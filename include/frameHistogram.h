#ifndef FRAMEHISTOGRAM_H
#define FRAMEHISTOGRAM_H

#include <QMetaType>
#include <QRect>
#include <limits>
#include <QVector>

struct FrameHistogram
{
    QVector<quint32> counts;
    quint64 pixels = 0;
    quint32 width = 0;
    quint32 height = 0;
    quint32 bitDepth = 0;
    bool luminance = false;

    // Single-frame acquisition stores 8-bit mono in the high byte of each word.
    static FrameHistogram fromPixels(const uchar *data, quint32 width, quint32 height,
                                     quint32 bits, quint32 channels, bool expandedMono8 = false,
                                     const QRect &effectiveArea = QRect())
    {
        FrameHistogram hist;
        const quint64 size = quint64(width) * height;
        if(!data || !size || size > 0xffffffffu ||
           width > std::numeric_limits<int>::max() || height > std::numeric_limits<int>::max() ||
           !((channels == 1 && (bits == 8 || bits == 16)) ||
             (channels == 3 && bits == 8 && !expandedMono8)))
            return hist;

        hist.counts.resize(65536);
        hist.pixels = size;
        hist.width = width;
        hist.height = height;
        hist.bitDepth = bits;
        hist.luminance = channels == 3;
        const QRect frame(0, 0, int(width), int(height));
        const QRect crop = effectiveArea.isValid() && effectiveArea != frame && frame.contains(effectiveArea)
                         ? effectiveArea : QRect();
        if(channels == 3)
        {
            hist.countPixels(data, 3, crop, [](const uchar *p) {
                return ((29 * p[0] + 150 * p[1] + 77 * p[2] + 128) >> 8) << 8;
            });
        }
        else if(bits == 16)
        {
            hist.countPixels(data, 2, crop, [](const uchar *p) {
                return (int(p[1]) << 8) | p[0];
            });
        }
        else
        {
            const int stride = expandedMono8 ? 2 : 1;
            hist.countPixels(data + stride - 1, stride, crop, [](const uchar *p) {
                return int(*p) << 8;
            });
        }
        return hist;
    }

    QVector<quint64> plotBins(bool preferEffectiveArea = false) const
    {
        QVector<quint64> bins(256);
        for(int i = 0; i < counts.size(); ++i)
            bins[i >> 8] += countAt(i, preferEffectiveArea && effectivePixels);
        return bins;
    }

    bool percentileRange(int &black, int &white) const
    {
        const bool useEffectiveArea = effectivePixels > 0;
        const quint64 sampleSize = useEffectiveArea ? effectivePixels : pixels;
        if(!sampleSize) return false;
        black = quantile((sampleSize * 5 + 999) / 1000, useEffectiveArea);
        white = quantile((sampleSize * 995 + 999) / 1000, useEffectiveArea);
        // A separate pile of zero-valued pixels can pin the dark percentile
        // at zero even when most of the image has a measurable background.
        const quint64 zeros = countAt(0, useEffectiveArea);
        if(black == 0 && zeros * 2 < sampleSize)
        {
            const quint64 rank = zeros + ((sampleSize - zeros) * 5 + 999) / 1000;
            const int background = quantile(rank, useEffectiveArea);
            if(background < white) black = background;
        }
        return black < white;
    }

private:
    quint64 effectivePixels = 0;
    QVector<quint32> excludedCounts;

    template<typename Decode>
    void countPixels(const uchar *data, int stride, const QRect &crop, Decode decode)
    {
        auto *full = counts.data();
        const auto accumulate = [stride, decode](const uchar *start, quint64 count, quint32 *bins) {
            for(quint64 i = 0; i < count; ++i)
                ++bins[decode(start + i * stride)];
        };
        if(crop.isEmpty())
        {
            accumulate(data, pixels, full);
            return;
        }

        // Count the science image and sensor margins separately in a single pass.
        effectivePixels = quint64(crop.width()) * crop.height();
        excludedCounts.resize(counts.size());
        auto *excluded = excludedCounts.data();
        const int right = crop.right() + 1;
        for(int y = 0; y < int(height); ++y)
        {
            const auto *row = data + quint64(y) * width * stride;
            if(y < crop.top() || y > crop.bottom())
            {
                accumulate(row, width, excluded);
                continue;
            }

            accumulate(row, crop.left(), excluded);
            accumulate(row + quint64(crop.left()) * stride, crop.width(), full);
            if(right < int(width))
                accumulate(row + quint64(right) * stride, width - right, excluded);
        }
        for(int i = 0; i < counts.size(); ++i)
            full[i] += excluded[i];
    }

    quint32 countAt(int index, bool effectiveOnly) const
    {
        return effectiveOnly ? counts[index] - excludedCounts[index] : counts[index];
    }

    int quantile(quint64 rank, bool effectiveOnly) const
    {
        quint64 cumulative = 0;
        for(int i = 0; i < counts.size(); ++i)
        {
            cumulative += countAt(i, effectiveOnly);
            if(cumulative >= rank) return i;
        }
        return 65535;
    }
};

Q_DECLARE_METATYPE(FrameHistogram)

#endif
