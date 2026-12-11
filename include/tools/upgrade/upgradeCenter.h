#ifndef UPGRADECENTER_H
#define UPGRADECENTER_H

#include "tools/upgrade/fpgaUpgradeWorker.h"
#include "tools/upgrade/thpIapWorker.h"

#include <QByteArray>
#include <QDialog>
#include <QPointer>

namespace Ui {
class UpgradeCenter;
}
class QCloseEvent;
class QEvent;
class QPlainTextEdit;
class QShowEvent;
class QWidget;

// Customer-facing upgrade center (Tools -> Upgrade).
// Self-contained module covering version inspection, firmware/USB/SD placeholders,
// and live GD32 THPSensor I2C IAP upgrades over USB vendor 0xD5.
class UpgradeCenter : public QDialog
{
    Q_OBJECT

public:
    explicit UpgradeCenter(QWidget *parent = 0);
    ~UpgradeCenter();

protected:
    void reject() override;
    void showEvent(QShowEvent *event);
    void closeEvent(QCloseEvent *event);
    void changeEvent(QEvent *event);

private slots:
    void on_btnRefresh_clicked();
    void on_btnBrowseFpgaFile_clicked();
    void on_btnStartFpgaUpgrade_clicked();
    void on_btnBrowseFx10File_clicked();
    void on_btnStartFx10Upgrade_clicked();
    void on_btnCheckThpStatus_clicked();
    void on_btnBrowseThpFile_clicked();
    void on_btnStartThpUpgrade_clicked();

    void onNavRowChanged(int row);
    void onThpLogMessage(const QString &msg);
    void onThpProgressChanged(int percent, const QString &stage);
    void onThpUpgradeFinished(bool ok, const QString &summary, const ThpBoardStatus &newStatus);

private:
    Ui::UpgradeCenter *ui;
    QString fpgaFilePath;
    QString fpgaConfirmationCamera;
    bool fpgaWatchdogRestorePending = false;
    QString fx10FilePath;
    QString thpFilePath;
    QByteArray thpPayload;
    ThpPackageInfo thpPkgInfo;
    ThpBoardStatus thpStatus;
    QPointer<FpgaUpgrade::Worker> fpgaWorker;
    QPointer<ThpIapWorker> thpWorker;
    bool thpUpgrading;

    void applyModernStyle();
    void repolishWidget(QWidget *widget);
    void setBadgeState(QWidget *badge, const QString &state);
    void setHintState(QWidget *hint, const QString &state);
    void refreshVersionInfo();
    void confirmFpgaAfterReconnect();
    void refreshThpStatus(bool logResult = false);
    void applyThpStatusUi(const ThpBoardStatus &status);
    void updateFx10FileHintUi();
    void updateThpFileHintUi();
    void setThpUiBusy(bool busy);
    bool isCameraConnected() const;
    bool isDualFirmwareCamera() const;
    bool isCameraBusyCapturing() const;
    bool looksLikeIntelHex(const QString &filePath) const;
    void appendLog(QPlainTextEdit *log, const QString &text);
};

#endif // UPGRADECENTER_H
