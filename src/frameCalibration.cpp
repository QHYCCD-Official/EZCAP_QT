#include "frameCalibration.h"

/*
 * 计算平场增益 = mean(flat-bias) / (flat-bias)。
 *
 * 过扫区没有光照，(flat - bias) 接近于 0；如果直接相除再乘回 mean(flat)，
 * 噪声会被放大几万倍，表现就是黑边上出现白点。
 * 这里对"平场信号过低"的像素直接跳过平场（只保留减暗场的结果），
 * 并把正常像素的增益限制在 [0.1, 10]，避免个别低信号点被过度放大。
 */
static bool flatGainOf(double flatValue, double flatMean, double &gain)
{
    if(flatMean <= 1.0)
        return false;

    if(flatValue < flatMean * 0.05)
        return false;

    gain = flatMean / flatValue;

    if(gain > 10.0)
        gain = 10.0;
    if(gain < 0.1)
        gain = 0.1;

    return true;
}

bool applyFrameCalibration(unsigned char *imgData,
                           const unsigned char *darkData,
                           const uint16_t *flatData,
                           double avgFlatBias1,
                           double avgFlatBias2,
                           double avgFlatBias3,
                           uint32_t width,
                           uint32_t height,
                           uint32_t bits,
                           uint32_t channels,
                           bool useDark,
                           bool useFlat)
{
    if(imgData == NULL || width == 0 || height == 0)
        return false;

    if(!useDark && !useFlat)
        return false;

    //平场校正公式里含暗场，没有暗场就不做
    if(darkData == NULL)
        return false;

    if(useFlat && flatData == NULL)
        useFlat = false;

    //16 位彩色不做：暗场缓冲按 3 字节/像素分配，装不下 6 字节/像素的数据
    if(bits == 16 && channels == 3)
        return false;

    const uint32_t pixels = width * height;

    if(bits == 16 && channels == 1)
    {
        for(uint32_t i = 0; i < pixels; i++)
        {
            const int cur  = int(imgData[2*i]) | (int(imgData[2*i+1]) << 8);
            const int dark = int(darkData[2*i]) | (int(darkData[2*i+1]) << 8);

            int v = cur - dark;
            if(v < 0)
                v = 0;

            if(useFlat)
            {
                double gain = 1.0;
                if(flatGainOf(double(flatData[i]), avgFlatBias1, gain))
                {
                    v = int(double(v) * gain);
                    if(v < 0)     v = 0;
                    if(v > 65535) v = 65535;
                }
            }

            imgData[2*i]     = (unsigned char)(v & 0xFF);
            imgData[2*i + 1] = (unsigned char)((v >> 8) & 0xFF);
        }

        return true;
    }

    if(bits == 8 && channels == 1)
    {
        for(uint32_t i = 0; i < pixels; i++)
        {
            int v = int(imgData[i]) - int(darkData[i]);
            if(v < 0)
                v = 0;

            if(useFlat)
            {
                double gain = 1.0;
                if(flatGainOf(double(flatData[i]), avgFlatBias1, gain))
                {
                    v = int(double(v) * gain);
                    if(v < 0)   v = 0;
                    if(v > 255) v = 255;
                }
            }

            imgData[i] = (unsigned char)v;
        }

        return true;
    }

    if(bits == 8 && channels == 3)
    {
        const double avg[3] = { avgFlatBias1, avgFlatBias2, avgFlatBias3 };

        for(uint32_t i = 0; i < pixels; i++)
        {
            for(int c = 0; c < 3; c++)
            {
                const uint32_t idx = 3 * i + c;

                int v = int(imgData[idx]) - int(darkData[idx]);
                if(v < 0)
                    v = 0;

                if(useFlat)
                {
                    double gain = 1.0;
                    if(flatGainOf(double(flatData[idx]), avg[c], gain))
                    {
                        v = int(double(v) * gain);
                        if(v < 0)   v = 0;
                        if(v > 255) v = 255;
                    }
                }

                imgData[idx] = (unsigned char)v;
            }
        }

        return true;
    }

    //其它位深/通道组合不处理
    return false;
}
