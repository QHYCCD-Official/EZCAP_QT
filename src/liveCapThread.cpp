#include "liveCapThread.h"
#include "dllqhyccd.h"
#include "windowsTimerResolution.h"
#include "frameCalibration.h"
#include "highSpeedSaver.h"
#include "calibrationAccumulator.h"
#include <QDateTime>
#include <QElapsedTimer>
#include <cstdio>
#include <QDebug>
#include "outputdebug.h"
#include <opencv/cv.h>
#include <opencv/highgui.h>
#include <QImage>
#include <QMutex>
#include <QMutexLocker>
#include <QQueue>

extern QMutex fpsMutex;
extern QMutex gpsMutex;
extern qhyccd_handle *camhandle;

LiveCapThread::LiveCapThread(QObject *parent) :
    QThread(parent)
{
    quit = false;
    quitted = false;
}

void LiveCapThread::run()
{
    WindowsTimerResolutionGuard liveTimerResolution(1);
    uint32_t ret = QHYCCD_ERROR;

    quit = false;
    quitted = false;
    ix.frame = 0;
    ix.frameLast = 0;
    ix.timeLast = QDateTime::currentDateTime().toMSecsSinceEpoch();
    const quint32 generation = ++histGeneration;
    qint64 lastHistogramTime = 0;
    QSize histogramFrameSize;
    QRect histogramArea;

    //每秒打印一次实时采集耗时，用来区分帧率瓶颈在相机/SDK 还是在本进程循环里
    QElapsedTimer perfTimer;
    perfTimer.start();
    qint64 windowStartNs = 0;
    qint64 loopNsSum = 0;
    qint64 sdkNsSum  = 0;
    int    loopCount = 0;
    int    okCount   = 0;

    while(quit == false)
    {
        const qint64 loopStartNs = perfTimer.nsecsElapsed();

        //FPS
        ix.time = QDateTime::currentDateTime().toMSecsSinceEpoch();

        ret = libqhyccd->GetQHYCCDLiveFrame(camhandle, &ix.FrameW, &ix.FrameH, &ix.FrameB, &ix.FrameC, ix.ImgData);
        const qint64 sdkNs = perfTimer.nsecsElapsed() - loopStartNs;
        if(ret == QHYCCD_SUCCESS)
        {
            sdkNsSum += sdkNs;
            ++okCount;
            ret = QHYCCD_ERROR;
            ix.frame++;

            if(ix.time-ix.timeLast > 1000 && fpsMutex.tryLock())
            {
                ix.timeCount  = ix.time - ix.timeLast;
                ix.frameCount = ix.frame - ix.frameLast;
                ix.timeLast   = ix.time;
                ix.frameLast  = ix.frame;
                emit gotFPSData();

                fpsMutex.unlock();
            }

            //GPS
            if(ix.GPS)
            {
                ix.GPS_LocalTime = QDateTime::currentDateTime().toString("yyyy-MM-dd_hh-mm-ss-zzz");
                {
                    QMutexLocker locker(&gpsMutex);
                    memset(ix.ImgData_GPS, 0, 1024);
                    memcpy(ix.ImgData_GPS, ix.ImgData, 1024);
                }
                emit gotGPSData();
            }

            //校准帧拍摄期间不做图像校正，避免母版被二次校正
            const bool calCapturing = CalibrationAccumulator::instance()->isActive();

            //Calibrate：连续模式与单帧模式共用同一套算法
            if((ix.darkCal || ix.frameCal) && !calCapturing)
            {
                applyFrameCalibration(ix.ImgData, ix.ImgData_Dark, ix.ImgData_FB,
                                      ix.avgFlatBias1, ix.avgFlatBias2, ix.avgFlatBias3,
                                      ix.FrameW, ix.FrameH, ix.FrameB, ix.FrameC,
                                      ix.darkCal, ix.frameCal);
            }

            //连续模式校正帧：累加原始帧，够张数后由 darkFrameTool 取平均写盘
            if(calCapturing)
            {
                CalibrationAccumulator::instance()->addFrame(ix.ImgData, ix.FrameW, ix.FrameH,
                                                             ix.FrameB, ix.FrameC);
            }

            //连续模式高速存盘：把处理完的帧投递给写盘线程（队列满时由 saver 计丢帧）
            if(HighSpeedSaver::instance()->isSaving())
            {
                HighSpeedSaver::instance()->enqueue(ix.ImgData, ix.FrameW, ix.FrameH,
                                                    ix.FrameB, ix.FrameC);
            }

            if(ix.saveFlag)
            {
                memcpy(ix.ImgData_Save, ix.ImgData, ix.FrameW*ix.FrameH*ix.FrameC*(ix.FrameB/8));
                ix.FrameW_Save = ix.FrameW;
                ix.FrameH_Save = ix.FrameH;
                ix.FrameB_Save = ix.FrameB;
                ix.FrameC_Save = ix.FrameC;
                ix.saveFlag        = false;
                emit gotSaveData();
            }

            if(!ix.locked)
            {
                memcpy(ix.ImgData_Last, ix.ImgData, ix.FrameW*ix.FrameH*ix.FrameC*(ix.FrameB/8));
                ix.FrameW_Last = ix.FrameW;
                ix.FrameH_Last = ix.FrameH;
                ix.FrameB_Last = ix.FrameB;
                ix.FrameC_Last = ix.FrameC;
                ix.locked = true;

                if(!lastHistogramTime || ix.time - lastHistogramTime >= 500)
                {
                    lastHistogramTime = ix.time;
                    const QSize frameSize(ix.FrameW, ix.FrameH);
                    if(histogramFrameSize != frameSize)
                    {
                        histogramArea = libqhyccd->effectiveHistogramArea(camhandle, frameSize);
                        histogramFrameSize = frameSize;
                    }
                    const auto histogram = FrameHistogram::fromPixels(
                        ix.ImgData, ix.FrameW, ix.FrameH, ix.FrameB, ix.FrameC, false, histogramArea);
                    emit gotHistData(histogram, generation);
                }
            }
        }

        //实时采集耗时统计：每秒一行，用来区分瓶颈在相机/SDK 还是在本进程循环里
        loopNsSum += perfTimer.nsecsElapsed() - loopStartNs;
        ++loopCount;

        const qint64 windowNs = perfTimer.nsecsElapsed() - windowStartNs;
        if(windowNs >= 1000000000LL)
        {
            double liveExpUs = 0.0;
            if(libqhyccd->GetQHYCCDParam != NULL)
                liveExpUs = libqhyccd->GetQHYCCDParam(camhandle, CONTROL_EXPOSURE);

            qCritical("livePerf: fps=%.2f  loop=%.1f ms  sdk=%.1f ms  frame=%ux%u b=%u c=%u  exp=%.0f us",
                      double(okCount) * 1.0e9 / double(windowNs),
                      double(loopNsSum) / double(loopCount) / 1.0e6,
                      okCount > 0 ? double(sdkNsSum) / double(okCount) / 1.0e6 : 0.0,
                      (unsigned)ix.FrameW, (unsigned)ix.FrameH, (unsigned)ix.FrameB, (unsigned)ix.FrameC,
                      liveExpUs);

            windowStartNs = perfTimer.nsecsElapsed();
            loopNsSum = 0;
            sdkNsSum  = 0;
            loopCount = 0;
            okCount   = 0;
        }
    }

    quitted = true;
}

void LiveCapThread::closeThread()
{
    ++histGeneration;
    quit = true;
    while(quitted != true) QThread::msleep(100);
}

