#include "tools/upgrade/upgradeCenter.h"
#include "ui_upgradeCenter.h"

#include "dllqhyccd.h"
#include "myStruct.h"
#include "outputdebug.h"

#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QShowEvent>
#include <QPlainTextEdit>
#include <QTime>

extern qhyccd_handle *camhandle;

UpgradeCenter::UpgradeCenter(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::UpgradeCenter)
{
    ui->setupUi(this);
}

UpgradeCenter::~UpgradeCenter()
{
    delete ui;
}

void UpgradeCenter::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    refreshVersionInfo();
}

bool UpgradeCenter::isCameraConnected() const
{
    return camhandle != NULL;
}

void UpgradeCenter::refreshVersionInfo()
{
    bool connected = isCameraConnected();

    ui->labelFwVersion->setText(connected ? ix.FPGAVer : tr("-")); // "firmware" here means the mainboard/FPGA image
    ui->labelMax10Ver->setText(connected ? ix.FPGAVer1 : tr("-")); // GetQHYCCDFPGAVersion index 1 is the MAX10 version
    ui->labelCurMainboardVer->setText(connected ? ix.FPGAVer : tr("-"));
    ui->labelCurMax10Ver->setText(connected ? ix.FPGAVer1 : tr("-"));
    ui->labelUsbDriverVer->setText(tr("-"));    // FX10 vendor protocol not wired up yet
    ui->labelCurUsbDriverVer->setText(tr("-"));

    uint32_t sdkYear = 0, sdkMonth = 0, sdkDay = 0, sdkSub = 0;
    if(libqhyccd->GetQHYCCDSDKVersion != NULL &&
       libqhyccd->GetQHYCCDSDKVersion(&sdkYear, &sdkMonth, &sdkDay, &sdkSub) == QHYCCD_SUCCESS)
        ui->labelSdkVer->setText(QString("%1-%2-%3-%4").arg(sdkYear).arg(sdkMonth).arg(sdkDay).arg(sdkSub));
    else
        ui->labelSdkVer->setText(tr("-"));
}

void UpgradeCenter::appendLog(QPlainTextEdit *log, const QString &text)
{
    if(log != NULL)
        log->appendPlainText(QString("[%1] %2").arg(QTime::currentTime().toString("HH:mm:ss")).arg(text));
}

void UpgradeCenter::on_btnRefresh_clicked()
{
    refreshVersionInfo();
}

void UpgradeCenter::on_btnCheckOnlineUpdate_clicked()
{
    QMessageBox::information(this, tr("Check for Updates"),
        tr("Online update check requires access to the QHYCCD website and is not available in this version."));
}

void UpgradeCenter::on_btnBrowseFpgaFile_clicked()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Select Firmware Upgrade File"),
        QString(), tr("Firmware image files (*.bin *.hex *.svf);;All files (*.*)"));
    if(path.isEmpty())
        return;

    fpgaFilePath = path;
    ui->lineEditFpgaFile->setText(path);
    appendLog(ui->plainTextEditFpgaLog, tr("Selected file: %1").arg(path));
}

void UpgradeCenter::on_btnStartFpgaUpgrade_clicked()
{
    if(!isCameraConnected())
    {
        appendLog(ui->plainTextEditFpgaLog, tr("Camera not connected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please connect a camera first."));
        return;
    }
    if(fpgaFilePath.isEmpty() || !QFile::exists(fpgaFilePath))
    {
        appendLog(ui->plainTextEditFpgaLog, tr("No valid upgrade file selected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please select a valid upgrade file first."));
        return;
    }

    QMessageBox::StandardButton reply = QMessageBox::question(this, tr("Confirm Upgrade"),
        tr("Camera: %1\nFile: %2\n\nThis upgrades the firmware user image only (the factory image is not affected).\nContinue?")
            .arg(ix.CamID).arg(fpgaFilePath),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if(reply != QMessageBox::Yes)
    {
        appendLog(ui->plainTextEditFpgaLog, tr("Upgrade cancelled by user."));
        return;
    }

    appendLog(ui->plainTextEditFpgaLog, tr("Upgrade confirmed for %1.").arg(ix.CamID));
    DBGOPT_INFO("Firmware upgrade requested, file=%s (protocol not wired up yet)", fpgaFilePath.toLocal8Bit().data());
    appendLog(ui->plainTextEditFpgaLog, tr("Upgrade protocol not integrated yet -- preview only, nothing written to the camera."));
    QMessageBox::information(this, tr("Not Available Yet"),
        tr("The firmware upgrade protocol is not integrated in this build yet. This is a UI preview only -- nothing has been written to the camera."));
}

void UpgradeCenter::on_btnBrowseMax10File_clicked()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Select MAX10 Upgrade File"),
        QString(), tr("Firmware image files (*.pof *.jic *.bin);;All files (*.*)"));
    if(path.isEmpty())
        return;

    max10FilePath = path;
    ui->lineEditMax10File->setText(path);
    appendLog(ui->plainTextEditMax10Log, tr("Selected file: %1").arg(path));
}

void UpgradeCenter::on_btnStartMax10Upgrade_clicked()
{
    if(!isCameraConnected())
    {
        appendLog(ui->plainTextEditMax10Log, tr("Camera not connected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please connect a camera first."));
        return;
    }
    if(max10FilePath.isEmpty() || !QFile::exists(max10FilePath))
    {
        appendLog(ui->plainTextEditMax10Log, tr("No valid upgrade file selected."));
        QMessageBox::warning(this, tr("Warning"), tr("Please select a valid upgrade file first."));
        return;
    }

    QMessageBox::StandardButton reply = QMessageBox::question(this, tr("Confirm Upgrade"),
        tr("Camera: %1\nFile: %2\n\nThis upgrades the MAX10 user image only (the factory image is not affected).\nContinue?")
            .arg(ix.CamID).arg(max10FilePath),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if(reply != QMessageBox::Yes)
    {
        appendLog(ui->plainTextEditMax10Log, tr("Upgrade cancelled by user."));
        return;
    }

    appendLog(ui->plainTextEditMax10Log, tr("Upgrade confirmed for %1.").arg(ix.CamID));
    DBGOPT_INFO("MAX10 upgrade requested, file=%s (protocol not wired up yet)", max10FilePath.toLocal8Bit().data());
    appendLog(ui->plainTextEditMax10Log, tr("Upgrade protocol not integrated yet -- preview only, nothing written to the camera."));
    QMessageBox::information(this, tr("Not Available Yet"),
        tr("The MAX10 upgrade protocol is not integrated in this build yet. This is a UI preview only -- nothing has been written to the camera."));
}

void UpgradeCenter::on_btnBrowseFx10File_clicked()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Select USB Driver Upgrade File"),
        QString(), tr("Intel HEX files (*.hex);;All files (*.*)"));
    if(path.isEmpty())
        return;

    fx10FilePath = path;
    ui->lineEditFx10File->setText(path);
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
    QMessageBox::information(this, tr("Not Available Yet"),
        tr("The USB driver upgrade protocol is not integrated in this build yet. This is a UI preview only -- nothing has been written to the camera."));
}
