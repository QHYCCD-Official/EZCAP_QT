#ifndef QHYCCD_EMMC_FRAME_H
#define QHYCCD_EMMC_FRAME_H
#include <stdint.h>

#define QHYCCD_EMMC_ERROR_CANCELLED 0xFFFFFFFBU
#define QHYCCD_EMMC_ERROR_BUSY 0xFFFFFFFAU
#define QHYCCD_EMMC_ERROR_UNSUPPORTED 0xFFFFFFF9U
#define QHYCCD_EMMC_ERROR_FRAME 0xFFFFFFF8U
#define QHYCCD_EMMC_ERROR_MODE 0xFFFFFFF7U

/* A nonzero callback result stops the host operation, without aborting camera saving.
 * Callbacks run between mailbox transactions and must not close the camera handle. */
typedef uint32_t (*QHYCCD_EMMC_PROGRESS)(void *user);

/* Initialize structSize before use. Frame IDs are opaque 16-byte values.
 * Capture parameters describe the output ROI and the unbinned SDK read-mode size. */
typedef struct QHYCCD_EMMC_FRAME_INFO {
    uint64_t exposureUs;
    uint32_t structSize;
    uint32_t frameStatus;
    uint32_t persistentStatus;
    uint32_t sequence;
    uint32_t blocks;
    uint8_t frameId[16];
    uint32_t readMode;
    uint32_t binX;
    uint32_t binY;
    uint32_t roiX;
    uint32_t roiY;
    uint32_t width;
    uint32_t height;
    uint32_t rawWidth;
    uint32_t rawHeight;
    uint32_t bits;
    uint32_t channels;
    uint32_t gain;
    uint32_t offset;
} QHYCCD_EMMC_FRAME_INFO;
#endif
