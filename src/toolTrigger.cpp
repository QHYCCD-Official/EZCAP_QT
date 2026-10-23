#include "toolTrigger.h"
#include "ui_toolTrigger.h"
#include "dllqhyccd.h"
#include "myStruct.h"
#include "outputdebug.h"

#include <QTimer>
#include <QVariant>
#include <QShowEvent>
#include <QHideEvent>

ToolTrigger *toolTrigger_dialog;

extern qhyccd_handle *camhandle;
extern struct IX ix;

ToolTrigger::ToolTrigger(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ToolTrigger),
    stateTimer(new QTimer(this)),
    capability(0),
    currentMode(QHYCCD_TRIGGER_OFF),
    connected(false),
    usingUnifiedApi(false),
    initializing(false)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    connect(stateTimer, SIGNAL(timeout()), this, SLOT(updateUiAvailability()));
    updateUiAvailability();
}

ToolTrigger::~ToolTrigger()
{
    delete ui;
}

void ToolTrigger::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    updateUiAvailability();
    if (connected && !stateTimer->isActive())
        stateTimer->start(250);
}

void ToolTrigger::hideEvent(QHideEvent *event)
{
    stateTimer->stop();
    QDialog::hideEvent(event);
}

uint32_t ToolTrigger::setTriggerMode(uint32_t mode)
{
    if (!camhandle)
        return QHYCCD_ERROR;

    // QHY4040-family cameras expose TrigIn and TrigOut as mutually exclusive.
    // Keep their proven TrigOut-only sequence: select GPIO/SMA immediately
    // before enabling the output, then use the legacy TrigOut entry point.
    // The unified SDK path used to mark TrigOut-only as ExternalTriggerMode,
    // which made acquisition behave as if it were waiting for TrigIn.
    if ((capability & TRIGGER_CAP_IN_OUT_EXCLUSIVE) &&
        mode == QHYCCD_TRIGGER_TRIGOUT)
    {
        if (!libqhyccd->SetQHYCCDTrigerInterface ||
            !libqhyccd->EnableQHYCCDTrigerOut ||
            ui->comboBox_TrigInterface->currentIndex() < 0)
            return QHYCCD_ERROR;

        // When changing directly from TrigIn, leave that state first.  Do not
        // repeat this reset when coming from Off: the original working EZCAP
        // flow enabled TrigOut directly after selecting the interface.
        uint32_t ret = QHYCCD_SUCCESS;
        if (currentMode != QHYCCD_TRIGGER_OFF)
        {
            if (!libqhyccd->SetQHYCCDTrigerFunction)
                return QHYCCD_ERROR;
            ret = libqhyccd->SetQHYCCDTrigerFunction(camhandle, false);
        }

        const uint32_t interfaceIndex =
            ui->comboBox_TrigInterface->currentData().toUInt();
        if (ret == QHYCCD_SUCCESS)
            ret = libqhyccd->SetQHYCCDTrigerInterface(camhandle, interfaceIndex);
        if (ret == QHYCCD_SUCCESS)
            ret = libqhyccd->EnableQHYCCDTrigerOut(camhandle);
        return ret;
    }

    if (usingUnifiedApi && libqhyccd->SetQHYCCDTrigerFunctionMode)
        return libqhyccd->SetQHYCCDTrigerFunctionMode(camhandle, mode);

    if (!libqhyccd->SetQHYCCDTrigerFunction ||
        (mode != QHYCCD_TRIGGER_OFF && mode != QHYCCD_TRIGGER_TRIGIN))
        return QHYCCD_ERROR;

    return libqhyccd->SetQHYCCDTrigerFunction(camhandle, mode != QHYCCD_TRIGGER_OFF);
}

void ToolTrigger::populateFunctionModes()
{
    ui->comboBox_Trigger->clear();
    ui->comboBox_Trigger->addItem(tr("Off"), QHYCCD_TRIGGER_OFF);

    if (capability & TRIGGER_CAP_LEGACY_UNKNOWN)
    {
        ui->comboBox_Trigger->addItem(tr("External Trigger"), QHYCCD_TRIGGER_TRIGIN);
        return;
    }

    if (capability & TRIGGER_CAP_IN_OUT_INDEPENDENT)
    {
        ui->comboBox_Trigger->addItem(tr("TrigIn"), QHYCCD_TRIGGER_TRIGIN);
        ui->comboBox_Trigger->addItem(tr("TrigOut"), QHYCCD_TRIGGER_TRIGOUT);
        ui->comboBox_Trigger->addItem(tr("TrigIn + TrigOut"), QHYCCD_TRIGGER_TRIGIN_OUT);
    }
    else if (capability & TRIGGER_CAP_IN_OUT_EXCLUSIVE)
    {
        ui->comboBox_Trigger->addItem(tr("TrigIn"), QHYCCD_TRIGGER_TRIGIN);
        ui->comboBox_Trigger->addItem(tr("TrigOut"), QHYCCD_TRIGGER_TRIGOUT);
    }
    else if (capability & TRIGGER_CAP_OUT_AUTO_WITH_IN)
        ui->comboBox_Trigger->addItem(tr("TrigIn + TrigOut"), QHYCCD_TRIGGER_TRIGIN_OUT);
    else if (capability & TRIGGER_CAP_TRIGIN)
        ui->comboBox_Trigger->addItem(tr("TrigIn"), QHYCCD_TRIGGER_TRIGIN);
    else if (capability & TRIGGER_CAP_TRIGOUT)
        ui->comboBox_Trigger->addItem(tr("TrigOut"), QHYCCD_TRIGGER_TRIGOUT);
}

void ToolTrigger::updateCapabilityNote()
{
    if (capability & TRIGGER_CAP_LEGACY_UNKNOWN)
        ui->label_CapabilityNote->setText(tr("Legacy control: TrigOut behavior has not been confirmed for this camera."));
    else if (capability & TRIGGER_CAP_IN_OUT_EXCLUSIVE)
        ui->label_CapabilityNote->setText(tr("TrigIn and TrigOut are mutually exclusive on this camera."));
    else if (capability & TRIGGER_CAP_OUT_AUTO_WITH_IN)
        ui->label_CapabilityNote->setText(tr("TrigOut is enabled automatically together with TrigIn."));
    else if (capability & TRIGGER_CAP_IN_OUT_INDEPENDENT)
        ui->label_CapabilityNote->setText(tr("TrigIn and TrigOut can be controlled independently."));
    else
        ui->label_CapabilityNote->setText(tr("External trigger is not available for this camera."));
}

void ToolTrigger::updatePullupWarning()
{
    const QString interfaceName = ui->comboBox_TrigInterface->currentText();
    const bool needsPullup = interfaceName.contains("SMA", Qt::CaseInsensitive) ||
                             interfaceName.contains("OPTIC", Qt::CaseInsensitive);
    ui->label_PullupWarning->setVisible(
        needsPullup && ((capability & TRIGGER_CAP_TRIGOUT) ||
                        (capability & TRIGGER_CAP_LEGACY_UNKNOWN)));
}

void ToolTrigger::camera_connected()
{
    connected = true;
    initializing = true;
    capability = 0;
    currentMode = QHYCCD_TRIGGER_OFF;
    ui->label_Status->clear();

    usingUnifiedApi = libqhyccd->GetQHYCCDTrigerFunctionCapability &&
                      libqhyccd->SetQHYCCDTrigerFunctionMode;
    if (usingUnifiedApi)
    {
        if (libqhyccd->GetQHYCCDTrigerFunctionCapability(camhandle, &capability) != QHYCCD_SUCCESS)
        {
            usingUnifiedApi = false;
            capability = TRIGGER_CAP_TRIGIN | TRIGGER_CAP_LEGACY_UNKNOWN;
        }
    }
    else
        capability = TRIGGER_CAP_TRIGIN | TRIGGER_CAP_LEGACY_UNKNOWN;

    if (capability != 0 && setTriggerMode(QHYCCD_TRIGGER_OFF) != QHYCCD_SUCCESS)
        ui->label_Status->setText(tr("Failed to reset external trigger to Off."));

    ui->comboBox_TrigInterface->blockSignals(true);
    ui->comboBox_TrigMode->blockSignals(true);
    ui->comboBox_Trigger->blockSignals(true);

    ui->comboBox_TrigInterface->clear();
    if (libqhyccd->GetQHYCCDTrigerInterfaceNumber && libqhyccd->GetQHYCCDTrigerInterfaceName)
    {
        uint32_t count = 0;
        if (libqhyccd->GetQHYCCDTrigerInterfaceNumber(camhandle, &count) == QHYCCD_SUCCESS)
        {
            for (uint32_t i = 0; i < count; ++i)
            {
                char name[40] = {0};
                if (libqhyccd->GetQHYCCDTrigerInterfaceName(camhandle, i, name) == QHYCCD_SUCCESS)
                    ui->comboBox_TrigInterface->addItem(QString::fromLocal8Bit(name), i);
            }
        }
    }
    if (ui->comboBox_TrigInterface->count() > 0 && libqhyccd->SetQHYCCDTrigerInterface)
        libqhyccd->SetQHYCCDTrigerInterface(camhandle, ui->comboBox_TrigInterface->itemData(0).toUInt());

    ui->comboBox_TrigMode->clear();
    if (!(capability & TRIGGER_CAP_LEGACY_UNKNOWN) &&
        (capability & TRIGGER_CAP_TRIGOUT) &&
        libqhyccd->GetQHYCCDTrigerModeNumber && libqhyccd->GetQHYCCDTrigerModeName)
    {
        uint32_t count = 0;
        if (libqhyccd->GetQHYCCDTrigerModeNumber(camhandle, &count) == QHYCCD_SUCCESS)
        {
            for (uint32_t i = 0; i < count; ++i)
            {
                char name[40] = {0};
                if (libqhyccd->GetQHYCCDTrigerModeName(camhandle, i, name) == QHYCCD_SUCCESS)
                    ui->comboBox_TrigMode->addItem(QString::fromLocal8Bit(name), i);
            }
        }
    }

    populateFunctionModes();
    ui->comboBox_Trigger->setCurrentIndex(0);
    updateCapabilityNote();
    updatePullupWarning();

    ui->comboBox_TrigInterface->blockSignals(false);
    ui->comboBox_TrigMode->blockSignals(false);
    ui->comboBox_Trigger->blockSignals(false);
    initializing = false;
    updateUiAvailability();
    if (isVisible() && !stateTimer->isActive())
        stateTimer->start(250);
}

void ToolTrigger::camera_disconnected()
{
    connected = false;
    currentMode = QHYCCD_TRIGGER_OFF;
    stateTimer->stop();
    close();
    updateUiAvailability();
}

void ToolTrigger::on_comboBox_TrigInterface_currentIndexChanged(int index)
{
    if (initializing || !connected || currentMode != QHYCCD_TRIGGER_OFF || ix.cameraState != Camera_Idle)
        return;
    if (!libqhyccd->SetQHYCCDTrigerInterface)
        return;

    const uint32_t interfaceIndex = ui->comboBox_TrigInterface->itemData(index).toUInt();
    if (libqhyccd->SetQHYCCDTrigerInterface(camhandle, interfaceIndex) != QHYCCD_SUCCESS)
        ui->label_Status->setText(tr("Failed to set the trigger interface."));
    else
        ui->label_Status->clear();
    updatePullupWarning();
}

void ToolTrigger::on_comboBox_TrigMode_currentIndexChanged(int index)
{
    if (initializing || !connected || currentMode != QHYCCD_TRIGGER_OFF || ix.cameraState != Camera_Idle)
        return;
    if (!libqhyccd->SetQHYCCDTrigerMode)
        return;

    const uint32_t modeIndex = ui->comboBox_TrigMode->itemData(index).toUInt();
    if (libqhyccd->SetQHYCCDTrigerMode(camhandle, modeIndex) != QHYCCD_SUCCESS)
        ui->label_Status->setText(tr("Failed to set the TrigOut mode."));
    else
        ui->label_Status->clear();
}

void ToolTrigger::on_comboBox_Trigger_currentIndexChanged(int index)
{
    if (initializing || !connected)
        return;

    if (ix.cameraState != Camera_Idle)
    {
        ui->label_Status->setText(tr("External trigger can only be changed while the camera is idle."));
        ui->comboBox_Trigger->blockSignals(true);
        ui->comboBox_Trigger->setCurrentIndex(ui->comboBox_Trigger->findData(currentMode));
        ui->comboBox_Trigger->blockSignals(false);
        return;
    }

    const uint32_t requestedMode = ui->comboBox_Trigger->itemData(index).toUInt();
    if (setTriggerMode(requestedMode) != QHYCCD_SUCCESS)
    {
        ui->label_Status->setText(tr("Failed to change the external trigger mode. The camera was left Off."));
        currentMode = QHYCCD_TRIGGER_OFF;
        ui->comboBox_Trigger->blockSignals(true);
        ui->comboBox_Trigger->setCurrentIndex(ui->comboBox_Trigger->findData(QHYCCD_TRIGGER_OFF));
        ui->comboBox_Trigger->blockSignals(false);
    }
    else
    {
        currentMode = requestedMode;
        ui->label_Status->clear();
    }
    updateUiAvailability();
}

void ToolTrigger::updateUiAvailability()
{
    const bool idle = connected && camhandle && ix.cameraState == Camera_Idle;
    const bool configurable = idle && currentMode == QHYCCD_TRIGGER_OFF;
    const bool functionEnabled = idle && ui->comboBox_Trigger->count() > 1;
    const bool interfaceEnabled = configurable && ui->comboBox_TrigInterface->count() > 0;
    const bool trigModeVisible = ui->comboBox_TrigMode->count() > 0;
    const bool trigModeEnabled = configurable && trigModeVisible;

    if (ui->comboBox_Trigger->isEnabled() != functionEnabled)
        ui->comboBox_Trigger->setEnabled(functionEnabled);
    if (ui->comboBox_TrigInterface->isEnabled() != interfaceEnabled)
        ui->comboBox_TrigInterface->setEnabled(interfaceEnabled);
    if (ui->comboBox_TrigMode->isEnabled() != trigModeEnabled)
        ui->comboBox_TrigMode->setEnabled(trigModeEnabled);
    if (ui->label_TrigMode->isVisible() != trigModeVisible)
        ui->label_TrigMode->setVisible(trigModeVisible);
    if (ui->comboBox_TrigMode->isVisible() != trigModeVisible)
        ui->comboBox_TrigMode->setVisible(trigModeVisible);
}
