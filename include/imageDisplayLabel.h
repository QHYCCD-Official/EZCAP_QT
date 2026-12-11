#ifndef IMAGEDISPLAYLABEL_H
#define IMAGEDISPLAYLABEL_H

#include <QLabel>
#include <QPainter>
#include <QPaintEvent>

// QLabel::setScaledContents can cache a pixmap as large as the entire widget.
// At camera resolution and high zoom, paint the exposed pixels directly.
class ImageDisplayLabel : public QLabel
{
public:
    using QLabel::QLabel;

protected:
    void paintEvent(QPaintEvent *event) override
    {
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        const QPixmap image = pixmap(Qt::ReturnByValue);
#else
        const QPixmap image = pixmap() ? *pixmap() : QPixmap();
#endif
        const QRect area = contentsRect();
        if(!hasScaledContents() || image.isNull() || area.isEmpty() ||
           (area.width() <= image.width() && area.height() <= image.height()))
        {
            QLabel::paintEvent(event);
            return;
        }

        const QRect visible = event->rect().intersected(area);
        if(visible.isEmpty()) return;

        QPainter painter(this);
        painter.setClipRect(visible);
        const double scaleX = double(image.width()) / area.width();
        const double scaleY = double(image.height()) / area.height();
        const QRectF source((visible.x() - area.x()) * scaleX,
                            (visible.y() - area.y()) * scaleY,
                            visible.width() * scaleX, visible.height() * scaleY);
        painter.drawPixmap(QRectF(visible), image, source);
    }
};

#endif
