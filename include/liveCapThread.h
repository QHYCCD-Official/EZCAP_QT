#ifndef LIVECAPTHREAD_H
#define LIVECAPTHREAD_H

#include <QThread>
#include <QDateTime>
#include <atomic>
#include "frameHistogram.h"

#include "myStruct.h"

class LiveCapThread : public QThread
{
    Q_OBJECT
public:
    explicit LiveCapThread(QObject *parent = 0);

signals:
    void gotFPSData();
    void gotGPSData();
    void gotHistData(const FrameHistogram &histogram, quint32 generation);
    void gotShowData();
    void gotSaveData();
    void gotDarkData();
    void gotCalData();

public:
    void run();
    void closeThread();
    quint32 histogramGeneration() const { return histGeneration.load(); }

private:
    bool quit;
    bool quitted;
    std::atomic<quint32> histGeneration{0};
    qint64 timeEnd;
    qint64 timeShowStart;
    qint64 timeShowEnd;
};

#endif // LIVECAPTHREAD_H
