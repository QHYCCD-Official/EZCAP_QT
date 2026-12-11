#ifndef FRAMECALIBRATION_H
#define FRAMECALIBRATION_H

#include <cstdint>

/*
 * 对一帧图像应用暗场 / 平场校正（连续模式与单帧模式共用同一实现）：
 *   useDark : frame = frame - dark
 *   useFlat : frame = (frame - dark) / (flat - bias) * mean(flat - bias)
 *
 * 数据约定与工程内既有缓冲区一致：
 *   - 16 位数据按小端存放，第 2i 字节为低字节、第 2i+1 字节为高字节
 *   - flatData 是 (flat - bias) 的逐像素值，加载时已保证 >= 1
 *
 * 返回 false 表示当前格式不支持校正（16 位彩色）或缺少必要的校正帧，
 * 此时图像保持原样。
 */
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
                           bool useFlat);

#endif // FRAMECALIBRATION_H
