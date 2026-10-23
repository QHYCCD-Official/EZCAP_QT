#ifndef UPGRADECENTER_H
#define UPGRADECENTER_H

#include <QDialog>

namespace Ui {
class UpgradeCenter;
}
class QPlainTextEdit;

// Customer-facing upgrade wizard shell (Tools -> Upgrade).
// Self-contained module: only reads existing camera/SDK state that is
// already available elsewhere in the app (camhandle, ix, libqhyccd).
// FPGA/FX10 write protocols are not implemented yet -- Start Upgrade only
// previews the confirm flow. See doc/Design/工具整合架构.md phase 2.
class UpgradeCenter : public QDialog
{
    Q_OBJECT

public:
    explicit UpgradeCenter(QWidget *parent = 0);
    ~UpgradeCenter();

protected:
    void showEvent(QShowEvent *event);

private slots:
    void on_btnRefresh_clicked();
    void on_btnCheckOnlineUpdate_clicked();
    void on_btnBrowseFpgaFile_clicked();
    void on_btnStartFpgaUpgrade_clicked();
    void on_btnBrowseMax10File_clicked();
    void on_btnStartMax10Upgrade_clicked();
    void on_btnBrowseFx10File_clicked();
    void on_btnStartFx10Upgrade_clicked();

private:
    Ui::UpgradeCenter *ui;
    QString fpgaFilePath;
    QString max10FilePath;
    QString fx10FilePath;

    void refreshVersionInfo();
    bool isCameraConnected() const;
    bool looksLikeIntelHex(const QString &filePath) const;
    void appendLog(QPlainTextEdit *log, const QString &text);
};

#endif // UPGRADECENTER_H
