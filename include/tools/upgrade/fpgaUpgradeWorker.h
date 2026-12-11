#ifndef FPGAUPGRADEWORKER_H
#define FPGAUPGRADEWORKER_H

#include <QByteArray>
#include <QString>
#include <QThread>
#include <functional>

namespace FpgaUpgrade {

enum Board { Unknown, T35, Lattice, Anlogic, Titan, Eris };
using Transfer = std::function<quint32(bool, quint8, quint16, quint16, QByteArray &)>;

struct Target
{
    Board board = Unknown;
    quint8 sid = 0;
    quint32 start = 0;
    int capacity = 0;
    int sector = 0;
    int packet = 0;
};

struct Image
{
    QByteArray bytes;
    int eraseLength = 0;
    bool legacy = false;
};

QString boardName(Board board);
bool probe(const Transfer &transfer, const QString &camera, Target &target, QString &error);
bool loadImage(const Target &target, const QString &path, const QString &mapPath,
               Image &image, QString &error);

class Worker : public QThread
{
    Q_OBJECT

public:
    Worker(Transfer transfer, const Target &target, const Image &image, QObject *parent);

signals:
    void logMessage(const QString &message);
    void progressChanged(int percent, const QString &stage, qint64 remainingSeconds);
    void completed(const QString &version, const QString &message);
    void confirmationPending(const QString &message, bool restoreWatchdog);

protected:
    void run() override;

private:
    Transfer transfer;
    Target target;
    Image image;
};

} // namespace FpgaUpgrade

#endif
