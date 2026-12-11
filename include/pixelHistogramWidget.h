#ifndef PIXELHISTOGRAMWIDGET_H
#define PIXELHISTOGRAMWIDGET_H

#include "frameHistogram.h"
#include <QWidget>

class QCheckBox;
class QLabel;
class QToolButton;

class PixelHistogramWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PixelHistogramWidget(QWidget *parent = nullptr);
    void setHistogram(const FrameHistogram &histogram);
    QSize sizeHint() const override { return QSize(640, 235); }
    void retranslate();

signals:
    void closeRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    QRectF plotRect() const;
    void updateReadout();

    QLabel *title;
    QLabel *statistics;
    QLabel *readout;
    QCheckBox *logScale;
    QToolButton *closeButton;
    QVector<quint64> bins;
    quint64 sampleCount = 0;
    quint64 peak = 0;
    quint32 bitDepth = 0;
    bool luminance = false;
    double mean = 0;
    double deviation = 0;
    QPoint cursorPosition{-1, -1};
    int hoveredBin = -1;
};

#endif
