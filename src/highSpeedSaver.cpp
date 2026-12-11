#include "highSpeedSaver.h"

#include <QDir>
#include <QFile>

#include "opencv2/core.hpp"
#include "opencv2/imgcodecs.hpp"

#include <cstring>

namespace {

const size_t kFrameBufferBudget = 512ull * 1024 * 1024;   //用于帧缓冲的总内存预算

QString normalizedFormat(const QString &format)
{
    return format.trimmed().toUpper();
}

QString extensionOf(const QString &format)
{
    if(format == QLatin1String("PNG"))   return QStringLiteral(".png");
    if(format == QLatin1String("RAW"))   return QStringLiteral(".raw");
    if(format == QLatin1String("FIT") || format == QLatin1String("FITS"))
        return QStringLiteral(".fit");
    return QStringLiteral(".tif");                          //TIFF 及其它默认按 TIFF
}

int matTypeOf(quint32 bits, quint32 channels)
{
    if(bits == 8)  return (channels == 3) ? CV_8UC3  : CV_8UC1;
    if(bits == 16) return (channels == 3) ? CV_16UC3 : CV_16UC1;
    return -1;
}

/* ---------------- FITS 写出（连续模式高速存盘用） ---------------- */

/* 一条 80 列 FITS 卡片：关键字 8 列 + "= " + 20 列值 + " / 注释" */
QByteArray fitsCard(const QByteArray &key, const QByteArray &value20, const QByteArray &comment)
{
    QByteArray card = key.leftJustified(8, ' ', true) + "= " + value20;

    if(!comment.isEmpty())
        card += " / " + comment;

    if(card.size() < 80)
        card = card.leftJustified(80, ' ', true);
    else
        card = card.left(80);

    return card;
}

QByteArray fitsInt(quint32 v)
{
    return QByteArray::number(v).rightJustified(20, ' ');
}

QByteArray fitsLogical(bool v)
{
    return QByteArray(v ? "T" : "F").rightJustified(20, ' ');
}

/* 没传头时用的最小头：SIMPLE / BITPIX / NAXIS* / BZERO / BSCALE / EXTEND / END */
QByteArray minimalFitsHeader(quint32 width, quint32 height, quint32 bits, quint32 channels)
{
    const bool color = (channels == 3);

    QByteArray header;
    header += fitsCard("SIMPLE", fitsLogical(true), "");
    header += fitsCard("BITPIX", fitsInt(bits), "");
    header += fitsCard("NAXIS",  fitsInt(color ? 3 : 2), "");
    header += fitsCard("NAXIS1", fitsInt(width), "");
    header += fitsCard("NAXIS2", fitsInt(height), "");

    if(color)
        header += fitsCard("NAXIS3", fitsInt(3), "");

    if(bits == 16)
    {
        header += fitsCard("BZERO",  fitsInt(32768), "");
        header += fitsCard("BSCALE", fitsInt(1), "");
    }

    header += fitsCard("EXTEND", fitsLogical(true), "");
    header += QByteArray("END").leftJustified(80, ' ', true);

    const int remain = header.size() % 2880;
    if(remain != 0)
        header += QByteArray(2880 - remain, ' ');

    return header;
}

/*
 * 写 FITS：头（2880 对齐）+ 大端像素数据（16 位按 BZERO=32768 约定）+ 数据区 2880 对齐填充
 */
bool writeFitsFile(const QString &fileName, const QByteArray &header,
                   const unsigned char *data, quint32 width, quint32 height,
                   quint32 bits, quint32 channels, QString &error)
{
    if(data == nullptr || width == 0 || height == 0 ||
       (bits != 8 && bits != 16) || (channels != 1 && channels != 3))
    {
        error = QStringLiteral("Unsupported FITS pixel format");
        return false;
    }

    QFile file(fileName);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        error = file.errorString();
        return false;
    }

    if(file.write(header) != header.size())
    {
        error = QStringLiteral("Short write on FITS header");
        file.close();
        return false;
    }

    const quint64 pixels = (quint64)width * height;
    const quint64 total  = pixels * channels;
    const quint32 bps    = (bits == 16) ? 2 : 1;
    const bool    color  = (channels == 3);

    //1MB 一块搬运，避免为 16 位彩色再额外分配一整帧大小的缓冲
    QByteArray chunk;
    chunk.resize(1 << 20);
    const quint64 step = (quint64)chunk.size() / bps;

    quint64 done = 0;
    while(done < total)
    {
        const quint64 n = qMin<quint64>(step, total - done);
        char *dst = chunk.data();

        for(quint64 k = 0; k < n; k++)
        {
            const quint64 out = done + k;

            //与 FitHeader::FITwrite_Live 保持一致：彩色按通道倒序存（BGR -> RGB）
            const quint64 in = color ? (quint64)channels * (out % pixels) + (channels - 1 - (out / pixels))
                                     : out;

            if(bits == 16)
            {
                const unsigned int v = (unsigned int)data[2 * in] | ((unsigned int)data[2 * in + 1] << 8);
                const unsigned int s = (v ^ 0x8000u) & 0xFFFFu;   //cfitsio USHORT_IMG：存的是 值-32768
                dst[2 * k]     = (char)((s >> 8) & 0xFF);
                dst[2 * k + 1] = (char)(s & 0xFF);
            }
            else
            {
                dst[k] = (char)data[in];
            }
        }

        const qint64 bytes = (qint64)(n * bps);
        if(file.write(dst, bytes) != bytes)
        {
            error = QStringLiteral("Short write on FITS data");
            file.close();
            return false;
        }

        done += n;
    }

    const qint64 pad = (qint64)((2880 - (total * bps) % 2880) % 2880);
    if(pad > 0)
    {
        QByteArray zeros((int)pad, '\0');
        if(file.write(zeros) != pad)
        {
            error = QStringLiteral("Short write on FITS padding");
            file.close();
            return false;
        }
    }

    file.close();
    return true;
}

} // namespace

HighSpeedSaver *HighSpeedSaver::instance()
{
    static HighSpeedSaver saver;
    return &saver;
}

size_t HighSpeedSaver::bytesPerFrame(quint32 width, quint32 height, quint32 bits, quint32 channels)
{
    if(width == 0 || height == 0 || (bits != 8 && bits != 16) || (channels != 1 && channels != 3))
        return 0;

    return static_cast<size_t>(width) * height * channels * (bits / 8);
}

HighSpeedSaver::HighSpeedSaver(QObject *parent) : QThread(parent)
{
}

HighSpeedSaver::~HighSpeedSaver()
{
    stop();
}

bool HighSpeedSaver::start(const QString &directory, const QString &baseName, const QString &format,
                           size_t frameCapacity, quint64 maxFrames, qint64 maxDurationMs,
                           const QByteArray &fitsHeader, QString &error)
{
    if(isRunning())
    {
        error = QStringLiteral("Save writer is already running");
        return false;
    }

    if(frameCapacity == 0)
    {
        error = QStringLiteral("Invalid frame buffer size");
        return false;
    }

    if(!QDir().mkpath(directory))
    {
        error = QStringLiteral("Cannot create image directory: %1").arg(directory);
        return false;
    }

    //按内存预算决定槽数量，最少 2 个、最多 8 个
    size_t slotTotal = kFrameBufferBudget / frameCapacity;
    if(slotTotal < 2)  slotTotal = 2;
    if(slotTotal > frames.size()) slotTotal = frames.size();

    for(size_t i = 0; i < slotTotal; i++)
    {
        frames[i].data.reset(new (std::nothrow) unsigned char[frameCapacity]);
        if(!frames[i].data)
        {
            for(size_t j = 0; j < i; j++)
                frames[j].data.reset();

            error = QStringLiteral("Cannot allocate frame buffers");
            return false;
        }
    }

    QMutexLocker lock(&mutex);
    outputDirectory = QDir(directory).absolutePath();
    fileBaseName    = baseName;
    fileFormat      = normalizedFormat(format);
    fitsHeaderBytes = fitsHeader;          //FIT 会话用，写盘线程直接写这份头
    capacity        = frameCapacity;
    slotCount       = slotTotal;
    first           = 0;
    counts          = Statistics();
    accepting       = true;

    this->maxFrames     = maxFrames;
    this->maxDurationMs = maxDurationMs;
    sessionTimer.start();

    lock.unlock();
    QThread::start();

    return true;
}

bool HighSpeedSaver::isSaving() const
{
    QMutexLocker lock(&mutex);
    return accepting;
}

bool HighSpeedSaver::enqueue(const unsigned char *data, quint32 width, quint32 height,
                             quint32 bits, quint32 channels)
{
    const size_t bytes = bytesPerFrame(width, height, bits, channels);

    QMutexLocker lock(&mutex);
    if(!accepting)
        return false;

    //到达帧数或时长上限：停止接收，且不计入丢帧统计
    if(maxFrames > 0 && (counts.saved + counts.failed + counts.pending) >= maxFrames)
    {
        accepting = false;
        return false;
    }

    if(maxDurationMs > 0 && sessionTimer.elapsed() >= maxDurationMs)
    {
        accepting = false;
        return false;
    }

    if(bytes == 0 || bytes > capacity || counts.pending >= slotCount)
    {
        ++counts.dropped;
        return false;
    }

    Frame &slot = frames[(first + counts.pending) % slotCount];
    std::memcpy(slot.data.get(), data, bytes);
    slot.width    = width;
    slot.height   = height;
    slot.bits     = bits;
    slot.channels = channels;
    slot.sequence = counts.saved + counts.failed + counts.pending + 1;

    ++counts.pending;
    ready.wakeOne();
    return true;
}

void HighSpeedSaver::stop()
{
    {
        QMutexLocker lock(&mutex);
        if(!accepting && !isRunning())
            return;

        accepting = false;
        ready.wakeOne();
        slotAvailable.wakeAll();
    }

    if(isRunning())
        wait();

    QMutexLocker lock(&mutex);
    for(Frame &frame : frames)
        frame.data.reset();

    slotCount = 0;
    capacity  = 0;
}

HighSpeedSaver::Statistics HighSpeedSaver::statistics() const
{
    QMutexLocker lock(&mutex);
    return counts;
}

QString HighSpeedSaver::directory() const
{
    QMutexLocker lock(&mutex);
    return outputDirectory;
}

void HighSpeedSaver::run()
{
    for(;;)
    {
        QMutexLocker lock(&mutex);

        while(counts.pending == 0 && accepting)
            ready.wait(&mutex);

        if(counts.pending == 0)
            return;                                       //不再接收且队列已空

        Frame &frame = frames[first];
        const QString base = fileBaseName;
        const QString format = fileFormat;
        const QString directory = outputDirectory;

        lock.unlock();

        const QString fileName = QStringLiteral("%1/%2-%3%4")
                .arg(directory)
                .arg(base)
                .arg(frame.sequence, 6, 10, QLatin1Char('0'))
                .arg(extensionOf(format));

        QString error;
        const bool ok = writeFrame(fileName, format, frame, error);

        lock.relock();
        first = (first + 1) % slotCount;
        --counts.pending;

        if(ok)
        {
            ++counts.saved;
        }
        else
        {
            const bool firstFailure = (++counts.failed == 1);
            lock.unlock();
            if(firstFailure)
                emit writeFailed(QStringLiteral("Save failed: %1 (%2)").arg(fileName, error));
        }

        slotAvailable.wakeOne();
    }
}

bool HighSpeedSaver::writeImageFile(const QString &fileName, const QString &format,
                             const unsigned char *data, quint32 width, quint32 height,
                             quint32 bits, quint32 channels, QString &error,
                             const QByteArray *fitsHeader)
{
    const size_t bytes = bytesPerFrame(width, height, bits, channels);
    if(bytes == 0 || data == nullptr)
    {
        error = QStringLiteral("Invalid frame");
        return false;
    }

    //先写临时文件，成功后再改名，避免失败/中断留下半个文件
    const QString extension = extensionOf(format);
    const QString partName  = fileName.left(fileName.length() - extension.length())
            + QStringLiteral(".part") + extension;

    bool ok = false;

    if(format == QLatin1String("FIT") || format == QLatin1String("FITS"))
    {
        //头已由 GUI 线程从 FitHeader 表格生成；没有就退回最小头
        const QByteArray header = (fitsHeader != nullptr && !fitsHeader->isEmpty())
                ? *fitsHeader
                : minimalFitsHeader(width, height, bits, channels);

        ok = writeFitsFile(partName, header, data, width, height, bits, channels, error);
    }
    else if(format == QLatin1String("RAW"))
    {
        QFile file(partName);
        if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            error = file.errorString();
            return false;
        }

        const qint64 written = file.write(reinterpret_cast<const char *>(data),
                                          static_cast<qint64>(bytes));
        file.close();

        if(written != static_cast<qint64>(bytes))
        {
            error = QStringLiteral("Short write");
        }
        else
        {
            ok = true;
        }
    }
    else
    {
        const int type = matTypeOf(bits, channels);
        if(type < 0)
        {
            error = QStringLiteral("Unsupported pixel format");
            return false;
        }

        try
        {
            cv::Mat image(static_cast<int>(height), static_cast<int>(width), type);
            std::memcpy(image.data, data, bytes);

            std::vector<int> params;
            if(format == QLatin1String("PNG"))
            {
                params.push_back(cv::IMWRITE_PNG_COMPRESSION);
                params.push_back(0);
            }
            else
            {
                params.push_back(cv::IMWRITE_TIFF_COMPRESSION);
                params.push_back(1);                      //不压缩
            }

            const QByteArray path = QFile::encodeName(partName);
            ok = cv::imwrite(path.constData(), image, params);

            if(!ok)
                error = QStringLiteral("imwrite failed");
        }
        catch(const cv::Exception &e)
        {
            error = QString::fromStdString(e.what());
        }
    }

    if(!ok)
    {
        QFile::remove(partName);
        return false;
    }

    if(!QFile::rename(partName, fileName))
    {
        error = QStringLiteral("Cannot rename completed file");
        QFile::remove(partName);
        return false;
    }

    return true;
}

bool HighSpeedSaver::writeFrame(const QString &fileName, const QString &format,
                                const Frame &frame, QString &error) const
{
    return writeImageFile(fileName, format, frame.data.get(), frame.width, frame.height,
                          frame.bits, frame.channels, error, &fitsHeaderBytes);
}
