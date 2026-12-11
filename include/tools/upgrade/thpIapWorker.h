#ifndef THPIAPWORKER_H
#define THPIAPWORKER_H

#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QThread>

typedef void qhyccd_handle;
class ThreadTempControl;

// Parsed header metadata for GD32 THPSensor *_iap.bin packages.
struct ThpPackageInfo
{
    bool valid = false;
    quint32 fileSize = 0;
    quint32 version = 0;
    quint32 appSize = 0;
    quint32 appCrc32 = 0;
    QString errorText;

    QString versionString() const;
};

// Live status read from the camera over USB vendor 0xD5 (wIndex 0x0009 / 0x0011).
struct ThpBoardStatus
{
    enum State
    {
        Disconnected = 0,
        Unsupported,
        AppReady,
        BootloaderRecovery,
        Fx3BootloaderReady
    };

    State state = Disconnected;
    quint8 boardId = 0;
    quint8 version = 0;
    quint8 sensorType = 0;
    quint8 bootVersion = 0;
    quint8 iapErr = 0;
    bool viaPlanA = false;
    QString transportHint;
    QString detailText;

    QString versionString() const;
    QString sensorName() const;
};

Q_DECLARE_METATYPE(ThpBoardStatus)

// Background worker executing the 4-step GD32 I2C IAP sequence over USB 0xD5.
class ThpIapWorker : public QThread
{
    Q_OBJECT

public:
    explicit ThpIapWorker(qhyccd_handle *handle,
                          const QByteArray &payload,
                          quint8 targetVersion,
                          ThreadTempControl *tempThread,
                          QObject *parent = 0);

    // Optional VID/PID of a disconnected normal camera to reset (0xDF) into FX3 bootloader.
    void setPreResetVidPid(quint16 vid, quint16 pid);

    static quint16 calcCrc16Ccitt(const quint8 *data, quint16 len);
    static quint32 calcCrc32Ieee(const quint8 *data, quint32 len);
    static ThpPackageInfo parseIapPackage(const QString &filePath, QByteArray *payloadOut = NULL);
    static ThpBoardStatus probeBoard(qhyccd_handle *handle);

signals:
    void logMessage(const QString &msg);
    void progressChanged(int percent, const QString &stage);
    void finishedUpgrade(bool ok, const QString &summary, const ThpBoardStatus &newStatus);

protected:
    void run();

private:
    qhyccd_handle *m_handle;
    QByteArray m_payload;
    quint8 m_targetVersion;
    ThreadTempControl *m_tempThread;
    quint16 m_preResetVid = 0;
    quint16 m_preResetPid = 0;
};

#endif // THPIAPWORKER_H
