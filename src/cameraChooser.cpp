#include "include/cameraChooser.h"
#include "ui_cameraChooser.h"
#include "ezCap.h"
#include "mainMenu.h"
#include "managementMenu.h"
#include "ui_managementMenu.h"
//20200220 lyl Add ReadMode Dialog
//#include "readmode.h"
//#include "ui_readmode.h"
#include "outputdebug.h"
#include <QException>

#include "favorite.h"
#include "ui_favorite.h"

#include "liveCapThread.h"
#include "threadProcessImage.h"
#include "gpsTool.h"
//#include "qhyccdStatus.h"
#include "include/dllqhyccd.h"
#include "include/fpgaAccess.h"
#include <QDebug>
#include <QApplication>
#include <QEvent>
#include <QEventLoop>
#include <QKeyEvent>
#include <QThread>
#include <QLayout>
#include <QProgressBar>
#include <QMessageBox>
#include <QDesktopServices>
#include <QUrl>
#include <QtCore/QtGlobal>
#include <QScrollArea>
#include <QTimer>

extern struct IX ix;

extern qhyccd_handle *camhandle;

CameraChooser *cameraChooser;

//未完成的进度条也就是"忙碌"进度条的取值范围：minimum == maximum == 0 时进度条持续滚动，不显示百分比
#define CONNECT_BUSY_PROGRESS_VALUE 0
#define CONNECT_BUSY_MIN_MS         300     //进度条至少显示这么久，避免一闪而过

//char camid[64];
extern char camid[64];

CameraChooser::CameraChooser(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::CameraChooser)
{
    ui->setupUi(this);

    isConnecting        = false;
    isConnectRequested  = false;
    isCancelOnFinish    = false;
    workerOpened        = false;
    workerReadModeRet   = 0;
    workerStreamModeRet = 0;
    workerInitRet       = 0;

    connectProgressBar  = ui->progressBar_Connect; //ui 里的忙碌进度条，表示"正在连接"

    //界面改成 QGridLayout 后，对话框大小交给布局决定：
    //SetFixedSize 让对话框始终等于"可见内容"的需求大小，隐藏 label_Connecting /
    //progressBar_Connect 的那几行就不再占位置，窗口会自己收窄，不会留一片空白。
    ui->gridLayout->setSizeConstraint(QLayout::SetFixedSize);
    this->setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);// hide the "?" help button ont the title bar

    mainWidget = (EZCAP*)this->parentWidget();//获取父窗口指针

    //进度条和说明文字默认隐藏，只在连接相机期间一起显示
    refreshProgressBar();
    setConnectIndicatorVisible(false);

    //连接相机期间屏蔽 Esc / 回车：这两个键会直接关闭或接受对话框，
    //对话框一旦关闭，SDK 初始化还没返回就会被继续执行下去。
    installEventFilter(this);
    ui->okBtn_cameraChooser->installEventFilter(this);
    ui->cancelBtn_cameraChooser->installEventFilter(this);
}

CameraChooser::~CameraChooser()
{
    delete ui;
}

/**
 * @brief CameraChooser::eventFilter
 * 连接相机期间屏蔽 Esc / 回车。这两个键会让 QDialog 直接关闭或 accept 对话框，
 * 而此时 SDK 初始化还跑在工作线程里、connectCamera() 还没走到收尾，
 * 对话框一旦消失，后续的界面更新就会落到一个已经关闭的窗口上。
 * 连接结束后控件恢复正常，用户可以照常取消。
 */
bool CameraChooser::eventFilter(QObject *watched, QEvent *event)
{
    if(!isConnecting || event->type() != QEvent::KeyPress)
        return QDialog::eventFilter(watched, event);

    const int key = static_cast<QKeyEvent *>(event)->key();
    if(key != Qt::Key_Escape && key != Qt::Key_Return && key != Qt::Key_Enter)
        return QDialog::eventFilter(watched, event);

    //连接期间不响应 Esc / 回车（避免靠 processEvents() 关掉或接受对话框）
    return true;
}

/**
 * @brief CameraChooser::busyProgressBar
 * @return 表示"正在连接"的忙碌进度条。正常情况下就是 ui 里的 progressBar_Connect；
 *         如果以后把进度条挪到父窗口上，这里退回按名字去找，不至于整块功能失效。
 */
QProgressBar *CameraChooser::busyProgressBar() const
{
    if(connectProgressBar == NULL && mainWidget != NULL)
        connectProgressBar = mainWidget->findChild<QProgressBar *>("progressBar_Connect");

    return connectProgressBar;
}

/**
 * @brief CameraChooser::setConnectIndicatorVisible
 * "正在连接"的提示由 label_Connecting（文字）和 progressBar_Connect（滚动条）两部分组成，
 * 它们必须一起显示、一起隐藏。所有显示状态都只通过这一个函数改，避免两处漏改导致只剩一半。
 */
void CameraChooser::setConnectIndicatorVisible(bool visible)
{
    QProgressBar *bar = busyProgressBar();
    if(bar != NULL)
        bar->setVisible(visible);

    ui->label_Connecting->setVisible(visible);

    //隐藏的控件在布局里不占位置（QWidgetItem::isEmpty() 对隐藏控件返回 true），
    //所以这里让布局立即重算一次，对话框会跟着收到"刚好装下可见内容"的大小。
    //invalidate() 先清掉已激活标记，否则 activate() 会直接返回、不重新设置尺寸。
    ui->gridLayout->invalidate();
    ui->gridLayout->activate();
}

/**
 * @brief CameraChooser::refreshProgressBar
 * 把进度条置为"未完成"形态（minimum == maximum == 0）并请求重绘。
 * 真正让它转起来的是 Qt 自己的动画定时器，前提是事件循环在跑，见 waitForSdkInit()。
 */
void CameraChooser::refreshProgressBar()
{
    QProgressBar *bar = busyProgressBar();
    if(bar == NULL)
        return;

    //minimum == maximum == 0：未完成的进度条，持续滚动，不显示实际进度数值
    bar->setRange(CONNECT_BUSY_PROGRESS_VALUE, CONNECT_BUSY_PROGRESS_VALUE);
    bar->setValue(CONNECT_BUSY_PROGRESS_VALUE);
    bar->setTextVisible(false);
    bar->update();
}

/**
 * @brief CameraChooser::beginConnect
 * 连接开始：显示忙碌进度条并锁住输入，让界面先反映出"正在连接"。
 */
void CameraChooser::beginConnect()
{
    isConnecting = true;
    connectionElapsed.start();

    refreshProgressBar();
    setConnectIndicatorVisible(true);

    ui->okBtn_cameraChooser->setEnabled(false);
    ui->cancelBtn_cameraChooser->setEnabled(false);
    ui->logo_cameraChooser->setEnabled(false);
    ui->coBox_cameraChooser->setEnabled(false);
    ui->comboBox_readmode->setEnabled(false);
    //连接期间把鼠标手势还原，避免在忙碌进度条上还显示手型
    ui->coBox_cameraChooser->setCursor(Qt::ArrowCursor);

    //先把进度条和禁用状态画出来，避免 SDK 一上来就把第一次重绘拖到后面
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

/**
 * @brief CameraChooser::runSdkInit
 * 在【工作线程】里执行耗时的 SDK 初始化，结果写进成员变量，回到界面线程再取用。
 * 注意：这里刻意不碰任何界面对象，也不弹对话框。
 */
void CameraChooser::runSdkInit()
{
    workerOpened        = false;
    workerReadModeRet   = QHYCCD_ERROR;
    workerStreamModeRet = QHYCCD_ERROR;
    workerInitRet       = QHYCCD_ERROR;

    camhandle = libqhyccd->OpenQHYCCD(camid);
    if(camhandle == NULL)
        return;

    workerOpened = true;
    // Check before changing sensor settings; the FPGA may still be saving autonomously.
    if(!qhyCanInitializeCamera(camhandle, ix.CamID))
    {
        workerInitRet = QHYCCD_EMMC_ERROR_BUSY;
        return;
    }
    workerReadModeRet   = libqhyccd->SetQHYCCDReadMode(camhandle, ix.ReadMode);
    workerStreamModeRet = libqhyccd->SetQHYCCDStreamMode(camhandle, ix.camStreamMode);
    workerInitRet       = libqhyccd->InitQHYCCD(camhandle);
    if(workerInitRet == QHYCCD_SUCCESS && !qhyCanInitializeCamera(camhandle, ix.CamID))
        workerInitRet = QHYCCD_ERROR;
}

/**
 * @brief CameraChooser::waitForSdkInit
 * 起一个工作线程跑 runSdkInit()，界面线程在嵌套事件循环里等它结束。
 *
 * 这是本功能的关键：以前 SDK 调用直接在界面线程里同步执行，事件循环被整个堵住，
 * 进度条的动画定时器（QStyleAnimation，依赖事件循环推进）根本得不到执行，
 * 所以界面看起来就是"卡死"。把阻塞调用挪到工作线程后，界面线程始终留在正常的事件循环里，
 * 进度条就能自己转起来。SDK 本身在本工程里已经被采集线程等大量跨线程调用，这样做和现有用法一致。
 *
 * @return true = OpenQHYCCD 成功
 */
bool CameraChooser::waitForSdkInit()
{
    QThread *worker = QThread::create([this]() { runSdkInit(); });

    QEventLoop loop;
    connect(worker, &QThread::finished, &loop, &QEventLoop::quit);
    worker->start();

    //嵌套事件循环期间界面线程正常处理事件，进度条持续转动
    loop.exec();

    worker->wait();
    delete worker;

    return workerOpened;
}

/**
 * @brief CameraChooser::finishConnect
 * 连接结束：停下进度条并恢复控件，且保证进度条至少显示一个肉眼可见的最短时间，
 * 否则在"没有相机 / 相机秒连"的情况下进度条会一闪而过，看起来像没反应。
 */
void CameraChooser::finishConnect()
{
    //保证进度条至少显示一个肉眼可见的最短时间，否则"没有相机 / 相机秒连"时会一闪而过，
    //看起来像没反应。这里用内嵌事件循环等，进度条在这段时间里仍然在转。
    if(isConnecting && connectionElapsed.isValid())
    {
        const qint64 remaining = CONNECT_BUSY_MIN_MS - connectionElapsed.elapsed();
        if(remaining > 0)
        {
            QEventLoop loop;
            QTimer::singleShot(static_cast<int>(remaining), &loop, &QEventLoop::quit);
            loop.exec();
        }
    }

    isConnecting = false;

    setConnectIndicatorVisible(false);

    ui->okBtn_cameraChooser->setEnabled(ui->coBox_cameraChooser->currentText() != "");
    ui->cancelBtn_cameraChooser->setEnabled(true);
    ui->logo_cameraChooser->setEnabled(true);
    ui->coBox_cameraChooser->setEnabled(true);
    ui->comboBox_readmode->setEnabled(ix.ReadMode_Num > 1);
    ui->coBox_cameraChooser->setCursor(Qt::PointingHandCursor);

    //连接过程中用户点过 Cancel：连接已经结束，现在再关闭对话框
    if(isCancelOnFinish)
    {
        isCancelOnFinish = false;
        this->close();
    }
}

/**
 * @brief CameraChooser::on_coBox_cameraChooser_currentIndexChanged        
 */
void CameraChooser::on_coBox_cameraChooser_currentTextChanged(const QString &arg1)
{
    if(arg1 == "")//No Camera
    {
        ui->okBtn_cameraChooser->setEnabled(false);
    }
    else
    {
        ui->okBtn_cameraChooser->setEnabled(true);

        ix.CamID        = ui->coBox_cameraChooser->currentText();
        ix.CamModel     = ix.CamID.left(ix.CamID.lastIndexOf('-'));

        //根据相机ID获得的相机型号，查看之前连接的相机记录里是否有相同型号，如果有则使用之前保留的参数，若没有则使用SDK默认参数进行设置
        if(mainWidget->SearchCamFromIni(ix.CamModel + "-" + QString::number(ix.camStreamMode)))
        {
            ix.FoundCam = true;
            mainWidget->loadParasFromIni();
        }

        uint32_t ret    = QHYCCD_ERROR;
        QByteArray pstr = ix.CamID.toLatin1();

        memset(camid, '\0', 64);
        memcpy(camid, pstr.data(),pstr.size());

        camhandle = libqhyccd->OpenQHYCCD(camid);
        if(camhandle != NULL)
        {
            ix.ReadMode_Num = 0;
            ix.ReadMode_List.clear();//清空列表

            if(libqhyccd->GetQHYCCDNumberOfReadModes)
            {
                ret = libqhyccd->GetQHYCCDNumberOfReadModes(camhandle,&ix.ReadMode_Num);

                if(ix.ReadMode_Num >=1 && ret == QHYCCD_SUCCESS)
                {
                    for(int i = 0; i < ix.ReadMode_Num; i++)
                    {
                        if (libqhyccd->GetQHYCCDReadModeName(camhandle, i, ix.ReadMode_Name) == QHYCCD_SUCCESS)
                        {
                            ix.ReadMode_List.append(ix.ReadMode_Name);//列表填充
                        }
                    }

                    ui->comboBox_readmode->blockSignals(true);
                    ui->comboBox_readmode->clear();
                    ui->comboBox_readmode->addItems(ix.ReadMode_List);

                    if(ix.ReadMode_Num == 1)
                    {
                        OutputDebug("EZCAP | %s | %s | camReadMode = 0", __FILE__, __FUNCTION__);
                        ix.ReadMode = 0;
                        ui->comboBox_readmode->setEnabled(false);
                    }
                    else
                    {
                        if(!ix.FoundCam)
                        {
                            ix.ReadMode = 0;
                        }
                        ui->comboBox_readmode->setEnabled(true);
                    }
                    ui->comboBox_readmode->setCurrentIndex(ix.ReadMode);
                    ui->comboBox_readmode->blockSignals(false);
                }
                else
                {
                    OutputDebug("EZCAPWARNING | %s | %s | GetQHYCCDNumberOfReadModes() Failed!", __FILE__, __FUNCTION__);
                }
            }
            else
            {
                OutputDebug("EZCAPWARNING | %s | %s | GetQHYCCDNumberOfReadModes() Has No This Function!", __FILE__, __FUNCTION__);
            }

            ret = libqhyccd->CloseQHYCCD(camhandle);
            if(ret == QHYCCD_ERROR)
            {
                OutputDebug("EZCAPWARNING | %s | %s | CloseQHYCCD() Failed!", __FILE__, __FUNCTION__);
            }
        }
    }
}

/**
 * @brief CameraChooser::on_cancelBtn_cameraChooser_clicked       
 */
void CameraChooser::on_cancelBtn_cameraChooser_clicked()
{
    if(isConnecting)
    {
        //相机连接过程在同一个线程里同步执行，这里只能先记下"取消"，连接结束后再关闭，
        //不能直接 close()，否则对话框会在 OpenQHYCCD / InitQHYCCD 还没返回时就被销毁。
        isCancelOnFinish = true;
        return;
    }

    this->close();
}

/**
 * @brief CameraChooser::on_okBtn_cameraChooser_clicked 
 * 点击 OK：先把进度条画出来（beginConnect），再执行真正的相机连接（connectCamera）。
 */        
void CameraChooser::on_okBtn_cameraChooser_clicked()
{
    if(isConnecting || isConnectRequested)
        return;

    isConnectRequested = true;
    beginConnect();
    connectCamera();
}

/**
 * @brief CameraChooser::connectCamera
 * 真正的相机连接。耗时的 SDK 初始化交给工作线程（runSdkInit），界面线程在嵌套事件循环里等待，
 * 因此进度条在 SDK 执行期间能一直转动，不会出现"点了 OK 就卡住"。
 * 无论成功、失败还是中途取消，退出时都保证进度条停下。
 */
void CameraChooser::connectCamera()
{
    bool connected = false;

    QByteArray pstr = ix.CamID.toLatin1();

    memset(camid, '\0', 64);
    memcpy(camid, pstr.data(),pstr.size());

    //---- 耗时部分：工作线程执行，界面线程等它，进度条持续转动 ----
    const bool opened = waitForSdkInit();

    if(opened && workerInitRet == QHYCCD_SUCCESS)
    {
        uint32_t ret = QHYCCD_ERROR;

        ix.isConnected = true;
        mainWidget->resetFrameCount();

        OutputDebug("EZCAP | %s | %s | camReadMode = %d", __FILE__, __FUNCTION__, ix.ReadMode);

        if(workerReadModeRet != QHYCCD_SUCCESS)
        {
            OutputDebug("EZCAPWARNING | %s | %s | SetQHYCCDReadMode() Failed!", __FILE__, __FUNCTION__);
        }
        else
        {
            ix.ReadMode_Last = ix.ReadMode;
        }

        if(workerStreamModeRet != QHYCCD_SUCCESS)
        {
            OutputDebug("EZCAPWARNING | %s | %s | SetQHYCCDStreamMode() Failed! | StreamMode = %d", __FILE__, __FUNCTION__, ix.camStreamMode);
        }
        else
        {
            ix.lastCamStreamMode = ix.camStreamMode;
        }

        connected = true;

        ix.zoomMode = Zoom_SpecifyScaling;
        ix.scaleFactor = 1.0;
        mainMenuBar->actFitWindow->trigger();
        mainWidget->scrollArea_ImgShow->setWidgetResizable(true);

        /*
         * OSD(20200512lyl)
         */
        //列表填充
        ix.OSDList.clear();
        ix.OSDList.append("Disable OSD");
        ix.OSDList.append("HardwareFrameCounter");
        ix.OSDList.append("GPS Data");
        favorite_dialog->ui->comboBox_OSD->clear();
        favorite_dialog->ui->comboBox_OSD->addItems(ix.OSDList);

        //重连前先停掉上一次会话可能残留的采集线程与刷新定时器，
        //否则它们会继续访问即将被重建的图像缓冲，导致模式切换后崩溃
        if(mainWidget->liveCap && mainWidget->liveCap->isRunning())
            mainWidget->liveCap->closeThread();
        if(mainWidget->threadProcessImage->isRunning())
            mainWidget->threadProcessImage->stop();
        if(mainWidget->updateImgTimer->isActive())
            mainWidget->updateImgTimer->stop();
        if(mainWidget->updateFrameTimer->isActive())
            mainWidget->updateFrameTimer->stop();

        mainWidget->getParamsFromCamera();//设置界面控件初始状态

        // 发送相机连接信号
        emit connect_camera();

        if(ix.camStreamMode == 1)
        {
            mainWidget->setStretchLUT(mainWidget->Live_WPOS, mainWidget->Live_BPOS);
            managerMenu->ui->hSlider_bPos->setValue(mainWidget->Live_BPOS);
            managerMenu->ui->hSlider_wPos->setValue(mainWidget->Live_WPOS);

            ret = libqhyccd->BeginQHYCCDLive(camhandle);
            if(ret != QHYCCD_SUCCESS)
            {
                OutputDebug("EZCAPWARNING | %s | %s | BeginQHYCCDLive() Failed!", __FILE__, __FUNCTION__);
            }
            else
            {
                if(!mainWidget->liveCap->isRunning())
                    mainWidget->liveCap->start();
                if(!mainWidget->threadProcessImage->isRunning())
                    mainWidget->threadProcessImage->start();

                mainWidget->updateImgTimer->start(30);
                mainWidget->updateFrameTimer->start(300);
            }
        }
    }
    else
    {
        if(opened)
        {
            libqhyccd->CloseQHYCCD(camhandle);
            camhandle = NULL;
            ix.isConnected = false;
            qWarning("Camera chooser initialization or status check failed");
        }
        else
            qCritical("OpenQHYCCD: failure");
    }

    isConnectRequested = false;
    finishConnect();

    //---- 进度条已经收起，之后再弹提示框，避免提示框出现在"还在转"的状态里 ----
    if(!opened)
    {
        QMessageBox::critical(this,tr("Warning"),tr("Camera Connect Failure!"),QMessageBox::Ok);
        return;
    }
    if(!connected)
    {
        if(workerInitRet == QHYCCD_EMMC_ERROR_BUSY)
            QMessageBox::warning(this, tr("Camera unavailable"), tr("Camera is exposing or saving, or USB status is unavailable. Please wait and reconnect."), QMessageBox::Ok);
        else
            QMessageBox::critical(this,tr("Error"),tr("Camera can not connect as init failure!"),QMessageBox::Ok);
    }

    //连接成功后收起对话框，回到主界面；连接失败时保留对话框，让用户重新选择相机或重试。
    if(connected && !isCancelOnFinish)
    {
        this->close();
    }
}

/**
 * @brief CameraChooser::on_logo_cameraChooser_clicked      
 */
void CameraChooser::on_logo_cameraChooser_clicked()
{
    QDesktopServices::openUrl(QUrl("http://www.qhyccd.com"));
}

void CameraChooser::resetUI()
{
    ui->retranslateUi(this);
}

void CameraChooser::on_comboBox_readmode_currentIndexChanged(int index)
{
    OutputDebug("EZCAP | %s | %s | index = %d", __FILE__, __FUNCTION__, index);

    if(isConnecting)
    {
        //连接期间列表是禁用的，这里再确认一次，避免连接过程中 ReadMode 被改掉
        return;
    }

    if(index >= 0)
    {
        ix.ReadMode = index;
    }
    else
    {
        OutputDebug("EZCAPERROR | %s | %s | Index Value Error!", __FILE__, __FUNCTION__);
    }
}
