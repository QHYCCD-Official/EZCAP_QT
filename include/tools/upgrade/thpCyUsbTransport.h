#ifndef THPCYUSBTRANSPORT_H
#define THPCYUSBTRANSPORT_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QtGlobal>

// Enumerated Cypress CyUSB3 device interface entry.
struct ThpCyUsbDeviceInfo
{
    QString devicePath;
    quint16 vid = 0;
    quint16 pid = 0;

    QString vidPidString() const;
};

// Low-level CyUSB3 EP0 control transport for Plan A (FX3_THP_Updater.img).
// Talks directly to Cypress CyUSB3 (e.g. QHY5IIIAllIn_IO) via Win32 SetupAPI + IOCTL,
// matching thp_i2c_updater.c without requiring MSVC CyAPI.lib.
class ThpCyUsbTransport
{
public:
    static const quint16 THP_UPDATER_VID       = 0x1618U;
    static const quint16 THP_UPDATER_PID       = 0x5301U;
    static const quint16 FX3_BOOT_CYPRESS_VID  = 0x04B4U;
    static const quint16 FX3_BOOT_CYPRESS_PID  = 0x00F3U;
    static const quint16 FX3_BOOT_QHY411_VID   = 0x1618U;
    static const quint16 FX3_BOOT_QHY411_PID   = 0xC413U;

    ThpCyUsbTransport();
    ~ThpCyUsbTransport();

    static QList<ThpCyUsbDeviceInfo> enumerateDevices();
    static bool findUpdaterOrBootloader(ThpCyUsbDeviceInfo *outInfo, bool *isUpdaterOut = NULL);
    static bool resolveCameraVidPid(const QString &camId, quint16 *vidOut, quint16 *pidOut);

    bool openByPath(const QString &devicePath);
    bool openByVidPid(quint16 vid, quint16 pid, QString *matchedPathOut = NULL);
    void close();
    bool isOpen() const;

    bool ep0Transfer(bool dirIn,
                     quint8 req,
                     quint16 val,
                     quint16 idx,
                     quint8 *buf,
                     quint16 len,
                     quint32 timeoutMs = 2000);

    // Load a Cypress FX3 .img file into FX3 RAM via Vendor 0xA0 and jump to entry.
    bool loadFx3RamImage(const QByteArray &imgData, QString *errOut = NULL);

    // Reset FX3 via Vendor 0xDF so it exits temporary 1618:5301 updater firmware.
    bool resetFx3();

private:
    Q_DISABLE_COPY(ThpCyUsbTransport)

#ifdef Q_OS_WIN
    void *m_handle; // HANDLE
#endif
};

#endif // THPCYUSBTRANSPORT_H
