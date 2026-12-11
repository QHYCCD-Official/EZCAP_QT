#include <QApplication>
#include <QPushButton>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QDir>
#include <QDebug>
#include <QMessageBox>
#include <QStyleFactory>
#include <QLibrary>
#include <QDebug>
#include <QScreen>
#include <QProgressBar>
#include <QLabel>
#include <QVBoxLayout>
#include <QSettings>
#include <QTranslator>
#include <cstdio>
#include <exception>

#include "ezCap.h"
#include "mcpIpcServer.h"
#include "qhyccdstruct.h"
#include "windowsTimerResolution.h"

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
#include <QTextCodec>
#endif

QString logFileFullName;

char _mali_clz_lut[256] = {
    8, 7, 6, 6, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
#ifdef Q_OS_WIN
#include <windows.h>
#endif

/*
 * 未处理异常（访问冲突等）日志：
 * 崩溃时把异常码、异常地址、模块基址以及调用栈（RVA）写入 log/crash_*.log，
 * 事后可用 addr2line -e EZCAP.exe -f -C <rva> 还原到源码行。
 * 这里只用 Win32 API，避免在堆已损坏时再次崩溃。
 */
#ifdef Q_OS_WIN
static LONG WINAPI ezcapCrashHandler(EXCEPTION_POINTERS *info)
{
    wchar_t exePath[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, exePath, MAX_PATH);

    for(int i = (int)wcslen(exePath) - 1; i > 0; i--)
    {
        if(exePath[i] == L'\\')
        {
            exePath[i + 1] = 0;
            break;
        }
    }

    wchar_t logDir[MAX_PATH] = {0};
    wsprintfW(logDir, L"%slog", exePath);
    CreateDirectoryW(logDir, NULL);

    SYSTEMTIME st;
    GetLocalTime(&st);

    wchar_t fileName[MAX_PATH] = {0};
    wsprintfW(fileName, L"%s\\crash_%04d%02d%02d_%02d%02d%02d.log",
              logDir, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    HANDLE file = CreateFileW(fileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if(file == INVALID_HANDLE_VALUE)
        return EXCEPTION_EXECUTE_HANDLER;

    char buffer[8192] = {0};
    int len = 0;

    const HMODULE moduleBase = GetModuleHandleW(NULL);

    len += wsprintfA(buffer + len,
            "EZCAP crash report\r\n"
            "time       : %04d-%02d-%02d %02d:%02d:%02d\r\n"
            "excode     : 0x%08X\r\n"
            "exaddress  : 0x%p\r\n"
            "modulebase : 0x%p\r\n"
            "exrva      : 0x%08I64X\r\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
            (unsigned int)info->ExceptionRecord->ExceptionCode,
            info->ExceptionRecord->ExceptionAddress,
            (void *)moduleBase,
            (unsigned long long)((char *)info->ExceptionRecord->ExceptionAddress - (char *)moduleBase));

    void *frames[48] = {0};
    USHORT frameCount = RtlCaptureStackBackTrace(0, 48, frames, NULL);

    len += wsprintfA(buffer + len, "stack (%u frames):\r\n", (unsigned int)frameCount);
    for(USHORT i = 0; i < frameCount && len < 7600; i++)
    {
        len += wsprintfA(buffer + len, "  #%02u 0x%p  rva 0x%08I64X\r\n",
                         (unsigned int)i, frames[i],
                         (unsigned long long)((char *)frames[i] - (char *)moduleBase));
    }

    DWORD written = 0;
    WriteFile(file, buffer, (DWORD)len, &written, NULL);
    CloseHandle(file);

    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

//回调函数实现debug信息到文件
void myMessageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    QByteArray localMsg = msg.toLocal8Bit();
    QString logText = "";
    switch (type)
    {
    case QtDebugMsg:
        //logText = QString("\tDebug\t %1 (%2:%3, %4)").arg(localMsg.constData()).arg(context.file).arg(context.line).arg(context.function);
        logText = QString("\tDebug\t %1").arg(localMsg.constData());
        break;
    case QtInfoMsg:
        logText = QString("\tInfo\t %1").arg(localMsg.constData());
        break;
    case QtWarningMsg:
        logText = QString("\tWarning\t %1").arg(localMsg.constData());
        break;
    case QtCriticalMsg:
        logText = QString("\tCritical\t %1").arg(localMsg.constData());
        break;
    case QtFatalMsg:
        logText = QString("\tFatal\t %1").arg(localMsg.constData());
        break;
    }

    QDateTime dt = QDateTime::currentDateTime();//获取系统现在的时间
    QString current_date = dt.toString("yyyy/MM/dd hh:mm:ss");

    QFile outFile(logFileFullName);
    if(outFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
    {
        QTextStream logTextStream(&outFile);
        logTextStream << current_date << logText << QT_ENDL;

        outFile.flush();
        outFile.close();
    }
    else
    {
        qDebug() << "Failed to open log file.";
    }
    // Preserve the fatal message on disk before terminating the process.
    if(type == QtFatalMsg) abort();
}

static void installMsgHandler()
{
    //create a logfilename with current datatime
    QDateTime dt = QDateTime::currentDateTime();//get the current system datatime
    QString current_date = dt.toString("yyyy-MM-dd.hh-mm-ss");

    QString logPath = QCoreApplication::applicationDirPath() + "/log";
    logPath = QDir::toNativeSeparators(logPath);

    QDir logdir;
    if(!logdir.exists(logPath))
        logdir.mkdir(logPath); //if log folder not exists, make it

    QString logfileName = current_date + ".log";
    logFileFullName = logPath + "/" + logfileName;
    logFileFullName = QDir::toNativeSeparators(logFileFullName);

#ifdef QT_NO_DEBUG_OUTPUT
    qInstallMessageHandler(myMessageOutput);
#else
    qInstallMessageHandler(0);  //To restore the message handler, will output to console
#endif

}

/* 未捕获异常（多为 OpenCV 断言失败）时记录原因：否则只会看到程序直接闪退 */
static void ezcapTerminateHandler()
{
    QString reason = QStringLiteral("unknown exception");

    try
    {
        std::exception_ptr eptr = std::current_exception();
        if(eptr)
            std::rethrow_exception(eptr);
    }
    catch(const std::exception &e)
    {
        reason = QString::fromLocal8Bit(e.what());
    }
    catch(...)
    {
        reason = QStringLiteral("non-std exception");
    }

    qCritical("terminate: uncaught exception | %s", qPrintable(reason));
    std::abort();
}

/* 接管 terminate，并把 stderr 重定向到文件（OpenCV 自己的 terminate 处理会往 cerr 打印断言详情） */
static void installTerminateHandler(const QString &logFileName)
{
    std::set_terminate(ezcapTerminateHandler);

#ifdef Q_OS_WIN
    QString errFileName = logFileName;
    errFileName.replace(QStringLiteral(".log"), QStringLiteral(".stderr.log"));
    if(FILE *errFile = freopen(QDir::toNativeSeparators(errFileName).toLocal8Bit().constData(), "a", stderr))
        setvbuf(errFile, NULL, _IOLBF, 0);
#else
    Q_UNUSED(logFileName)
#endif
}

/* 启动时的 Loading 窗口：InitQHYCCDResource 在部分机型/驱动上要好几秒，
   先给用户一个"正在启动"的反馈，初始化完成后关闭再显示主窗口 */
static QWidget *createLoadingWindow()
{
    QWidget *loading = new QWidget(NULL, Qt::SplashScreen | Qt::FramelessWindowHint);
    loading->setObjectName(QStringLiteral("loadingWindow"));
    loading->setWindowTitle(QStringLiteral("EZCAP"));

    //沿用主界面的深色风格：主窗口 #101010、面板/对话框 #252525、边框 #434343、文字 #cdcdcd；
    //进度条不单独设样式，直接走全局 qss/style.qss，与 readmode / cameraChooser 里的保持一致
    loading->setStyleSheet(QStringLiteral(
        "QWidget#loadingWindow { background-color: #252525; border: 1px solid #434343; }"
        "QLabel#loadingTitle { color: #e8e8e8; }"
        "QLabel#loadingMessage { color: #cdcdcd; }"
        "QLabel#loadingNote { color: #8c8c8c; }"));

    QVBoxLayout *layout = new QVBoxLayout(loading);
    layout->setContentsMargins(26, 22, 26, 22);
    layout->setSpacing(9);

    QLabel *title = new QLabel(QObject::tr("EZCAP"), loading);
    title->setObjectName(QStringLiteral("loadingTitle"));
    QFont titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 4);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setAlignment(Qt::AlignCenter);

    QLabel *message = new QLabel(QObject::tr("Loading ..."), loading);
    message->setObjectName(QStringLiteral("loadingMessage"));
    message->setAlignment(Qt::AlignCenter);

    QProgressBar *bar = new QProgressBar(loading);
    bar->setRange(0, 0);//忙碌模式：持续循环滚动
    bar->setTextVisible(false);
    bar->setMinimumWidth(320);

    QLabel *note = new QLabel(QObject::tr("Initializing camera SDK, please wait..."), loading);
    note->setObjectName(QStringLiteral("loadingNote"));
    note->setAlignment(Qt::AlignCenter);

    layout->addWidget(title);
    layout->addWidget(message);
    layout->addWidget(bar);
    layout->addWidget(note);

    loading->resize(380, 160);

    if(QScreen *screen = QGuiApplication::primaryScreen())
    {
        const QRect area = screen->availableGeometry();
        loading->move(area.center() - QPoint(loading->width() / 2, loading->height() / 2));
    }

    return loading;
}

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN32

#if(QT_VERSION >= QT_VERSION_CHECK(4,0,0))
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif

    QApplication a(argc, argv);

    const float DEFAULT_DPI = 96.0;
    QList<QScreen*> screens = QApplication::screens();

    if (screens.size() > 0) {
        QScreen* screen = screens[0];
        double dpiX = screen->logicalDotsPerInch();
          //rate = dpiX / 96.0;
        float fontSize = dpiX / DEFAULT_DPI;
        if (fontSize < 1.1) {
            fontSize = 1.0;
        } else if (fontSize < 1.4) {
            fontSize = 1.25;
        } else if (fontSize < 1.6) {
            fontSize = 1.5;
        } else if (fontSize < 1.8) {
            fontSize = 1.75;
        } else {
            fontSize = 2.0;
        }
        QFont font = a.font();
        font.setPointSize(font.pointSize()*fontSize);
        a.setFont(font);
    }
#else
    QApplication a(argc, argv);
#endif

    // 统一应用程序样式（在可能弹出任何对话框之前设置）
    WindowsTimerResolutionGuard processTimerResolution(1);

    //启动阶段的提示弹窗（例如找不到 SDK）和 Loading 窗口都走 tr()，而主窗口的翻译是在
    //EZCAP 构造里才装的，所以这里先按 EZCAP.ini 保存的语言（Language = EN/CN/JP）装一份，
    //否则这些界面永远是英文。EZCAP 构造时会再装一份，以主窗口的设置为准。
    QTranslator startupTranslator;
    {
        QSettings iniRead(QCoreApplication::applicationDirPath() + "/EZCAP.ini",
                          QSettings::IniFormat);
        iniRead.beginGroup("SoftSetting");     //语言存在 [SoftSetting] 组里
        const QString lang = iniRead.value("Language", "EN").toString();
        iniRead.endGroup();

        QString qmFile = QStringLiteral(":/language/lan_en_us.qm");
        if(lang.compare("CN") == 0)      qmFile = QStringLiteral(":/language/lan_zh_cn.qm");
        else if(lang.compare("JP") == 0) qmFile = QStringLiteral(":/language/lan_ja_jp.qm");
        else if(lang.compare("FR") == 0) qmFile = QStringLiteral(":/language/lan_fr_fr.qm");
        else if(lang.compare("ES") == 0) qmFile = QStringLiteral(":/language/lan_es_es.qm");
        else if(lang.compare("RU") == 0) qmFile = QStringLiteral(":/language/lan_ru_ru.qm");
        else if(lang.compare("DE") == 0) qmFile = QStringLiteral(":/language/lan_de_de.qm");

        if(startupTranslator.load(qmFile))
            QCoreApplication::installTranslator(&startupTranslator);
        else
            qCritical() << "startup translator load failed:" << qmFile;
    }

    QApplication::setStyle(QStyleFactory::create("Fusion"));
    // 设置应用样式表，确保 QMessageBox 与主界面风格一致
    QString qss;
    QFile qssFile(":/qss/style.qss");
    qssFile.open(QFile::ReadOnly);
    if(qssFile.isOpen())
    {
        qss = QLatin1String(qssFile.readAll());
        a.setStyleSheet(qss);
        qssFile.close();
    }

    // 检测SDK文件是否存在（需在 QApplication 创建后再进行，以便可弹窗提示）
    QString dll_path;
#ifdef Q_OS_WIN
    dll_path = QCoreApplication::applicationDirPath() + "/qhyccd.dll";
#endif
#ifdef Q_OS_UNIX
    dll_path = "/usr/local/lib/libqhyccd.so";
#endif
#ifdef Q_OS_MAC
    dll_path = QCoreApplication::applicationDirPath() + "/../Frameworks/libqhyccd.20.dylib";
#endif
    QFile dll_file(dll_path);
    if(!dll_file.exists())
    {
        QMessageBox::critical(nullptr,
                              QObject::tr("Error"),
                              QObject::tr("No SDK file be found!"),
                              QMessageBox::Ok);
        return -1;
    }

    installMsgHandler();

    //OpenCV 断言失败会抛 cv::Exception，未被捕获时其 terminate 处理会直接 abort()
    //（界面表现就是闪退）。接管后至少能在日志里看到断言原文。
    installTerminateHandler(logFileFullName);

#ifdef Q_OS_WIN
    SetUnhandledExceptionFilter(ezcapCrashHandler);
#endif

//    libqhyccd =new dllqhyccd();
//    unsigned int ret=NULL;
    QDir *temp = new QDir;
    bool exist = temp->exists("./Bias");
    if(!exist)
    {
        bool ok = temp->mkdir("./Bias");
        if(ok)
        {
            qDebug() << "mkdir Bias failed" << QT_ENDL;
        }
    }
    exist = temp->exists("./Black");
    if(!exist)
    {
        bool ok = temp->mkdir("./Black");
        if(ok)
        {
            qDebug() << "mkdir Black failed" << QT_ENDL;
        }
    }
//    ret =libqhyccd->InitQHYCCDResource(); //ret = InitQHYCCDResource();
//    if(ret != QHYCCD_SUCCESS)
//    {
//        qCritical("InitQHYCCDResource: failed");
//        if(libqhyccd)
//        {
//            delete libqhyccd;
//            libqhyccd=NULL;
//        }
//    }
//    else
//    {
//        qDebug() << "EZCAP   InitQHYCCDSDK success";
//    }
//20200426 lyl 修正样式
    // 样式与样式表已在 SDK 检测前设置，避免重复设置
//    double rate = 0;
//    QList<QScreen*> screens = QApplication::screens();
//    if (screens.size() > 0) {
//        QScreen* screen = screens[0];
//        double dpi = screen->logicalDotsPerInch();
//        rate = dpi / 96.0;
//        if (rate < 1.1) {
//            rate = 1.0;
//        } else if (rate < 1.4) {
//            rate = 1.25;
//        } else if (rate < 1.6) {
//            rate = 1.5;
//        } else if (rate < 1.8) {
//            rate = 1.75;
//        } else {
//            rate = 2.0;
//        }
//    }
//    qputenv("QT_SCALE_FACTOR", QString::number(rate).toLatin1());
    //双击后先弹出 Loading 窗口：SDK 资源初始化要几秒，这段时间空着什么都没有，
    //用户会以为程序没启动
    QWidget *loadingWindow = createLoadingWindow();
    loadingWindow->show();
    QCoreApplication::processEvents();

    EZCAP w;

    //主窗口显示之前完成 SDK 资源初始化（工作线程执行，Loading 窗口持续滚动），
    //showEvent() 里的 initLibqhyccd() 会因为已初始化而直接返回
    w.prepareSdkResource();

    loadingWindow->close();
    delete loadingWindow;
    loadingWindow = NULL;
    McpIpcServer mcpServer(&w);
    const QStringList args = QCoreApplication::arguments();
    if (McpIpcServer::isEnabledByEnv() || McpIpcServer::isEnabledByArgs(args)) {
        QString errorMessage;
        if (!mcpServer.start(McpIpcServer::defaultServerName(), &errorMessage)) {
            qWarning() << "MCP IPC server failed to start:" << errorMessage;
        } else {
            qInfo() << "MCP IPC server listening on"
                    << McpIpcServer::defaultServerName();
        }
    }
    w.resize(1250,800);//*rate *rate
    w.show();
    return a.exec();
}
