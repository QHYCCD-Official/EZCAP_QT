#include "calibrationAccumulator.h"

#include <QMutexLocker>

#include <cstring>
#include <new>

CalibrationAccumulator *CalibrationAccumulator::instance()
{
    static CalibrationAccumulator accumulator;
    return &accumulator;
}

bool CalibrationAccumulator::start(quint32 frameCount, QString &error)
{
    if(frameCount == 0)
    {
        error = QStringLiteral("Invalid frame count");
        return false;
    }

    QMutexLocker lock(&mutex);

    resetLocked();

    targetFrames = frameCount;
    active       = true;

    return true;
}

void CalibrationAccumulator::abort()
{
    QMutexLocker lock(&mutex);
    resetLocked();
}

void CalibrationAccumulator::resetLocked()
{
    delete [] sum;
    sum = nullptr;

    active       = false;
    targetFrames = 0;
    frames       = 0;
    width        = 0;
    height       = 0;
    bits         = 0;
    channels     = 0;
    samples      = 0;
}

bool CalibrationAccumulator::isActive() const
{
    QMutexLocker lock(&mutex);
    return active;
}

quint32 CalibrationAccumulator::target() const
{
    QMutexLocker lock(&mutex);
    return targetFrames;
}

quint32 CalibrationAccumulator::collected() const
{
    QMutexLocker lock(&mutex);
    return frames;
}

bool CalibrationAccumulator::addFrame(const unsigned char *data, quint32 frameWidth,
                                      quint32 frameHeight, quint32 frameBits,
                                      quint32 frameChannels)
{
    if(data == nullptr || frameWidth == 0 || frameHeight == 0 ||
       (frameBits != 8 && frameBits != 16) ||
       (frameChannels != 1 && frameChannels != 3))
        return false;

    QMutexLocker lock(&mutex);
    if(!active)
        return false;

    const size_t sampleCount = static_cast<size_t>(frameWidth) * frameHeight * frameChannels;

    if(sum == nullptr)
    {
        sum = new (std::nothrow) uint32_t[sampleCount];
        if(sum == nullptr)
        {
            active = false;
            return false;
        }

        std::memset(sum, 0, sampleCount * sizeof(uint32_t));

        width    = frameWidth;
        height   = frameHeight;
        bits     = frameBits;
        channels = frameChannels;
        samples  = sampleCount;
    }
    else if(frameWidth != width || frameHeight != height ||
            frameBits != bits || frameChannels != channels)
    {
        //格式变了（例如中途切换 bin/ROI），本帧不计入
        return false;
    }

    if(bits == 16)
    {
        for(size_t i = 0; i < samples; i++)
        {
            const uint32_t value = static_cast<uint32_t>(data[2 * i]) |
                    (static_cast<uint32_t>(data[2 * i + 1]) << 8);
            sum[i] += value;
        }
    }
    else
    {
        for(size_t i = 0; i < samples; i++)
            sum[i] += data[i];
    }

    ++frames;

    if(frames >= targetFrames)
        active = false;      //收满后停止接收，结果保留待取

    return true;
}

unsigned char *CalibrationAccumulator::takeResult(quint32 &resultWidth, quint32 &resultHeight,
                                                  quint32 &resultBits, quint32 &resultChannels)
{
    QMutexLocker lock(&mutex);

    if(sum == nullptr || frames == 0 || samples == 0)
        return nullptr;

    const size_t bytes = samples * (bits / 8);
    unsigned char *result = new (std::nothrow) unsigned char[bytes];
    if(result == nullptr)
        return nullptr;

    if(bits == 16)
    {
        for(size_t i = 0; i < samples; i++)
        {
            const uint32_t value = sum[i] / frames;
            result[2 * i]     = static_cast<unsigned char>(value & 0xFF);
            result[2 * i + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
        }
    }
    else
    {
        for(size_t i = 0; i < samples; i++)
            result[i] = static_cast<unsigned char>(sum[i] / frames);
    }

    resultWidth    = width;
    resultHeight   = height;
    resultBits     = bits;
    resultChannels = channels;

    return result;
}

void CalibrationAccumulator::releaseResult(unsigned char *buffer)
{
    delete [] buffer;
}
