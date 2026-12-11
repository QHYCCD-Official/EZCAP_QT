#include "pixelHistogramWidget.h"

#include <QCheckBox>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

PixelHistogramWidget::PixelHistogramWidget(QWidget *parent)
    : QWidget(parent),
      title(new QLabel(this)),
      statistics(new QLabel(this)),
      readout(new QLabel(this)),
      logScale(new QCheckBox(this)),
      closeButton(new QToolButton(this))
{
    setMouseTracking(true);
    setMinimumHeight(150);
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::Window);
    QPalette panelPalette = palette();
    panelPalette.setColor(QPalette::Window, QColor("#25282c"));
    panelPalette.setColor(QPalette::Base, QColor("#17191c"));
    panelPalette.setColor(QPalette::Mid, QColor("#41454b"));
    panelPalette.setColor(QPalette::Text, QColor("#e3e8ee"));
    panelPalette.setColor(QPalette::WindowText, QColor("#e3e8ee"));
    panelPalette.setColor(QPalette::Highlight, QColor("#70c8e8"));
    setPalette(panelPalette);

    QFont headingFont = title->font();
    headingFont.setBold(true);
    title->setFont(headingFont);
    closeButton->setAutoRaise(true);
    closeButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));

    auto *header = new QHBoxLayout;
    header->addWidget(title);
    header->addStretch();
    header->addWidget(logScale);
    header->addWidget(closeButton);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->setSpacing(3);
    layout->addLayout(header);
    layout->addWidget(statistics);
    layout->addStretch();
    layout->addWidget(readout);
    readout->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);

    connect(closeButton, &QToolButton::clicked, this, &PixelHistogramWidget::closeRequested);
    connect(logScale, &QCheckBox::toggled, this, [this] { update(); });
    retranslate();
}

void PixelHistogramWidget::retranslate()
{
    title->setText(tr("Pixel Histogram"));
    setAccessibleName(title->text());
    logScale->setText(tr("Log scale"));
    closeButton->setToolTip(tr("Hide histogram"));
    closeButton->setAccessibleName(closeButton->toolTip());
    updateReadout();
    update();
}

void PixelHistogramWidget::setHistogram(const FrameHistogram &histogram)
{
    sampleCount = histogram.pixels;
    bitDepth = histogram.bitDepth;
    luminance = histogram.luminance;
    bins.clear();
    peak = 0;
    if(sampleCount)
    {
        bins = histogram.plotBins();
        peak = *std::max_element(bins.cbegin(), bins.cend());

        // Recover moments from the exact counts in the camera's native units.
        const auto &counts = histogram.counts;
        const int step = bitDepth == 8 ? 256 : 1;
        double sum = 0;
        double sumOfSquares = 0;
        for(int i = 0; i < counts.size(); i += step)
        {
            const double value = i / step;
            const double weighted = value * counts[i];
            sum += weighted;
            sumOfSquares += weighted * value;
        }
        mean = sum / sampleCount;
        deviation = std::sqrt(qMax(0.0, sumOfSquares / sampleCount - mean * mean));
    }
    updateReadout();
    update();
}

QRectF PixelHistogramWidget::plotRect() const
{
    const int left = qMax(62, fontMetrics().horizontalAdvance(QLocale().toString(peak)) + 18);
    const int top = statistics->geometry().bottom() + 12;
    const int bottom = readout->geometry().top() - fontMetrics().height() - 8;
    return QRectF(left, top, width() - left - 28, bottom - top);
}

void PixelHistogramWidget::paintEvent(QPaintEvent *)
{
    const QRectF plot = plotRect();
    if(!plot.isValid())
        return;

    QPainter painter(this);
    const QColor textColor = palette().color(QPalette::Text);
    const QColor accent = palette().color(QPalette::Highlight);
    painter.fillRect(plot, palette().base());
    const bool logarithmic = logScale->isChecked();
    const double topValue = logarithmic ? std::log10(1.0 + peak) : double(peak);
    const QLocale locale;

    for(int tick = 0; tick <= 4; ++tick)
    {
        const double fraction = tick / 4.0;
        const qreal y = plot.bottom() - fraction * plot.height();
        painter.setPen(palette().color(QPalette::Mid));
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        if(peak)
        {
            const double scaled = fraction * topValue;
            const auto count = quint64(std::round(logarithmic ? std::pow(10.0, scaled) - 1 : scaled));
            painter.setPen(textColor);
            painter.drawText(QRectF(0, y - 9, plot.left() - 6, 18),
                             Qt::AlignRight | Qt::AlignVCenter, locale.toString(count));
        }
    }
    const int tickCount = plot.width() >= 450 ? 10 : 4;
    for(int tick = 0; tick <= tickCount; ++tick)
    {
        const qreal x = plot.left() + double(tick) * plot.width() / tickCount;
        painter.setPen(palette().color(QPalette::Mid));
        painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom() + 3));
        painter.setPen(textColor);
        painter.drawText(QRectF(x - 28, plot.bottom() + 4, 56, fontMetrics().height()),
                         Qt::AlignHCenter, QString::number(100 * tick / tickCount) + '%');
    }

    if(!peak)
    {
        painter.drawText(plot, Qt::AlignCenter, tr("Waiting for an image"));
        return;
    }

    painter.save();
    painter.setClipRect(plot.adjusted(0, -1, 0, 1));
    const qreal binWidth = plot.width() / bins.size();
    QPainterPath curve(QPointF(plot.left(), plot.bottom()));
    for(int i = 0; i < bins.size(); ++i)
    {
        const double scaled = logarithmic ? std::log10(1.0 + bins[i]) : double(bins[i]);
        const qreal y = plot.bottom() - plot.height() * scaled / topValue;
        curve.lineTo(plot.left() + i * binWidth, y);
        curve.lineTo(plot.left() + (i + 1) * binWidth, y);
    }
    curve.lineTo(plot.right(), plot.bottom());
    QColor fill = accent;
    fill.setAlpha(70);
    painter.fillPath(curve, fill);
    painter.setPen(QPen(accent, 1.5));
    painter.drawPath(curve);
    if(hoveredBin >= 0)
    {
        const qreal x = plot.left() + (hoveredBin + 0.5) * binWidth;
        painter.setPen(QPen(textColor, 1, Qt::DashLine));
        painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    }
    painter.restore();
}

void PixelHistogramWidget::updateReadout()
{
    const QLocale locale;
    if(sampleCount)
    {
        const QString sampleType = luminance ? tr("Luminance") : tr("Sensor values");
        statistics->setText(tr("%1 · %2-bit · Pixels %3 · Mean %4 ADU · SD %5 ADU")
                            .arg(sampleType).arg(bitDepth).arg(locale.toString(sampleCount),
                             locale.toString(mean, 'f', 2), locale.toString(deviation, 'f', 2)));
    }
    else
        statistics->setText(tr("Pixel count by intensity"));

    const QRectF plot = plotRect();
    hoveredBin = peak && plot.isValid() && plot.contains(cursorPosition)
            ? qMin(bins.size() - 1, int((cursorPosition.x() - plot.left()) * bins.size() / plot.width()))
            : -1;
    if(hoveredBin < 0)
    {
        readout->setText(tr("Horizontal axis shows intensity as a percentage of full scale"));
        return;
    }

    const int first = bitDepth == 8 ? hoveredBin : hoveredBin * 256;
    const int last = bitDepth == 8 ? first : first + 255;
    const QString range = first == last ? locale.toString(first)
            : tr("%1–%2").arg(locale.toString(first), locale.toString(last));
    readout->setText(tr("%1 ADU · %2 pixels").arg(range, locale.toString(bins[hoveredBin])));
}

void PixelHistogramWidget::mouseMoveEvent(QMouseEvent *event)
{
    cursorPosition = event->pos();
    updateReadout();
    update();
}

void PixelHistogramWidget::leaveEvent(QEvent *)
{
    cursorPosition = QPoint(-1, -1);
    updateReadout();
    update();
}

void PixelHistogramWidget::resizeEvent(QResizeEvent *)
{
    updateReadout();
}
