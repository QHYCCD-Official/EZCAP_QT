#ifndef READMODE_H
#define READMODE_H

#include <QDialog>

class EZCAP;
namespace Ui {
class ReadMode;
}

class ReadMode : public QDialog
{
    Q_OBJECT

public:
    explicit ReadMode(QWidget *parent = 0);
    ~ReadMode();

    /* 连接中：显示循环滚动的进度条，并禁用下拉框与按钮 */
    void setConnecting(bool connecting);

signals:
    /* OK：请求外层继续连接（对话框保持显示，直到连接结束） */
    void connectRequested();
    /* Cancel：外层应中止本次连接 */
    void cancelRequested();

private slots:
    //void on_cancelpBtn_readmode_clicked();

    void on_comboBox_readmode_currentIndexChanged(int index);

    void resetUI();
    void on_okpBtn_readmode_clicked();
    void on_cancelBtn_readmode_clicked();

public://private
    Ui::ReadMode *ui;
    void showEvent(QShowEvent *);
    bool auto_select =false;
};
extern class ReadMode *readMode;
#endif // READMODE_H
