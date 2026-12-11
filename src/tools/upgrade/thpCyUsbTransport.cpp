#include "tools/upgrade/thpCyUsbTransport.h"

#include <QtEndian>
#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#include <setupapi.h>
#include <winioctl.h>

namespace {

// Cypress CyUSB3 driver interface GUID: {ae18aa60-7f6a-11d4-97dd-00010229b959}
const GUID CYUSB_INTERFACE_GUID = {
    0xae18aa60UL, 0x7f6aU, 0x11d4U, { 0x97U, 0xddU, 0x00U, 0x01U, 0x02U, 0x29U, 0xb9U, 0x59U }
};

#define THP_IOCTL_ADAPT_SEND_EP0_CONTROL_TRANSFER \
    CTL_CODE(FILE_DEVICE_UNKNOWN, 8, METHOD_BUFFERED, FILE_ANY_ACCESS)

#pragma pack(push, 1)
struct CySetupPacket
{
    UCHAR  bmRequest;
    UCHAR  bRequest;
    USHORT wValue;
    USHORT wIndex;
    USHORT wLength;
    ULONG  ulTimeOut;
};

struct CySingleTransfer
{
    CySetupPacket SetupPacket;
    UCHAR  reserved;
    UCHAR  ucEndpointAddress;
    ULONG  NtStatus;
    ULONG  UsbdStatus;
    ULONG  IsoPacketOffset;
    ULONG  IsoPacketLength;
    ULONG  BufferOffset;
    ULONG  BufferLength;
};
#pragma pack(pop)

quint16 parseHexIdTag(const QString &lowerPath, const char *tag)
{
    const int idx = lowerPath.indexOf(QString::fromLatin1(tag));
    if(idx < 0 || idx + 8 > lowerPath.size())
        return 0;
    bool ok = false;
    const quint16 val = lowerPath.mid(idx + 4, 4).toUShort(&ok, 16);
    return ok ? val : 0;
}

} // namespace
#endif // Q_OS_WIN

QString ThpCyUsbDeviceInfo::vidPidString() const
{
    return QString("%1:%2")
        .arg(QString("%1").arg(vid, 4, 16, QChar('0')).toUpper())
        .arg(QString("%1").arg(pid, 4, 16, QChar('0')).toUpper());
}

ThpCyUsbTransport::ThpCyUsbTransport()
#ifdef Q_OS_WIN
    : m_handle(INVALID_HANDLE_VALUE)
#endif
{
}

ThpCyUsbTransport::~ThpCyUsbTransport()
{
    close();
}

QList<ThpCyUsbDeviceInfo> ThpCyUsbTransport::enumerateDevices()
{
    QList<ThpCyUsbDeviceInfo> list;
#ifdef Q_OS_WIN
    HDEVINFO di = SetupDiGetClassDevsA(&CYUSB_INTERFACE_GUID, NULL, NULL,
                                     DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if(di == INVALID_HANDLE_VALUE)
        return list;

    SP_DEVICE_INTERFACE_DATA did;
    std::memset(&did, 0, sizeof(did));
    did.cbSize = sizeof(did);

    for(DWORD idx = 0; SetupDiEnumDeviceInterfaces(di, NULL, &CYUSB_INTERFACE_GUID, idx, &did); ++idx)
    {
        DWORD req = 0;
        SetupDiGetDeviceInterfaceDetailA(di, &did, NULL, 0, &req, NULL);
        if(req < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A))
            continue;

        QByteArray detailBuf(static_cast<int>(req), 0);
        SP_DEVICE_INTERFACE_DETAIL_DATA_A *det =
            reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_A *>(detailBuf.data());
        det->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if(!SetupDiGetDeviceInterfaceDetailA(di, &did, det, req, NULL, NULL))
            continue;

        ThpCyUsbDeviceInfo info;
        info.devicePath = QString::fromLocal8Bit(det->DevicePath);
        const QString lower = info.devicePath.toLower();
        info.vid = parseHexIdTag(lower, "vid_");
        info.pid = parseHexIdTag(lower, "pid_");
        list.append(info);
    }

    SetupDiDestroyDeviceInfoList(di);
#endif
    return list;
}

bool ThpCyUsbTransport::findUpdaterOrBootloader(ThpCyUsbDeviceInfo *outInfo, bool *isUpdaterOut)
{
    if(isUpdaterOut != NULL)
        *isUpdaterOut = false;

    const QList<ThpCyUsbDeviceInfo> devices = enumerateDevices();

    // Priority 1: Already running temporary updater firmware (1618:5301).
    for(int i = 0; i < devices.size(); ++i)
    {
        if(devices[i].vid == THP_UPDATER_VID && devices[i].pid == THP_UPDATER_PID)
        {
            if(outInfo != NULL)
                *outInfo = devices[i];
            if(isUpdaterOut != NULL)
                *isUpdaterOut = true;
            return true;
        }
    }

    // Priority 2: Standard Cypress FX3 RAM bootloader (04B4:00F3).
    for(int i = 0; i < devices.size(); ++i)
    {
        if(devices[i].vid == FX3_BOOT_CYPRESS_VID && devices[i].pid == FX3_BOOT_CYPRESS_PID)
        {
            if(outInfo != NULL)
                *outInfo = devices[i];
            return true;
        }
    }

    // Priority 3: QHY411C FX3 bootloader PID (1618:C413); never match arbitrary QHY PIDs.
    for(int i = 0; i < devices.size(); ++i)
    {
        if(devices[i].vid == FX3_BOOT_QHY411_VID && devices[i].pid == FX3_BOOT_QHY411_PID)
        {
            if(outInfo != NULL)
                *outInfo = devices[i];
            return true;
        }
    }

    return false;
}

bool ThpCyUsbTransport::resolveCameraVidPid(const QString &camId, quint16 *vidOut, quint16 *pidOut)
{
    if(vidOut == NULL || pidOut == NULL)
        return false;

    const QList<ThpCyUsbDeviceInfo> devices = enumerateDevices();
    if(camId.contains(QStringLiteral("QHY411"), Qt::CaseInsensitive))
    {
        for(int i = 0; i < devices.size(); ++i)
        {
            if(devices[i].vid == 0x1618U && devices[i].pid == 0xC414U)
            {
                *vidOut = devices[i].vid;
                *pidOut = devices[i].pid;
                return true;
            }
        }
    }

    // Fallback when a single non-unrelated QHY CyUSB3 device is attached.
    int qhyCount = 0;
    ThpCyUsbDeviceInfo soleQhy;
    for(int i = 0; i < devices.size(); ++i)
    {
        if(devices[i].vid == 0x1618U)
        {
            soleQhy = devices[i];
            ++qhyCount;
        }
    }
    if(qhyCount == 1)
    {
        *vidOut = soleQhy.vid;
        *pidOut = soleQhy.pid;
        return true;
    }
    return false;
}

bool ThpCyUsbTransport::openByPath(const QString &devicePath)
{
    close();
#ifdef Q_OS_WIN
    if(devicePath.isEmpty())
        return false;
    const QByteArray local = devicePath.toLocal8Bit();
    HANDLE h = CreateFileA(local.constData(),
                           GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if(h == INVALID_HANDLE_VALUE)
        return false;
    m_handle = static_cast<void *>(h);
    return true;
#else
    Q_UNUSED(devicePath);
    return false;
#endif
}

bool ThpCyUsbTransport::openByVidPid(quint16 vid, quint16 pid, QString *matchedPathOut)
{
    const QList<ThpCyUsbDeviceInfo> devices = enumerateDevices();
    for(int i = 0; i < devices.size(); ++i)
    {
        if(devices[i].vid == vid && devices[i].pid == pid)
        {
            if(openByPath(devices[i].devicePath))
            {
                if(matchedPathOut != NULL)
                    *matchedPathOut = devices[i].devicePath;
                return true;
            }
        }
    }
    return false;
}

void ThpCyUsbTransport::close()
{
#ifdef Q_OS_WIN
    HANDLE h = static_cast<HANDLE>(m_handle);
    if(h != INVALID_HANDLE_VALUE)
    {
        CloseHandle(h);
        m_handle = INVALID_HANDLE_VALUE;
    }
#endif
}

bool ThpCyUsbTransport::isOpen() const
{
#ifdef Q_OS_WIN
    return static_cast<HANDLE>(m_handle) != INVALID_HANDLE_VALUE;
#else
    return false;
#endif
}

bool ThpCyUsbTransport::ep0Transfer(bool dirIn,
                                    quint8 req,
                                    quint16 val,
                                    quint16 idx,
                                    quint8 *buf,
                                    quint16 len,
                                    quint32 timeoutMs)
{
#ifdef Q_OS_WIN
    HANDLE h = static_cast<HANDLE>(m_handle);
    if(h == INVALID_HANDLE_VALUE)
        return false;

    const size_t total = sizeof(CySingleTransfer) + static_cast<size_t>(len);
    QByteArray pkt(static_cast<int>(total), 0);
    CySingleTransfer *st = reinterpret_cast<CySingleTransfer *>(pkt.data());

    st->SetupPacket.bmRequest = dirIn ? 0xC0U : 0x40U;
    st->SetupPacket.bRequest  = req;
    st->SetupPacket.wValue    = val;
    st->SetupPacket.wIndex    = idx;
    st->SetupPacket.wLength   = len;
    st->SetupPacket.ulTimeOut = timeoutMs;
    st->ucEndpointAddress     = 0x00U;
    st->BufferOffset          = static_cast<ULONG>(sizeof(CySingleTransfer));
    st->BufferLength          = len;

    if(!dirIn && len > 0U && buf != NULL)
        std::memcpy(pkt.data() + sizeof(CySingleTransfer), buf, len);

    DWORD retBytes = 0;
    const BOOL ok = DeviceIoControl(h, THP_IOCTL_ADAPT_SEND_EP0_CONTROL_TRANSFER,
                                    pkt.data(), static_cast<DWORD>(total),
                                    pkt.data(), static_cast<DWORD>(total),
                                    &retBytes, NULL);
    if(ok && dirIn && len > 0U && buf != NULL)
        std::memcpy(buf, pkt.constData() + sizeof(CySingleTransfer), len);

    return (ok && st->NtStatus == 0UL);
#else
    Q_UNUSED(dirIn);
    Q_UNUSED(req);
    Q_UNUSED(val);
    Q_UNUSED(idx);
    Q_UNUSED(buf);
    Q_UNUSED(len);
    Q_UNUSED(timeoutMs);
    return false;
#endif
}

bool ThpCyUsbTransport::loadFx3RamImage(const QByteArray &imgData, QString *errOut)
{
    if(!isOpen())
    {
        if(errOut != NULL)
            *errOut = QStringLiteral("CyUSB3 handle is not open.");
        return false;
    }

    const int fsize = imgData.size();
    const uchar *img = reinterpret_cast<const uchar *>(imgData.constData());
    if(fsize < 16 || img[0] != 'C' || img[1] != 'Y')
    {
        if(errOut != NULL)
            *errOut = QStringLiteral("Invalid Cypress FX3 image (missing 'CY' header).");
        return false;
    }

    int pos = 4; // Skip 'CY', image_ctl, image_type
    while(pos + 8 <= fsize)
    {
        const quint32 dlenWords = qFromLittleEndian<quint32>(img + pos);
        const quint32 addr      = qFromLittleEndian<quint32>(img + pos + 4);
        pos += 8;

        if(dlenWords == 0U)
        {
            const bool jumpOk = ep0Transfer(false, 0xA0U,
                                            static_cast<quint16>(addr & 0xFFFFU),
                                            static_cast<quint16>(addr >> 16),
                                            NULL, 0, 2000);
            if(!jumpOk && errOut != NULL)
                *errOut = QStringLiteral("FX3 0xA0 entry jump failed.");
            return jumpOk;
        }

        const quint64 dlen64 = static_cast<quint64>(dlenWords) * 4ULL;
        if(dlen64 > static_cast<quint64>(fsize - pos))
        {
            if(errOut != NULL)
                *errOut = QStringLiteral("Truncated FX3 image section.");
            return false;
        }

        const size_t dlen = static_cast<size_t>(dlen64);
        for(size_t off = 0; off < dlen; off += 4096U)
        {
            const quint16 chunk = (dlen - off > 4096U) ? 4096U : static_cast<quint16>(dlen - off);
            const quint32 cur = addr + static_cast<quint32>(off);
            if(!ep0Transfer(false, 0xA0U,
                            static_cast<quint16>(cur & 0xFFFFU),
                            static_cast<quint16>(cur >> 16),
                            const_cast<quint8 *>(reinterpret_cast<const quint8 *>(img + pos + off)),
                            chunk, 3000))
            {
                if(errOut != NULL)
                    *errOut = QStringLiteral("FX3 0xA0 write failed at 0x%1.")
                                  .arg(QString("%1").arg(cur, 8, 16, QChar('0')).toUpper());
                return false;
            }
        }
        pos += static_cast<int>(dlen);
    }

    if(errOut != NULL)
        *errOut = QStringLiteral("Unexpected EOF in FX3 image.");
    return false;
}

bool ThpCyUsbTransport::resetFx3()
{
    if(!isOpen())
        return false;
    return ep0Transfer(false, 0xDFU, 0U, 0U, NULL, 0U, 2000U);
}
