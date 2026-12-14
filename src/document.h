#pragma once

#include <QColor>
#include <QFont>
#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>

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

QFont makeUiFont();
QRectF textBounds(const QPointF &position, const QString &text, qreal width);
QRectF annotationBounds(const Annotation &annotation);
QColor filledShapeBorderColor(const QColor &base);
QColor filledShapeBackgroundColor(const QColor &base);
void drawVectorAnnotation(QPainter &painter, const Annotation &annotation);
void applyEffect(QImage &image, const Annotation &annotation);
QImage renderDocument(const Document &document, int skipIndex = -1);
void translateAnnotation(Annotation &annotation, const QPointF &delta);
bool hitAnnotation(const Annotation &annotation, const QPointF &point, qreal tolerance);
