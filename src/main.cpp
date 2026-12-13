#include <QtConcurrent/QtConcurrentMap>
#include <array>
#include <cstdint>
#include <vector>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QCommandLineParser>
#include <QCursor>
#include <QDialog>
#include <QDir>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImageReader>
#include <QImageWriter>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QSettings>
#include <QSlider>
#include <QTemporaryDir>
#include <QTimer>
#include <QThread>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <optional>

#include <zlib.h>

namespace {

enum class Tool {
    Pointer,
    Crop,
    Brush,
    Highlight,
    Line,
    Arrow,
    Rectangle,
    Ellipse,
    Text,
    Marker,
    Blur,
    Pixelate,
};

struct Annotation {
    Tool type = Tool::Brush;
    QVector<QPointF> points;
    QPointF start;
    QPointF end;
    QRectF rect;
    QColor color = QColor("#e06c75");
    qreal width = 5.0;
    QString text;
    int number = 0;
    bool filled = false;
};

struct Document {
    QImage base;
    QVector<Annotation> annotations;
};

constexpr qreal kPi = 3.14159265358979323846;

void appendBigEndian32(QByteArray &target, quint32 value)
{
    const char bytes[] = {
        char((value >> 24) & 0xff),
        char((value >> 16) & 0xff),
        char((value >> 8) & 0xff),
        char(value & 0xff),
    };
    target.append(bytes, 4);
}

void appendPngChunk(QByteArray &target, const char type[4], const QByteArray &data)
{
    appendBigEndian32(target, quint32(data.size()));
    target.append(type, 4);
    target.append(data);
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, reinterpret_cast<const Bytef *>(type), 4);
    crc = crc32(crc, reinterpret_cast<const Bytef *>(data.constData()), uInt(data.size()));
    appendBigEndian32(target, quint32(crc));
}

QString toolName(Tool tool)
{
    switch (tool) {
    case Tool::Pointer: return QStringLiteral("Pointer");
    case Tool::Crop: return QStringLiteral("Crop");
    case Tool::Brush: return QStringLiteral("Brush");
    case Tool::Highlight: return QStringLiteral("Highlighter");
    case Tool::Line: return QStringLiteral("Line");
    case Tool::Arrow: return QStringLiteral("Arrow");
    case Tool::Rectangle: return QStringLiteral("Rectangle");
    case Tool::Ellipse: return QStringLiteral("Ellipse");
    case Tool::Text: return QStringLiteral("Text");
    case Tool::Marker: return QStringLiteral("Number");
    case Tool::Blur: return QStringLiteral("Blur");
    case Tool::Pixelate: return QStringLiteral("Pixelate");
    }
    return {};
}

QString toolShortcut(Tool tool)
{
    switch (tool) {
    case Tool::Pointer: return QStringLiteral("V");
    case Tool::Crop: return QStringLiteral("C");
    case Tool::Brush: return QStringLiteral("B");
    case Tool::Highlight: return QStringLiteral("H");
    case Tool::Line: return QStringLiteral("L");
    case Tool::Arrow: return QStringLiteral("A");
    case Tool::Rectangle: return QStringLiteral("R");
    case Tool::Ellipse: return QStringLiteral("E");
    case Tool::Text: return QStringLiteral("T");
    case Tool::Marker: return QStringLiteral("M");
    case Tool::Blur: return QStringLiteral("U");
    case Tool::Pixelate: return QStringLiteral("X");
    }
    return {};
}

int cyrillicToLatinKey(QChar ch)
{
    switch (ch.toUpper().unicode()) {
    case 0x0424: return Qt::Key_A;
    case 0x0418: return Qt::Key_B;
    case 0x0421: return Qt::Key_C;
    case 0x0412: return Qt::Key_D;
    case 0x0423: return Qt::Key_E;
    case 0x0410: return Qt::Key_F;
    case 0x041F: return Qt::Key_G;
    case 0x0420: return Qt::Key_H;
    case 0x0428: return Qt::Key_I;
    case 0x041E: return Qt::Key_J;
    case 0x041B: return Qt::Key_K;
    case 0x0414: return Qt::Key_L;
    case 0x042C: return Qt::Key_M;
    case 0x0422: return Qt::Key_N;
    case 0x0429: return Qt::Key_O;
    case 0x0417: return Qt::Key_P;
    case 0x0419: return Qt::Key_Q;
    case 0x041A: return Qt::Key_R;
    case 0x042B: return Qt::Key_S;
    case 0x0415: return Qt::Key_T;
    case 0x0413: return Qt::Key_U;
    case 0x041C: return Qt::Key_V;
    case 0x0426: return Qt::Key_W;
    case 0x0427: return Qt::Key_X;
    case 0x041D: return Qt::Key_Y;
    case 0x042F: return Qt::Key_Z;
    default: return 0;
    }
}

int xkbCyrillicKeysymToLatinKey(quint32 sym)
{
    switch (sym) {
    case 0x06c6: case 0x06e6: return Qt::Key_A;
    case 0x06c9: case 0x06e9: return Qt::Key_B;
    case 0x06d3: case 0x06f3: return Qt::Key_C;
    case 0x06d7: case 0x06f7: return Qt::Key_D;
    case 0x06d5: case 0x06f5: return Qt::Key_E;
    case 0x06c1: case 0x06e1: return Qt::Key_F;
    case 0x06d0: case 0x06f0: return Qt::Key_G;
    case 0x06d2: case 0x06f2: return Qt::Key_H;
    case 0x06db: case 0x06fb: return Qt::Key_I;
    case 0x06cf: case 0x06ef: return Qt::Key_J;
    case 0x06cc: case 0x06ec: return Qt::Key_K;
    case 0x06c4: case 0x06e4: return Qt::Key_L;
    case 0x06d8: case 0x06f8: return Qt::Key_M;
    case 0x06d4: case 0x06f4: return Qt::Key_N;
    case 0x06dd: case 0x06fd: return Qt::Key_O;
    case 0x06da: case 0x06fa: return Qt::Key_P;
    case 0x06ca: case 0x06ea: return Qt::Key_Q;
    case 0x06cb: case 0x06eb: return Qt::Key_R;
    case 0x06d9: case 0x06f9: return Qt::Key_S;
    case 0x06c5: case 0x06e5: return Qt::Key_T;
    case 0x06c7: case 0x06e7: return Qt::Key_U;
    case 0x06cd: case 0x06ed: return Qt::Key_V;
    case 0x06c3: case 0x06e3: return Qt::Key_W;
    case 0x06de: case 0x06fe: return Qt::Key_X;
    case 0x06ce: case 0x06ee: return Qt::Key_Y;
    case 0x06d1: case 0x06f1: return Qt::Key_Z;
    default: return 0;
    }
}

int evdevScanCodeToLatinKey(quint32 scanCode)
{
    switch (scanCode) {
    case 24: return Qt::Key_Q;
    case 25: return Qt::Key_W;
    case 26: return Qt::Key_E;
    case 27: return Qt::Key_R;
    case 28: return Qt::Key_T;
    case 29: return Qt::Key_Y;
    case 30: return Qt::Key_U;
    case 31: return Qt::Key_I;
    case 32: return Qt::Key_O;
    case 33: return Qt::Key_P;
    case 38: return Qt::Key_A;
    case 39: return Qt::Key_S;
    case 40: return Qt::Key_D;
    case 41: return Qt::Key_F;
    case 42: return Qt::Key_G;
    case 43: return Qt::Key_H;
    case 44: return Qt::Key_J;
    case 45: return Qt::Key_K;
    case 46: return Qt::Key_L;
    case 52: return Qt::Key_Z;
    case 53: return Qt::Key_X;
    case 54: return Qt::Key_C;
    case 55: return Qt::Key_V;
    case 56: return Qt::Key_B;
    case 57: return Qt::Key_N;
    case 58: return Qt::Key_M;
    default: return 0;
    }
}

int normalizeShortcutKey(const QKeyEvent *event)
{
    const int rawKey = event->key();
    if (rawKey >= Qt::Key_A && rawKey <= Qt::Key_Z)
        return rawKey;
    if (rawKey >= 0x0400 && rawKey <= 0x04ff) {
        if (const int mapped = cyrillicToLatinKey(QChar(char32_t(rawKey))))
            return mapped;
    }
    const QString text = event->text();
    if (text.size() == 1) {
        const QChar ch = text.at(0);
        if (ch >= QLatin1Char('a') && ch <= QLatin1Char('z'))
            return Qt::Key_A + (ch.unicode() - 'a');
        if (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z'))
            return Qt::Key_A + (ch.unicode() - 'A');
        if (const int mapped = cyrillicToLatinKey(ch))
            return mapped;
    }
    if (const int mapped = xkbCyrillicKeysymToLatinKey(event->nativeVirtualKey()))
        return mapped;
    if ((rawKey == 0 || rawKey == Qt::Key_unknown) && event->nativeScanCode() != 0) {
        if (const int mapped = evdevScanCodeToLatinKey(event->nativeScanCode()))
            return mapped;
    }
    return rawKey;
}

QString resolveOutputPath(const QString &inputPath, const QString &explicitOutput)
{
    if (!explicitOutput.isEmpty())
        return explicitOutput;
    if (inputPath != QStringLiteral("-"))
        return inputPath;
    return {};
}

QFont makeUiFont()
{
    QFont font;
    font.setFamilies({QStringLiteral("Inter"), QStringLiteral("Cantarell"),
                      QStringLiteral("Noto Sans"), QStringLiteral("Sans Serif")});
    return font;
}

QFont annotationFont(const Annotation &annotation)
{
    QFont font = makeUiFont();
    font.setPixelSize(std::max(16, qRound(13.0 + annotation.width * 3.1)));
    font.setWeight(QFont::DemiBold);
    return font;
}

QRectF textBounds(const QPointF &position, const QString &text, qreal width)
{
    Annotation temporary;
    temporary.width = width;
    const QFontMetricsF metrics(annotationFont(temporary));
    const QStringList lines = text.split(QLatin1Char('\n'));
    qreal longest = 1.0;
    for (const QString &line : lines)
        longest = std::max(longest, metrics.horizontalAdvance(line.isEmpty() ? QStringLiteral(" ") : line));
    const qreal height = std::max<qreal>(metrics.height(), metrics.lineSpacing() * lines.size());
    return QRectF(position, QSizeF(longest + 8.0, height + 6.0));
}

QPainterPath smoothPath(const QVector<QPointF> &points)
{
    QPainterPath path;
    if (points.isEmpty())
        return path;
    path.moveTo(points.first());
    if (points.size() == 1)
        return path;
    for (qsizetype i = 1; i + 1 < points.size(); ++i) {
        const QPointF middle = (points[i] + points[i + 1]) / 2.0;
        path.quadTo(points[i], middle);
    }
    path.lineTo(points.last());
    return path;
}

QRectF annotationBounds(const Annotation &annotation)
{
    const qreal padding = std::max<qreal>(6.0, annotation.width * 1.8);
    switch (annotation.type) {
    case Tool::Brush:
    case Tool::Highlight: {
        if (annotation.points.isEmpty())
            return {};
        qreal left = annotation.points.first().x();
        qreal right = left;
        qreal top = annotation.points.first().y();
        qreal bottom = top;
        for (const QPointF &point : annotation.points) {
            left = std::min(left, point.x());
            right = std::max(right, point.x());
            top = std::min(top, point.y());
            bottom = std::max(bottom, point.y());
        }
        const qreal extra = annotation.type == Tool::Highlight
            ? std::max<qreal>(10.0, annotation.width * 3.0)
            : padding;
        return QRectF(QPointF(left, top), QPointF(right, bottom)).normalized().adjusted(-extra, -extra, extra, extra);
    }
    case Tool::Line:
    case Tool::Arrow:
        return QRectF(annotation.start, annotation.end).normalized().adjusted(-padding, -padding, padding, padding);
    case Tool::Text:
        return annotation.rect.isValid() ? annotation.rect : textBounds(annotation.start, annotation.text, annotation.width);
    case Tool::Marker:
    case Tool::Rectangle:
    case Tool::Ellipse:
    case Tool::Blur:
    case Tool::Pixelate:
        return annotation.rect.normalized().adjusted(-padding, -padding, padding, padding);
    case Tool::Pointer:
    case Tool::Crop:
        break;
    }
    return {};
}

QColor filledShapeBorderColor(const QColor &base)
{
    QColor color = base;
    color.setAlphaF(0.55);
    return color;
}

QColor filledShapeBackgroundColor(const QColor &base)
{
    QColor color(base.red() / 2, base.green() / 2, base.blue() / 2);
    color.setAlphaF(0.30);
    return color;
}

void drawVectorAnnotation(QPainter &painter, const Annotation &annotation)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QColor color = annotation.color;
    qreal strokeWidth = std::max<qreal>(1.0, annotation.width);
    if (annotation.type == Tool::Highlight) {
        color.setAlpha(92);
        strokeWidth = std::max<qreal>(12.0, annotation.width * 4.2);
    } else if (annotation.filled
               && (annotation.type == Tool::Rectangle || annotation.type == Tool::Ellipse)) {
        color = filledShapeBorderColor(annotation.color);
    }

    QPen pen(color, strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    switch (annotation.type) {
    case Tool::Brush:
    case Tool::Highlight:
        if (annotation.points.size() == 1) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawEllipse(annotation.points.first(), strokeWidth / 2.0, strokeWidth / 2.0);
        } else {
            painter.drawPath(smoothPath(annotation.points));
        }
        break;
    case Tool::Line:
        painter.drawLine(annotation.start, annotation.end);
        break;
    case Tool::Arrow: {
        painter.drawLine(annotation.start, annotation.end);
        const QLineF line(annotation.start, annotation.end);
        if (line.length() > 1.0) {
            const qreal angle = std::atan2(-line.dy(), line.dx());
            const qreal head = std::clamp(line.length() * 0.24, 13.0, 32.0) + annotation.width;
            const QPointF wingA = annotation.end - QPointF(std::cos(angle + kPi / 5.5) * head,
                                                            -std::sin(angle + kPi / 5.5) * head);
            const QPointF wingB = annotation.end - QPointF(std::cos(angle - kPi / 5.5) * head,
                                                            -std::sin(angle - kPi / 5.5) * head);
            QPainterPath headPath;
            headPath.moveTo(annotation.end);
            headPath.lineTo(wingA);
            headPath.moveTo(annotation.end);
            headPath.lineTo(wingB);
            painter.drawPath(headPath);
        }
        break;
    }
    case Tool::Rectangle: {
        const QRectF rect = annotation.rect.normalized();
        if (annotation.filled)
            painter.setBrush(filledShapeBackgroundColor(annotation.color));
        const qreal radius = std::min<qreal>(12.0, std::min(rect.width(), rect.height()) / 4.0);
        painter.drawRoundedRect(rect, radius, radius);
        break;
    }
    case Tool::Ellipse:
        if (annotation.filled)
            painter.setBrush(filledShapeBackgroundColor(annotation.color));
        painter.drawEllipse(annotation.rect.normalized());
        break;
    case Tool::Text:
        painter.setFont(annotationFont(annotation));
        painter.setPen(annotation.color);
        painter.drawText(annotation.rect, Qt::AlignLeft | Qt::AlignTop, annotation.text);
        break;
    case Tool::Marker: {
        const QRectF rect = annotation.rect.normalized();
        painter.setPen(Qt::NoPen);
        painter.setBrush(annotation.color);
        painter.drawEllipse(rect);
        QColor textColor = (annotation.color.lightnessF() > 0.62) ? QColor("#20211f") : Qt::white;
        QFont font = makeUiFont();
        font.setPixelSize(std::max(12, qRound(rect.height() * 0.55)));
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(textColor);
        painter.drawText(rect, Qt::AlignCenter, QString::number(annotation.number));
        break;
    }
    case Tool::Pointer:
    case Tool::Crop:
    case Tool::Blur:
    case Tool::Pixelate:
        break;
    }
    painter.restore();
}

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

} // namespace



QImage renderDocument(const Document &document, int skipIndex = -1)
{
    QImage result = document.base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter painter;
    for (qsizetype i = 0; i < document.annotations.size(); ++i) {
        if (i == skipIndex)
            continue;
        const Annotation &annotation = document.annotations[i];
        if (annotation.type == Tool::Blur || annotation.type == Tool::Pixelate) {
            if (painter.isActive())
                painter.end();
            applyEffect(result, annotation);
        } else {
            if (!painter.isActive())
                painter.begin(&result);
            drawVectorAnnotation(painter, annotation);
        }
    }
    if (painter.isActive())
        painter.end();
    return result;
}

void translateAnnotation(Annotation &annotation, const QPointF &delta)
{
    annotation.start += delta;
    annotation.end += delta;
    annotation.rect.translate(delta);
    for (QPointF &point : annotation.points)
        point += delta;
}

qreal pointSegmentDistance(const QPointF &point, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const qreal lengthSquared = QPointF::dotProduct(ab, ab);
    if (lengthSquared <= 0.0001)
        return QLineF(point, a).length();
    const qreal t = std::clamp(QPointF::dotProduct(point - a, ab) / lengthSquared, 0.0, 1.0);
    return QLineF(point, a + ab * t).length();
}

bool hitAnnotation(const Annotation &annotation, const QPointF &point, qreal tolerance)
{
    if (!annotationBounds(annotation).adjusted(-tolerance, -tolerance, tolerance, tolerance).contains(point))
        return false;
    if (annotation.type == Tool::Line || annotation.type == Tool::Arrow)
        return pointSegmentDistance(point, annotation.start, annotation.end) <= tolerance + annotation.width;
    if (annotation.type == Tool::Brush || annotation.type == Tool::Highlight) {
        for (qsizetype i = 1; i < annotation.points.size(); ++i) {
            if (pointSegmentDistance(point, annotation.points[i - 1], annotation.points[i]) <= tolerance + annotation.width * 2.0)
                return true;
        }
    }
    return true;
}

QIcon toolIcon(Tool tool)
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor("#d7d7d7"), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    const QRectF box(10, 10, 28, 28);

    switch (tool) {
    case Tool::Pointer: {
        QPainterPath path;
        path.moveTo(10, 7);
        path.lineTo(38, 28);
        path.lineTo(27, 30);
        path.lineTo(22, 41);
        path.lineTo(17, 38);
        path.lineTo(21, 29);
        path.lineTo(10, 25);
        path.closeSubpath();
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#d7d7d7"));
        painter.drawPath(path);
        break;
    }
    case Tool::Crop:
        painter.drawLine(13, 8, 13, 34);
        painter.drawLine(13, 34, 39, 34);
        painter.drawLine(8, 14, 34, 14);
        painter.drawLine(34, 14, 34, 40);
        break;
    case Tool::Brush: {
        QPainterPath pencil;
        pencil.moveTo(10, 38);
        pencil.lineTo(14, 29);
        pencil.lineTo(31, 12);
        pencil.lineTo(37, 18);
        pencil.lineTo(20, 35);
        pencil.closeSubpath();
        painter.setBrush(QColor(215, 215, 215, 70));
        painter.drawPath(pencil);
        painter.drawLine(31, 12, 37, 18);
        break;
    }
    case Tool::Highlight:
        pen.setWidthF(7.5);
        pen.setColor(QColor(215, 215, 215, 150));
        pen.setCapStyle(Qt::FlatCap);
        painter.setPen(pen);
        painter.drawLine(12, 36, 36, 12);
        pen.setWidthF(2.2);
        pen.setColor(QColor("#d7d7d7"));
        painter.setPen(pen);
        painter.drawLine(9, 39, 16, 32);
        break;
    case Tool::Line:
        painter.drawLine(11, 37, 37, 11);
        break;
    case Tool::Arrow:
        painter.drawLine(11, 37, 37, 11);
        painter.drawLine(37, 11, 27, 13);
        painter.drawLine(37, 11, 35, 21);
        break;
    case Tool::Rectangle:
        painter.drawRoundedRect(box, 3, 3);
        break;
    case Tool::Ellipse:
        painter.drawEllipse(box);
        break;
    case Tool::Text: {
        QFont font = makeUiFont();
        font.setPixelSize(31);
        font.setBold(true);
        painter.setFont(font);
        painter.drawText(QRectF(5, 4, 38, 39), Qt::AlignCenter, QStringLiteral("T"));
        break;
    }
    case Tool::Marker:
        painter.setBrush(QColor("#d7d7d7"));
        painter.drawEllipse(box);
        painter.setPen(QColor("#202020"));
        painter.drawText(box, Qt::AlignCenter, QStringLiteral("1"));
        break;
    case Tool::Blur:
        for (int radius : {5, 10, 15})
            painter.drawEllipse(QPointF(24, 24), radius, radius);
        break;
    case Tool::Pixelate:
        pen.setWidthF(2.4);
        painter.setPen(pen);
        for (int y = 11; y <= 29; y += 9)
            for (int x = 11; x <= 29; x += 9)
                painter.drawRect(QRectF(x, y, 7, 7));
        break;
    }
    return QIcon(pixmap);
}

QIcon fillIcon()
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRectF shape(10, 10, 28, 28);
    painter.setPen(QPen(QColor("#d7d7d7"), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(shape, 4, 4);
    painter.setClipRect(QRectF(9, 24, 30, 15));
    painter.fillRect(shape, QColor(215, 215, 215, 150));
    return QIcon(pixmap);
}

QIcon eyedropperIcon()
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor("#d7d7d7"), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    // Bulb and collar (top-right)
    QPainterPath bulb;
    bulb.moveTo(27, 17);
    bulb.lineTo(33, 11);
    bulb.quadTo(37, 9, 39, 11);
    bulb.quadTo(41, 13, 39, 17);
    bulb.lineTo(33, 23);
    painter.setBrush(QColor(215, 215, 215, 70));
    painter.drawPath(bulb);
    painter.drawLine(QPointF(24, 14), QPointF(34, 24));

    // Pipette body and tip (bottom-left)
    QPainterPath tube;
    tube.moveTo(26, 18);
    tube.lineTo(13, 31);
    tube.lineTo(10, 38);
    tube.lineTo(17, 35);
    tube.lineTo(30, 22);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(tube);
    return QIcon(pixmap);
}

class ColorSwatchButton final : public QToolButton {
public:
    explicit ColorSwatchButton(QWidget *parent = nullptr)
        : QToolButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setFixedSize(34, 34);
        setToolTip(QStringLiteral("Color"));
    }

    void setColor(const QColor &color)
    {
        color_ = color;
        update();
    }

    QColor color() const { return color_; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        if (underMouse() || isDown())
            painter.setBrush(QColor(255, 255, 255, isDown() ? 28 : 18));
        else
            painter.setBrush(Qt::NoBrush);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 9, 9);

        const QPointF center = rect().center();
        painter.setBrush(QColor(0, 0, 0, 52));
        painter.drawEllipse(center + QPointF(0, 1.3), 10.2, 10.2);
        painter.setBrush(color_);
        QColor edge = color_.lightnessF() > 0.72 ? QColor(0, 0, 0, 55)
                                                  : QColor(255, 255, 255, 30);
        painter.setPen(QPen(edge, 1.0));
        painter.drawEllipse(center, 9.7, 9.7);
    }

private:
    QColor color_ = QColor("#e06c75");
};

class ColorPlane final : public QWidget {
public:
    explicit ColorPlane(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(224, 138);
        setCursor(Qt::CrossCursor);
    }

    std::function<void(const QColor &, bool)> colorChanged;

    void setColor(const QColor &color)
    {
        int hue = 0;
        color.getHsv(&hue, &saturation_, &value_);
        if (hue >= 0)
            hue_ = hue;
        update();
    }

    void setHue(int hue)
    {
        hue_ = (hue % 360 + 360) % 360;
        update();
    }

    QColor color() const { return QColor::fromHsv(hue_, saturation_, value_); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath clip;
        clip.addRoundedRect(rect(), 9, 9);
        painter.setClipPath(clip);
        painter.fillRect(rect(), QColor::fromHsv(hue_, 255, 255));

        QLinearGradient saturation(0, 0, width(), 0);
        saturation.setColorAt(0.0, Qt::white);
        saturation.setColorAt(1.0, QColor(255, 255, 255, 0));
        painter.fillRect(rect(), saturation);

        QLinearGradient value(0, 0, 0, height());
        value.setColorAt(0.0, QColor(0, 0, 0, 0));
        value.setColorAt(1.0, Qt::black);
        painter.fillRect(rect(), value);
        painter.setClipping(false);

        const QPointF marker(saturation_ / 255.0 * (width() - 1),
                             (1.0 - value_ / 255.0) * (height() - 1));
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0, 135), 3.5));
        painter.drawEllipse(marker, 6.0, 6.0);
        painter.setPen(QPen(QColor(245, 245, 247, 225), 1.7));
        painter.drawEllipse(marker, 5.0, 5.0);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return;
        dragging_ = true;
        updateFromPosition(event->position(), false);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (dragging_)
            updateFromPosition(event->position(), false);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton || !dragging_)
            return;
        dragging_ = false;
        updateFromPosition(event->position(), true);
    }

private:
    void updateFromPosition(const QPointF &position, bool final)
    {
        saturation_ = qRound(std::clamp(position.x() / std::max(1, width() - 1), 0.0, 1.0) * 255.0);
        value_ = qRound((1.0 - std::clamp(position.y() / std::max(1, height() - 1), 0.0, 1.0)) * 255.0);
        update();
        if (colorChanged)
            colorChanged(color(), final);
    }

    int hue_ = 355;
    int saturation_ = 132;
    int value_ = 224;
    bool dragging_ = false;
};

class HueBar final : public QWidget {
public:
    explicit HueBar(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(224, 14);
        setCursor(Qt::PointingHandCursor);
    }

    std::function<void(int, bool)> hueChanged;

    void setHue(int hue)
    {
        hue_ = (hue % 360 + 360) % 360;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath clip;
        clip.addRoundedRect(rect(), 7, 7);
        painter.setClipPath(clip);
        QLinearGradient gradient(0, 0, width(), 0);
        gradient.setColorAt(0.0, QColor::fromHsv(0, 255, 255));
        gradient.setColorAt(1.0 / 6.0, QColor::fromHsv(60, 255, 255));
        gradient.setColorAt(2.0 / 6.0, QColor::fromHsv(120, 255, 255));
        gradient.setColorAt(3.0 / 6.0, QColor::fromHsv(180, 255, 255));
        gradient.setColorAt(4.0 / 6.0, QColor::fromHsv(240, 255, 255));
        gradient.setColorAt(5.0 / 6.0, QColor::fromHsv(300, 255, 255));
        gradient.setColorAt(1.0, QColor::fromHsv(359, 255, 255));
        painter.fillRect(rect(), gradient);
        painter.setClipping(false);
        const qreal x = hue_ / 359.0 * (width() - 1);
        painter.setPen(QPen(QColor(0, 0, 0, 130), 4.0));
        painter.drawLine(QPointF(x, 1), QPointF(x, height() - 1));
        painter.setPen(QPen(QColor(245, 245, 247, 230), 1.8));
        painter.drawLine(QPointF(x, 2), QPointF(x, height() - 2));
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return;
        dragging_ = true;
        updateFromPosition(event->position(), false);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (dragging_)
            updateFromPosition(event->position(), false);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton || !dragging_)
            return;
        dragging_ = false;
        updateFromPosition(event->position(), true);
    }

private:
    void updateFromPosition(const QPointF &position, bool final)
    {
        hue_ = qRound(std::clamp(position.x() / std::max(1, width() - 1), 0.0, 1.0) * 359.0);
        update();
        if (hueChanged)
            hueChanged(hue_, final);
    }

    int hue_ = 355;
    bool dragging_ = false;
};

class ColorPopup final : public QDialog {
public:
    explicit ColorPopup(QWidget *parent = nullptr)
        : QDialog(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        auto *panel = new QWidget;
        panel->setObjectName(QStringLiteral("colorPopupPanel"));
        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(12, 12, 12, 11);
        layout->setSpacing(10);

        auto *presets = new QHBoxLayout;
        presets->setSpacing(5);
        const QVector<QColor> colors = {
            QColor("#e06c75"), QColor("#d19a66"), QColor("#e5c07b"), QColor("#98c379"),
            QColor("#56b6c2"), QColor("#61afef"), QColor("#c678dd"), QColor("#d7d7d6"),
        };
        for (const QColor &color : colors) {
            auto *swatch = new ColorSwatchButton;
            swatch->setFixedSize(23, 23);
            swatch->setColor(color);
            swatch->setToolTip(color.name().toUpper());
            presets->addWidget(swatch);
            connect(swatch, &QToolButton::clicked, this, [this, color] { applyColor(color, true); });
        }
        layout->addLayout(presets);

        plane_ = new ColorPlane;
        hue_ = new HueBar;
        layout->addWidget(plane_);
        layout->addWidget(hue_);

        auto *footer = new QHBoxLayout;
        footer->setContentsMargins(2, 0, 2, 0);
        preview_ = new ColorSwatchButton;
        preview_->setFixedSize(22, 22);
        preview_->setEnabled(false);
        hex_ = new QLabel;
        hex_->setObjectName(QStringLiteral("colorHex"));
        eyedropperButton_ = new QToolButton;
        eyedropperButton_->setObjectName(QStringLiteral("eyedropperButton"));
        eyedropperButton_->setIcon(eyedropperIcon());
        eyedropperButton_->setIconSize(QSize(18, 18));
        eyedropperButton_->setFixedSize(26, 26);
        eyedropperButton_->setCursor(Qt::PointingHandCursor);
        eyedropperButton_->setToolTip(QStringLiteral("Eyedropper (I)"));
        footer->addWidget(preview_);
        footer->addWidget(hex_);
        footer->addStretch(1);
        footer->addWidget(eyedropperButton_);
        layout->addLayout(footer);
        outer->addWidget(panel);

        setStyleSheet(QStringLiteral(R"CSS(
            QWidget#colorPopupPanel {
                background: rgba(32, 32, 32, 235);
                border: 1px solid rgba(255, 255, 255, 41);
                border-radius: 18px;
            }
            QLabel#colorHex {
                color: #a4a4a4;
                font-family: "Inter", "Cantarell", "Noto Sans", sans-serif;
                font-size: 9pt;
                font-weight: 600;
            }
            QToolButton#eyedropperButton {
                background: transparent;
                border: 0;
                border-radius: 7px;
                padding: 2px;
            }
            QToolButton#eyedropperButton:hover {
                background: rgba(255, 255, 255, 31);
            }
        )CSS"));

        connect(eyedropperButton_, &QToolButton::clicked, this, [this] {
            hide();
            if (eyedropperRequested)
                eyedropperRequested();
        });

        plane_->colorChanged = [this](const QColor &color, bool final) {
            updatePresentation(color);
            if (final && colorSelected)
                colorSelected(color);
        };
        hue_->hueChanged = [this](int hue, bool final) {
            plane_->setHue(hue);
            const QColor color = plane_->color();
            updatePresentation(color);
            if (final && colorSelected)
                colorSelected(color);
        };
    }

    std::function<void(const QColor &)> colorSelected;
    std::function<void()> eyedropperRequested;

    void showFor(QWidget *anchor, const QColor &color)
    {
        applyColor(color, false);
        adjustSize();
        QPoint position = anchor->mapToGlobal(QPoint(0, anchor->height() + 8));
        QScreen *screen = QGuiApplication::screenAt(position);
        if (screen) {
            const QRect area = screen->availableGeometry();
            position.setX(std::clamp(position.x(), area.left() + 8, area.right() - width() - 8));
            position.setY(std::clamp(position.y(), area.top() + 8, area.bottom() - height() - 8));
        }
        move(position);
        show();
        raise();
    }

private:
    void applyColor(const QColor &color, bool notify)
    {
        int hue = 0;
        int saturation = 0;
        int value = 0;
        color.getHsv(&hue, &saturation, &value);
        if (hue < 0)
            hue = 0;
        plane_->setColor(color);
        hue_->setHue(hue);
        updatePresentation(color);
        if (notify && colorSelected)
            colorSelected(color);
    }

    void updatePresentation(const QColor &color)
    {
        preview_->setColor(color);
        hex_->setText(color.name().toUpper());
    }

    ColorPlane *plane_ = nullptr;
    HueBar *hue_ = nullptr;
    ColorSwatchButton *preview_ = nullptr;
    QLabel *hex_ = nullptr;
    QToolButton *eyedropperButton_ = nullptr;
};

class Canvas final : public QWidget {
public:
    explicit Canvas(QImage image, QWidget *parent = nullptr)
        : QWidget(parent)
    {
        document_.base = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        // Keep backing-store compositing intact inside the translucent frameless window;
        // WA_OpaquePaintEvent with a rounded clip causes black partial-damage artifacts on Wayland.

        textEditor_ = new QPlainTextEdit(this);
        textEditor_->setPlaceholderText(QStringLiteral("Type text…  Ctrl+Enter to apply"));
        textEditor_->setTabChangesFocus(false);
        textEditor_->setFrameStyle(QFrame::NoFrame);
        textEditor_->setStyleSheet(QStringLiteral(
            "QPlainTextEdit { background: rgba(32,32,32,238); color: #ededed; "
            "border: 1px solid rgba(255,255,255,0.28); border-radius: 10px; padding: 8px; "
            "selection-background-color: rgba(224,224,224,0.32); }"));
        textEditor_->installEventFilter(this);
        textEditor_->hide();
        rebuildCache();
    }

    std::function<void(const QString &)> statusChanged;
    std::function<void()> historyChanged;
    std::function<void()> copyRequested;
    std::function<void(Tool)> toolChanged;
    std::function<void(const QColor &)> colorPicked;

    Tool tool() const { return tool_; }
    QColor color() const { return color_; }
    qreal strokeWidth() const { return strokeWidth_; }
    bool fillShapes() const { return fillShapes_; }
    bool eyedropperActive() const { return eyedropperActive_; }
    bool canUndo() const { return !undo_.isEmpty(); }
    bool canRedo() const { return !redo_.isEmpty(); }
    bool textEditorActive() const { return textEditor_->isVisible(); }
    qsizetype annotationCountForTest() const { return document_.annotations.size(); }
    bool hasSelectionForTest() const { return selected_ >= 0; }
    std::optional<Annotation> lastAnnotationForTest() const
    {
        if (document_.annotations.isEmpty())
            return std::nullopt;
        return document_.annotations.constLast();
    }

    void setTool(Tool tool)
    {
        if (eyedropperActive_)
            setEyedropperActive(false);
        if (tool_ == tool)
            return;
        finishText(true);
        preview_.reset();
        drawing_ = false;
        tool_ = tool;
        setCursor(desiredCursor());
        update();
    }

    void setEyedropperActive(bool active)
    {
        if (eyedropperActive_ == active)
            return;
        if (active) {
            finishText(true);
            preview_.reset();
            drawing_ = false;
        }
        eyedropperActive_ = active;
        setCursor(desiredCursor());
        update();
    }

    void setColor(const QColor &color)
    {
        if (!color.isValid())
            return;
        color_ = color;
        if (selected_ >= 0 && selected_ < document_.annotations.size()) {
            pushUndo(document_);
            document_.annotations[selected_].color = color_;
            rebuildCache();
            notifyChanged();
        }
    }

    void setStrokeWidth(qreal width)
    {
        strokeWidth_ = std::clamp(width, 1.0, 30.0);
        update();
    }

    void applyStrokeWidthToSelection()
    {
        if (selected_ < 0 || selected_ >= document_.annotations.size())
            return;
        if (qFuzzyCompare(document_.annotations[selected_].width, strokeWidth_))
            return;
        pushUndo(document_);
        document_.annotations[selected_].width = strokeWidth_;
        if (document_.annotations[selected_].type == Tool::Text)
            document_.annotations[selected_].rect = textBounds(document_.annotations[selected_].rect.topLeft(),
                                                                document_.annotations[selected_].text,
                                                                strokeWidth_);
        rebuildCache();
        notifyChanged();
    }

    void setFillShapes(bool enabled)
    {
        fillShapes_ = enabled;
        if (selected_ >= 0 && selected_ < document_.annotations.size()) {
            Annotation &annotation = document_.annotations[selected_];
            if ((annotation.type == Tool::Rectangle || annotation.type == Tool::Ellipse)
                && annotation.filled != enabled) {
                pushUndo(document_);
                annotation.filled = enabled;
                rebuildCache();
                notifyChanged();
            }
        }
    }

    QImage renderedImage()
    {
        finishText(true);
        if (cache_.isNull())
            rebuildCache();
        return cache_;
    }

    void undo()
    {
        finishText(true);
        if (undo_.isEmpty())
            return;
        redo_.append(document_);
        document_ = undo_.takeLast();
        selected_ = -1;
        rebuildCache();
        notifyChanged();
        if (statusChanged)
            statusChanged(QStringLiteral("Undone"));
    }

    void redo()
    {
        finishText(true);
        if (redo_.isEmpty())
            return;
        undo_.append(document_);
        document_ = redo_.takeLast();
        selected_ = -1;
        rebuildCache();
        notifyChanged();
        if (statusChanged)
            statusChanged(QStringLiteral("Redone"));
    }

    void deleteSelection()
    {
        if (selected_ < 0 || selected_ >= document_.annotations.size())
            return;
        pushUndo(document_);
        document_.annotations.removeAt(selected_);
        selected_ = -1;
        rebuildCache();
        notifyChanged();
        if (statusChanged)
            statusChanged(QStringLiteral("Item deleted"));
    }

    bool cancelTransient()
    {
        if (textEditor_->isVisible()) {
            finishText(false);
            return true;
        }
        if (eyedropperActive_) {
            setEyedropperActive(false);
            return true;
        }
        if (drawing_) {
            drawing_ = false;
            preview_.reset();
            update();
            return true;
        }
        if (selected_ >= 0) {
            selected_ = -1;
            update();
            return true;
        }
        return false;
    }

    void zoomBy(qreal factor, const QPointF &anchor = {})
    {
        const QPointF effectiveAnchor = anchor.isNull() ? rect().center() : anchor;
        const QPointF before = widgetToImage(effectiveAnchor, false);
        const qreal oldZoom = zoom_;
        zoom_ = std::clamp(zoom_ * factor, 0.25, 6.0);
        if (!qFuzzyCompare(oldZoom, zoom_)) {
            const QPointF after = imageToWidget(before);
            pan_ += effectiveAnchor - after;
            update();
        }
    }

    void resetView()
    {
        zoom_ = 1.0;
        pan_ = {};
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        QPainterPath clip;
        constexpr qreal radius = 17.0;
        clip.moveTo(0, 0);
        clip.lineTo(width(), 0);
        clip.lineTo(width(), height() - radius);
        clip.arcTo(QRectF(width() - radius * 2.0, height() - radius * 2.0,
                          radius * 2.0, radius * 2.0), 0, -90);
        clip.lineTo(radius, height());
        clip.arcTo(QRectF(0, height() - radius * 2.0, radius * 2.0, radius * 2.0),
                   270, -90);
        clip.closeSubpath();
        painter.setClipPath(clip);
        painter.fillRect(rect(), QColor("#202020"));
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF target = imageRect();
        painter.fillRect(target.adjusted(-1, -1, 1, 1), QColor(0, 0, 0, 125));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, target.width() < cache_.width());

        const QImage *shown = &cache_;
        QImage movingEffect;
        if (draggingSelection_) {
            if (selected_ >= 0 && selected_ < document_.annotations.size()
                && (document_.annotations[selected_].type == Tool::Blur
                    || document_.annotations[selected_].type == Tool::Pixelate)) {
                movingEffect = dragCache_;
                applyEffect(movingEffect, document_.annotations[selected_]);
                shown = &movingEffect;
            } else {
                shown = &dragCache_;
            }
        }
        painter.drawImage(target, *shown);

        painter.save();
        painter.translate(target.topLeft());
        painter.scale(displayScale(), displayScale());
        if (draggingSelection_ && selected_ >= 0 && selected_ < document_.annotations.size()
            && document_.annotations[selected_].type != Tool::Blur
            && document_.annotations[selected_].type != Tool::Pixelate) {
            drawVectorAnnotation(painter, document_.annotations[selected_]);
        }
        if (preview_)
            drawPreview(painter, *preview_);
        painter.restore();

        if (selected_ >= 0 && selected_ < document_.annotations.size())
            drawSelection(painter, annotationBounds(document_.annotations[selected_]));
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (textEditor_->isVisible())
            positionTextEditor();
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        setFocus(Qt::MouseFocusReason);
        if (event->button() == Qt::RightButton) {
            if (eyedropperActive_) {
                setEyedropperActive(false);
                return;
            }
            if (copyRequested)
                copyRequested();
            return;
        }
        if (event->button() == Qt::MiddleButton
            || (event->button() == Qt::LeftButton && spaceHeld_)) {
            panning_ = true;
            lastMouse_ = event->position();
            setCursor(desiredCursor());
            return;
        }
        if (event->button() != Qt::LeftButton)
            return;

        if (eyedropperActive_ || event->modifiers().testFlag(Qt::AltModifier)) {
            finishText(true);
            pickColorAtWidgetPos(event->position());
            return;
        }

        const QPointF imagePoint = widgetToImage(event->position(), false);
        if (!QRectF(document_.base.rect()).contains(imagePoint) && tool_ != Tool::Crop)
            return;

        finishText(true);
        if (tool_ == Tool::Pointer) {
            const qreal tolerance = 7.0 / std::max<qreal>(0.1, displayScale());
            int hit = -1;
            for (int i = document_.annotations.size() - 1; i >= 0; --i) {
                if (hitAnnotation(document_.annotations[i], imagePoint, tolerance)) {
                    hit = i;
                    break;
                }
            }
            selected_ = hit;
            if (selected_ >= 0) {
                draggingSelection_ = true;
                dragStart_ = imagePoint;
                dragOriginal_ = document_.annotations[selected_];
                dragBefore_ = document_;
                dragCache_ = renderDocument(document_, selected_);
            }
            update();
            return;
        }

        if (tool_ == Tool::Text) {
            beginText(imagePoint);
            return;
        }

        if (tool_ == Tool::Marker) {
            Annotation marker;
            marker.type = Tool::Marker;
            marker.color = color_;
            marker.width = strokeWidth_;
            marker.number = nextMarkerNumber();
            const qreal radius = std::max<qreal>(14.0, 10.0 + strokeWidth_ * 1.8);
            marker.rect = QRectF(imagePoint.x() - radius, imagePoint.y() - radius,
                                 radius * 2.0, radius * 2.0);
            addAnnotation(marker);
            return;
        }

        drawing_ = true;
        Annotation annotation;
        annotation.type = tool_;
        annotation.color = color_;
        annotation.width = strokeWidth_;
        annotation.filled = fillShapes_;
        annotation.start = imagePoint;
        annotation.end = imagePoint;
        annotation.rect = QRectF(imagePoint, imagePoint);
        if (tool_ == Tool::Brush || tool_ == Tool::Highlight)
            annotation.points.append(imagePoint);
        preview_ = annotation;
        update();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (panning_) {
            pan_ += event->position() - lastMouse_;
            lastMouse_ = event->position();
            update();
            return;
        }
        if (draggingSelection_ && selected_ >= 0 && selected_ < document_.annotations.size()) {
            const QPointF point = widgetToImage(event->position(), true);
            document_.annotations[selected_] = dragOriginal_;
            translateAnnotation(document_.annotations[selected_], point - dragStart_);
            update();
            return;
        }
        if (!drawing_ || !preview_)
            return;
        const bool freeCrop = preview_->type == Tool::Crop;
        const QPointF point = widgetToImage(event->position(), !freeCrop);
        updatePreviewPoint(point, event->modifiers());
        if (preview_->type == Tool::Brush || preview_->type == Tool::Highlight) {
            if (preview_->points.isEmpty()
                || QLineF(preview_->points.last(), point).length() >= 0.7 / std::max<qreal>(displayScale(), 0.1))
                preview_->points.append(point);
        }
        update();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::MiddleButton
            || (event->button() == Qt::LeftButton && panning_)) {
            panning_ = false;
            setCursor(desiredCursor());
            return;
        }
        if (event->button() != Qt::LeftButton)
            return;

        if (draggingSelection_) {
            draggingSelection_ = false;
            if (selected_ >= 0 && selected_ < document_.annotations.size()) {
                const QPointF delta = widgetToImage(event->position(), true) - dragStart_;
                if (QLineF(QPointF(), delta).length() > 0.5) {
                    pushUndo(dragBefore_);
                    rebuildCache();
                    notifyChanged();
                } else {
                    document_.annotations[selected_] = dragOriginal_;
                }
            }
            dragCache_ = {};
            update();
            return;
        }
        if (!drawing_ || !preview_)
            return;

        const bool freeCrop = preview_->type == Tool::Crop;
        updatePreviewPoint(widgetToImage(event->position(), !freeCrop), event->modifiers());
        drawing_ = false;
        Annotation annotation = *preview_;
        preview_.reset();

        const QRectF normalized = annotation.rect.normalized();
        const bool pathTool = annotation.type == Tool::Brush || annotation.type == Tool::Highlight;
        const bool lineTool = annotation.type == Tool::Line || annotation.type == Tool::Arrow;
        const bool largeEnough = pathTool
            || (lineTool ? QLineF(annotation.start, annotation.end).length() >= 2.0
                         : normalized.width() >= 3.0 && normalized.height() >= 3.0);
        if (!largeEnough) {
            update();
            return;
        }

        annotation.rect = normalized;
        if (annotation.type == Tool::Crop)
            applyCrop(annotation.rect);
        else
            addAnnotation(annotation);
    }

    void wheelEvent(QWheelEvent *event) override
    {
        const qreal factor = event->angleDelta().y() > 0 ? 1.12 : 1.0 / 1.12;
        zoomBy(factor, event->position());
        event->accept();
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
            spaceHeld_ = true;
            setCursor(desiredCursor());
            event->accept();
            return;
        }
        QWidget::keyPressEvent(event);
    }

    void keyReleaseEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
            spaceHeld_ = false;
            if (!panning_)
                setCursor(desiredCursor());
            event->accept();
            return;
        }
        QWidget::keyReleaseEvent(event);
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == textEditor_ && event->type() == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Escape) {
                finishText(false);
                return true;
            }
            if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
                && key->modifiers().testFlag(Qt::ControlModifier)) {
                finishText(true);
                return true;
            }
        }
        if (object == textEditor_ && event->type() == QEvent::FocusOut) {
            QTimer::singleShot(0, this, [this] {
                if (textEditor_->isVisible() && !textEditor_->hasFocus())
                    finishText(true);
            });
        }
        return QWidget::eventFilter(object, event);
    }

private:
    QCursor desiredCursor() const
    {
        if (panning_)
            return Qt::ClosedHandCursor;
        if (spaceHeld_)
            return Qt::OpenHandCursor;
        if (eyedropperActive_)
            return Qt::CrossCursor;
        if (tool_ == Tool::Pointer)
            return Qt::ArrowCursor;
        if (tool_ == Tool::Text)
            return Qt::IBeamCursor;
        return Qt::CrossCursor;
    }

    bool pickColorAtWidgetPos(const QPointF &position)
    {
        if (document_.base.isNull())
            return false;
        const QPointF imagePoint = widgetToImage(position, false);
        if (!QRectF(document_.base.rect()).contains(imagePoint))
            return false;
        const int px = std::clamp(int(std::floor(imagePoint.x())), 0, document_.base.width() - 1);
        const int py = std::clamp(int(std::floor(imagePoint.y())), 0, document_.base.height() - 1);
        QColor picked = document_.base.pixelColor(px, py);
        if (!picked.isValid())
            return false;
        picked.setAlpha(255);
        setColor(picked);
        if (eyedropperActive_) {
            eyedropperActive_ = false;
            setCursor(desiredCursor());
        }
        if (colorPicked)
            colorPicked(picked);
        if (statusChanged)
            statusChanged(QStringLiteral("Color: %1").arg(picked.name().toUpper()));
        update();
        return true;
    }

    qreal fitScale() const
    {
        if (document_.base.isNull())
            return 1.0;
        const QSizeF room(std::max(1, width() - 28), std::max(1, height() - 28));
        return std::min(room.width() / document_.base.width(), room.height() / document_.base.height());
    }

    qreal displayScale() const { return fitScale() * zoom_; }

    QRectF imageRect() const
    {
        const qreal scale = displayScale();
        const QSizeF size(document_.base.width() * scale, document_.base.height() * scale);
        return QRectF(QPointF((width() - size.width()) / 2.0, (height() - size.height()) / 2.0) + pan_, size);
    }

    QPointF widgetToImage(const QPointF &point, bool clamp) const
    {
        const QRectF target = imageRect();
        QPointF result = (point - target.topLeft()) / displayScale();
        if (clamp) {
            result.setX(std::clamp(result.x(), 0.0, qreal(document_.base.width() - 1)));
            result.setY(std::clamp(result.y(), 0.0, qreal(document_.base.height() - 1)));
        }
        return result;
    }

    QPointF imageToWidget(const QPointF &point) const
    {
        return imageRect().topLeft() + point * displayScale();
    }

    QPointF snappedLinePoint(const QPointF &start, const QPointF &raw) const
    {
        const QPointF delta = raw - start;
        qreal length = std::hypot(delta.x(), delta.y());
        if (length < 0.001)
            return raw;
        const qreal step = kPi / 4.0;
        const qreal angle = std::round(std::atan2(delta.y(), delta.x()) / step) * step;
        const QPointF direction(std::cos(angle), std::sin(angle));
        qreal limit = length;
        constexpr qreal epsilon = 0.00001;
        if (direction.x() > epsilon)
            limit = std::min(limit, (document_.base.width() - 1.0 - start.x()) / direction.x());
        else if (direction.x() < -epsilon)
            limit = std::min(limit, (0.0 - start.x()) / direction.x());
        if (direction.y() > epsilon)
            limit = std::min(limit, (document_.base.height() - 1.0 - start.y()) / direction.y());
        else if (direction.y() < -epsilon)
            limit = std::min(limit, (0.0 - start.y()) / direction.y());
        return start + direction * std::max<qreal>(0.0, limit);
    }

    QPointF squarePoint(const QPointF &start, const QPointF &raw) const
    {
        const QPointF delta = raw - start;
        const qreal signX = delta.x() < 0.0 ? -1.0 : 1.0;
        const qreal signY = delta.y() < 0.0 ? -1.0 : 1.0;
        qreal side = std::max(std::abs(delta.x()), std::abs(delta.y()));
        const qreal availableX = signX > 0.0 ? document_.base.width() - 1.0 - start.x() : start.x();
        const qreal availableY = signY > 0.0 ? document_.base.height() - 1.0 - start.y() : start.y();
        side = std::max<qreal>(0.0, std::min({side, availableX, availableY}));
        return start + QPointF(signX * side, signY * side);
    }

    void updatePreviewPoint(const QPointF &raw, Qt::KeyboardModifiers modifiers)
    {
        if (!preview_)
            return;
        QPointF point = raw;
        if (modifiers.testFlag(Qt::ShiftModifier)) {
            if (preview_->type == Tool::Line || preview_->type == Tool::Arrow)
                point = snappedLinePoint(preview_->start, raw);
            else if (preview_->type == Tool::Rectangle || preview_->type == Tool::Ellipse)
                point = squarePoint(preview_->start, raw);
        }
        preview_->end = point;
        preview_->rect = QRectF(preview_->start, point);
    }

    void rebuildCache()
    {
        cache_ = renderDocument(document_);
        update();
    }

    void pushUndo(const Document &before)
    {
        undo_.append(before);
        if (undo_.size() > 60)
            undo_.removeFirst();
        redo_.clear();
    }

    void notifyChanged()
    {
        if (historyChanged)
            historyChanged();
    }

    void addAnnotation(const Annotation &annotation)
    {
        pushUndo(document_);
        document_.annotations.append(annotation);
        selected_ = -1;
        rebuildCache();
        notifyChanged();
    }

    void applyCrop(const QRectF &requested)
    {
        QRect crop = requested.normalized().toAlignedRect().intersected(document_.base.rect());
        if (crop.width() < 8 || crop.height() < 8)
            return;
        pushUndo(document_);
        document_.base = document_.base.copy(crop);
        const QPointF shift(-crop.x(), -crop.y());
        QVector<Annotation> kept;
        const QRectF newBounds(document_.base.rect());
        for (Annotation annotation : std::as_const(document_.annotations)) {
            translateAnnotation(annotation, shift);
            if (annotationBounds(annotation).intersects(newBounds))
                kept.append(annotation);
        }
        document_.annotations = kept;
        selected_ = -1;
        zoom_ = 1.0;
        pan_ = {};
        rebuildCache();
        notifyChanged();
        if (statusChanged)
            statusChanged(QStringLiteral("Cropped to %1×%2").arg(crop.width()).arg(crop.height()));
    }

    int nextMarkerNumber() const
    {
        int largest = 0;
        for (const Annotation &annotation : document_.annotations) {
            if (annotation.type == Tool::Marker)
                largest = std::max(largest, annotation.number);
        }
        return largest + 1;
    }

    void beginText(const QPointF &imagePoint)
    {
        textPosition_ = imagePoint;
        textEditor_->clear();
        positionTextEditor();
        textEditor_->show();
        textEditor_->raise();
        textEditor_->setFocus(Qt::MouseFocusReason);
    }

    void positionTextEditor()
    {
        const QPointF widgetPoint = imageToWidget(textPosition_);
        const int editorWidth = std::min(360, std::max(180, width() - 24));
        const int editorHeight = 112;
        const int x = std::clamp(qRound(widgetPoint.x()), 12, std::max(12, width() - editorWidth - 12));
        const int y = std::clamp(qRound(widgetPoint.y()), 12, std::max(12, height() - editorHeight - 12));
        textEditor_->setGeometry(x, y, editorWidth, editorHeight);
    }

    void finishText(bool accept)
    {
        if (!textEditor_->isVisible())
            return;
        const QString text = textEditor_->toPlainText().trimmed();
        textEditor_->hide();
        setFocus(Qt::OtherFocusReason);
        if (!accept || text.isEmpty()) {
            update();
            return;
        }
        Annotation annotation;
        annotation.type = Tool::Text;
        annotation.start = textPosition_;
        annotation.color = color_;
        annotation.width = strokeWidth_;
        annotation.text = text;
        annotation.rect = textBounds(textPosition_, text, strokeWidth_);
        addAnnotation(annotation);
    }

    void drawPreview(QPainter &painter, const Annotation &annotation)
    {
        if (annotation.type == Tool::Crop) {
            const QRectF crop = annotation.rect.normalized();
            painter.save();
            QPainterPath outside;
            outside.addRect(QRectF(document_.base.rect()));
            QPainterPath inside;
            inside.addRect(crop);
            painter.fillPath(outside.subtracted(inside), QColor(0, 0, 0, 125));
            QPen pen(QColor("#ededed"), 1.5, Qt::DashLine);
            pen.setCosmetic(true);
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(crop);
            painter.restore();
            return;
        }
        if (annotation.type == Tool::Blur || annotation.type == Tool::Pixelate) {
            painter.save();
            QColor fill = annotation.type == Tool::Blur ? QColor(160, 180, 210, 45)
                                                        : QColor(220, 220, 220, 42);
            painter.fillRect(annotation.rect.normalized(), fill);
            QPen pen(QColor(245, 245, 247, 210), 1.4, Qt::DashLine);
            pen.setCosmetic(true);
            painter.setPen(pen);
            painter.drawRect(annotation.rect.normalized());
            painter.restore();
            return;
        }
        drawVectorAnnotation(painter, annotation);
    }

    void drawSelection(QPainter &painter, const QRectF &imageBounds)
    {
        QRectF box(imageToWidget(imageBounds.topLeft()), imageToWidget(imageBounds.bottomRight()));
        box = box.normalized();
        painter.save();
        QPen pen(QColor(245, 245, 247, 220), 1.0, Qt::DashLine);
        pen.setCosmetic(true);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(box);
        painter.setPen(QPen(QColor("#202020"), 1));
        painter.setBrush(QColor("#ededed"));
        constexpr qreal handle = 6.0;
        for (const QPointF &point : {box.topLeft(), box.topRight(), box.bottomLeft(), box.bottomRight()})
            painter.drawEllipse(point, handle / 2.0, handle / 2.0);
        painter.restore();
    }

    Document document_;
    QImage cache_;
    QVector<Document> undo_;
    QVector<Document> redo_;
    Tool tool_ = Tool::Pointer;
    QColor color_ = QColor("#e06c75");
    qreal strokeWidth_ = 5.0;
    bool fillShapes_ = false;
    bool eyedropperActive_ = false;
    int selected_ = -1;

    std::optional<Annotation> preview_;
    bool drawing_ = false;
    bool draggingSelection_ = false;
    QPointF dragStart_;
    Annotation dragOriginal_;
    Document dragBefore_;
    QImage dragCache_;

    qreal zoom_ = 1.0;
    QPointF pan_;
    bool panning_ = false;
    bool spaceHeld_ = false;
    QPointF lastMouse_;

    QPlainTextEdit *textEditor_ = nullptr;
    QPointF textPosition_;
};

class EditorWindow final : public QMainWindow {
public:
    EditorWindow(QImage image, QString outputPath, bool saveAfterCopy)
        : settings_(QSettings::IniFormat, QSettings::UserScope,
                    QStringLiteral("screenshot-editor"), QStringLiteral("settings")),
          outputPath_(std::move(outputPath)), saveAfterCopy_(saveAfterCopy)
    {
        setWindowTitle(QStringLiteral("Screenshot Editor"));
        setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setMinimumSize(1250, 620);

        QWidget *root = new QWidget;
        root->setObjectName(QStringLiteral("root"));
        auto *layout = new QVBoxLayout(root);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);

        canvas_ = new Canvas(std::move(image));
        canvas_->setObjectName(QStringLiteral("canvas"));
        const QColor storedColor(settings_.value(QStringLiteral("annotation-color"),
                                                 QStringLiteral("#e06c75")).toString());
        if (storedColor.isValid())
            canvas_->setColor(storedColor);
        const int storedWidth = std::clamp(settings_.value(QStringLiteral("stroke-width"), 5).toInt(),
                                           1, 30);
        canvas_->setStrokeWidth(storedWidth);
        const bool storedFill = settings_.value(QStringLiteral("fill-shapes"), false).toBool();
        canvas_->setFillShapes(storedFill);

        QWidget *toolbar = new QWidget;
        toolbar->setObjectName(QStringLiteral("toolbar"));
        auto *toolbarLayout = new QHBoxLayout(toolbar);
        toolbarLayout->setContentsMargins(12, 7, 12, 7);
        toolbarLayout->setSpacing(0);

        auto *leftZone = new QWidget;
        leftZone->setFixedWidth(300);
        auto *left = new QHBoxLayout(leftZone);
        left->setContentsMargins(0, 0, 0, 0);
        left->setSpacing(7);

        colorButton_ = new ColorSwatchButton;
        colorButton_->setColor(canvas_->color());
        left->addWidget(colorButton_);

        widthSlider_ = new QSlider(Qt::Horizontal);
        widthSlider_->setObjectName(QStringLiteral("widthSlider"));
        widthSlider_->setRange(1, 30);
        widthSlider_->setValue(storedWidth);
        widthSlider_->setFixedWidth(104);
        widthSlider_->setToolTip(QStringLiteral("Stroke width"));
        left->addWidget(widthSlider_);

        fillButton_ = new QToolButton;
        fillButton_->setObjectName(QStringLiteral("fillButton"));
        fillButton_->setIcon(fillIcon());
        fillButton_->setIconSize(QSize(21, 21));
        fillButton_->setCheckable(true);
        fillButton_->setChecked(storedFill);
        fillButton_->setProperty("toolButton", true);
        fillButton_->setToolTip(QStringLiteral("Fill shapes"));
        fillButton_->hide();
        left->addWidget(fillButton_);
        left->addStretch(1);

        auto *centerZone = new QWidget;
        auto *center = new QHBoxLayout(centerZone);
        center->setContentsMargins(0, 0, 0, 0);
        center->setSpacing(3);
        center->addStretch(1);

        toolGroup_ = new QActionGroup(this);
        toolGroup_->setExclusive(true);
        const QVector<Tool> allTools = {
            Tool::Pointer, Tool::Crop, Tool::Brush, Tool::Highlight,
            Tool::Line, Tool::Arrow, Tool::Rectangle, Tool::Ellipse,
            Tool::Text, Tool::Marker, Tool::Blur, Tool::Pixelate,
        };
        for (Tool tool : allTools) {
            auto *action = new QAction(toolIcon(tool), toolName(tool), this);
            action->setCheckable(true);
            action->setData(static_cast<int>(tool));
            action->setToolTip(QStringLiteral("%1 (%2)").arg(toolName(tool), toolShortcut(tool)));
            toolGroup_->addAction(action);
            auto *button = new QToolButton;
            button->setDefaultAction(action);
            button->setIconSize(QSize(22, 22));
            button->setProperty("toolButton", true);
            center->addWidget(button);
            toolActions_.insert(static_cast<int>(tool), action);
            connect(action, &QAction::triggered, this, [this, tool] { selectTool(tool); });
        }
        center->addStretch(1);
        toolActions_.value(static_cast<int>(Tool::Pointer))->setChecked(true);

        auto *rightZone = new QWidget;
        rightZone->setFixedWidth(300);
        auto *right = new QHBoxLayout(rightZone);
        right->setContentsMargins(0, 0, 0, 0);
        right->setSpacing(0);
        right->addStretch(1);
        saveButton_ = new QPushButton(QStringLiteral("Save"));
        saveButton_->setObjectName(QStringLiteral("primaryButton"));
        saveButton_->setToolTip(QStringLiteral("Enter"));
        right->addWidget(saveButton_);

        toolbarLayout->addWidget(leftZone);
        toolbarLayout->addWidget(centerZone, 1);
        toolbarLayout->addWidget(rightZone);

        layout->addWidget(toolbar);
        layout->addWidget(canvas_, 1);
        setCentralWidget(root);

        toast_ = new QLabel(canvas_);
        toast_->setObjectName(QStringLiteral("toast"));
        toast_->setAttribute(Qt::WA_TransparentForMouseEvents);
        toast_->hide();

        setStyleSheet(QStringLiteral(R"CSS(
            QMainWindow { background: transparent; }
            QWidget#root {
                background: #202020;
                border: 0;
                border-radius: 18px;
                color: #d7d7d7;
                font-family: "Inter", "Cantarell", "Noto Sans", sans-serif;
                font-size: 14px;
                font-weight: 600;
            }
            QWidget#toolbar {
                background: #202020;
                border-top-left-radius: 18px;
                border-top-right-radius: 18px;
                border: 0;
            }
            QWidget#canvas {
                background: #202020;
                border-bottom-left-radius: 18px;
                border-bottom-right-radius: 18px;
            }
            QToolButton, QPushButton {
                background: transparent;
                color: #d7d7d7;
                border: 0;
                border-radius: 10px;
                min-height: 30px;
                padding: 2px 9px;
            }
            QToolButton[toolButton="true"] { min-width: 32px; padding: 2px; }
            QToolButton:hover, QPushButton:hover {
                background: rgba(255, 255, 255, 31);
                color: #ededed;
            }
            QToolButton:checked {
                background: rgba(255, 255, 255, 41);
                color: #ededed;
            }
            QPushButton#primaryButton {
                background: rgba(255, 255, 255, 41);
                color: #d7d7d7;
                padding-left: 14px;
                padding-right: 14px;
            }
            QPushButton#primaryButton:hover {
                background: rgba(255, 255, 255, 51);
                color: #ededed;
            }
            QSlider::groove:horizontal {
                height: 4px;
                border-radius: 2px;
                background: rgba(255,255,255,27);
            }
            QSlider::sub-page:horizontal { background: #d7d7d7; border-radius: 2px; }
            QSlider::handle:horizontal {
                width: 12px; height: 12px; margin: -4px 0;
                border-radius: 6px; background: #ededed;
            }
            QLabel#toast {
                background: rgba(32,32,32,238);
                color: #d7d7d7;
                border: 1px solid rgba(255,255,255,32);
                border-radius: 10px;
                padding: 7px 11px;
                font-size: 9pt;
            }
            QToolTip {
                background: rgba(32,32,32,245); color: #ededed;
                border: 1px solid rgba(255,255,255,38); border-radius: 10px; padding: 5px;
            }
        )CSS"));

        colorPopup_ = new ColorPopup(this);
        colorPopup_->colorSelected = [this](const QColor &color) {
            canvas_->setColor(color);
            colorButton_->setColor(color);
            settings_.setValue(QStringLiteral("annotation-color"), color.name(QColor::HexRgb));
            settings_.sync();
        };
        colorPopup_->eyedropperRequested = [this] {
            canvas_->setEyedropperActive(true);
            canvas_->setFocus(Qt::OtherFocusReason);
            showToast(QStringLiteral("Eyedropper: click on the image"));
        };
        connect(colorButton_, &QToolButton::clicked, this, [this] {
            colorPopup_->showFor(colorButton_, canvas_->color());
        });
        connect(widthSlider_, &QSlider::valueChanged, this, [this](int value) {
            canvas_->setStrokeWidth(value);
            settings_.setValue(QStringLiteral("stroke-width"), value);
        });
        connect(widthSlider_, &QSlider::sliderReleased, this, [this] {
            canvas_->applyStrokeWidthToSelection();
            settings_.sync();
        });
        connect(fillButton_, &QToolButton::toggled, this, [this](bool enabled) {
            canvas_->setFillShapes(enabled);
            settings_.setValue(QStringLiteral("fill-shapes"), enabled);
            settings_.sync();
        });
        connect(saveButton_, &QPushButton::clicked, this, &EditorWindow::saveImage);

        canvas_->statusChanged = [this](const QString &message) { showToast(message); };
        canvas_->copyRequested = [this] { copyImage(); };
        canvas_->toolChanged = [this](Tool tool) { selectTool(tool); };
        canvas_->colorPicked = [this](const QColor &color) {
            colorButton_->setColor(color);
            settings_.setValue(QStringLiteral("annotation-color"), color.name(QColor::HexRgb));
            settings_.sync();
        };

        QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        const QRect available = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
        resize(std::min(2000, qRound(available.width() * 0.92)),
               std::min(1215, qRound(available.height() * 0.90)));
        setFixedSize(size());
    }

    QPixmap colorPopupPreview()
    {
        colorPopup_->showFor(colorButton_, canvas_->color());
        QCoreApplication::processEvents();
        const QPixmap preview = colorPopup_->grab();
        colorPopup_->hide();
        return preview;
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (canvas_->textEditorActive()) {
            QMainWindow::keyPressEvent(event);
            return;
        }

        const Qt::KeyboardModifiers modifiers = event->modifiers() & ~(Qt::KeypadModifier | Qt::GroupSwitchModifier);
        const int key = normalizeShortcutKey(event);
        if (modifiers.testFlag(Qt::ControlModifier)) {
            if (key == Qt::Key_Z && modifiers.testFlag(Qt::ShiftModifier)) {
                canvas_->redo();
                return;
            }
            if (key == Qt::Key_Z) {
                canvas_->undo();
                return;
            }
            if (key == Qt::Key_Y) {
                canvas_->redo();
                return;
            }
            if (key == Qt::Key_C) {
                copyImage();
                return;
            }
        }

        if (modifiers == Qt::NoModifier) {
            const auto toolForKey = [](int k) -> std::optional<Tool> {
                switch (k) {
                case Qt::Key_V: return Tool::Pointer;
                case Qt::Key_C: return Tool::Crop;
                case Qt::Key_B: return Tool::Brush;
                case Qt::Key_H: return Tool::Highlight;
                case Qt::Key_L: return Tool::Line;
                case Qt::Key_A: return Tool::Arrow;
                case Qt::Key_R: return Tool::Rectangle;
                case Qt::Key_E: return Tool::Ellipse;
                case Qt::Key_T: return Tool::Text;
                case Qt::Key_M: return Tool::Marker;
                case Qt::Key_U: return Tool::Blur;
                case Qt::Key_X: return Tool::Pixelate;
                default: return std::nullopt;
                }
            };
            if (const auto tool = toolForKey(key)) {
                selectTool(*tool);
                return;
            }
            if (key == Qt::Key_I) {
                const bool next = !canvas_->eyedropperActive();
                canvas_->setEyedropperActive(next);
                showToast(next ? QStringLiteral("Eyedropper: click on the image")
                               : QStringLiteral("Eyedropper cancelled"));
                return;
            }
            if (key == Qt::Key_Delete || key == Qt::Key_Backspace) {
                canvas_->deleteSelection();
                return;
            }
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                saveImage();
                return;
            }
            if (key == Qt::Key_0) {
                canvas_->resetView();
                return;
            }
            if (key == Qt::Key_Plus || key == Qt::Key_Equal) {
                canvas_->zoomBy(1.15);
                return;
            }
            if (key == Qt::Key_Minus) {
                canvas_->zoomBy(1.0 / 1.15);
                return;
            }
            if (key == Qt::Key_Escape) {
                if (!canvas_->cancelTransient())
                    close();
                return;
            }
        } else if (modifiers == Qt::ShiftModifier && key == Qt::Key_Plus) {
            canvas_->zoomBy(1.15);
            return;
        }
        QMainWindow::keyPressEvent(event);
    }

private:
    void selectTool(Tool tool)
    {
        QAction *action = toolActions_.value(static_cast<int>(tool));
        if (action && !action->isChecked())
            action->setChecked(true);
        canvas_->setTool(tool);
        fillButton_->setVisible(tool == Tool::Rectangle || tool == Tool::Ellipse);
    }

    void showToast(const QString &message)
    {
        statusSerial_++;
        const int serial = statusSerial_;
        toast_->setText(message);
        toast_->adjustSize();
        toast_->move(std::max(12, (canvas_->width() - toast_->width()) / 2),
                     std::max(12, canvas_->height() - toast_->height() - 18));
        toast_->show();
        toast_->raise();
        QTimer::singleShot(1750, this, [this, serial] {
            if (serial == statusSerial_)
                toast_->hide();
        });
    }

    bool writeImage(const QString &path, const QImage &image)
    {
        if (path.isEmpty())
            return false;
        const QFileInfo info(path);
        if (!QDir().mkpath(info.absolutePath())) {
            showToast(QStringLiteral("Failed to create directory"));
            return false;
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            showToast(QStringLiteral("Failed to open file"));
            return false;
        }
        const QString suffix = info.suffix().toLower();
        const QByteArray format = (suffix == QStringLiteral("jpg") || suffix == QStringLiteral("jpeg"))
            ? QByteArray("jpeg")
            : (suffix == QStringLiteral("webp") ? QByteArray("webp") : QByteArray("png"));
        QImageWriter writer(&file, format);
        if (format == "png")
            writer.setCompression(0);
        else
            writer.setQuality(95);
        writer.setOptimizedWrite(false);
        if (!writer.write(image) || !file.commit()) {
            showToast(QStringLiteral("Save failed: %1").arg(writer.errorString()));
            return false;
        }
        outputPath_ = path;
        return true;
    }

    static QByteArray encodePng(const QImage &image, QString *error)
    {
        if (image.isNull() || image.width() <= 0 || image.height() <= 0) {
            if (error)
                *error = QStringLiteral("Empty image");
            return {};
        }

        const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
        const qint64 rowBytes = qint64(rgba.width()) * 4;
        const qint64 rawSize = (rowBytes + 1) * rgba.height();
        if (rawSize <= 0 || rawSize > std::numeric_limits<int>::max()) {
            if (error)
                *error = QStringLiteral("Image too large for PNG");
            return {};
        }

        QByteArray raw;
        raw.resize(int(rawSize));
        char *destination = raw.data();
        for (int y = 0; y < rgba.height(); ++y) {
            *destination++ = 0; // PNG filter: None
            std::memcpy(destination, rgba.constScanLine(y), size_t(rowBytes));
            destination += rowBytes;
        }

        QByteArray deflate;
        uLongf compressedSize = compressBound(uLong(raw.size()));
        deflate.resize(qsizetype(compressedSize));
        const int result = compress2(reinterpret_cast<Bytef *>(deflate.data()), &compressedSize,
                                     reinterpret_cast<const Bytef *>(raw.constData()),
                                     uLong(raw.size()), Z_BEST_SPEED);
        if (result != Z_OK) {
            if (error)
                *error = QStringLiteral("PNG compression error (%1)").arg(result);
            return {};
        }
        deflate.resize(qsizetype(compressedSize));

        QByteArray ihdr;
        ihdr.reserve(13);
        appendBigEndian32(ihdr, quint32(rgba.width()));
        appendBigEndian32(ihdr, quint32(rgba.height()));
        ihdr.append(char(8)); // bit depth
        ihdr.append(char(6)); // RGBA
        ihdr.append(char(0)); // compression
        ihdr.append(char(0)); // filtering
        ihdr.append(char(0)); // no interlace

        QByteArray encoded;
        encoded.reserve(8 + 25 + deflate.size() + 12);
        static constexpr char signature[] = {'\x89', 'P', 'N', 'G', '\r', '\n', '\x1a', '\n'};
        encoded.append(signature, 8);
        appendPngChunk(encoded, "IHDR", ihdr);
        appendPngChunk(encoded, "IDAT", deflate);
        appendPngChunk(encoded, "IEND", {});
        return encoded;
    }

    bool writePng(const QString &path, const QByteArray &encoded)
    {
        if (path.isEmpty())
            return false;
        const QFileInfo info(path);
        if (!QDir().mkpath(info.absolutePath())) {
            showToast(QStringLiteral("Failed to create directory"));
            return false;
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            showToast(QStringLiteral("Failed to open file"));
            return false;
        }
        if (file.write(encoded) != encoded.size() || !file.commit()) {
            showToast(QStringLiteral("Failed to save PNG"));
            return false;
        }
        outputPath_ = path;
        return true;
    }

    bool savePreparedImage(const QImage &image, const QByteArray &png)
    {
        if (outputPath_.isEmpty()) {
            showToast(QStringLiteral("No output file specified"));
            return false;
        }
        const QString suffix = QFileInfo(outputPath_).suffix().toLower();
        if (!png.isEmpty() && (suffix.isEmpty() || suffix == QStringLiteral("png")))
            return writePng(outputPath_, png);
        return writeImage(outputPath_, image);
    }

    void restoreAfterFailedExport()
    {
        exporting_ = false;
        show();
        raise();
        activateWindow();
    }

    void exportImage(bool copy)
    {
        if (exporting_)
            return;
        if (!copy && outputPath_.isEmpty()) {
            showToast(QStringLiteral("No output file specified"));
            return;
        }
        exporting_ = true;
        const QImage image = canvas_->renderedImage();
        hide();
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

        // Encode an immutable image in the worker; clipboard and widgets stay on the GUI thread.
        auto *watcher = new QFutureWatcher<QByteArray>(this);
        connect(watcher, &QFutureWatcher<QByteArray>::finished, this, [this, watcher, image, copy] {
            const QByteArray png = watcher->result();
            watcher->deleteLater();
            if (copy) {
                if (!png.isEmpty()) {
                    auto *mime = new QMimeData;
                    mime->setData(QStringLiteral("image/png"), png);
                    QGuiApplication::clipboard()->setMimeData(mime, QClipboard::Clipboard);
                } else {
                    QGuiApplication::clipboard()->setImage(image, QClipboard::Clipboard);
                }
            }
            if ((!copy || saveAfterCopy_) && !savePreparedImage(image, png)) {
                restoreAfterFailedExport();
                if (copy)
                    showToast(QStringLiteral("Copied, but failed to save file"));
                return;
            }
            QTimer::singleShot(copy ? 220 : 0, qApp, &QCoreApplication::quit);
        });
        watcher->setFuture(QtConcurrent::run([image] {
            QString error;
            const QByteArray png = encodePng(image, &error);
            if (png.isEmpty())
                qWarning("PNG: %s", qPrintable(error));
            return png;
        }));
    }

    void saveImage() { exportImage(false); }
    void copyImage() { exportImage(true); }

    Canvas *canvas_ = nullptr;
    QSettings settings_;
    QActionGroup *toolGroup_ = nullptr;
    QHash<int, QAction *> toolActions_;
    ColorSwatchButton *colorButton_ = nullptr;
    ColorPopup *colorPopup_ = nullptr;
    QSlider *widthSlider_ = nullptr;
    QToolButton *fillButton_ = nullptr;
    QPushButton *saveButton_ = nullptr;
    QLabel *toast_ = nullptr;
    QString outputPath_;
    bool saveAfterCopy_ = false;
    bool exporting_ = false;
    int statusSerial_ = 0;
};

int runSelfTest(const QString &outputPath)
{
    const QColor sampleColor("#e06c75");
    const QColor borderColor = filledShapeBorderColor(sampleColor);
    const QColor backgroundColor = filledShapeBackgroundColor(sampleColor);
    if (borderColor.red() != sampleColor.red()
        || borderColor.green() != sampleColor.green()
        || borderColor.blue() != sampleColor.blue()
        || borderColor.alpha() != qRound(255.0 * 0.55))
        return 4;
    if (backgroundColor.red() != sampleColor.red() / 2
        || backgroundColor.green() != sampleColor.green() / 2
        || backgroundColor.blue() != sampleColor.blue() / 2
        || backgroundColor.alpha() != qRound(255.0 * 0.30))
        return 5;

    QImage base(720, 420, QImage::Format_ARGB32_Premultiplied);
    {
        QPainter painter(&base);
        QLinearGradient gradient(base.rect().topLeft(), base.rect().bottomRight());
        gradient.setColorAt(0.0, QColor("#30475e"));
        gradient.setColorAt(1.0, QColor("#f2a365"));
        painter.fillRect(base.rect(), gradient);
        painter.setPen(Qt::white);
        painter.setFont(QFont(QStringLiteral("Sans"), 22));
        painter.drawText(base.rect(), Qt::AlignCenter, QStringLiteral("screenshot-editor self-test"));
    }

    Document document;
    document.base = base;

    Annotation brush;
    brush.type = Tool::Brush;
    brush.color = QColor("#ff5f74");
    brush.width = 7;
    brush.points = {{40, 70}, {90, 35}, {145, 80}, {200, 42}};
    document.annotations.append(brush);

    Annotation highlight;
    highlight.type = Tool::Highlight;
    highlight.color = QColor("#ffe66d");
    highlight.width = 8;
    highlight.points = {{45, 125}, {225, 125}};
    document.annotations.append(highlight);

    Annotation arrow;
    arrow.type = Tool::Arrow;
    arrow.color = Qt::white;
    arrow.width = 5;
    arrow.start = {45, 185};
    arrow.end = {240, 225};
    document.annotations.append(arrow);

    Annotation rectangle;
    rectangle.type = Tool::Rectangle;
    rectangle.color = QColor("#5eead4");
    rectangle.width = 5;
    rectangle.filled = true;
    rectangle.rect = {285, 35, 175, 105};
    document.annotations.append(rectangle);

    Annotation ellipse = rectangle;
    ellipse.type = Tool::Ellipse;
    ellipse.color = QColor("#c4b5fd");
    ellipse.rect = {500, 35, 155, 105};
    document.annotations.append(ellipse);

    Annotation text;
    text.type = Tool::Text;
    text.color = Qt::white;
    text.width = 6;
    text.text = QStringLiteral("Text");
    text.rect = textBounds({300, 175}, text.text, text.width);
    document.annotations.append(text);

    Annotation marker;
    marker.type = Tool::Marker;
    marker.color = QColor("#ff5f74");
    marker.rect = {510, 165, 52, 52};
    marker.number = 1;
    document.annotations.append(marker);

    Annotation blur;
    blur.type = Tool::Blur;
    blur.rect = {285, 265, 170, 100};
    blur.width = 8;
    document.annotations.append(blur);

    Annotation pixel;
    pixel.type = Tool::Pixelate;
    pixel.rect = {500, 265, 155, 100};
    pixel.width = 8;
    document.annotations.append(pixel);

    const QImage result = renderDocument(document);
    if (result.isNull() || result.size() != base.size() || result == base)
        return 2;
    if (!outputPath.isEmpty() && !result.save(outputPath, "PNG"))
        return 3;
    return 0;
}

void sendMouse(QWidget *widget, QEvent::Type type, const QPointF &position,
               Qt::MouseButton button, Qt::MouseButtons buttons,
               Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const QPointF global = widget->mapToGlobal(position.toPoint());
    QMouseEvent event(type, position, global, button, buttons, modifiers);
    QCoreApplication::sendEvent(widget, &event);
    QCoreApplication::processEvents();
}

int runUiSelfTest(const QString &outputPath)
{
    QTemporaryDir settingsDirectory(QDir::tempPath()
                                     + QStringLiteral("/screenshot-editor-settings-test-XXXXXX"));
    if (!settingsDirectory.isValid())
        return 28;
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());
    {
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("screenshot-editor"), QStringLiteral("settings"));
        settings.setValue(QStringLiteral("annotation-color"), QStringLiteral("#e06c75"));
        settings.setValue(QStringLiteral("stroke-width"), 17);
        settings.setValue(QStringLiteral("fill-shapes"), true);
        settings.sync();
    }

    QImage base(1280, 720, QImage::Format_ARGB32_Premultiplied);
    {
        QPainter painter(&base);
        QLinearGradient gradient(0, 0, base.width(), base.height());
        gradient.setColorAt(0.0, QColor("#25364a"));
        gradient.setColorAt(1.0, QColor("#9b6b43"));
        painter.fillRect(base.rect(), gradient);
        painter.setPen(QColor(255, 255, 255, 95));
        for (int x = 0; x < base.width(); x += 80)
            painter.drawLine(x, 0, x, base.height());
    }

    const QString savedPath = QDir::tempPath()
        + QStringLiteral("/screenshot-editor-save-test-%1.png").arg(QCoreApplication::applicationPid());
    QFile::remove(savedPath);
    EditorWindow window(base, savedPath, true);
    window.resize(1200, 780);
    window.show();
    QCoreApplication::processEvents();

    QWidget *canvasWidget = window.findChild<QWidget *>(QStringLiteral("canvas"));
    auto *canvas = dynamic_cast<Canvas *>(canvasWidget);
    if (!canvas || canvas->width() < 400 || canvas->height() < 300)
        return 10;
    auto *widthSlider = window.findChild<QSlider *>(QStringLiteral("widthSlider"));
    if (!widthSlider || widthSlider->value() != 17 || canvas->strokeWidth() != 17.0)
        return 29;
    widthSlider->setValue(13);
    QMetaObject::invokeMethod(widthSlider, "sliderReleased", Qt::DirectConnection);
    QSettings storedSettings(QSettings::IniFormat, QSettings::UserScope,
                             QStringLiteral("screenshot-editor"), QStringLiteral("settings"));
    if (storedSettings.value(QStringLiteral("stroke-width")).toInt() != 13)
        return 30;
    auto *fillButton = window.findChild<QToolButton *>(QStringLiteral("fillButton"));
    if (!fillButton || !fillButton->isChecked() || !canvas->fillShapes())
        return 31;
    fillButton->setChecked(false);
    storedSettings.sync();
    if (storedSettings.value(QStringLiteral("fill-shapes")).toBool() || canvas->fillShapes())
        return 32;
    fillButton->setChecked(true);
    storedSettings.sync();
    if (!storedSettings.value(QStringLiteral("fill-shapes")).toBool() || !canvas->fillShapes())
        return 33;

    const QImage initial = canvas->renderedImage();
    canvas->setTool(Tool::Rectangle);
    sendMouse(canvas, QEvent::MouseButtonPress, {220, 170}, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, {520, 360}, Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, {520, 360}, Qt::LeftButton, Qt::NoButton);
    const QImage rectangleResult = canvas->renderedImage();
    if (!canvas->canUndo() || rectangleResult == initial)
        return 11;

    canvas->undo();
    if (canvas->renderedImage() != initial || !canvas->canRedo())
        return 12;
    canvas->redo();
    if (canvas->renderedImage() != rectangleResult)
        return 13;

    struct ShiftCase {
        Tool tool;
        QPointF start;
        QPointF end;
        bool square;
        int errorCode;
    };
    const QVector<ShiftCase> shiftCases = {
        {Tool::Line, {250, 165}, {465, 292}, false, 22},
        {Tool::Arrow, {620, 165}, {850, 285}, false, 23},
        {Tool::Rectangle, {650, 390}, {865, 510}, true, 24},
        {Tool::Ellipse, {835, 185}, {1010, 285}, true, 25},
    };
    for (const ShiftCase &test : shiftCases) {
        const qsizetype before = canvas->annotationCountForTest();
        canvas->setTool(test.tool);
        sendMouse(canvas, QEvent::MouseButtonPress, test.start,
                  Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier);
        sendMouse(canvas, QEvent::MouseMove, test.end,
                  Qt::NoButton, Qt::LeftButton, Qt::ShiftModifier);
        sendMouse(canvas, QEvent::MouseButtonRelease, test.end,
                  Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier);
        const std::optional<Annotation> annotation = canvas->lastAnnotationForTest();
        if (!annotation || canvas->annotationCountForTest() != before + 1
            || annotation->type != test.tool || canvas->hasSelectionForTest())
            return test.errorCode;

        if (test.square) {
            const QRectF rect = annotation->rect.normalized();
            if (std::abs(rect.width() - rect.height()) > 0.05)
                return test.errorCode;
        } else {
            const qreal dx = std::abs(annotation->end.x() - annotation->start.x());
            const qreal dy = std::abs(annotation->end.y() - annotation->start.y());
            const bool snapped = dx < 0.05 || dy < 0.05 || std::abs(dx - dy) < 0.05;
            if (!snapped)
                return test.errorCode;
        }
        canvas->undo();
    }
    if (canvas->renderedImage() != rectangleResult)
        return 26;

    canvas->setTool(Tool::Brush);
    sendMouse(canvas, QEvent::MouseButtonPress, {300, 470}, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, {390, 420}, Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, {500, 480}, Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, {590, 430}, Qt::LeftButton, Qt::NoButton);
    const QImage brushResult = canvas->renderedImage();
    if (brushResult == rectangleResult)
        return 14;

    canvas->setTool(Tool::Pointer);
    sendMouse(canvas, QEvent::MouseButtonPress, {350, 250}, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, {405, 285}, Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, {405, 285}, Qt::LeftButton, Qt::NoButton);
    const QImage movedResult = canvas->renderedImage();
    if (movedResult == brushResult)
        return 15;

    if (resolveOutputPath(QStringLiteral("/tmp/shot.png"), QString()) != QStringLiteral("/tmp/shot.png")
        || !resolveOutputPath(QStringLiteral("-"), QString()).isEmpty()
        || resolveOutputPath(QStringLiteral("-"), QStringLiteral("/tmp/out.png")) != QStringLiteral("/tmp/out.png")
        || resolveOutputPath(QStringLiteral("/tmp/in.png"), QStringLiteral("/tmp/out.png")) != QStringLiteral("/tmp/out.png"))
        return 34;

    const struct RuToolCase {
        int key;
        const char *text;
        Tool expected;
    } ruToolCases[] = {
        {0x041C, "\u043c", Tool::Pointer},
        {0x0421, "\u0441", Tool::Crop},
        {0x0418, "\u0438", Tool::Brush},
        {0x0420, "\u0440", Tool::Highlight},
        {0x0414, "\u0434", Tool::Line},
        {0x0424, "\u0444", Tool::Arrow},
        {0x041A, "\u043a", Tool::Rectangle},
        {0x0423, "\u0443", Tool::Ellipse},
        {0x0415, "\u0435", Tool::Text},
        {0x042C, "\u044c", Tool::Marker},
        {0x0413, "\u0433", Tool::Blur},
        {0x0427, "\u0447", Tool::Pixelate},
    };
    for (const auto &test : ruToolCases) {
        QKeyEvent ev(QEvent::KeyPress, test.key, Qt::NoModifier, QString::fromUtf8(test.text));
        QCoreApplication::sendEvent(&window, &ev);
        if (canvas->tool() != test.expected)
            return 35;
    }

    // Eyedropper via I / Cyrillic layout key, Alt+LeftClick, and ColorPopup button
    {
        canvas->setTool(Tool::Brush);
        QKeyEvent enEye(QEvent::KeyPress, Qt::Key_I, Qt::NoModifier, QStringLiteral("i"));
        QCoreApplication::sendEvent(&window, &enEye);
        if (!canvas->eyedropperActive())
            return 36;
        QKeyEvent toggleOff(QEvent::KeyPress, Qt::Key_I, Qt::NoModifier, QStringLiteral("i"));
        QCoreApplication::sendEvent(&window, &toggleOff);
        if (canvas->eyedropperActive())
            return 36;
        QKeyEvent ruEye(QEvent::KeyPress, 0x0428, Qt::NoModifier, QStringLiteral("\u0448"));
        QCoreApplication::sendEvent(&window, &ruEye);
        if (!canvas->eyedropperActive())
            return 36;
        sendMouse(canvas, QEvent::MouseButtonPress, {285, 215}, Qt::LeftButton, Qt::LeftButton);
        sendMouse(canvas, QEvent::MouseButtonRelease, {285, 215}, Qt::LeftButton, Qt::NoButton);
        const QColor topLeftColor = canvas->color();
        if (canvas->eyedropperActive() || canvas->tool() != Tool::Brush
            || topLeftColor == QColor("#e06c75") || topLeftColor.blue() <= topLeftColor.red())
            return 37;

        sendMouse(canvas, QEvent::MouseButtonPress, {920, 520},
                  Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
        sendMouse(canvas, QEvent::MouseButtonRelease, {920, 520},
                  Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
        const QColor bottomRightColor = canvas->color();
        if (bottomRightColor == topLeftColor || bottomRightColor.red() <= bottomRightColor.blue())
            return 38;

        auto *eyeBtn = window.findChild<QToolButton *>(QStringLiteral("eyedropperButton"));
        if (!eyeBtn)
            return 39;
        eyeBtn->click();
        if (!canvas->eyedropperActive())
            return 40;
        QKeyEvent escEv(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(&window, &escEv);
        if (canvas->eyedropperActive())
            return 41;
        // Restore color before crop/export checks
        canvas->setColor(QColor("#e06c75"));
        storedSettings.setValue(QStringLiteral("annotation-color"), QStringLiteral("#e06c75"));
        storedSettings.sync();
    }

    canvas->setTool(Tool::Crop);
    sendMouse(canvas, QEvent::MouseButtonPress, {160, 120}, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, {qreal(canvas->width() + 120), qreal(canvas->height() + 90)},
              Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease,
              {qreal(canvas->width() + 120), qreal(canvas->height() + 90)},
              Qt::LeftButton, Qt::NoButton);
    const QImage cropped = canvas->renderedImage();
    if (cropped.width() >= base.width() || cropped.height() >= base.height()
        || cropped.width() < 400 || cropped.height() < 250)
        return 16;

    // Cyrillic Ctrl+Z (Undo) and Ctrl+Shift+Z (Redo)
    {
        QKeyEvent ruUndo(QEvent::KeyPress, 0x042f, Qt::ControlModifier, QStringLiteral("\u044f"));
        QCoreApplication::sendEvent(&window, &ruUndo);
        if (canvas->renderedImage() != movedResult)
            return 42;
        QKeyEvent ruRedo(QEvent::KeyPress, 0x042f, Qt::ControlModifier | Qt::ShiftModifier, QStringLiteral("\u042f"));
        QCoreApplication::sendEvent(&window, &ruRedo);
        if (canvas->renderedImage() != cropped)
            return 43;
    }

    if (!outputPath.isEmpty()) {
        if (!window.grab().save(outputPath, "PNG"))
            return 19;
        const QFileInfo info(outputPath);
        const QString pickerPath = info.absolutePath() + QLatin1Char('/')
            + info.completeBaseName() + QStringLiteral("-color.") + info.suffix();
        if (!window.colorPopupPreview().save(pickerPath, "PNG"))
            return 20;
    }

    QKeyEvent copyEvent(QEvent::KeyPress, 0x0421, Qt::ControlModifier, QStringLiteral("\u0441"));
    QCoreApplication::sendEvent(&window, &copyEvent);
    QElapsedTimer exportTimer;
    exportTimer.start();
    while (!QFileInfo::exists(savedPath) && exportTimer.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    if (window.isVisible())
        return 21;
    const QMimeData *copiedMime = QGuiApplication::clipboard()->mimeData(QClipboard::Clipboard);
    if (!copiedMime || !copiedMime->hasFormat(QStringLiteral("image/png")))
        return 17;
    const QImage copiedImage = QImage::fromData(copiedMime->data(QStringLiteral("image/png")), "PNG");
    const QImage expectedPixels = cropped.convertToFormat(QImage::Format_RGBA8888);
    if (copiedImage.isNull()
        || copiedImage.convertToFormat(QImage::Format_RGBA8888) != expectedPixels)
        return 27;
    QImageReader savedReader(savedPath);
    const QImage saved = savedReader.read();
    QFile::remove(savedPath);
    if (saved.isNull() || saved.convertToFormat(QImage::Format_RGBA8888) != expectedPixels)
        return 18;
    window.close();
    QCoreApplication::processEvents();
    return 0;
}

constexpr int kMaxImageDimension = 16384;
constexpr quint64 kMaxImagePixelBytes = 256ULL * 1024 * 1024;
constexpr qint64 kMaxStdinBytes = 128LL * 1024 * 1024;

bool validateImageBounds(const QSize &sz, QString *errOut)
{
    if (!sz.isValid())
        return true;
    if (sz.width() <= 0 || sz.height() <= 0 ||
        sz.width() > kMaxImageDimension || sz.height() > kMaxImageDimension) {
        if (errOut) {
            *errOut = QStringLiteral("Image dimensions (%1x%2) exceed the %3px limit")
                          .arg(sz.width())
                          .arg(sz.height())
                          .arg(kMaxImageDimension);
        }
        return false;
    }
    const quint64 rgbaBytes = static_cast<quint64>(sz.width()) * static_cast<quint64>(sz.height()) * 4ULL;
    if (rgbaBytes > kMaxImagePixelBytes) {
        if (errOut) {
            *errOut = QStringLiteral("Image pixel buffer exceeds 256 MiB limit");
        }
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    QImageReader::setAllocationLimit(256);
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("screenshot-editor"));
    app.setApplicationDisplayName(QStringLiteral("Screenshot Editor"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.x0arch.ScreenshotEditor"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Fast native Linux screenshot annotation editor"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({{"i", "input"}, QStringLiteral("Source image path (or '-' for stdin)"), QStringLiteral("file")});
    parser.addOption({{"c", "clipboard"}, QStringLiteral("Load source image from system clipboard")});
    parser.addOption({{"o", "output"}, QStringLiteral("Output image path for saving"), QStringLiteral("file")});
    parser.addOption({"save-after-copy", QStringLiteral("Also save to --output after copying to clipboard")});
    parser.addOption({"self-test", QStringLiteral("Verify offscreen rendering without opening a window")});
    parser.addOption({"self-test-output", QStringLiteral("Save render self-test output image"), QStringLiteral("file")});
    parser.addOption({"ui-self-test", QStringLiteral("Run UI editor self-test without manual input")});
    parser.addOption({"ui-self-test-output", QStringLiteral("Save UI self-test window snapshot"), QStringLiteral("file")});
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Source image if --input is omitted"));
    parser.process(app);

    if (parser.isSet("self-test"))
        return runSelfTest(parser.value("self-test-output"));
    if (parser.isSet("ui-self-test"))
        return runUiSelfTest(parser.value("ui-self-test-output"));

    const bool fromClipboard = parser.isSet("clipboard");
    QString inputPath = parser.value("input");
    if (!fromClipboard && inputPath.isEmpty() && !parser.positionalArguments().isEmpty())
        inputPath = parser.positionalArguments().first();
    if (!fromClipboard && inputPath.isEmpty()) {
        QTextStream(stderr) << "Missing input file. Usage: screenshot-editor --input FILE | --clipboard\n";
        return 2;
    }

    QImage image;
    QString readError;
    if (fromClipboard) {
        image = QGuiApplication::clipboard()->image(QClipboard::Clipboard);
        if (image.isNull()) {
            readError = QStringLiteral("Clipboard does not contain an image");
        } else if (!validateImageBounds(image.size(), &readError)) {
            image = QImage();
        }
        if (inputPath.isEmpty())
            inputPath = QStringLiteral("-");
    } else if (inputPath == QStringLiteral("-")) {
        QFile input;
        if (!input.open(stdin, QIODevice::ReadOnly)) {
            QTextStream(stderr) << "Failed to open standard input\n";
            return 3;
        }
        QByteArray raw;
        while (!input.atEnd()) {
            QByteArray chunk = input.read(65536);
            if (chunk.isEmpty())
                break;
            if (raw.size() + chunk.size() > kMaxStdinBytes) {
                QTextStream(stderr) << "Failed to open image: stdin stream exceeds 128 MiB limit\n";
                return 3;
            }
            raw.append(chunk);
        }
        QBuffer buf(&raw);
        buf.open(QIODevice::ReadOnly);
        QImageReader reader(&buf);
        reader.setAutoTransform(true);
        if (!validateImageBounds(reader.size(), &readError)) {
            QTextStream(stderr) << "Failed to open image: " << readError << '\n';
            return 3;
        }
        image = reader.read();
        if (readError.isEmpty())
            readError = reader.errorString();
    } else {
        QImageReader reader(inputPath);
        reader.setAutoTransform(true);
        if (!validateImageBounds(reader.size(), &readError)) {
            QTextStream(stderr) << "Failed to open image: " << readError << '\n';
            return 3;
        }
        image = reader.read();
        if (readError.isEmpty())
            readError = reader.errorString();
    }
    if (!image.isNull() && !validateImageBounds(image.size(), &readError))
        image = QImage();
    if (image.isNull()) {
        QTextStream(stderr) << "Failed to open image: " << readError << '\n';
        return 3;
    }

    EditorWindow window(image, resolveOutputPath(inputPath, parser.value("output")),
                        parser.isSet("save-after-copy"));
    window.show();
    return app.exec();
}
