#ifndef CAMERACHOOSER_H
#define CAMERACHOOSER_H


#include <QDialog>
#include <QElapsedTimer>

//-----前置声明-----
class EZCAP;
class QEvent;
class QProgressBar;
//-----------------

namespace Ui {
class CameraChooser;
}

class CameraChooser : public QDialog
{
    Q_OBJECT
public:
    explicit CameraChooser(QWidget *parent = 0);
    ~CameraChooser();

protected:
    bool eventFilter(QObject *watched, QEvent *event);

private slots:
    void on_coBox_cameraChooser_currentTextChanged(const QString &arg1);

    void on_cancelBtn_cameraChooser_clicked();

    void on_okBtn_cameraChooser_clicked();

    void on_logo_cameraChooser_clicked();

    void resetUI();

    void on_comboBox_readmode_currentIndexChanged(int index);

signals:
    void connect_camera();

public:
    Ui::CameraChooser *ui;

private:
    //连接相机期间，progressBar_Connect 持续转动的进度指示（无实际进度数值）
    bool            isConnecting;       //正在连接相机
    bool            isConnectRequested; //OK 已点击一次，等待开始连接
    bool            isCancelOnFinish;   //连接结束后关闭对话框（连接成功自动关闭 / 用户点了 Cancel）
    mutable QProgressBar *connectProgressBar;
    QElapsedTimer   connectionElapsed;

    //下面几个是工作线程里执行 SDK 初始化后带回来的结果，只在界面线程读取
    bool            workerOpened;
    quint32         workerReadModeRet;
    quint32         workerStreamModeRet;
    quint32         workerInitRet;

    void        beginConnect();
    void        finishConnect();
    void        connectCamera();
    void        runSdkInit();
    bool        waitForSdkInit();
    void        refreshProgressBar();
    void        setConnectIndicatorVisible(bool visible);
    QProgressBar *busyProgressBar() const;

};

extern class CameraChooser *cameraChooser;//define global class object

#endif // CAMERACHOOSER_H
