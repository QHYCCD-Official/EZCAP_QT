#ifndef HIGHSPEEDSAVER_H
#define HIGHSPEEDSAVER_H

#include <QThread>
#include <QElapsedTimer>
#include <QMutex>
#include <QWaitCondition>
#include <QString>

#include <array>
#include <memory>

/*
 * 连续模式高速存盘：生产者（LiveCapThread）把每帧投递进来，
 * 这里用「环形缓冲 + 独立写盘线程」异步落盘，避免阻塞采集/显示。
 *
 * 设计来自 Demo（QtMinGW_HighSpeedSave_Live）的 SaveThread，做了两点扩展：
 *   1. 支持 TIFF / PNG / RAW / FIT（Demo 只写 FIT）
 *   2. 缓冲槽数量按帧大小动态计算，避免大靶面相机占用过多内存
 */
class HighSpeedSaver : public QThread
{
    Q_OBJECT

public:
    struct Statistics
    {
        quint64 saved   = 0;   //成功写盘帧数
        quint64 dropped = 0;   //队列满/参数非法被丢弃的帧数
        quint64 failed  = 0;   //写盘失败帧数
        size_t  pending = 0;   //还在队列里的帧数
    };

    static HighSpeedSaver *instance();

    /*
     * 开始一次连续存盘会话：目录 + 文件名前缀 + 格式（TIFF/PNG/RAW/FIT）
     * fitsHeader 只在 format 为 FIT 时使用：由 GUI 线程从 FitHeader 表格生成好的
     * 2880 字节对齐头，写盘线程直接写它，避免在工作线程里碰 Qt 控件。
     * maxFrames / maxDurationMs 为 0 表示不限制；到限后投递端直接拒收，保证帧数精确
     */
    bool start(const QString &directory, const QString &baseName, const QString &format,
               size_t frameCapacity, quint64 maxFrames, qint64 maxDurationMs,
               const QByteArray &fitsHeader, QString &error);

    /* 停止接收新帧，并等待队列里的帧写完 */
    void stop();

    bool isSaving() const;

    /* 投递一帧：拷贝进空闲槽后返回；队列满时立即返回 false 并计入 dropped */
    bool enqueue(const unsigned char *data, quint32 width, quint32 height,
                 quint32 bits, quint32 channels);

    Statistics statistics() const;

    QString directory() const;

    /* 单个文件的大小（用于磁盘占用估算），与写入内容保持一致 */
    static size_t bytesPerFrame(quint32 width, quint32 height, quint32 bits, quint32 channels);

    /* 单帧写盘（TIFF/PNG/RAW/FIT），校正帧母版等场景复用 */
    static bool writeImageFile(const QString &fileName, const QString &format,
                               const unsigned char *data, quint32 width, quint32 height,
                               quint32 bits, quint32 channels, QString &error,
                               const QByteArray *fitsHeader = nullptr);

signals:
    void writeFailed(const QString &message);

protected:
    void run() override;

private:
    explicit HighSpeedSaver(QObject *parent = nullptr);
    ~HighSpeedSaver() override;

    struct Frame
    {
        std::unique_ptr<unsigned char[]> data;
        quint32 width    = 0;
        quint32 height   = 0;
        quint32 bits     = 0;
        quint32 channels = 0;
        quint64 sequence = 0;
    };

    bool writeFrame(const QString &fileName, const QString &format, const Frame &frame,
                    QString &error) const;

    mutable QMutex mutex;
    QWaitCondition ready;
    QWaitCondition slotAvailable;

    std::array<Frame, 8> frames;
    size_t first    = 0;
    size_t capacity = 0;      //单帧缓冲字节数
    size_t slotCount = 0;     //实际使用的槽数
    bool accepting  = false;

    quint64        maxFrames     = 0;   //最多接收的帧数，0 表示不限
    qint64         maxDurationMs = 0;   //最长接收时长(毫秒)，0 表示不限
    QElapsedTimer  sessionTimer;        //本次会话已运行时间

    Statistics counts;
    QString outputDirectory;
    QString fileBaseName;
    QString fileFormat;
    QByteArray fitsHeaderBytes;   //FIT 会话用的文件头（start() 时由 GUI 线程生成）
};

#endif // HIGHSPEEDSAVER_H
