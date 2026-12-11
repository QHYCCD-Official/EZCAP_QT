#ifndef DOWNLOADCAPTHREAD_H
#define DOWNLOADCAPTHREAD_H

#include "ezCap.h"
#include <QThread>
#include <atomic>

class DownloadCapThread : public QThread
{
    Q_OBJECT
public:
    explicit DownloadCapThread(QObject *parent = 0);
    std::atomic_bool discardFrame{false};
    bool hashRawFrame = false;
    QByteArray expectedRawHash;
    QSize expectedFrameSize;
    uint32_t expectedFrameBits = 0;
    uint32_t expectedFrameChannels = 0;

signals:
    void updateGPSInfo();

public slots:

protected:
    void run();
};

#endif // DOWNLOADCAPTHREAD_H
