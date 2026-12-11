#include "tools/upgrade/thpCyUsbTransport.h"
#include "tools/upgrade/upgradeCenter.h"
#include "ui_upgradeCenter.h"

#include "dllqhyccd.h"
#include "downloadCapThread.h"
#include "downloadFocThread.h"
#include "downloadPreThread.h"
#include "ezCap.h"
#include "liveCapThread.h"
#include "mainMenu.h"
#include "myStruct.h"
#include "outputdebug.h"
#include "threadTempControl.h"

#include <QCloseEvent>
#include <QDate>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QScopeGuard>
#include <QSharedPointer>
#include <QIcon>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QShowEvent>
#include <QStyle>
#include <QTextStream>
#include <QTime>

extern qhyccd_handle *camhandle;
extern EZCAP *mainWidget;

namespace {

const int PAGE_VERSION  = 0;
const int PAGE_FIRMWARE = 1;
const int PAGE_USB      = 2;
const int PAGE_THP      = 3;
const int PAGE_SD       = 4;

struct FpgaResult
{
    QString version;
    QString message;
    bool pending = false;
    bool restoreWatchdog = false;
};

} // namespace

UpgradeCenter::UpgradeCenter(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::UpgradeCenter),
    thpUpgrading(false)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setWindowIcon(QIcon(":/image/upgrade_icon.png"));
    applyModernStyle();

    connect(ui->navList, &QListWidget::currentRowChanged,
            this, &UpgradeCenter::onNavRowChanged);
    ui->navList->setCurrentRow(PAGE_VERSION);
    ui->frameFwComingSoon->hide();
    ui->labelFpgaProgress->hide();
    if(auto *cameraWindow = qobject_cast<EZCAP *>(parent))
        connect(cameraWindow, &EZCAP::cameraVersionAvailable, this, &UpgradeCenter::confirmFpgaAfterReconnect);
}

UpgradeCenter::~UpgradeCenter()
{
    if(fpgaWorker)
        fpgaWorker->wait();
    if(thpWorker)
        thpWorker->wait(3000);
    delete ui;
}

void UpgradeCenter::applyModernStyle()
{
    // Match EZCAP's native charcoal grays (#1C1C1C / #252525 / #3E3E3E) and QHY cyan-blue (#0588CA)
    // while unifying child typography inside UpgradeCenter.
    ui->labelHeaderTitle->setProperty("role", "headerTitle");
    ui->labelCameraStatus->setProperty("role", "badge");

    ui->labelVersionTitle->setProperty("role", "pageTitle");
    ui->labelVersionSubtitle->setProperty("role", "pageSubtitle");
    ui->labelFirmwareTitle->setProperty("role", "pageTitle");
    ui->labelFirmwareSubtitle->setProperty("role", "pageSubtitle");
    ui->labelUsbTitle->setProperty("role", "pageTitle");
    ui->labelUsbSubtitle->setProperty("role", "pageSubtitle");
    ui->labelThpTitle->setProperty("role", "pageTitle");
    ui->labelThpSubtitle->setProperty("role", "pageSubtitle");
    ui->labelSdTitle->setProperty("role", "pageTitle");
    ui->labelSdSubtitle->setProperty("role", "pageSubtitle");

    ui->frameFwComingSoon->setProperty("banner", "comingSoon");
    ui->frameUsbComingSoon->setProperty("banner", "comingSoon");
    ui->frameSdComingSoon->setProperty("banner", "comingSoon");
    ui->labelFwComingSoon->setProperty("role", "comingSoonText");
    ui->labelUsbComingSoon->setProperty("role", "comingSoonText");
    ui->labelSdComingSoon->setProperty("role", "comingSoonText");

    ui->frameVersionCard->setProperty("card", true);
    ui->frameFwStatusCard->setProperty("card", true);
    ui->frameFwFileCard->setProperty("card", true);
    ui->frameUsbStatusCard->setProperty("card", true);
    ui->frameUsbFileCard->setProperty("card", true);
    ui->frameThpStatusCard->setProperty("card", true);
    ui->frameThpFileCard->setProperty("card", true);
    ui->frameSdCard->setProperty("card", true);

    ui->lineHeader->setProperty("divider", true);
    ui->lineNavDivider->setProperty("divider", true);
    ui->lineFw2Version->setProperty("divider", true);
    ui->lineUsbVer->setProperty("divider", true);
    ui->lineSdkVer->setProperty("divider", true);
    ui->lineCurFw2Ver->setProperty("divider", true);

    ui->labelFwVersionTitle->setProperty("role", "fieldKey");
    ui->labelFw2VersionTitle->setProperty("role", "fieldKey");
    ui->labelUsbDriverVerTitle->setProperty("role", "fieldKey");
    ui->labelSdkVerTitle->setProperty("role", "fieldKey");
    ui->labelCurMainboardVerTitle->setProperty("role", "fieldKey");
    ui->labelCurFw2VerTitle->setProperty("role", "fieldKey");
    ui->labelFpgaFileTitle->setProperty("role", "fieldKey");
    ui->labelFwFile2Title->setProperty("role", "fieldKey");
    ui->labelCurUsbDriverVerTitle->setProperty("role", "fieldKey");
    ui->labelFx10FileTitle->setProperty("role", "fieldKey");
    ui->labelThpStatusTitle->setProperty("role", "fieldKey");
    ui->labelThpFileTitle->setProperty("role", "fieldKey");

    ui->labelFwVersion->setProperty("role", "fieldValue");
    ui->labelFw2Version->setProperty("role", "fieldValue");
    ui->labelUsbDriverVer->setProperty("role", "fieldValue");
    ui->labelSdkVer->setProperty("role", "fieldValue");
    ui->labelCurMainboardVer->setProperty("role", "fieldValue");
    ui->labelCurFw2Ver->setProperty("role", "fieldValue");
    ui->labelCurUsbDriverVer->setProperty("role", "fieldValue");

    ui->labelVersionHint->setProperty("role", "hint");
    ui->labelFx10FileHint->setProperty("role", "hint");
    ui->labelThpBoardInfo->setProperty("role", "hint");
    ui->labelThpFileHint->setProperty("role", "hint");
    ui->labelSdNote->setProperty("role", "hint");

    ui->labelThpStatusBadge->setProperty("role", "badge");

    ui->btnStartFpgaUpgrade->setProperty("btnRole", "primary");
    ui->btnStartFx10Upgrade->setProperty("btnRole", "primary");
    ui->btnStartThpUpgrade->setProperty("btnRole", "primary");

    setBadgeState(ui->labelCameraStatus, "muted");
    setBadgeState(ui->labelThpStatusBadge, "muted");
    setHintState(ui->labelThpFileHint, "info");
    setHintState(ui->labelFx10FileHint, "info");

    this->setStyleSheet(
        "UpgradeCenter, UpgradeCenter * {"
        "  font-family: \"Segoe UI\", \"Microsoft YaHei\", \"Tahoma\", sans-serif;"
        "  font-size: 14px;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter {"
        "  background-color: #252525;"
        "}"
        "UpgradeCenter QWidget#widgetHeader {"
        "  background-color: #1A1A1A;"
        "}"
        "UpgradeCenter QWidget#stackedPages, UpgradeCenter QStackedWidget {"
        "  background-color: #252525;"
        "}"
        "UpgradeCenter QFrame[divider=\"true\"] {"
        "  background-color: #454545;"
        "  border: none;"
        "}"
        "UpgradeCenter QListWidget#navList {"
        "  background-color: #1A1A1A;"
        "  border: none;"
        "  padding: 12px 8px;"
        "  outline: 0;"
        "}"
        "UpgradeCenter QListWidget#navList::item {"
        "  padding: 11px 14px;"
        "  margin: 2px 0px;"
        "  border-radius: 5px;"
        "  border-left: 4px solid transparent;"
        "  font-size: 14px;"
        "  font-weight: 600;"
        "  color: #E6E6E6;"
        "}"
        "UpgradeCenter QListWidget#navList::item:hover {"
        "  background-color: #2A2A2A;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QListWidget#navList::item:selected {"
        "  background-color: #29404E;"
        "  border-left: 4px solid #0AA0EB;"
        "  color: #FFFFFF;"
        "  font-weight: 700;"
        "}"
        "UpgradeCenter QFrame[card=\"true\"] {"
        "  background-color: #2B2B2B;"
        "  border: 1px solid #4A4A4A;"
        "  border-radius: 6px;"
        "}"
        "UpgradeCenter QFrame[banner=\"comingSoon\"] {"
        "  background-color: #2E2614;"
        "  border: 1px solid #947428;"
        "  border-radius: 6px;"
        "}"
        "UpgradeCenter QLabel {"
        "  background: transparent;"
        "}"
        "UpgradeCenter QLabel[role=\"headerTitle\"] {"
        "  font-size: 17px;"
        "  font-weight: 700;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QLabel[role=\"pageTitle\"] {"
        "  font-size: 18px;"
        "  font-weight: 700;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QLabel[role=\"pageSubtitle\"] {"
        "  font-size: 13px;"
        "  font-weight: 500;"
        "  color: #EAEAEA;"
        "}"
        "UpgradeCenter QLabel[role=\"comingSoonText\"] {"
        "  font-size: 13px;"
        "  font-weight: 700;"
        "  color: #FFD875;"
        "}"
        "UpgradeCenter QLabel[role=\"fieldKey\"] {"
        "  font-size: 14px;"
        "  font-weight: 700;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QLabel[role=\"fieldValue\"] {"
        "  font-size: 14px;"
        "  font-weight: 600;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QLabel[role=\"hint\"] {"
        "  font-size: 13px;"
        "  font-weight: 500;"
        "  color: #EAEAEA;"
        "}"
        "UpgradeCenter QLabel[role=\"hint\"][hintState=\"ok\"] {"
        "  color: #6BFF9E;"
        "  font-weight: 600;"
        "}"
        "UpgradeCenter QLabel[role=\"hint\"][hintState=\"error\"] {"
        "  color: #FF8A8A;"
        "  font-weight: 600;"
        "}"
        "UpgradeCenter QLabel[role=\"badge\"] {"
        "  border-radius: 10px;"
        "  padding: 3px 12px;"
        "  font-size: 12px;"
        "  font-weight: 700;"
        "}"
        "UpgradeCenter QLabel[role=\"badge\"][badgeState=\"muted\"] {"
        "  background-color: #3E3E3E;"
        "  color: #FFFFFF;"
        "  border: 1px solid #5C5C5C;"
        "}"
        "UpgradeCenter QLabel[role=\"badge\"][badgeState=\"ok\"] {"
        "  background-color: #123B24;"
        "  color: #6BFF9E;"
        "  border: 1px solid #2E8555;"
        "}"
        "UpgradeCenter QLabel[role=\"badge\"][badgeState=\"warn\"] {"
        "  background-color: #402F0E;"
        "  color: #FFD55A;"
        "  border: 1px solid #8F681B;"
        "}"
        "UpgradeCenter QLabel[role=\"badge\"][badgeState=\"error\"] {"
        "  background-color: #45191C;"
        "  color: #FF8A8A;"
        "  border: 1px solid #8F3138;"
        "}"
        "UpgradeCenter QPushButton {"
        "  border-image: none;"
        "  background-color: #3B3B3B;"
        "  border: 1px solid #5C5C5C;"
        "  border-radius: 5px;"
        "  padding: 6px 16px;"
        "  font-size: 14px;"
        "  color: #FFFFFF;"
        "  font-weight: 700;"
        "}"
        "UpgradeCenter QPushButton:hover {"
        "  border-image: none;"
        "  background-color: #4A4A4A;"
        "  border-color: #707070;"
        "}"
        "UpgradeCenter QPushButton:pressed {"
        "  border-image: none;"
        "  background-color: #2C2C2C;"
        "}"
        "UpgradeCenter QPushButton:disabled {"
        "  border-image: none;"
        "  background-color: #2B2B2B;"
        "  border-color: #3E3E3E;"
        "  color: #888888;"
        "}"
        "UpgradeCenter QPushButton[btnRole=\"primary\"] {"
        "  border-image: none;"
        "  background-color: #0588CA;"
        "  border: 1px solid #12A8F5;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QPushButton[btnRole=\"primary\"]:hover {"
        "  border-image: none;"
        "  background-color: #0AA0EB;"
        "}"
        "UpgradeCenter QPushButton[btnRole=\"primary\"]:pressed {"
        "  border-image: none;"
        "  background-color: #046FA6;"
        "}"
        "UpgradeCenter QPushButton[btnRole=\"primary\"]:disabled {"
        "  border-image: none;"
        "  background-color: #233845;"
        "  border-color: #314F61;"
        "  color: #8A9BA6;"
        "}"
        "UpgradeCenter QLineEdit {"
        "  background-color: #121212;"
        "  border: 1px solid #505050;"
        "  border-radius: 5px;"
        "  padding: 6px 10px;"
        "  font-size: 13px;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QLineEdit:focus {"
        "  border-color: #0AA0EB;"
        "}"
        "UpgradeCenter QPlainTextEdit {"
        "  background-color: #101010;"
        "  border: 1px solid #484848;"
        "  border-radius: 5px;"
        "  padding: 6px;"
        "  color: #F2F2F2;"
        "  font-size: 13px;"
        "}"
        "UpgradeCenter QProgressBar {"
        "  background-color: #121212;"
        "  border: 1px solid #505050;"
        "  border-radius: 5px;"
        "  height: 26px;"
        "  text-align: center;"
        "  font-size: 13px;"
        "  font-weight: 700;"
        "  color: #FFFFFF;"
        "}"
        "UpgradeCenter QProgressBar::chunk {"
        "  background-color: #0588CA;"
        "  border: none;"
        "  border-radius: 4px;"
        "}"
    );
}

void UpgradeCenter::repolishWidget(QWidget *widget)
{
    if(widget == NULL)
        return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

void UpgradeCenter::setBadgeState(QWidget *badge, const QString &state)
{
    if(badge == NULL)
        return;
    badge->setProperty("badgeState", state);
    repolishWidget(badge);
}

void UpgradeCenter::setHintState(QWidget *hint, const QString &state)
{
    if(hint == NULL)
        return;
    hint->setProperty("hintState", state);
    repolishWidget(hint);
}

void UpgradeCenter::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    if(fpgaWorker)
        return;
    refreshVersionInfo();
    if(ui->stackedPages->currentIndex() == PAGE_THP && !thpUpgrading)
        refreshThpStatus(false);
}

void UpgradeCenter::reject()
{
    if(!fpgaWorker)
        QDialog::reject();
}

void UpgradeCenter::closeEvent(QCloseEvent *event)
{
    if(fpgaWorker)
    {
        event->ignore();
        return;
    }
    if(thpUpgrading)
    {
        QMessageBox::warning(this, tr("Upgrade in Progress"),
            tr("THP sensor firmware upgrade is currently running. Please wait until it finishes."));
        event->ignore();
        return;
    }
    QDialog::closeEvent(event);
}

void UpgradeCenter::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    if(event != NULL && event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
        if(fpgaWorker)
            return;
        refreshVersionInfo();
        applyThpStatusUi(thpStatus);
        updateFx10FileHintUi();
        updateThpFileHintUi();
    }
}

bool UpgradeCenter::isCameraConnected() const
{
    return camhandle != NULL;
}

bool UpgradeCenter::isDualFirmwareCamera() const
{
    if(!isCameraConnected())
        return false;
    const QString id = ix.CamID.toUpper();
    return id.contains("6060") || id.contains("4040");
}

bool UpgradeCenter::isCameraBusyCapturing() const
{
    if(ix.onLiveMode)
        return true;
    if(mainWidget == NULL)
        return false;

    if(mainWidget->liveCap != NULL && mainWidget->liveCap->isRunning())
        return true;
    if(mainWidget->downloadCap != NULL && mainWidget->downloadCap->isRunning())
        return true;
    if(mainWidget->downloadPre != NULL && mainWidget->downloadPre->isRunning())
        return true;
    if(mainWidget->downloadFoc != NULL && mainWidget->downloadFoc->isRunning())
        return true;
    if(mainWidget->exePlanTable != NULL && mainWidget->exePlanTable->isRunning())
        return true;

    return false;
}

void UpgradeCenter::refreshVersionInfo()
{
    const bool connected = isCameraConnected();
    const bool hasFw2 = isDualFirmwareCamera();

    if(connected)
    {
        ui->labelCameraStatus->setText(tr("Connected: %1").arg(ix.CamID.isEmpty() ? tr("Camera") : ix.CamID));
        setBadgeState(ui->labelCameraStatus, "ok");
    }
    else
    {
        ui->labelCameraStatus->setText(tr("No Camera Connected"));
        setBadgeState(ui->labelCameraStatus, "muted");
    }

    ui->labelFwVersion->setText(connected ? ix.FPGAVer : tr("-"));
    ui->labelCurMainboardVer->setText(connected ? ix.FPGAVer : tr("-"));

    // The second FPGA remains visible in version information for QHY6060 / QHY4040.
    ui->lineFw2Version->setVisible(hasFw2);
    ui->rowFw2Version->setVisible(hasFw2);
    ui->lineCurFw2Ver->setVisible(hasFw2);
    ui->rowCurFw2Ver->setVisible(hasFw2);
    ui->widgetFwFile2->hide();
    if(hasFw2)
    {
        const QString fw2Text = ix.FPGAVer1.isEmpty() ? tr("-") : ix.FPGAVer1;
        ui->labelFw2Version->setText(fw2Text);
        ui->labelCurFw2Ver->setText(fw2Text);
    }

    ui->labelUsbDriverVer->setText(tr("-")); // FX10 version query not wired up yet
    ui->labelCurUsbDriverVer->setText(tr("-"));

    uint32_t sdkYear = 0, sdkMonth = 0, sdkDay = 0, sdkSub = 0;
    if(libqhyccd != NULL && libqhyccd->GetQHYCCDSDKVersion != NULL &&
       libqhyccd->GetQHYCCDSDKVersion(&sdkYear, &sdkMonth, &sdkDay, &sdkSub) == QHYCCD_SUCCESS)
    {
        ui->labelSdkVer->setText(QString("%1-%2-%3-%4").arg(sdkYear).arg(sdkMonth).arg(sdkDay).arg(sdkSub));
    }
    else
    {
        ui->labelSdkVer->setText(tr("-"));
    }
}

void UpgradeCenter::confirmFpgaAfterReconnect()
{
    if(fpgaConfirmationCamera.isEmpty() || ix.CamID != fpgaConfirmationCamera || !camhandle)
        return;

    refreshVersionInfo();
    if(fpgaWatchdogRestorePending)
    {
        uint8_t command[] = {0xb5, 0x01, 0x00, 0x01};
        if(!libqhyccd || !libqhyccd->QHYCCDVendRequestWrite ||
           libqhyccd->QHYCCDVendRequestWrite(camhandle, 0xd1, 0, 0, sizeof(command), command) != QHYCCD_SUCCESS)
        {
            const QString message = tr("FPGA startup check pending: could not restore the camera watchdog. Reconnect this camera.");
            ui->labelFpgaProgress->setText(message);
            appendLog(ui->plainTextEditFpgaLog, message);
            return;
        }
        fpgaWatchdogRestorePending = false;
    }

    const QString version = ix.FPGAVer;
    const QStringList parts = version.split('-');
    bool yearOk = false, monthOk = false, dayOk = false, subOk = false;
    const int year = parts.value(0).toInt(&yearOk);
    const int month = parts.value(1).toInt(&monthOk);
    const int day = parts.value(2).toInt(&dayOk);
    const int sub = parts.value(3).toInt(&subOk);
    if(parts.size() != 4 || !yearOk || !monthOk || !dayOk || !subOk ||
       year < 5 || year > 60 || !QDate(2000 + year, month, day).isValid() || sub < 0 || sub > 255)
    {
        const QString message = tr("Reconnected, but the FPGA version is still unavailable.");
        ui->labelFpgaProgress->setText(message);
        appendLog(ui->plainTextEditFpgaLog, message);
        return;
    }

    fpgaConfirmationCamera.clear();
    const QString message = (sub & 0xc0) == 0x80
        ? tr("User firmware running after reconnect (FPGA version %1).").arg(version)
        : tr("Camera did not boot the user firmware (FPGA version %1).").arg(version);
    ui->labelFpgaProgress->setText(message);
    appendLog(ui->plainTextEditFpgaLog, message);
}

void UpgradeCenter::refreshThpStatus(bool logResult)
{
    thpStatus = ThpIapWorker::probeBoard(camhandle);
    applyThpStatusUi(thpStatus);
    if(logResult)
    {
        if(thpStatus.state == ThpBoardStatus::AppReady)
        {
            appendLog(ui->plainTextEditThpLog,
                tr("THP board detected: %1 (Board 0x%2, Sensor %3)")
                    .arg(thpStatus.versionString())
                    .arg(QString("%1").arg(thpStatus.boardId, 2, 16, QChar('0')).toUpper())
                    .arg(thpStatus.sensorName()));
        }
        else
        {
            appendLog(ui->plainTextEditThpLog, thpStatus.detailText);
        }
    }
}

void UpgradeCenter::applyThpStatusUi(const ThpBoardStatus &status)
{
    switch(status.state)
    {
    case ThpBoardStatus::AppReady:
        ui->labelThpStatusBadge->setText(tr("Ready"));
        setBadgeState(ui->labelThpStatusBadge, "ok");
        ui->labelThpBoardInfo->setText(
            tr("Current Version: %1  |  Board ID: 0x%2  |  Sensor: %3")
                .arg(status.versionString())
                .arg(QString("%1").arg(status.boardId, 2, 16, QChar('0')).toUpper())
                .arg(status.sensorName()));
        break;
    case ThpBoardStatus::BootloaderRecovery:
        ui->labelThpStatusBadge->setText(tr("Recovery Mode"));
        setBadgeState(ui->labelThpStatusBadge, "warn");
        ui->labelThpBoardInfo->setText(
            tr("Sensor board is waiting in Bootloader (%1). Select a valid *_iap.bin package to recover.")
                .arg(status.versionString()));
        break;
    case ThpBoardStatus::Fx3BootloaderReady:
        ui->labelThpStatusBadge->setText(tr("FX3 Updater Ready (%1)").arg(status.transportHint));
        setBadgeState(ui->labelThpStatusBadge, "info");
        ui->labelThpBoardInfo->setText(
            tr("FX3 Bootloader detected (%1). Temporary updater firmware will be loaded automatically during upgrade.")
                .arg(status.transportHint));
        break;
    case ThpBoardStatus::Unsupported:
        ui->labelThpStatusBadge->setText(tr("Compatibility Mode"));
        setBadgeState(ui->labelThpStatusBadge, "warn");
        ui->labelThpBoardInfo->setText(
            tr("Camera firmware does not support native THP query. Click Start Upgrade to switch to temporary updater mode (1618:5301)."));
        break;
    case ThpBoardStatus::Disconnected:
    default:
        ui->labelThpStatusBadge->setText(tr("Disconnected"));
        setBadgeState(ui->labelThpStatusBadge, "muted");
        ui->labelThpBoardInfo->setText(tr("Connect a camera to check sensor board status."));
        break;
    }
}

void UpgradeCenter::updateFx10FileHintUi()
{
    if(fx10FilePath.isEmpty())
    {
        ui->labelFx10FileHint->setText(tr("Select an Intel HEX (.hex) firmware file."));
        setHintState(ui->labelFx10FileHint, "info");
    }
    else if(looksLikeIntelHex(fx10FilePath))
    {
        ui->labelFx10FileHint->setText(tr("Valid Intel HEX file format detected."));
        setHintState(ui->labelFx10FileHint, "ok");
    }
    else
    {
        ui->labelFx10FileHint->setText(tr("File does not start with ':' (not a valid Intel HEX file)."));
        setHintState(ui->labelFx10FileHint, "error");
    }
}

void UpgradeCenter::updateThpFileHintUi()
{
    if(ui->lineEditThpFile->text().isEmpty())
    {
        ui->labelThpFileHint->setText(tr("Only *_iap.bin packages are accepted (factory binaries are blocked automatically)."));
        setHintState(ui->labelThpFileHint, "info");
    }
    else if(thpPkgInfo.valid)
    {
        ui->labelThpFileHint->setText(
            tr("Valid IAP package  |  Target: %1  |  Size: %2 bytes")
                .arg(thpPkgInfo.versionString())
                .arg(thpPkgInfo.fileSize));
        setHintState(ui->labelThpFileHint, "ok");
    }
    else
    {
        ThpPackageInfo recheck = ThpIapWorker::parseIapPackage(ui->lineEditThpFile->text(), NULL);
        ui->labelThpFileHint->setText(recheck.errorText);
        setHintState(ui->labelThpFileHint, "error");
    }
}

void UpgradeCenter::setThpUiBusy(bool busy)
{
    thpUpgrading = busy;
    ui->navList->setEnabled(!busy);
    ui->btnCheckThpStatus->setEnabled(!busy);
    ui->btnBrowseThpFile->setEnabled(!busy);
    ui->btnStartThpUpgrade->setEnabled(!busy);
}

void UpgradeCenter::appendLog(QPlainTextEdit *log, const QString &text)
{
    if(log != NULL)
        log->appendPlainText(QString("[%1] %2").arg(QTime::currentTime().toString("HH:mm:ss")).arg(text));
}

void UpgradeCenter::onNavRowChanged(int row)
{
    if(row < 0 || row >= ui->stackedPages->count())
        return;
    ui->stackedPages->setCurrentIndex(row);
    if(row == PAGE_THP && !thpUpgrading)
        refreshThpStatus(false);
}

void UpgradeCenter::on_btnRefresh_clicked()
{
    refreshVersionInfo();
}

void UpgradeCenter::on_btnBrowseFpgaFile_clicked()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Select Firmware Upgrade File"),
        QString(), tr("FPGA user images (*.bin *.rpd *.mcs)"));
    if(path.isEmpty())
        return;

    fpgaFilePath = path;
    ui->lineEditFpgaFile->setText(path);
    appendLog(ui->plainTextEditFpgaLog, tr("Selected file: %1").arg(path));
}

void UpgradeCenter::on_btnStartFpgaUpgrade_clicked()
{
    const auto fail = [this](const QString &message) {
        appendLog(ui->plainTextEditFpgaLog, message);
        QMessageBox::warning(this, tr("FPGA Upgrade"), message);
    };
    if(fpgaWorker || thpUpgrading)
        return;
    if(!camhandle || !ix.isConnected || !mainWidget)
    {
        fail(tr("Please connect a camera first."));
        return;
    }
    if(fpgaWatchdogRestorePending && fpgaConfirmationCamera == ix.CamID)
    {
        fail(tr("Reconnect this camera to restore the watchdog before starting another upgrade."));
        return;
    }
    if(isCameraBusyCapturing() || ix.cameraState != Camera_Idle ||
       mainWidget->fpgaUpgradePeripheralBusy() || mainWidget->emmcOperationBusy())
    {
        fail(tr("Stop the active camera operation before starting the FPGA upgrade."));
        return;
    }
    if(!libqhyccd || !libqhyccd->QHYCCDVendRequestRead || !libqhyccd->QHYCCDVendRequestWrite)
    {
        fail(tr("The loaded QHYCCD SDK does not support FPGA upgrade transfers."));
        return;
    }
    if(fpgaFilePath.isEmpty())
    {
        fail(tr("Please select an FPGA user image first."));
        return;
    }

    const QString camera = ix.CamID;
    qhyccd_handle *const handle = camhandle;
    ThreadTempControl *const temperature = mainWidget->threadTempControl;
    bool resumeTemperature = false;
    auto temperatureGuard = qScopeGuard([&]() {
        if(resumeTemperature && ix.isConnected && camhandle == handle && ix.CamID == camera)
            temperature->resume();
    });
    if(temperature && temperature->isRunning() && !temperature->suspendForUpgrade(3500, resumeTemperature))
    {
        fail(tr("Could not pause camera temperature polling."));
        return;
    }

    const auto sdkRead = libqhyccd->QHYCCDVendRequestRead;
    const auto sdkWrite = libqhyccd->QHYCCDVendRequestWrite;
    const FpgaUpgrade::Transfer transfer = [handle, sdkRead, sdkWrite](
            bool write, quint8 request, quint16 value, quint16 index, QByteArray &data) {
        const auto fn = write ? sdkWrite : sdkRead;
        return fn(handle, request, value, index, data.size(), reinterpret_cast<uint8_t *>(data.data()));
    };
    FpgaUpgrade::Target target;
    FpgaUpgrade::Image image;
    QString error;
    if(!FpgaUpgrade::probe(transfer, camera, target, error))
    {
        fail(error);
        return;
    }

    QString mapPath;
    if(target.board == FpgaUpgrade::Eris)
    {
        mapPath = QFileDialog::getOpenFileName(this, tr("Select the matching ERIS user MAP"),
            QFileInfo(fpgaFilePath).absolutePath(), tr("FPGA map (*.map)"));
        if(mapPath.isEmpty())
            return;
    }
    if(!FpgaUpgrade::loadImage(target, fpgaFilePath, mapPath, image, error))
    {
        fail(error);
        return;
    }
    QString details = tr("Camera: %1\nCurrent version: %2\nBoard: %3\nImage: %4\n"
                         "User flash range: 0x%5 through 0x%6\n")
        .arg(camera, ix.FPGAVer, FpgaUpgrade::boardName(target.board), fpgaFilePath)
        .arg(target.start, 0, 16).arg(target.start + quint32(image.eraseLength) - 1, 0, 16);
    if(!mapPath.isEmpty())
        details += tr("MAP: %1\n").arg(mapPath);
    if(image.legacy)
        details += tr("This is a legacy T35 single-image BIN. Check that it matches the camera.\n");
    details += tr("\nKeep the camera powered and connected during the upgrade. Continue?");
    if(QMessageBox::question(this, tr("Confirm FPGA Upgrade"), details,
                            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
    {
        appendLog(ui->plainTextEditFpgaLog, tr("Upgrade cancelled by user."));
        return;
    }
    if(!ix.isConnected || camhandle != handle || ix.CamID != camera ||
       isCameraBusyCapturing() || ix.cameraState != Camera_Idle ||
       mainWidget->fpgaUpgradePeripheralBusy() || mainWidget->emmcOperationBusy())
    {
        fail(tr("Camera state changed during upgrade preparation. Start again with an idle, connected camera."));
        return;
    }

    if(fpgaConfirmationCamera == camera)
        fpgaConfirmationCamera.clear();
    auto *worker = new FpgaUpgrade::Worker(transfer, target, image, this);
    fpgaWorker = worker;
    mainWidget->beginFpgaUpgrade(worker);
    ui->btnBrowseFpgaFile->setEnabled(false);
    ui->btnStartFpgaUpgrade->setEnabled(false);
    ui->navList->setEnabled(false);
    ui->progressBarFpga->setValue(0);
    ui->labelFpgaProgress->setText(tr("Preparing upgrade..."));
    ui->labelFpgaProgress->show();
    const Qt::WindowModality previousModality = windowModality();
    hide();
    setWindowModality(Qt::ApplicationModal);
    show();
    appendLog(ui->plainTextEditFpgaLog, tr("Starting %1 user firmware upgrade.").arg(FpgaUpgrade::boardName(target.board)));

    auto result = QSharedPointer<FpgaResult>::create();
    connect(worker, &FpgaUpgrade::Worker::completed, this,
        [result](const QString &version, const QString &message) {
            result->version = version;
            result->message = message;
        });
    connect(worker, &FpgaUpgrade::Worker::confirmationPending, this,
        [result](const QString &message, bool restoreWatchdog) {
            result->message = message;
            result->pending = true;
            result->restoreWatchdog = restoreWatchdog;
        });
    connect(worker, &FpgaUpgrade::Worker::logMessage, this, [this](const QString &message) {
        appendLog(ui->plainTextEditFpgaLog, message);
    });
    connect(worker, &FpgaUpgrade::Worker::progressChanged, this,
        [this](int percent, const QString &stage, qint64 remainingSeconds) {
            ui->progressBarFpga->setValue(percent);
            QString status = stage;
            if(remainingSeconds >= 0)
            {
                const QString duration = remainingSeconds < 60
                    ? tr("%1 s").arg(remainingSeconds)
                    : tr("%1 min %2 s").arg(remainingSeconds / 60).arg(remainingSeconds % 60);
                status = tr("%1 · Estimated stage time remaining: %2").arg(stage, duration);
            }
            ui->labelFpgaProgress->setText(status);
        });
    connect(worker, &QThread::finished, this,
        [this, worker, result, camera, handle, temperature, resumeTemperature, previousModality]() {
            const bool removed = mainWidget->fpgaUpgradeDeviceRemoved();
            const bool running = !removed && !result->version.isEmpty();
            const bool pending = result->pending || (removed && !result->version.isEmpty());
            if(running)
            {
                ui->labelFpgaProgress->setText(tr("Upgrade complete"));
                ix.FPGAVer = result->version;
                mainWidget->updateWindowsTitle(false);
            }
            else if(pending)
            {
                fpgaConfirmationCamera = camera;
                fpgaWatchdogRestorePending = result->restoreWatchdog;
                ui->labelFpgaProgress->setText(tr("Firmware written. Reconnect to confirm."));
            }
            else
                ui->labelFpgaProgress->setText(tr("Upgrade incomplete"));
            if(!removed && resumeTemperature && ix.isConnected && camhandle == handle && ix.CamID == camera)
                temperature->resume();

            QString message = result->message;
            if(pending && !result->pending)
                message = tr("Firmware written. Reconnect this camera to confirm the running FPGA version.");
            else if(removed && !pending)
                message = tr("Camera disconnected during the FPGA upgrade. %1").arg(message);
            appendLog(ui->plainTextEditFpgaLog, message);
            mainWidget->endFpgaUpgrade();
            hide();
            setWindowModality(previousModality);
            fpgaWorker.clear();
            ui->btnBrowseFpgaFile->setEnabled(true);
            ui->btnStartFpgaUpgrade->setEnabled(true);
            ui->navList->setEnabled(true);
            show();
            worker->deleteLater();
            if(running)
                QMessageBox::information(this, tr("FPGA Upgrade Complete"), message);
            else if(pending)
                QMessageBox::information(this, tr("FPGA Startup Confirmation Pending"), message);
            else
                QMessageBox::warning(this, tr("FPGA Upgrade Incomplete"), message);
        });
    temperatureGuard.dismiss();
    worker->start();
}

void UpgradeCenter::on_btnBrowseFx10File_clicked()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Select USB Driver Upgrade File"),
        QString(), tr("Intel HEX files (*.hex);;All files (*.*)"));
    if(path.isEmpty())
        return;

    fx10FilePath = path;
    ui->lineEditFx10File->setText(path);
    updateFx10FileHintUi();
    appendLog(ui->plainTextEditFx10Log, tr("Selected file: %1").arg(path));
}

bool UpgradeCenter::looksLikeIntelHex(const QString &filePath) const
{
    QFile file(filePath);
    if(!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream in(&file);
    QString firstLine = in.readLine().trimmed();
    return firstLine.startsWith(":");
}

void UpgradeCenter::on_btnStartFx10Upgrade_clicked()
{
    if(!isCameraConnected())
    {
        appendLog(ui->plainTextEditFx10Log, tr("Camera not connected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please connect a camera first."));
        return;
    }
    if(fx10FilePath.isEmpty() || !QFile::exists(fx10FilePath))
    {
        appendLog(ui->plainTextEditFx10Log, tr("No valid upgrade file selected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please select a valid upgrade file first."));
        return;
    }
    if(!looksLikeIntelHex(fx10FilePath))
    {
        appendLog(ui->plainTextEditFx10Log, tr("Selected file does not look like a valid Intel HEX file."));
        QMessageBox::warning(this, tr("Warning"), tr("The selected file does not look like a valid Intel HEX file."));
        return;
    }

    QMessageBox::StandardButton reply = QMessageBox::question(this, tr("Confirm Upgrade"),
        tr("Camera: %1\nFile: %2\n\nContinue?").arg(ix.CamID).arg(fx10FilePath),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if(reply != QMessageBox::Yes)
    {
        appendLog(ui->plainTextEditFx10Log, tr("Upgrade cancelled by user."));
        return;
    }

    appendLog(ui->plainTextEditFx10Log, tr("Upgrade confirmed for %1.").arg(ix.CamID));
    DBGOPT_INFO("USB driver upgrade requested, file=%s (protocol not wired up yet)", fx10FilePath.toLocal8Bit().data());
    appendLog(ui->plainTextEditFx10Log, tr("Upgrade protocol not integrated yet -- preview only, nothing written to the camera."));
    QMessageBox::information(this, tr("Coming Soon"),
        tr("USB driver upgrade is not integrated in this version yet (coming soon). Nothing has been written to the camera."));
}

void UpgradeCenter::on_btnCheckThpStatus_clicked()
{
    if(thpUpgrading)
        return;
    refreshThpStatus(true);
}

void UpgradeCenter::on_btnBrowseThpFile_clicked()
{
    if(thpUpgrading)
        return;

    QString path = QFileDialog::getOpenFileName(this, tr("Select THP Sensor Upgrade Package"),
        QString(), tr("THP IAP firmware (*.bin);;All files (*.*)"));
    if(path.isEmpty())
        return;

    QByteArray payload;
    ThpPackageInfo pkg = ThpIapWorker::parseIapPackage(path, &payload);
    if(!pkg.valid)
    {
        thpFilePath.clear();
        thpPayload.clear();
        thpPkgInfo = ThpPackageInfo();
        ui->lineEditThpFile->setText(path);
        ui->labelThpFileHint->setText(pkg.errorText);
        setHintState(ui->labelThpFileHint, "error");
        appendLog(ui->plainTextEditThpLog, tr("Rejected file %1: %2").arg(path, pkg.errorText));
        QMessageBox::warning(this, tr("Invalid Firmware Package"), pkg.errorText);
        return;
    }

    thpFilePath = path;
    thpPayload = payload;
    thpPkgInfo = pkg;
    ui->lineEditThpFile->setText(path);
    updateThpFileHintUi();
    appendLog(ui->plainTextEditThpLog,
        tr("Loaded IAP package: %1 (%2, %3 bytes)")
            .arg(path, pkg.versionString())
            .arg(pkg.fileSize));
}

void UpgradeCenter::on_btnStartThpUpgrade_clicked()
{
    if(thpUpgrading)
        return;

    if(isCameraBusyCapturing())
    {
        appendLog(ui->plainTextEditThpLog, tr("Blocked: camera capture or live view is active."));
        QMessageBox::warning(this, tr("Capture Active"),
            tr("Please stop live view or image capture before upgrading the THP sensor."));
        return;
    }

    if(thpFilePath.isEmpty() || !QFile::exists(thpFilePath))
    {
        appendLog(ui->plainTextEditThpLog, tr("No valid THP IAP package selected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please select a valid *_iap.bin firmware package first."));
        return;
    }

    // Re-validate the package right before flashing in case the file changed on disk.
    QByteArray verifiedPayload;
    ThpPackageInfo verifiedInfo = ThpIapWorker::parseIapPackage(thpFilePath, &verifiedPayload);
    if(!verifiedInfo.valid)
    {
        thpPayload.clear();
        thpPkgInfo = ThpPackageInfo();
        ui->labelThpFileHint->setText(verifiedInfo.errorText);
        setHintState(ui->labelThpFileHint, "error");
        appendLog(ui->plainTextEditThpLog, tr("Package validation failed: %1").arg(verifiedInfo.errorText));
        QMessageBox::warning(this, tr("Invalid Firmware Package"), verifiedInfo.errorText);
        return;
    }
    thpPayload = verifiedPayload;
    thpPkgInfo = verifiedInfo;

    refreshThpStatus(false);
    if(!isCameraConnected() && thpStatus.state == ThpBoardStatus::Disconnected)
    {
        appendLog(ui->plainTextEditThpLog, tr("Camera not connected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please connect a camera first."));
        return;
    }

    const bool switchFromConnectedCamera = (isCameraConnected() && thpStatus.state == ThpBoardStatus::Unsupported);

    QString curVerDesc;
    if(thpStatus.state == ThpBoardStatus::BootloaderRecovery)
        curVerDesc = tr("Bootloader Recovery (%1)").arg(thpStatus.versionString());
    else if(thpStatus.state == ThpBoardStatus::Fx3BootloaderReady)
        curVerDesc = tr("FX3 Updater Mode (%1)").arg(thpStatus.transportHint);
    else if(switchFromConnectedCamera)
        curVerDesc = tr("Plan A switch required (via 1618:5301)");
    else
        curVerDesc = thpStatus.versionString();

    const QString targetDesc = thpStatus.viaPlanA
        ? tr("Plan A (%1)").arg(thpStatus.transportHint)
        : (ix.CamID.isEmpty() ? tr("Camera") : ix.CamID);

    const QString promptBody = switchFromConnectedCamera
        ? tr("Camera: %1\nCurrent THP Status: %2\nTarget Firmware: %3 (%4 bytes)\n\n"
             "EZCAP will reset the camera FX3 (0xDF), disconnect the camera, load temporary updater firmware (1618:5301), and upgrade the THP sensor.\n"
             "Do not disconnect the USB cable during the upgrade.\nContinue?")
              .arg(targetDesc)
              .arg(curVerDesc)
              .arg(thpPkgInfo.versionString())
              .arg(thpPkgInfo.fileSize)
        : tr("Camera: %1\nCurrent THP Status: %2\nTarget Firmware: %3 (%4 bytes)\n\n"
             "Do not disconnect the camera during the upgrade.\nContinue?")
              .arg(targetDesc)
              .arg(curVerDesc)
              .arg(thpPkgInfo.versionString())
              .arg(thpPkgInfo.fileSize);

    QMessageBox::StandardButton reply = QMessageBox::question(this, tr("Confirm THP Upgrade"),
        promptBody, QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if(reply != QMessageBox::Yes)
    {
        appendLog(ui->plainTextEditThpLog, tr("THP upgrade cancelled by user."));
        return;
    }

    qhyccd_handle *workerHandle = camhandle;
    quint16 preResetVid = 0;
    quint16 preResetPid = 0;
    ThreadTempControl *tempThread = (mainWidget != NULL) ? mainWidget->threadTempControl : NULL;

    if(switchFromConnectedCamera)
    {
        if(!ThpCyUsbTransport::resolveCameraVidPid(ix.CamID, &preResetVid, &preResetPid))
        {
            appendLog(ui->plainTextEditThpLog, tr("Could not resolve CyUSB3 VID/PID for connected camera."));
            QMessageBox::warning(this, tr("Not Supported"),
                tr("Could not locate the connected camera's CyUSB3 interface to switch into updater mode."));
            return;
        }

        // Stop temperature polling and close qhyccd.dll handle BEFORE resetting FX3 USB,
        // otherwise CloseQHYCCD / GetQHYCCDParam deadlocks or crashes on the gone USB device.
        if(tempThread != NULL && tempThread->isRunning())
            tempThread->stop();

        appendLog(ui->plainTextEditThpLog, tr("Disconnecting camera before switching FX3 to updater mode..."));
        if(ix.isConnected && mainMenuBar != NULL && mainMenuBar->actConnect != NULL)
        {
            mainMenuBar->actConnect->trigger();
        }
        workerHandle = NULL;
        tempThread = NULL;
    }

    ui->progressBarThp->setValue(0);
    ui->progressBarThp->setFormat(tr("Starting... (%p%)"));
    setThpUiBusy(true);
    appendLog(ui->plainTextEditThpLog,
        tr("Starting THP sensor upgrade to %1...").arg(thpPkgInfo.versionString()));

    thpWorker = new ThpIapWorker(workerHandle,
                                 thpPayload,
                                 static_cast<quint8>(thpPkgInfo.version & 0xFFU),
                                 tempThread,
                                 this);
    if(preResetVid != 0U && preResetPid != 0U)
        thpWorker->setPreResetVidPid(preResetVid, preResetPid);
    connect(thpWorker, &ThpIapWorker::logMessage, this, &UpgradeCenter::onThpLogMessage);
    connect(thpWorker, &ThpIapWorker::progressChanged, this, &UpgradeCenter::onThpProgressChanged);
    connect(thpWorker, &ThpIapWorker::finishedUpgrade, this, &UpgradeCenter::onThpUpgradeFinished);
    connect(thpWorker, &QThread::finished, thpWorker, &QObject::deleteLater);
    thpWorker->start();
}

void UpgradeCenter::onThpLogMessage(const QString &msg)
{
    appendLog(ui->plainTextEditThpLog, msg);
}

void UpgradeCenter::onThpProgressChanged(int percent, const QString &stage)
{
    ui->progressBarThp->setValue(percent);
    ui->progressBarThp->setFormat(QString("%1 (%p%)").arg(stage));
}

void UpgradeCenter::onThpUpgradeFinished(bool ok, const QString &summary, const ThpBoardStatus &newStatus)
{
    setThpUiBusy(false);
    thpStatus = newStatus;
    applyThpStatusUi(thpStatus);

    if(ok)
    {
        ui->progressBarThp->setValue(100);
        ui->progressBarThp->setFormat(tr("Completed (100%)"));
        appendLog(ui->plainTextEditThpLog, summary);
        QMessageBox::information(this, tr("Upgrade Complete"), summary);
    }
    else
    {
        ui->progressBarThp->setFormat(tr("Failed (%p%)"));
        appendLog(ui->plainTextEditThpLog, tr("ERROR: %1").arg(summary));
        QMessageBox::critical(this, tr("Upgrade Failed"), summary);
    }
}
