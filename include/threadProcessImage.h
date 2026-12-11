#ifndef THREADPROCESSIMAGE_H
#define THREADPROCESSIMAGE_H

#include <QThread>
#include <QMutex>
#include "liveImageViewport.h"

class ThreadProcessImage : public QThread
{
    Q_OBJECT
public:
    explicit ThreadProcessImage(QObject *parent = 0);

signals:
    void gotFPSData();
    void gotGPSData();
    void gotHistData();
    void gotShowData();
    void gotSaveData();
    void gotDarkData();
    void gotCalData();

private:
    QMutex viewportMutex;
    LiveImageViewport viewport;
    bool quitFlag;
    bool quittedFlag;

public:
    void run();
    void stop();
    void setViewport(const LiveImageViewport &value);
};

#endif
