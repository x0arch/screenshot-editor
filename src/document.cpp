#include "document.h"
#include <QFontMetricsF>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

QFont makeUiFont()
{
    QFont font;
    font.setFamilies({QStringLiteral("Inter"), QStringLiteral("Cantarell"),
                      QStringLiteral("Noto Sans"), QStringLiteral("Sans Serif")});
    return font;
}

static QFont annotationFont(const Annotation &annotation)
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

static QPainterPath smoothPath(const QVector<QPointF> &points)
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

QImage renderDocument(const Document &document, int skipIndex)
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

static qreal pointSegmentDistance(const QPointF &point, const QPointF &a, const QPointF &b)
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
