#ifndef FRAMETOOLCAL_H
#define FRAMETOOLCAL_H

#include <QDialog>
#include <QEvent>

namespace Ui {
class FrameToolCal;
}

class FrameToolCal : public QDialog
{
    Q_OBJECT

public:
    /* 把图像校正的启用状态同步到 Tools -> FrameCalibration 的勾选状态 */
    void updateMenuState();
    explicit FrameToolCal(QWidget *parent = nullptr);
    ~FrameToolCal();

protected:
    void changeEvent(QEvent *event) override;

private slots:

    void on_rBtn_FrameCal_toggled(bool checked);

    void on_rBtn_DarkCal_toggled(bool checked);

    void on_pBtn_SelectDark_clicked();

    void on_pBtn_SelectFlat_clicked();

    void on_pBtn_SelectBias_clicked();

    void on_pBtn_EnableCal_clicked();

private:
    Ui::FrameToolCal *ui;

    QString darkPath;
    QString flatPath;
    QString biasPath;
};

extern class FrameToolCal *frameToolCal_dialog;

#endif // FRAMETOOLCAL_H
