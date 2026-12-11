#ifndef CALIBRATIONACCUMULATOR_H
#define CALIBRATIONACCUMULATOR_H

#include <QMutex>
#include <QString>

#include <cstdint>

/*
 * 连续模式校正帧累加器
 * 把实时流里的每帧按“采样”累加到 32 位缓冲，够张数后求平均，得到一张母版。
 *
 * 注意：旧 FrameToolCapCal 是按“字节”累加再按字节平均，16 位数据会丢失进位
 * （例如 255 与 256 平均会得到 32512）。这里按 16 位/8 位采样累加，结果正确。
 */
class CalibrationAccumulator
{
public:
    static CalibrationAccumulator *instance();

    /* 开始一次累加会话，frameCount 为叠加张数 */
    bool start(quint32 frameCount, QString &error);

    /* 放弃本次会话并释放缓冲 */
    void abort();

    bool isActive() const;

    quint32 target() const;
    quint32 collected() const;

    /* 由 LiveCapThread 调用；帧格式变化或未激活时返回 false */
    bool addFrame(const unsigned char *data, quint32 width, quint32 height,
                  quint32 bits, quint32 channels);

    /* 取出平均结果，调用方负责 releaseResult() */
    unsigned char *takeResult(quint32 &width, quint32 &height,
                              quint32 &bits, quint32 &channels);
    void releaseResult(unsigned char *buffer);

private:
    CalibrationAccumulator() = default;

    void resetLocked();

    mutable QMutex mutex;

    bool    active       = false;
    quint32 targetFrames = 0;
    quint32 frames       = 0;

    quint32  width    = 0;
    quint32  height   = 0;
    quint32  bits     = 0;
    quint32  channels = 0;
    size_t   samples  = 0;

    uint32_t *sum = nullptr;
};

#endif // CALIBRATIONACCUMULATOR_H
