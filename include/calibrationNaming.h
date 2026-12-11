#ifndef CALIBRATIONNAMING_H
#define CALIBRATIONNAMING_H

#include <QString>

/*
 * 校正帧（暗场 / 平场 / Bias）统一命名：
 *
 *   <相机ID>-BIN<bx>x<by>-EXP<数值><单位>-G<gain>-O<offset>-B<bits>-C<channels>-<W>x<H>-RM<readmode>-T<temp>C.<ext>
 *
 * 例：
 *   ZW1800-X-3C_1-2c548cbf741a6c9d-BIN1x1-EXP1s-G10-O30-B16-C1-4096x4118-RM0-T-10.5C.tif
 *   ZW1800-X-3C_1-2c548cbf741a6c9d-BIN1x1-EXP50ms-G10-O30-B16-C1-4096x4118-RM0-T-10.5C.tif
 *   ZW1800-X-3C_1-2c548cbf741a6c9d-BIN1x1-EXP1us-G10-O30-B16-C1-4096x4118-RM0-T-10.5C.tif
 *
 * 说明：
 *   - 相机ID    ix.CamID，唯一标识一台相机（同型号多台不会互相覆盖），非法文件名字符替换为 '_'
 *   - BIN       水平x垂直合并，决定像素几何
 *   - EXP       曝光时间，按大小自动选单位：1s、50ms、1200s、1us（数值始终落在 1~1000）
 *   - G / O     Gain / Offset，影响信号标定与偏置电平
 *   - B / C     位深（8/16）与通道数（1/3），避免 8 位与 16 位同名覆盖
 *   - WxH       实际帧尺寸，避免同 bin 不同 ROI 混用
 *   - RM        读出模式（不同读出模式的偏置/噪声不同）
 *   - T         传感器温度（暗电流强相关，便于归档区分）
 */
QString calibrationImageFileName(const QString &directory,
                                 const QString &extension,
                                 const QString &cameraId,
                                 int binX, int binY,
                                 double exposureSeconds,
                                 int gain, int offset,
                                 int bits, int channels,
                                 int width, int height,
                                 int readMode,
                                 double temperatureC);

/* 引擎写盘后记录实际保存路径，供暗场工具核对结果（避免重新拼名字时温度等参数已变化） */
extern QString g_lastCalibrationSavedPath;

#endif // CALIBRATIONNAMING_H
