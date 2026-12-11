#include "tools/upgrade/fpgaUpgradeWorker.h"

#include <QDate>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QtEndian>
#include <algorithm>
#include <utility>

namespace FpgaUpgrade {
namespace {

struct Failure { QString message; };

void require(bool ok, const QString &message)
{
    if(!ok)
        throw Failure{message};
}

QString hex(quint32 value)
{
    return QString("0x%1").arg(value, 0, 16);
}

class Device
{
public:
    Device(const Transfer &transfer, const QThread *thread = nullptr)
        : transfer(transfer), thread(thread) {}

    QByteArray read(quint8 request, quint16 value, quint16 index, int length)
    {
        QByteArray data(length, 0);
        exchange(false, request, value, index, data);
        return data;
    }

    void write(quint8 request, quint16 value, quint16 index, QByteArray data)
    {
        exchange(true, request, value, index, data);
    }

    quint8 reg(quint16 index)
    {
        return quint8(read(0xbc, 0, index, 2).at(0));
    }

    void reg(quint16 index, quint16 value)
    {
        write(0xb9, value, index, QByteArray(1, 0));
    }

    void pulse(quint16 index)
    {
        reg(index, 1);
        reg(index, 0);
    }

    void address(quint16 first, quint32 value, int bytes)
    {
        for(int i = 0; i < bytes; ++i)
            reg(first + i, (value >> (8 * (bytes - 1 - i))) & 0xff);
    }

    void count(int value)
    {
        address(134, quint32(value), 2);
    }

    void waitT35()
    {
        QElapsedTimer timer;
        timer.start();
        while(reg(54) & 1)
        {
            require(timer.elapsed() < 3000, QStringLiteral("T35 flash stayed busy."));
            QThread::msleep(10);
        }
    }

    void protectEpcs(bool protect)
    {
        reg(110, protect ? 0x1c : 0);
        reg(117, 1);
        pulse(119);
        reg(117, 0);
    }

    void watchdog(bool enable, bool anlogic)
    {
        QByteArray data = QByteArray::fromHex(enable ? "b5010001" : "b5000100");
        if(enable && anlogic)
            data = QByteArray::fromHex("b5010100");
        write(0xd1, 0, 0, data);
    }

private:
    void exchange(bool output, quint8 request, quint16 value, quint16 index, QByteArray &data)
    {
        require(!thread || !thread->isInterruptionRequested(), QStringLiteral("Camera disconnected."));
        const quint32 status = transfer(output, request, value, index, data);
        require(status == 0, QStringLiteral("Camera request %1 failed (value %2, index %3, status %4).")
                    .arg(hex(request), hex(value), hex(index), hex(status)));
    }

    const Transfer &transfer;
    const QThread *thread;
};

bool nonblank(const QByteArray &data)
{
    return std::any_of(data.cbegin(), data.cend(), [](char value) { return quint8(value) != 0xff; });
}

QByteArray readFile(const QString &path, qint64 maxSize)
{
    QFile file(path);
    require(file.open(QIODevice::ReadOnly) && file.size() > 0 && file.size() <= maxSize,
            QStringLiteral("Cannot open image file or its size is outside the supported range: %1").arg(path));
    const qint64 size = file.size();
    const QByteArray data = file.read(size + 1);
    require(data.size() == size && file.error() == QFileDevice::NoError,
            QStringLiteral("Image file changed or could not be completely read: %1").arg(path));
    return data;
}

bool isHex(const QByteArray &value)
{
    return !value.isEmpty() && std::all_of(value.cbegin(), value.cend(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
    });
}

QByteArray latticeImage(const QByteArray &file, int capacity)
{
    QByteArray image(capacity, char(0xff));
    QByteArray written(capacity, 0);
    quint32 base = 0;
    int end = 0;
    bool eof = false;
    const QString invalid = QStringLiteral("Invalid Lattice Intel HEX record.");
    for(const QByteArray &entry : file.split('\n'))
    {
        const QByteArray line = entry.trimmed();
        if(line.isEmpty())
            continue;
        const QByteArray encoded = line.mid(1);
        require(!eof && line.startsWith(':') && line.size() >= 11 && line.size() <= 521 &&
                encoded.size() % 2 == 0 && isHex(encoded), invalid);
        const QByteArray record = QByteArray::fromHex(encoded);
        const int size = quint8(record[0]);
        int checksum = 0;
        for(char byte : record)
            checksum += quint8(byte);
        require(record.size() == size + 5 && !(checksum & 0xff), invalid);
        const quint16 offset = qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(record.constData() + 1));
        const quint8 type = quint8(record[3]);
        if(type == 0)
        {
            require(int(offset) + size <= 0x10000 && quint64(base) + offset + size <= 0x1000000, invalid);
            const int first = int(base + offset);
            // A merged MCS can describe the entire Flash. Import only the user slot.
            if(size == 0 || first >= capacity)
                continue;
            const int last = qMin(first + size, capacity);
            for(int address = first; address < last; ++address)
            {
                const char value = record[4 + address - first];
                require(!written[address] || image[address] == value, invalid);
                image[address] = value;
                written[address] = 1;
            }
            end = qMax(end, last);
        }
        else if((type == 2 || type == 4) && size == 2 && offset == 0)
        {
            const quint32 value = qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(record.constData() + 4));
            base = value << (type == 2 ? 4 : 16);
        }
        else if(type == 1 && size == 0 && offset == 0)
            eof = true;
        else
            require((type == 3 || type == 5) && size == 4 && offset == 0, invalid);
    }
    require(eof && end > 0, QStringLiteral("Lattice MCS is missing EOF or user image data."));
    image.truncate(end);
    return image;
}

bool match(const QByteArray &bytes, int offset, const char *pattern)
{
    const QByteArray expected = QByteArray::fromHex(pattern);
    return bytes.mid(offset, expected.size()) == expected;
}

QByteArray anlogicImage(const QByteArray &file)
{
    const int guide = 0x800000;
    const int golden = 0x810000;
    const char *signature = "4216b0d9abc636bd";
    require(file.size() >= golden + 0x1000 &&
            match(file, 4, "ddbb6622") && match(file, 0x0b, "82") &&
            match(file, 0x14, "000000aa11220044") && match(file, 0x28, "cc55aa33") &&
            match(file, 0x38, signature) &&
            match(file, guide + 4, "ddbb6622") && match(file, guide + 0x0b, "00") &&
            match(file, golden + 4, "ddbb6622") && match(file, golden + 0x0b, "82") &&
            match(file, golden + 0x38, signature) &&
            file.mid(guide, 0x100).contains(QByteArray::fromHex("00810000")) &&
            !nonblank(file.mid(guide + 0x100, golden - guide - 0x100)),
            QStringLiteral("The merged Anlogic PH1A90 image has an invalid Primary, Guide or Golden layout."));
    int end = guide;
    while(end > 0 && quint8(file[end - 1]) == 0xff)
        --end;
    return file.left(end);
}

void reverseBits(QByteArray &bytes)
{
    for(char &value : bytes)
    {
        quint8 byte = quint8(value);
        byte = (byte >> 4) | (byte << 4);
        byte = ((byte & 0xcc) >> 2) | ((byte & 0x33) << 2);
        value = char(((byte & 0xaa) >> 1) | ((byte & 0x55) << 1));
    }
}

} // namespace

QString boardName(Board board)
{
    switch(board)
    {
    case T35: return QStringLiteral("T35");
    case Lattice: return QStringLiteral("Lattice");
    case Anlogic: return QStringLiteral("Anlogic PH1A90");
    case Titan: return QStringLiteral("TITAN");
    case Eris: return QStringLiteral("ERIS");
    default: return QStringLiteral("Unknown");
    }
}

bool probe(const Transfer &transfer, const QString &camera, Target &target, QString &error)
{
    try
    {
        Device device(transfer);
        const quint8 type = device.reg(204);
        target = Target{};
        if(type == 0x04)
        {
            require(!(device.reg(206) & 2), QStringLiteral("This T35 camera does not support remote FPGA upgrade."));
            target = Target{T35, 0, 0x100000, 0x100000, 0x1000, 64};
            try
            {
                const QByteArray date = device.read(0xc2, 0, 0, 64);
                const QDate version(2000 + quint8(date[0]), quint8(date[1]), quint8(date[2]));
                if(version.isValid() && version >= QDate(2026, 5, 6))
                    target.packet = 256;
            }
            catch(const Failure &) {} // Older firmware uses the 64-byte transfer.
        }
        else if(type == 0x08)
            target = Target{Lattice, 0, 0, 0x200000, 0x10000, 256};
        else if(type == 0x05)
            target = Target{Anlogic, 0, 0, 0x800000, 0x10000, 512};
        else
        {
            // This ASMI command reads the serial flash ID into register 206.
            device.pulse(113);
            const quint8 sid = device.reg(206);
            if(sid == 0x20)
                target = Target{Eris, sid, 0x2000000, 0x2000000, 0x10000,
                    camera.contains("QHY811", Qt::CaseInsensitive) ||
                    camera.contains("QHY661", Qt::CaseInsensitive) ? 256 : 64};
            else if(sid == 0x12 || sid == 0x13)
            {
                // QHY992 with SID 0x12 stalls on the second 256-byte E0 write.
                const bool qhy992 = camera.compare(QStringLiteral("QHY992"), Qt::CaseInsensitive) == 0 ||
                    camera.startsWith(QStringLiteral("QHY992-"), Qt::CaseInsensitive);
                target = Target{Titan, sid, 0x40000, 0x40000, 0x10000, qhy992 && sid == 0x12 ? 64 : 256};
            }
            else
                throw Failure{QStringLiteral("Unsupported FPGA board %1 or flash SID %2.").arg(hex(type), hex(sid))};
        }
        return true;
    }
    catch(const Failure &failure)
    {
        error = failure.message;
        return false;
    }
}

bool loadImage(const Target &target, const QString &path, const QString &mapPath,
               Image &image, QString &error)
{
    try
    {
        require(target.board != Unknown && target.sector > 0 && target.packet > 0,
                QStringLiteral("Select a supported camera before loading an image."));
        const QString suffix = QFileInfo(path).suffix().toLower();
        const bool validSuffix = target.board == Lattice ? suffix == "mcs" :
            suffix == "bin" || ((target.board == Titan || target.board == Eris) && suffix == "rpd");
        require(validSuffix, QStringLiteral("Image extension is unsupported for %1.").arg(boardName(target.board)));

        const QByteArray file = readFile(path, target.board == Eris ? 0x2000000 : 0x1000000);
        image = Image{};
        switch(target.board)
        {
        case T35:
            image.legacy = file.size() <= 0x110000;
            image.bytes = image.legacy ? file : file.mid(0x100000, 0xf8700);
            break;
        case Lattice:
            image.bytes = latticeImage(file, target.capacity);
            break;
        case Anlogic:
            image.bytes = anlogicImage(file);
            break;
        case Titan:
            require(file.size() == target.capacity, QStringLiteral("TITAN requires a 256 KiB user image."));
            image.bytes = file;
            if(suffix == "rpd")
                reverseBits(image.bytes);
            break;
        case Eris:
        {
            const QByteArray field = readFile(mapPath, 0x100000).mid(126, 8);
            require(field.size() == 8 && isHex(field), QStringLiteral("ERIS MAP has an invalid user end address."));
            const quint64 end = field.toULongLong(nullptr, 16) + 1;
            require(file.size() == target.capacity && end <= quint64(file.size() - 0x20),
                    QStringLiteral("ERIS image or MAP extent is outside the supported user region."));
            image.bytes = file.mid(0x20, int(end));
            reverseBits(image.bytes);
            break;
        }
        default:
            break;
        }
        const bool hasSetBits = std::any_of(image.bytes.cbegin(), image.bytes.cend(),
                                           [](char value) { return value != 0; });
        require(hasSetBits && nonblank(image.bytes) && image.bytes.size() <= target.capacity,
                QStringLiteral("The user image is empty, blank or exceeds its flash partition."));
        const int eraseLength = target.board == Anlogic ? target.capacity :
            (image.bytes.size() + target.sector - 1) / target.sector * target.sector;
        // ERIS sends whole packets. Other boards support a short final transfer.
        if(target.board == Eris)
        {
            const int padding = (target.packet - image.bytes.size() % target.packet) % target.packet;
            image.bytes.append(QByteArray(padding, char(0xff)));
        }
        require(eraseLength <= target.capacity && image.bytes.size() <= eraseLength,
                QStringLiteral("Aligned flash operation would cross the user partition."));
        image.eraseLength = eraseLength;
        return true;
    }
    catch(const Failure &failure)
    {
        error = failure.message;
        return false;
    }
}

namespace {

void eraseSector(Device &device, const Target &target, quint32 address)
{
    switch(target.board)
    {
    case T35:
        device.waitT35();
        device.address(106, address + 2, 3);
        device.pulse(116);
        device.waitT35();
        break;
    case Lattice:
        device.reg(111, 1);
        device.reg(112, 1);
        device.count(4);
        device.reg(115, 0);
        device.reg(115, 1);
        device.reg(255, 1);
        device.address(105, 0xd8000000 | address, 4);
        device.reg(255, 0);
        device.pulse(140);
        QThread::msleep(400);
        break;
    case Anlogic:
    {
        QByteArray command(4, 0);
        qToBigEndian<quint32>(0xd8000000 | address, reinterpret_cast<uchar *>(command.data()));
        device.write(0xe0, 1, 0x8000, command);
        require(!(device.reg(218) & 8), QStringLiteral("Flash erase was refused at %1.").arg(hex(address)));
        break;
    }
    case Titan:
    case Eris:
        device.reg(110, 0xff);
        device.address(105, address, 4);
        device.reg(119, 1);
        device.pulse(116);
        device.reg(119, 0);
        QThread::msleep(target.board == Titan ? 800 : 400);
        break;
    default:
        throw Failure{QStringLiteral("Unsupported flash erase protocol.")};
    }
}

void jumpUserImage(Device &device, const Target &target)
{
    switch(target.board)
    {
    case T35:
        device.reg(133, 1);
        device.reg(136, 1);
        break;
    case Lattice:
        device.reg(137, 0);
        device.pulse(136);
        break;
    case Anlogic:
        device.reg(133, 0);
        device.reg(136, 0);
        device.pulse(136);
        break;
    case Titan:
    case Eris:
        device.reg(137, 1);
        QThread::msleep(50);
        device.reg(137, 0);
        device.reg(133, 5);
        device.address(129, 1, 4);
        device.pulse(139);
        device.address(129, target.sid == 0x12 ? 0x40000 : 0x2000000, 4);
        device.reg(133, 4);
        device.pulse(139);
        device.address(129, 0, 4);
        device.reg(133, 3);
        device.pulse(139);
        device.pulse(136);
        break;
    default:
        throw Failure{QStringLiteral("Unsupported FPGA startup protocol.")};
    }
}

} // namespace

Worker::Worker(Transfer transfer, const Target &target, const Image &image, QObject *parent)
    : QThread(parent), transfer(std::move(transfer)), target(target), image(image)
{
}

void Worker::run()
{
    Device device(transfer, this);
    const bool paceTitanWrites = target.board == Titan && target.packet == 64;
    bool feedChanged = false;
    bool watchdogChanged = false;
    bool flashChanged = false;
    bool readyToBoot = false;
    QStringList cleanupErrors;
    const auto restore = [this, &cleanupErrors](const std::function<void()> &operation) {
        if(isInterruptionRequested())
            return;
        try { operation(); }
        catch(const Failure &failure) { cleanupErrors.append(failure.message); }
    };
    const auto cleanup = [&](bool restoreWatchdog) {
        if(flashChanged)
        {
            if(target.board == T35)
            {
                restore([&]() { device.waitT35(); });
                restore([&]() { device.reg(117, 1); });
                restore([&]() { device.reg(132, 0); });
            }
            else
            {
                restore([&]() { device.reg(119, 0); });
                restore([&]() { device.protectEpcs(true); });
            }
        }
        if(watchdogChanged && target.board == Lattice)
            restore([&]() { device.reg(255, 0); });
        if(watchdogChanged && restoreWatchdog)
        {
            restore([&]() { device.watchdog(true, target.board == Anlogic); });
            watchdogChanged = false;
        }
        if(feedChanged)
            restore([&]() { device.reg(89, 1); });
        flashChanged = feedChanged = false;
    };
    QElapsedTimer stageTimer;
    QString stageLabel;
    int lastLoggedPercent = 0;
    qint64 lastUpdateMs = 0;
    const auto beginStage = [&](const QString &label) {
        stageLabel = label;
        lastLoggedPercent = 0;
        lastUpdateMs = 0;
        stageTimer.start();
        emit progressChanged(0, label, -1);
    };
    const auto reportProgress = [&](int done, int total) {
        const int percent = int(qint64(done) * 100 / total);
        if(percent == 100 || percent >= lastLoggedPercent + 10)
        {
            lastLoggedPercent = percent;
            emit logMessage(tr("%1 %2%").arg(stageLabel).arg(percent));
        }

        const qint64 elapsed = stageTimer.elapsed();
        if(done == total || elapsed - lastUpdateMs >= 250)
        {
            lastUpdateMs = elapsed;
            qint64 remainingSeconds = -1;
            if(done < total && elapsed >= 1000)
            {
                const qint64 remainingMs = elapsed * (total - done) / done;
                remainingSeconds = qMax<qint64>(1, (remainingMs + 999) / 1000);
            }
            emit progressChanged(percent, stageLabel, remainingSeconds);
        }
    };

    try
    {
        require(!isInterruptionRequested(), tr("Camera disconnected."));
        require(target.board != Unknown && !image.bytes.isEmpty() &&
                target.sector > 0 && target.packet > 0 &&
                image.eraseLength >= image.bytes.size() && image.eraseLength <= target.capacity &&
                image.eraseLength % target.sector == 0 && target.start % quint32(target.sector) == 0,
                tr("Invalid FPGA upgrade range."));
        feedChanged = true;
        device.reg(89, 0);
        if(target.board == Lattice || target.board == Anlogic || target.board == Eris || paceTitanWrites)
        {
            watchdogChanged = true;
            device.watchdog(false, target.board == Anlogic);
        }
        if(target.board == T35)
        {
            flashChanged = true;
            device.reg(117, 0);
            device.reg(132, 1);
        }
        else if(target.board == Titan || target.board == Eris)
        {
            flashChanged = true;
            device.protectEpcs(false);
        }

        emit logMessage(tr("Erasing the user partition."));
        beginStage(tr("Erase"));
        for(int offset = 0; offset < image.eraseLength; offset += target.sector)
        {
            eraseSector(device, target, target.start + quint32(offset));
            reportProgress(offset + target.sector, image.eraseLength);
        }

        if(target.board == T35)
            device.count(63);

        emit logMessage(tr("Programming the user image."));
        if(paceTitanWrites)
            emit logMessage(tr("TITAN compatibility mode: 64-byte writes, 20 ms between packets."));
        beginStage(tr("Write"));
        for(int offset = 0; offset < image.bytes.size(); offset += target.packet)
        {
            const QByteArray packet = image.bytes.mid(offset, target.packet);
            quint32 address = target.start + quint32(offset);
            if(target.board == Lattice)
            {
                device.count(4 + packet.size());
                address |= 0x02000000;
            }
            if(target.board != Anlogic || nonblank(packet))
            {
                device.write(0xe0, quint16(address), quint16(address >> 16), packet);
                if(paceTitanWrites)
                    QThread::msleep(20);
                if(target.board == Anlogic)
                    require(!(device.reg(218) & 8), tr("Flash programming was refused at %1.").arg(hex(address)));
            }
            reportProgress(offset + packet.size(), image.bytes.size());
        }

        readyToBoot = true;
        cleanup(!paceTitanWrites);
        require(cleanupErrors.isEmpty(), tr("Could not restore the flash or watchdog state."));
        require(!isInterruptionRequested(), tr("Camera disconnected."));

        emit logMessage(tr("Starting the FPGA user image."));
        emit progressChanged(100, tr("Confirming firmware startup..."), -1);
        jumpUserImage(device, target);
        QThread::msleep(target.board == T35 ? 200 : 1000);
        QElapsedTimer boot;
        boot.start();
        QString version;
        const int bootTimeoutMs = paceTitanWrites ? 15000 : 5000;
        while(version.isEmpty() && boot.elapsed() < bootTimeoutMs && !isInterruptionRequested())
        {
            QThread::msleep(200);
            try
            {
                const int year = device.reg(200);
                const int month = device.reg(201);
                const int day = device.reg(202);
                const quint8 sub = device.reg(203);
                if(year >= 5 && year <= 60 && QDate(2000 + year, month, day).isValid() &&
                   (sub & 0xc0) == 0x80)
                    version = QString("%1-%2-%3-%4").arg(year).arg(month).arg(day).arg(sub);
            }
            catch(const Failure &) {} // The FPGA can be temporarily unavailable during reconfiguration.
        }
        if(version.isEmpty())
        {
            if(watchdogChanged && !isInterruptionRequested())
            {
                try
                {
                    device.watchdog(true, false);
                    watchdogChanged = false;
                }
                catch(const Failure &failure)
                {
                    emit logMessage(failure.message);
                }
            }
            emit confirmationPending(
                tr("Firmware written. Disconnect and reconnect this camera to confirm the running FPGA version."),
                watchdogChanged);
            return;
        }
        if(watchdogChanged)
        {
            device.watchdog(true, false);
            watchdogChanged = false;
        }
        emit completed(version, tr("The FPGA is running in user image mode (version %1).").arg(version));
    }
    catch(const Failure &failure)
    {
        cleanup(true);
        QString message = readyToBoot
            ? tr("User image written. Startup confirmation failed. %1").arg(failure.message)
            : failure.message;
        if(!cleanupErrors.isEmpty())
            message += tr("\nCleanup failed: %1").arg(cleanupErrors.join(QStringLiteral("; ")));
        emit completed(QString(), message);
    }
}

} // namespace FpgaUpgrade
