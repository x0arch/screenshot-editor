#include "document.h"
#include <QThread>
#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

// Fast 3-pass separable box/stack-like filter (Gaussian approximation in O(1) per pixel).
// Operates in-place over a rectangular QImage region (Format_ARGB32_Premultiplied).
void parallelBoxBlurPassHorizontal(uint32_t *bits, int stridePixels, const QRect &area, int radius)
{
    const int width = area.width();
    const int x0 = area.left();
    const int y0 = area.top();
    const int y1 = y0 + area.height();
    const uint32_t div = static_cast<uint32_t>(2 * radius + 1);
    // Fixed-point (16.16) multiplier to replace division
    const uint32_t mul = (1u << 24) / div;

    auto processRowBand = [&](int yStart, int yEnd) {
        std::vector<uint32_t> rowBuffer(width);
        for (int y = yStart; y < yEnd; ++y) {
            uint32_t *line = bits + y * stridePixels + x0;
            std::memcpy(rowBuffer.data(), line, width * sizeof(uint32_t));

            uint32_t sumB = 0, sumG = 0, sumR = 0, sumA = 0;
            const uint32_t first = rowBuffer[0];
            sumB += (first & 0xFF) * (radius + 1);
            sumG += ((first >> 8) & 0xFF) * (radius + 1);
            sumR += ((first >> 16) & 0xFF) * (radius + 1);
            sumA += ((first >> 24) & 0xFF) * (radius + 1);

            for (int i = 1; i <= radius; ++i) {
                const uint32_t px = rowBuffer[std::min(i, width - 1)];
                sumB += (px & 0xFF);
                sumG += (px >> 8) & 0xFF;
                sumR += (px >> 16) & 0xFF;
                sumA += (px >> 24) & 0xFF;
            }

            for (int x = 0; x < width; ++x) {
                const uint32_t b = (sumB * mul) >> 24;
                const uint32_t g = (sumG * mul) >> 24;
                const uint32_t r = (sumR * mul) >> 24;
                const uint32_t a = (sumA * mul) >> 24;
                line[x] = (a << 24) | (r << 16) | (g << 8) | b;

                const uint32_t pOut = rowBuffer[std::max(0, x - radius)];
                const uint32_t pIn  = rowBuffer[std::min(width - 1, x + radius + 1)];

                sumB += (pIn & 0xFF) - (pOut & 0xFF);
                sumG += ((pIn >> 8) & 0xFF) - ((pOut >> 8) & 0xFF);
                sumR += ((pIn >> 16) & 0xFF) - ((pOut >> 16) & 0xFF);
                sumA += ((pIn >> 24) & 0xFF) - ((pOut >> 24) & 0xFF);
            }
        }
    };

    const int threads = std::clamp(QThread::idealThreadCount(), 1, 16);
    if (area.height() < 64 || threads == 1) {
        processRowBand(y0, y1);
        return;
    }

    QVector<QPair<int, int>> bands;
    bands.reserve(threads);
    const int step = (area.height() + threads - 1) / threads;
    for (int y = y0; y < y1; y += step)
        bands.append({y, std::min(y + step, y1)});

    QtConcurrent::blockingMap(bands, [&](const QPair<int, int> &band) {
        processRowBand(band.first, band.second);
    });
}

void parallelBoxBlurPassVertical(uint32_t *bits, int stridePixels, const QRect &area, int radius)
{
    const int height = area.height();
    const int x0 = area.left();
    const int x1 = x0 + area.width();
    const int y0 = area.top();
    const uint32_t div = static_cast<uint32_t>(2 * radius + 1);
    const uint32_t mul = (1u << 24) / div;

    auto processColBand = [&](int xStart, int xEnd) {
        // Process in blocks of 8 columns to fit L1 cache lines (64 bytes) and allow AVX2 auto-vectorization
        constexpr int kTile = 8;
        std::vector<uint32_t> colBuffer(height * kTile);

        for (int xBase = xStart; xBase < xEnd; xBase += kTile) {
            const int tileW = std::min(kTile, xEnd - xBase);
            for (int y = 0; y < height; ++y) {
                const uint32_t *src = bits + (y0 + y) * stridePixels + xBase;
                std::memcpy(&colBuffer[y * kTile], src, tileW * sizeof(uint32_t));
            }

            uint32_t sumB[kTile] = {}, sumG[kTile] = {}, sumR[kTile] = {}, sumA[kTile] = {};
            for (int c = 0; c < tileW; ++c) {
                const uint32_t first = colBuffer[c];
                sumB[c] = (first & 0xFF) * (radius + 1);
                sumG[c] = ((first >> 8) & 0xFF) * (radius + 1);
                sumR[c] = ((first >> 16) & 0xFF) * (radius + 1);
                sumA[c] = ((first >> 24) & 0xFF) * (radius + 1);
            }

            for (int i = 1; i <= radius; ++i) {
                const int yi = std::min(i, height - 1);
                for (int c = 0; c < tileW; ++c) {
                    const uint32_t px = colBuffer[yi * kTile + c];
                    sumB[c] += (px & 0xFF);
                    sumG[c] += (px >> 8) & 0xFF;
                    sumR[c] += (px >> 16) & 0xFF;
                    sumA[c] += (px >> 24) & 0xFF;
                }
            }

            for (int y = 0; y < height; ++y) {
                uint32_t *dst = bits + (y0 + y) * stridePixels + xBase;
                const int yOut = std::max(0, y - radius);
                const int yIn  = std::min(height - 1, y + radius + 1);

                for (int c = 0; c < tileW; ++c) {
                    const uint32_t b = (sumB[c] * mul) >> 24;
                    const uint32_t g = (sumG[c] * mul) >> 24;
                    const uint32_t r = (sumR[c] * mul) >> 24;
                    const uint32_t a = (sumA[c] * mul) >> 24;
                    dst[c] = (a << 24) | (r << 16) | (g << 8) | b;

                    const uint32_t pOut = colBuffer[yOut * kTile + c];
                    const uint32_t pIn  = colBuffer[yIn * kTile + c];

                    sumB[c] += (pIn & 0xFF) - (pOut & 0xFF);
                    sumG[c] += ((pIn >> 8) & 0xFF) - ((pOut >> 8) & 0xFF);
                    sumR[c] += ((pIn >> 16) & 0xFF) - ((pOut >> 16) & 0xFF);
                    sumA[c] += ((pIn >> 24) & 0xFF) - ((pOut >> 24) & 0xFF);
                }
            }
        }
    };

    const int threads = std::clamp(QThread::idealThreadCount(), 1, 16);
    if (area.width() < 64 || threads == 1) {
        processColBand(x0, x1);
        return;
    }

    QVector<QPair<int, int>> bands;
    bands.reserve(threads);
    const int step = ((area.width() + threads - 1) / threads + 7) & ~7; // Multiple of 8 for tiling
    for (int x = x0; x < x1; x += std::max(8, step))
        bands.append({x, std::min(x + std::max(8, step), x1)});

    QtConcurrent::blockingMap(bands, [&](const QPair<int, int> &band) {
        processColBand(band.first, band.second);
    });
}

} // namespace

void applyEffect(QImage &image, const Annotation &annotation)
{
    const QRect area = annotation.rect.normalized().toAlignedRect().intersected(image.rect());
    if (area.width() < 2 || area.height() < 2)
        return;

    uint32_t *bits = reinterpret_cast<uint32_t *>(image.bits());
    const int stridePixels = image.bytesPerLine() / 4;

    if (annotation.type == Tool::Blur) {
        const int radius = std::clamp(qRound(8.0 + annotation.width * 1.4), 6, 48);
        // 2 passes yield a tent kernel; 3 passes approximate a Gaussian.
        for (int pass = 0; pass < 2; ++pass) {
            parallelBoxBlurPassHorizontal(bits, stridePixels, area, radius);
            parallelBoxBlurPassVertical(bits, stridePixels, area, radius);
        }
    } else if (annotation.type == Tool::Pixelate) {
        // In-place block pixelation without QImage::copy() or QImage::scaled()
        const int cell = std::clamp(qRound(7.0 + annotation.width * 1.7), 8, 44);
        for (int y = area.top(); y <= area.bottom(); y += cell) {
            const int bh = std::min(cell, area.bottom() - y + 1);
            for (int x = area.left(); x <= area.right(); x += cell) {
                const int bw = std::min(cell, area.right() - x + 1);
                // Sample the center pixel of each block
                const uint32_t sample = bits[(y + bh / 2) * stridePixels + (x + bw / 2)];
                for (int py = 0; py < bh; ++py) {
                    uint32_t *row = bits + (y + py) * stridePixels + x;
                    std::fill_n(row, bw, sample);
                }
            }
        }
    }
}
