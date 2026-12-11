#ifndef FPGAACCESS_H
#define FPGAACCESS_H

#include <stdint.h>

typedef void qhyccd_handle;
class QString;

uint32_t qhyWriteFPGA(qhyccd_handle *handle, uint16_t index, uint16_t value);
uint8_t qhyReadFPGA(qhyccd_handle *handle, uint16_t index, uint32_t *result = nullptr);
uint32_t qhyWriteFPGAExtend(qhyccd_handle *handle, uint16_t index, uint32_t value);
uint32_t qhyReadFPGAExtend(qhyccd_handle *handle, uint16_t index, uint32_t *result = nullptr);

// Unsupported models return without accessing FPGA registers.
bool qhyReadEmmcState(qhyccd_handle *handle, const QString &cameraId, bool &supported, bool &enabled, uint32_t *frameStatus = nullptr);

// Defer hardware initialization while the standalone frame is being recorded.
bool qhyCanInitializeCamera(qhyccd_handle *handle, const QString &cameraId);

#endif // FPGAACCESS_H
