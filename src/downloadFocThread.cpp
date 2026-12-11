#include "downloadFocThread.h"
#include "include/dllqhyccd.h"
//#include "qhyccdStatus.h"
#include "myStruct.h"
#include "opencv2/opencv.hpp"
#include "outputdebug.h"

#include <QDebug>
#include <QTime>

extern qhyccd_handle *camhandle;

DownloadFocThread::DownloadFocThread(QObject *parent) :
    QThread(parent)
{
}

void DownloadFocThread::run()
{
    unsigned int ret = QHYCCD_ERROR;

    //get one frame
    ret = libqhyccd->GetQHYCCDSingleFrame(camhandle,&ix.FrameW,&ix.FrameH,&ix.FrameB,&ix.FrameC,ix.ImgData);
    //ret = GetQHYCCDSingleFrame(camhandle,&ix.FrameW,&ix.FrameH,&ix.FrameB,&ix.FrameC,ix.ImgData);
    if(ret != QHYCCD_ERROR)
    {
        DBGOPT_INFO("w = %d h = %d b = %d c = %d", ix.FrameW, ix.FrameH, ix.FrameB, ix.FrameC);
        ix.frame++;

        if(ix.FrameB == 8)
        {
            unsigned char *temparray = (unsigned char *)malloc(ix.FrameW * ix.FrameH * 2);

            int i = 0,j = 1;
            for(;i < (int)(ix.FrameW * ix.FrameH);i++)
            {
                temparray[j] = ix.ImgData[i];
                j += 2;
            }

            memcpy(ix.ImgData,temparray,ix.FrameW * ix.FrameH * 2);
            delete(temparray);
        }

        memset(ix.ImgData_Last, 0, ix.ImageW_Max * ix.ImageH_Max * 2);
        memcpy(ix.ImgData_Last, ix.ImgData, ix.FrameW * ix.FrameH * 2);
        ix.FrameW_Last = ix.FrameW;
        ix.FrameH_Last = ix.FrameH;
        ix.FrameB_Last = ix.FrameB;
        ix.FrameC_Last = ix.FrameC;

        memset(ix.ImgData_Save, 0, ix.ImageW_Max * ix.ImageH_Max * 2);
        memcpy(ix.ImgData_Save, ix.ImgData, ix.FrameW * ix.FrameH * 2);
        ix.FrameW_Save = ix.FrameW;
        ix.FrameH_Save = ix.FrameH;
        ix.FrameB_Save = ix.FrameB;
        ix.FrameC_Save = ix.FrameC;

        ix.imageReady = GetSingleFrame_Success;

    }
    else
    {
        qCritical("GetQHYCCDSingleFrame: failed");
        ix.imageReady = GetSingleFrame_Failed;
    }

}
