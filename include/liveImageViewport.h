#ifndef LIVEIMAGEVIEWPORT_H
#define LIVEIMAGEVIEWPORT_H

#include <opencv2/imgproc/imgproc.hpp>
#include <algorithm>
#include <cmath>

struct LiveImageViewport
{
    int mode = 0;
    double scale = 1.0;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    // Render directly into a viewport-sized image, preserving the offset even
    // when scrolling by less than one source pixel at high zoom.
    cv::Mat renderFixed(const cv::Mat &source) const
    {
        const int scaledW = std::max(1, int(std::lround(source.cols * scale)));
        const int scaledH = std::max(1, int(std::lround(source.rows * scale)));
        const int left = std::max(0, std::min(x, scaledW - width));
        const int top = std::max(0, std::min(y, scaledH - height));
        const int drawW = std::min(width, scaledW);
        const int drawH = std::min(height, scaledH);
        const double step = 1.0 / scale;
        const int srcX = int(left * step);
        const int srcY = int(top * step);
        const int srcRight = std::min(source.cols, int((left + drawW - 1) * step) + 2);
        const int srcBottom = std::min(source.rows, int((top + drawH - 1) * step) + 2);
        const cv::Mat region = source(cv::Rect(srcX, srcY, srcRight - srcX, srcBottom - srcY));

        cv::Mat output = cv::Mat::zeros(height, width, source.type());
        cv::Mat visible = output(cv::Rect(0, 0, drawW, drawH));
        const bool magnifying = scale >= 1.0;
        // Nearest-neighbor rounds coordinates. Shift by half a pixel to select
        // the source pixel containing the requested position.
        const double offset = magnifying ? -0.499 : 0.0;
        const cv::Matx23d transform(step, 0, left * step - srcX + offset,
                                    0, step, top * step - srcY + offset);
        cv::warpAffine(region, visible, transform, visible.size(),
                       cv::WARP_INVERSE_MAP | (magnifying ? cv::INTER_NEAREST : cv::INTER_LINEAR),
                       cv::BORDER_REPLICATE);
        return output;
    }
};

#endif
