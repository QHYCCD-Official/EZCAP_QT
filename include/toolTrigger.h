#ifndef TOOLTRIGGER_H
#define TOOLTRIGGER_H

#include <QDialog>
#include <stdint.h>

class QTimer;
class QShowEvent;
class QHideEvent;

namespace Ui {
class ToolTrigger;
}

class ToolTrigger : public QDialog
{
    Q_OBJECT

public:
    explicit ToolTrigger(QWidget *parent = nullptr);
    ~ToolTrigger();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private slots:
    void camera_connected();

    void camera_disconnected();

    void on_comboBox_TrigInterface_currentIndexChanged(int index);

    void on_comboBox_TrigMode_currentIndexChanged(int index);

    void on_comboBox_Trigger_currentIndexChanged(int index);

    void updateUiAvailability();

private:
    Ui::ToolTrigger *ui;
    QTimer *stateTimer;
    uint32_t capability;
    uint32_t currentMode;
    bool connected;
    bool usingUnifiedApi;
    bool initializing;

    uint32_t setTriggerMode(uint32_t mode);
    void populateFunctionModes();
    void updateCapabilityNote();
    void updatePullupWarning();
};

extern ToolTrigger *toolTrigger_dialog;

#endif // TOOLTRIGGER_H
