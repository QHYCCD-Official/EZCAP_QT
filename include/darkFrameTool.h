#ifndef DARKFRAMETOOL_H
#define DARKFRAMETOOL_H

#include <QDialog>
#include <QDebug>
#include <QTimer>
#include <QFileDialog>
#include <QMessageBox>
#include <QMouseEvent>
#include <QSettings>
#include <QMutex>
#include <QItemDelegate>
#include <QShowEvent>
#include <QElapsedTimer>

namespace Ui {
class DarkFrameTool;
}

class DarkFrameTool : public QDialog
{
    Q_OBJECT

public:
    explicit DarkFrameTool(QWidget *parent = 0);
    ~DarkFrameTool();

    void Save2PLN(QString name,int rowcount,int value[],const QString &expText = QString());

private slots:

    void on_pBtn_startcapture_clicked();

    /* 相机连接后：把采集面板三组控件的取值范围同步到本窗口 */
    void camera_connected();

    /* 校正帧类型：切换时自动套用建议参数与默认保存目录 */
    void on_radioButton_DarkFrame_toggled(bool checked);
    void on_radioButton_FlatFrame_toggled(bool checked);
    void on_radioButton_BiasFrame_toggled(bool checked);

    /* 选择保存目录 / 打开保存目录 */
    void on_pushButton_FrameSaveFolder_clicked();
    void on_pushButton_OpenSaveFolder_clicked();

    /* 连续模式：轮询累加进度，够张数后写母版 */
    void onCaptureTimer();

protected:
    void showEvent(QShowEvent *event);
    /* 窗口尺寸变化时重新省略状态文本，保证长文本不会反过来撑大窗口 */
    void resizeEvent(QResizeEvent *event);

private:
    /* 状态栏文本：按当前可用宽度省略显示，避免长文本改变对话框尺寸 */
    void setStatusText(const QString &text);

    /* 按类型套用建议参数：0 暗场 / 1 平场 / 2 Bias */
    void applyCalibrationDefaults(int type);

    /* 当前类型对应的默认保存目录 */
    QString defaultSaveDir(int type) const;

    /* 当前实际使用的保存目录（自定义优先） */
    QString currentSaveDir() const;

    /* 刷新保存目录按钮上的文字 */
    void updateSaveFolderButton();

    /* 校正帧的默认文件名称（类型 + 时间戳），同步给 planner 的文件名输入框 */
    QString defaultFrameBaseName() const;

    /* 连续模式：从实时流累加校正帧（不经过 planner） */
    void startContinuousCapture(int gain, int offset, int repeat);
    void finishContinuousCapture();

    /* 连续模式：把本窗口参数应用到实时面板/相机，并在结束后恢复 */
    void applyLiveParameters(int gain, int offset);
    void saveLiveParameters();
    void restoreLiveParameters();

    /* 按当前工作模式取亮场参数：单帧取采集面板，连续模式取实时面板/ix */
    int    sourceGain() const;
    int    sourceOffset() const;
    double sourceExposureValue() const;

    /* 把采集面板三组控件的范围/数值/曝光单位同步到本窗口 */
    void syncRangesFromCaptureMenu();
    void syncValuesFromCaptureMenu();

    /* 按曝光单位设置滑条范围（与采集面板相同），并把越界数值纠正到最大/最小值 */
    void applyExpUnit(int index);
    void onExpUnitChanged(int index);

    Ui::DarkFrameTool *ui;

    /* 完整的状态文本（label 上显示的是按宽度省略后的版本） */
    QString m_statusText;

    /* 本窗口曝光值当前使用的单位：一个单位等于多少微秒（与 ix.ExpUnit 相同） */
    double m_expUnit;

    /* 当前选择的校正帧类型：0 暗场 / 1 平场 / 2 Bias */
    int m_calType;

    /* 每类各自记住的自定义保存目录，空表示使用默认目录 */
    QString m_customDir[3];

    /* 连续模式校正帧拍摄 */
    QTimer        *m_capTimer;
    QElapsedTimer  m_capWatch;
    bool           m_capturing;
    bool           m_shutterClosed;
    quint32        m_lastCollected;
    int            m_savedGain;
    int            m_savedOffset;
    double         m_savedExpMs;

    /* 连续模式拍摄前保存的实时面板参数 */
    int            m_liveUnitSaved;
    QString        m_liveExpSaved;
    QString        m_liveGainSaved;
    QString        m_liveOffsetSaved;
    bool           m_liveSaved;
};

extern class DarkFrameTool *darkFrameTool_dialog;//定义全局类对象，供主界面类中使用

#endif // PHDLINK_H
