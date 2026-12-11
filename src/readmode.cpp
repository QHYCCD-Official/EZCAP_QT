#include "include/readmode.h"
#include "ui_readmode.h"
#include "ezCap.h"
//#include "qhyccdStatus.h"
#include "include/dllqhyccd.h"
#include "outputdebug.h"
#include <QDebug>
#include <QListView>
#include <QTimer>
#include <QCoreApplication>

extern struct IX ix;
extern qhyccd_handle *camhandle;
ReadMode *readMode;

ReadMode::ReadMode(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ReadMode)
{
    ui->setupUi(this);

    this->setFixedSize(this->width(), this->height());//设置窗口不可改变大小
    this->setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    ui->comboBox_readmode->setView(new QListView());
    mainWidget = (EZCAP*)this->parentWidget();//获取父窗口指针

    //默认不显示进度条：只有点 OK 开始连接后才出现
    setConnecting(false);
}

ReadMode::~ReadMode()
{
    delete ui;
}

void ReadMode::showEvent(QShowEvent *){
    if(auto_select){
        qDebug() << "auto select readMode by ini file: autoConnectLive";
        QTimer::singleShot(1000, this, SLOT(on_okpBtn_readmode_clicked()));
    }
}

void ReadMode::on_comboBox_readmode_currentIndexChanged(int index)
{
    if(index == -1)
    {
        ui->okpBtn_readmode->setEnabled(false);
    }
    else
    {
        ix.ReadMode=index;
        ui->okpBtn_readmode->setEnabled(true);
    }
}
void ReadMode::resetUI()
{
    ui->retranslateUi(this);
}

/* 切换"连接中"状态：进度条为忙碌模式（min==max==0，循环滚动） */
void ReadMode::setConnecting(bool connecting)
{
    ui->progressBar_Connect->setVisible(connecting);
    ui->label_Connecting->setVisible(connecting);

    ui->comboBox_readmode->setEnabled(!connecting);
    ui->okpBtn_readmode->setEnabled(!connecting);
    ui->cancelBtn_readmode->setEnabled(!connecting);

    if(connecting)
        ui->progressBar_Connect->setRange(0, 0);
    else
        ui->progressBar_Connect->setRange(0, 100);
}

void ReadMode::on_okpBtn_readmode_clicked()
{
    //先切到"连接中"并刷新一次界面，让进度条立刻出现，
    //然后只通知外层继续连接；窗口保持显示，连接结束时由外层关闭
    setConnecting(true);
    QCoreApplication::processEvents();

    //ReadMode 的实际设置交给外层连接流程（它在工作线程里执行，不会卡住界面）
    mainWidget->canConnect = true;

    emit connectRequested();
}

/* Cancel：关闭窗口并中止本次连接，不做任何连接操作 */
void ReadMode::on_cancelBtn_readmode_clicked()
{
    mainWidget->canConnect = false;

    emit cancelRequested();
    close();
}
