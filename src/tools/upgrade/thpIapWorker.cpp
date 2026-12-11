#include "tools/upgrade/thpIapWorker.h"

#include "dllqhyccd.h"
#include "threadTempControl.h"
#include "tools/upgrade/thpCyUsbTransport.h"

#include <QFile>
#include <QtEndian>
#include <cstring>

namespace {

const quint32 THP_APP_HDR_MAGIC_VAL = 0x54485031U; // "THP1" little-endian
const quint32 THP_MIN_IAP_SIZE      = 256U;
const quint32 THP_MAX_IAP_SIZE      = 56U * 1024U; // 57344 bytes

const quint8  THP_BOARD_ID_EXPECTED = 0x34U;
const quint8  THP_SENSOR_GXHTC3     = 0x01U;

const quint8  USB_REQ_THP           = 0xD5U;
const quint16 USB_IDX_THP_IAP       = 0x0009U;
const quint16 USB_IDX_THP_INFO      = 0x0011U;

const quint8  THP_IAP_CMD_ENTER_BOOT = 0xF0U;
const quint8  THP_IAP_CMD_ERASE_APP  = 0xF1U;
const quint8  THP_IAP_CMD_WRITE_BLK  = 0xF2U;
const quint8  THP_IAP_CMD_VERIFY_GO  = 0xF3U;

const quint8  THP_IAP_STATUS_MAGIC   = 0x5AU;
const quint8  THP_IAP_MODE_BOOT      = 0x01U;
const quint8  THP_IAP_STATE_IDLE     = 0x00U;
const quint8  THP_IAP_ERR_OK         = 0x00U;

const size_t  THP_CHUNK_SIZE         = 56U;
const int     THP_WRITE_RETRIES      = 3;

const char   *THP_FX3_UPDATER_QRC    = ":/firmware/FX3_THP_Updater.img";
const int     THP_FX3_ENUM_TIMEOUT_MS = 6000;
const int     THP_FX3_ENUM_POLL_MS    = 200;

struct ThpEp0Channel
{
    qhyccd_handle *sdkHandle = NULL;
    ThpCyUsbTransport *cyUsb = NULL;

    bool canRead() const
    {
        return (cyUsb != NULL && cyUsb->isOpen()) ||
               (sdkHandle != NULL && libqhyccd != NULL && libqhyccd->QHYCCDVendRequestRead != NULL);
    }

    bool canWrite() const
    {
        return (cyUsb != NULL && cyUsb->isOpen()) ||
               (sdkHandle != NULL && libqhyccd != NULL && libqhyccd->QHYCCDVendRequestWrite != NULL);
    }

    bool read(quint8 req, quint16 val, quint16 idx, quint8 *buf, quint16 len) const
    {
        if(cyUsb != NULL)
            return cyUsb->ep0Transfer(true, req, val, idx, buf, len, 2000U);
        if(sdkHandle != NULL && libqhyccd != NULL && libqhyccd->QHYCCDVendRequestRead != NULL)
            return libqhyccd->QHYCCDVendRequestRead(sdkHandle, req, val, idx, len, buf) == QHYCCD_SUCCESS;
        return false;
    }

    bool write(quint8 req, quint16 val, quint16 idx, const quint8 *buf, quint16 len) const
    {
        if(cyUsb != NULL)
            return cyUsb->ep0Transfer(false, req, val, idx, const_cast<quint8 *>(buf), len, 2000U);
        if(sdkHandle != NULL && libqhyccd != NULL && libqhyccd->QHYCCDVendRequestWrite != NULL)
            return libqhyccd->QHYCCDVendRequestWrite(sdkHandle, req, val, idx, len,
                                                    const_cast<uint8_t *>(buf)) == QHYCCD_SUCCESS;
        return false;
    }
};

bool readIapStatus(const ThpEp0Channel &ch, quint8 stOut[8])
{
    if(!ch.canRead())
        return false;

    std::memset(stOut, 0, 8);
    if(!ch.read(USB_REQ_THP, 0, USB_IDX_THP_IAP, stOut, 8))
        return false;

    if(stOut[0] != THP_IAP_STATUS_MAGIC)
        return false;

    quint8 x = 0;
    for(int i = 0; i < 7; ++i)
        x ^= stOut[i];
    return x == stOut[7];
}

bool readBoardInfo(const ThpEp0Channel &ch, quint8 infoOut[4])
{
    if(!ch.canRead())
        return false;

    // Retry briefly: FX3_THP_Updater may return one stale/0x6E first read right after enumeration.
    for(int attempt = 0; attempt < 3; ++attempt)
    {
        std::memset(infoOut, 0, 4);
        if(ch.read(USB_REQ_THP, 0, USB_IDX_THP_INFO, infoOut, 4) &&
           infoOut[0] == THP_BOARD_ID_EXPECTED)
        {
            return true;
        }
        if(attempt + 1 < 3)
            QThread::msleep(50);
    }
    return false;
}

bool waitBootIdle(const ThpEp0Channel &ch, quint8 stOut[8], int timeoutMs)
{
    int elapsed = 0;
    while(elapsed < timeoutMs)
    {
        if(readIapStatus(ch, stOut) && stOut[2] == THP_IAP_STATE_IDLE)
            return true;
        QThread::msleep(10);
        elapsed += 10;
    }
    return false;
}

bool writeIapCmd(const ThpEp0Channel &ch, const quint8 *buf, quint16 len)
{
    if(!ch.canWrite())
        return false;
    return ch.write(USB_REQ_THP, 0, USB_IDX_THP_IAP, buf, len);
}

QString formatMajorMinor(quint8 ver)
{
    return QString("v%1.%2 (0x%3)")
        .arg(ver >> 4)
        .arg(ver & 0x0FU)
        .arg(QString("%1").arg(ver, 2, 16, QChar('0')).toUpper());
}

ThpBoardStatus probeOverChannel(const ThpEp0Channel &ch, bool viaPlanA, const QString &transportHint)
{
    ThpBoardStatus status;
    status.viaPlanA = viaPlanA;
    status.transportHint = transportHint;

    quint8 st[8] = { 0 };
    if(readIapStatus(ch, st) && st[1] == THP_IAP_MODE_BOOT)
    {
        status.state = ThpBoardStatus::BootloaderRecovery;
        status.boardId = THP_BOARD_ID_EXPECTED;
        status.bootVersion = st[6];
        status.iapErr = st[3];
        status.detailText = ThpIapWorker::tr("Sensor board is in Bootloader recovery mode (Bootloader %1, last err=%2).")
                                .arg(formatMajorMinor(st[6]))
                                .arg(st[3]);
        return status;
    }

    quint8 info[4] = { 0 };
    if(readBoardInfo(ch, info))
    {
        status.state = ThpBoardStatus::AppReady;
        status.boardId = info[0];
        status.version = info[1];
        status.sensorType = info[2];
        status.detailText = viaPlanA
            ? ThpIapWorker::tr("Ready (via %1)").arg(transportHint)
            : ThpIapWorker::tr("Ready");
        return status;
    }

    // Do not treat zero/unanswered reads as version 0.
    status.state = ThpBoardStatus::Unsupported;
    status.detailText = ThpIapWorker::tr("THP sensor board did not respond (camera firmware may not support THP IAP yet).");
    return status;
}

// Ensures temperature/humidity polling is always resumed on any exit path.
class TempThreadSuspendGuard
{
public:
    explicit TempThreadSuspendGuard(ThreadTempControl *thread)
        : m_thread(thread), m_suspended(false)
    {
        if(m_thread != NULL && m_thread->isRunning())
        {
            m_thread->suspend();
            m_suspended = true;
        }
    }

    ~TempThreadSuspendGuard()
    {
        if(m_suspended && m_thread != NULL)
            m_thread->resume();
    }

    bool wasSuspended() const { return m_suspended; }

private:
    ThreadTempControl *m_thread;
    bool m_suspended;
};

} // namespace

QString ThpPackageInfo::versionString() const
{
    const quint8 v = static_cast<quint8>(version & 0xFFU);
    return formatMajorMinor(v);
}

QString ThpBoardStatus::versionString() const
{
    if(state == AppReady)
        return formatMajorMinor(version);
    if(state == BootloaderRecovery)
        return ThpIapWorker::tr("Bootloader %1").arg(formatMajorMinor(bootVersion));
    return QString("-");
}

QString ThpBoardStatus::sensorName() const
{
    if(sensorType == THP_SENSOR_GXHTC3)
        return QString("GXHTC3");
    if(sensorType == 0)
        return QString("-");
    return QString("0x%1").arg(QString("%1").arg(sensorType, 2, 16, QChar('0')).toUpper());
}

ThpIapWorker::ThpIapWorker(qhyccd_handle *handle,
                           const QByteArray &payload,
                           quint8 targetVersion,
                           ThreadTempControl *tempThread,
                           QObject *parent)
    : QThread(parent),
      m_handle(handle),
      m_payload(payload),
      m_targetVersion(targetVersion),
      m_tempThread(tempThread)
{
    qRegisterMetaType<ThpBoardStatus>("ThpBoardStatus");
}

void ThpIapWorker::setPreResetVidPid(quint16 vid, quint16 pid)
{
    m_preResetVid = vid;
    m_preResetPid = pid;
}

quint16 ThpIapWorker::calcCrc16Ccitt(const quint8 *data, quint16 len)
{
    quint16 crc = 0xFFFFU;
    for(quint16 i = 0; i < len; ++i)
    {
        crc ^= static_cast<quint16>(data[i]) << 8;
        for(int b = 0; b < 8; ++b)
            crc = (crc & 0x8000U) ? static_cast<quint16>((crc << 1) ^ 0x1021U)
                                    : static_cast<quint16>(crc << 1);
    }
    return crc;
}

quint32 ThpIapWorker::calcCrc32Ieee(const quint8 *data, quint32 len)
{
    quint32 crc = 0xFFFFFFFFU;
    for(quint32 i = 0; i < len; ++i)
    {
        crc ^= data[i];
        for(int b = 0; b < 8; ++b)
            crc = (crc & 1U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
    }
    return ~crc;
}

ThpPackageInfo ThpIapWorker::parseIapPackage(const QString &filePath, QByteArray *payloadOut)
{
    ThpPackageInfo info;
    QFile file(filePath);
    if(!file.open(QIODevice::ReadOnly))
    {
        info.errorText = tr("Cannot open file: %1").arg(file.errorString());
        return info;
    }

    const qint64 rawSize = file.size();
    if(rawSize < static_cast<qint64>(THP_MIN_IAP_SIZE) ||
       rawSize > static_cast<qint64>(THP_MAX_IAP_SIZE))
    {
        info.errorText = tr("Invalid IAP firmware size (%1 bytes, expected 256..57344 bytes).")
                             .arg(rawSize);
        return info;
    }

    const QByteArray bytes = file.readAll();
    if(static_cast<qint64>(bytes.size()) != rawSize)
    {
        info.errorText = tr("Failed to read complete firmware file.");
        return info;
    }

    info.fileSize = static_cast<quint32>(bytes.size());
    if((info.fileSize % 4U) != 0U)
    {
        info.errorText = tr("Firmware file size (%1 bytes) must be 4-byte aligned.")
                             .arg(info.fileSize);
        return info;
    }

    const uchar *raw = reinterpret_cast<const uchar *>(bytes.constData());
    const quint32 magic = qFromLittleEndian<quint32>(raw + 0);
    info.version        = qFromLittleEndian<quint32>(raw + 4);
    info.appSize        = qFromLittleEndian<quint32>(raw + 8);
    info.appCrc32       = qFromLittleEndian<quint32>(raw + 12);

    if(magic != THP_APP_HDR_MAGIC_VAL)
    {
        info.errorText = tr("Invalid IAP header magic 0x%1 (expected THP1; do not select *_factory.bin).")
                             .arg(QString("%1").arg(magic, 8, 16, QChar('0')).toUpper());
        return info;
    }

    if(info.appSize == 0U || (THP_MIN_IAP_SIZE + info.appSize) > info.fileSize)
    {
        info.errorText = tr("Corrupted IAP header: app_size=%1 exceeds file size %2.")
                             .arg(info.appSize)
                             .arg(info.fileSize);
        return info;
    }

    const quint32 calcCrc = calcCrc32Ieee(reinterpret_cast<const quint8 *>(raw + THP_MIN_IAP_SIZE),
                                          info.appSize);
    if(calcCrc != info.appCrc32)
    {
        info.errorText = tr("Firmware CRC32 mismatch (header 0x%1 vs actual 0x%2).")
                             .arg(QString("%1").arg(info.appCrc32, 8, 16, QChar('0')).toUpper())
                             .arg(QString("%1").arg(calcCrc, 8, 16, QChar('0')).toUpper());
        return info;
    }

    if(payloadOut != NULL)
        *payloadOut = bytes;

    info.valid = true;
    return info;
}

ThpBoardStatus ThpIapWorker::probeBoard(qhyccd_handle *handle)
{
    // Prefer Plan B when a connected camera natively answers 0xD5 over SDK handle.
    if(handle != NULL && libqhyccd != NULL && libqhyccd->QHYCCDVendRequestRead != NULL)
    {
        ThpEp0Channel sdkCh;
        sdkCh.sdkHandle = handle;
        const ThpBoardStatus sdkStatus = probeOverChannel(sdkCh, false, QString());
        if(sdkStatus.state == ThpBoardStatus::AppReady ||
           sdkStatus.state == ThpBoardStatus::BootloaderRecovery)
        {
            return sdkStatus;
        }
    }

    // Fallback to Plan A: detect temporary 1618:5301 updater or FX3 bootloader.
    ThpCyUsbDeviceInfo dev;
    bool isUpdater = false;
    if(ThpCyUsbTransport::findUpdaterOrBootloader(&dev, &isUpdater))
    {
        if(isUpdater)
        {
            ThpCyUsbTransport cyUsb;
            if(!cyUsb.openByPath(dev.devicePath))
            {
                ThpBoardStatus status;
                status.state = ThpBoardStatus::Unsupported;
                status.viaPlanA = true;
                status.transportHint = dev.vidPidString();
                status.detailText = tr("Failed to open FX3 updater device (%1). Close other camera tools and retry.")
                                        .arg(status.transportHint);
                return status;
            }
            ThpEp0Channel cyCh;
            cyCh.cyUsb = &cyUsb;
            return probeOverChannel(cyCh, true, dev.vidPidString());
        }

        ThpBoardStatus status;
        status.state = ThpBoardStatus::Fx3BootloaderReady;
        status.viaPlanA = true;
        status.transportHint = dev.vidPidString();
        status.detailText = tr("FX3 Bootloader ready (%1). Click Start Upgrade to load updater firmware automatically.")
                                .arg(status.transportHint);
        return status;
    }

    ThpBoardStatus status;
    if(handle == NULL)
    {
        status.state = ThpBoardStatus::Disconnected;
        status.detailText = tr("Camera not connected.");
        return status;
    }

    status.state = ThpBoardStatus::Unsupported;
    status.detailText = tr("THP sensor board did not respond (camera firmware may not support THP IAP yet).");
    return status;
}

void ThpIapWorker::run()
{
    ThpBoardStatus finalStatus;

    emit progressChanged(2, tr("Pausing temperature/humidity polling..."));
    TempThreadSuspendGuard tempGuard(m_tempThread);
    if(tempGuard.wasSuspended())
        emit logMessage(tr("Paused temperature/humidity polling thread."));

    ThpEp0Channel channel;
    ThpCyUsbTransport cyUsb;
    bool viaPlanA = false;
    QString transportHint;
    bool shouldResetFx3 = false;

    // 1. Check whether Plan B is natively supported on the connected SDK handle.
    if(m_handle != NULL && libqhyccd != NULL &&
       libqhyccd->QHYCCDVendRequestRead != NULL &&
       libqhyccd->QHYCCDVendRequestWrite != NULL)
    {
        ThpEp0Channel sdkCh;
        sdkCh.sdkHandle = m_handle;
        const ThpBoardStatus sdkStatus = probeOverChannel(sdkCh, false, QString());
        if(sdkStatus.state == ThpBoardStatus::AppReady ||
           sdkStatus.state == ThpBoardStatus::BootloaderRecovery)
        {
            channel = sdkCh;
        }
    }

    // 2. Otherwise use Plan A (FX3_THP_Updater.img 1618:5301 over CyUSB3).
    if(!channel.canWrite())
    {
        ThpCyUsbDeviceInfo dev;
        bool isUpdater = false;
        bool foundDevice = ThpCyUsbTransport::findUpdaterOrBootloader(&dev, &isUpdater);
        if(!foundDevice && m_preResetVid != 0U && m_preResetPid != 0U)
        {
            emit progressChanged(3, tr("Resetting camera FX3 to bootloader..."));
            emit logMessage(tr("Sending FX3 reset (0xDF) to %1:%2...")
                                .arg(QString("%1").arg(m_preResetVid, 4, 16, QChar('0')).toUpper())
                                .arg(QString("%1").arg(m_preResetPid, 4, 16, QChar('0')).toUpper()));
            ThpCyUsbTransport rstUsb;
            if(!rstUsb.openByVidPid(m_preResetVid, m_preResetPid))
            {
                emit finishedUpgrade(false,
                                     tr("Failed to open camera CyUSB3 device for FX3 reset."),
                                     probeBoard(m_handle));
                return;
            }
            const bool rstOk = rstUsb.resetFx3();
            rstUsb.close();
            if(!rstOk)
            {
                emit finishedUpgrade(false,
                                     tr("Failed to send FX3 reset (0xDF) to camera."),
                                     probeBoard(m_handle));
                return;
            }
        }
        if(!foundDevice)
        {
            // When switching from a connected camera via 0xDF, allow USB re-enumeration time.
            emit progressChanged(3, tr("Waiting for FX3 bootloader..."));
            for(int elapsed = 0; elapsed < THP_FX3_ENUM_TIMEOUT_MS; elapsed += THP_FX3_ENUM_POLL_MS)
            {
                QThread::msleep(THP_FX3_ENUM_POLL_MS);
                if(ThpCyUsbTransport::findUpdaterOrBootloader(&dev, &isUpdater))
                {
                    foundDevice = true;
                    break;
                }
            }
        }
        if(!foundDevice)
        {
            emit finishedUpgrade(false,
                                 tr("No THP-capable camera or FX3 bootloader detected."),
                                 probeBoard(m_handle));
            return;
        }

        viaPlanA = true;
        shouldResetFx3 = true;

        if(!isUpdater)
        {
            const QString bootVidPid = dev.vidPidString();
            emit progressChanged(4, tr("Loading FX3 updater firmware..."));
            emit logMessage(tr("Detected FX3 bootloader %1. Loading temporary updater firmware...")
                                .arg(bootVidPid));

            QFile imgFile(QString::fromLatin1(THP_FX3_UPDATER_QRC));
            if(!imgFile.open(QIODevice::ReadOnly))
            {
                emit finishedUpgrade(false,
                                     tr("Embedded FX3 updater image not found (%1).").arg(imgFile.errorString()),
                                     probeBoard(m_handle));
                return;
            }
            const QByteArray imgData = imgFile.readAll();
            imgFile.close();

            if(!cyUsb.openByPath(dev.devicePath))
            {
                emit finishedUpgrade(false,
                                     tr("Failed to open FX3 bootloader device (%1).").arg(bootVidPid),
                                     probeBoard(m_handle));
                return;
            }

            QString loadErr;
            const bool loaded = cyUsb.loadFx3RamImage(imgData, &loadErr);
            cyUsb.close();
            if(!loaded)
            {
                emit logMessage(tr("FX3 RAM firmware load failed: %1").arg(loadErr));
                emit finishedUpgrade(false,
                                     tr("Failed to load FX3 updater firmware: %1").arg(loadErr),
                                     probeBoard(m_handle));
                return;
            }

            emit logMessage(tr("Loaded FX3_THP_Updater.img into FX3 RAM (%1). Waiting for 1618:5301...")
                                .arg(bootVidPid));

            bool openedUpdater = false;
            for(int elapsed = 0; elapsed < THP_FX3_ENUM_TIMEOUT_MS; elapsed += THP_FX3_ENUM_POLL_MS)
            {
                QThread::msleep(THP_FX3_ENUM_POLL_MS);
                if(cyUsb.openByVidPid(ThpCyUsbTransport::THP_UPDATER_VID,
                                      ThpCyUsbTransport::THP_UPDATER_PID))
                {
                    openedUpdater = true;
                    break;
                }
            }
            if(!openedUpdater)
            {
                emit logMessage(tr("Timed out waiting for FX3 updater device 1618:5301."));
                emit finishedUpgrade(false,
                                     tr("FX3 updater device (1618:5301) did not enumerate after loading image."),
                                     probeBoard(m_handle));
                return;
            }

            QThread::msleep(300); // Allow FX3 I2C bridge to settle before probing GD32.
            transportHint = QStringLiteral("1618:5301");
            emit logMessage(tr("Connected to temporary FX3 updater device (%1).").arg(transportHint));
        }
        else
        {
            transportHint = dev.vidPidString();
            if(!cyUsb.openByPath(dev.devicePath))
            {
                emit finishedUpgrade(false,
                                     tr("Failed to open FX3 updater device (%1).").arg(transportHint),
                                     probeBoard(m_handle));
                return;
            }
            emit logMessage(tr("Using active FX3 updater device (%1).").arg(transportHint));
        }

        channel.cyUsb = &cyUsb;
    }

    auto cleanupPlanA = [&]() {
        if(viaPlanA && shouldResetFx3 && cyUsb.isOpen())
        {
            const bool resetOk = cyUsb.resetFx3();
            cyUsb.close();
            QThread::msleep(1500);
            if(resetOk)
                emit logMessage(tr("Sent FX3 reset (0xDF) to restore camera from 1618:5301."));
            else
                emit logMessage(tr("Warning: FX3 reset (0xDF) failed; power-cycle the camera to exit 1618:5301."));
        }
        else
        {
            cyUsb.close();
        }
    };

    // Step 1: Enter Bootloader (or reuse if already in Bootloader recovery mode)
    emit progressChanged(8, tr("Entering Bootloader..."));
    quint8 st[8] = { 0 };
    const bool inBoot = readIapStatus(channel, st) &&
                        st[1] == THP_IAP_MODE_BOOT &&
                        st[2] == THP_IAP_STATE_IDLE;
    if(inBoot)
    {
        emit logMessage(tr("Sensor board is already in Bootloader mode (Bootloader %1).")
                            .arg(formatMajorMinor(st[6])));
    }
    else
    {
        const quint8 enterCmd[5] = { THP_IAP_CMD_ENTER_BOOT, 'Q', 'H', 'Y', 'B' };
        writeIapCmd(channel, enterCmd, 5);
        QThread::msleep(100);
        if(!waitBootIdle(channel, st, 1500) || st[1] != THP_IAP_MODE_BOOT)
        {
            emit logMessage(tr("Failed to enter Bootloader (mode=%1, magic=0x%2).")
                                .arg(st[1])
                                .arg(QString("%1").arg(st[0], 2, 16, QChar('0')).toUpper()));
            const ThpBoardStatus errStatus = probeOverChannel(channel, viaPlanA, transportHint);
            cleanupPlanA();
            emit finishedUpgrade(false, tr("Failed to enter Bootloader mode."), errStatus);
            return;
        }
        emit logMessage(tr("Entered Bootloader mode (Bootloader %1).")
                            .arg(formatMajorMinor(st[6])));
    }
    emit progressChanged(15, tr("Bootloader ready"));

    // Step 2: Erase App pages
    const quint8 pages = static_cast<quint8>((m_payload.size() + 1023) / 1024);
    emit progressChanged(18, tr("Erasing %1 KB application area...").arg(pages));
    emit logMessage(tr("Erasing %1 flash pages (%2 KB)...").arg(pages).arg(pages));

    const quint8 eraseCmd[3] = {
        THP_IAP_CMD_ERASE_APP,
        pages,
        static_cast<quint8>(THP_IAP_CMD_ERASE_APP ^ pages)
    };
    if(!writeIapCmd(channel, eraseCmd, 3))
    {
        emit logMessage(tr("Erase command USB transfer failed."));
        const ThpBoardStatus errStatus = probeOverChannel(channel, viaPlanA, transportHint);
        cleanupPlanA();
        emit finishedUpgrade(false, tr("USB OUT failed during flash erase."), errStatus);
        return;
    }

    QThread::msleep(static_cast<unsigned long>(pages) * 35UL + 50UL);
    if(!waitBootIdle(channel, st, 3000) || st[3] != THP_IAP_ERR_OK)
    {
        emit logMessage(tr("Erase failed (bootloader err=%1).").arg(st[3]));
        const ThpBoardStatus errStatus = probeOverChannel(channel, viaPlanA, transportHint);
        cleanupPlanA();
        emit finishedUpgrade(false, tr("Flash erase failed (err=%1).").arg(st[3]), errStatus);
        return;
    }
    emit logMessage(tr("Flash erase completed."));
    emit progressChanged(25, tr("Writing firmware..."));

    // Step 3: Write 56-byte chunks with CRC16 & retry
    const size_t totalBytes = static_cast<size_t>(m_payload.size());
    const uchar *raw = reinterpret_cast<const uchar *>(m_payload.constData());
    for(size_t off = 0; off < totalBytes; off += THP_CHUNK_SIZE)
    {
        const size_t dlen = (totalBytes - off > THP_CHUNK_SIZE) ? THP_CHUNK_SIZE : (totalBytes - off);
        quint8 pkt[64] = { 0 };
        pkt[0] = THP_IAP_CMD_WRITE_BLK;
        pkt[1] = static_cast<quint8>((off >> 8) & 0xFFU);
        pkt[2] = static_cast<quint8>(off & 0xFFU);
        pkt[3] = static_cast<quint8>(dlen);
        std::memcpy(&pkt[4], raw + off, dlen);

        const quint16 crc = calcCrc16Ccitt(pkt, static_cast<quint16>(4U + dlen));
        pkt[4 + dlen] = static_cast<quint8>(crc >> 8);
        pkt[5 + dlen] = static_cast<quint8>(crc & 0xFFU);

        bool sentOk = false;
        for(int retry = 0; retry < THP_WRITE_RETRIES; ++retry)
        {
            if(writeIapCmd(channel, pkt, static_cast<quint16>(6U + dlen)) &&
               waitBootIdle(channel, st, 1000) &&
               st[3] == THP_IAP_ERR_OK)
            {
                sentOk = true;
                break;
            }
            QThread::msleep(20);
        }

        if(!sentOk)
        {
            const QString offHex = QString("%1").arg(static_cast<unsigned>(off), 4, 16, QChar('0')).toUpper();
            emit logMessage(tr("Write failed at offset 0x%1 (err=%2).").arg(offHex).arg(st[3]));
            const ThpBoardStatus errStatus = probeOverChannel(channel, viaPlanA, transportHint);
            cleanupPlanA();
            emit finishedUpgrade(false,
                                 tr("Write failed at offset 0x%1 (err=%2).").arg(offHex).arg(st[3]),
                                 errStatus);
            return;
        }

        const int pct = 25 + static_cast<int>(((off + dlen) * 65ULL) / totalBytes);
        emit progressChanged(pct, tr("Writing %1 / %2 bytes...").arg(off + dlen).arg(totalBytes));
    }
    emit logMessage(tr("Transferred %1 bytes over I2C.").arg(totalBytes));

    // Step 4: Verify CRC32 and jump to App
    emit progressChanged(93, tr("Verifying CRC32 & booting application..."));
    const quint8 goCmd[3] = { THP_IAP_CMD_VERIFY_GO, 'G', 'O' };
    writeIapCmd(channel, goCmd, 3);
    QThread::msleep(250);

    finalStatus = probeOverChannel(channel, viaPlanA, transportHint);
    const bool verified = (finalStatus.state == ThpBoardStatus::AppReady &&
                           finalStatus.boardId == THP_BOARD_ID_EXPECTED &&
                           finalStatus.version == m_targetVersion);

    if(verified)
    {
        emit logMessage(tr("Verified and booted %1 (Board 0x%2, %3).")
                            .arg(finalStatus.versionString())
                            .arg(QString("%1").arg(finalStatus.boardId, 2, 16, QChar('0')).toUpper())
                            .arg(finalStatus.sensorName()));
    }

    // Restore camera from temporary 1618:5301 updater firmware before notifying UI.
    cleanupPlanA();

    if(verified)
    {
        emit progressChanged(100, tr("Upgrade complete"));
        const QString msg = viaPlanA
            ? tr("THP Sensor upgraded successfully to %1. Camera FX3 has been reset; reconnect or power-cycle the camera if needed.").arg(finalStatus.versionString())
            : tr("THP Sensor upgraded successfully to %1.").arg(finalStatus.versionString());
        emit finishedUpgrade(true, msg, finalStatus);
        return;
    }

    emit logMessage(tr("Verification/boot did not reach expected version %1 (status: %2).")
                        .arg(formatMajorMinor(m_targetVersion))
                        .arg(finalStatus.detailText));
    emit finishedUpgrade(false,
                         tr("Verification failed after reboot (%1).").arg(finalStatus.detailText),
                         finalStatus);
}
