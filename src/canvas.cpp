#include "canvas.h"
#include <QCursor>
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <utility>

Canvas::Canvas(QImage image, QWidget *parent)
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

std::optional<Annotation> Canvas::lastAnnotationForTest() const
{
    if (document_.annotations.isEmpty())
        return std::nullopt;
    return document_.annotations.constLast();
}

void Canvas::setTool(Tool tool)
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

void Canvas::setEyedropperActive(bool active)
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

void Canvas::setColor(const QColor &color)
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

void Canvas::setStrokeWidth(qreal width)
{
    strokeWidth_ = std::clamp(width, 1.0, 30.0);
    update();
}

void Canvas::applyStrokeWidthToSelection()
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

void Canvas::setFillShapes(bool enabled)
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

QImage Canvas::renderedImage()
{
    finishText(true);
    if (cache_.isNull())
        rebuildCache();
    return cache_;
}

void Canvas::undo()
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

void Canvas::redo()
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

void Canvas::deleteSelection()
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

bool Canvas::cancelTransient()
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

void Canvas::zoomBy(qreal factor, const QPointF &anchor)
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

void Canvas::resetView()
{
    zoom_ = 1.0;
    pan_ = {};
    update();
}

void Canvas::paintEvent(QPaintEvent *)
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

void Canvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (textEditor_->isVisible())
        positionTextEditor();
}

void Canvas::mousePressEvent(QMouseEvent *event)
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

void Canvas::mouseMoveEvent(QMouseEvent *event)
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

void Canvas::mouseReleaseEvent(QMouseEvent *event)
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

void Canvas::wheelEvent(QWheelEvent *event)
{
    const qreal factor = event->angleDelta().y() > 0 ? 1.12 : 1.0 / 1.12;
    zoomBy(factor, event->position());
    event->accept();
}

void Canvas::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        spaceHeld_ = true;
        setCursor(desiredCursor());
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void Canvas::keyReleaseEvent(QKeyEvent *event)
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

bool Canvas::eventFilter(QObject *object, QEvent *event)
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

QCursor Canvas::desiredCursor() const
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

bool Canvas::pickColorAtWidgetPos(const QPointF &position)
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

qreal Canvas::fitScale() const
{
    if (document_.base.isNull())
        return 1.0;
    const QSizeF room(std::max(1, width() - 28), std::max(1, height() - 28));
    return std::min(room.width() / document_.base.width(), room.height() / document_.base.height());
}

QRectF Canvas::imageRect() const
{
    const qreal scale = displayScale();
    const QSizeF size(document_.base.width() * scale, document_.base.height() * scale);
    return QRectF(QPointF((width() - size.width()) / 2.0, (height() - size.height()) / 2.0) + pan_, size);
}

QPointF Canvas::widgetToImage(const QPointF &point, bool clamp) const
{
    const QRectF target = imageRect();
    QPointF result = (point - target.topLeft()) / displayScale();
    if (clamp) {
        result.setX(std::clamp(result.x(), 0.0, qreal(document_.base.width() - 1)));
        result.setY(std::clamp(result.y(), 0.0, qreal(document_.base.height() - 1)));
    }
    return result;
}

QPointF Canvas::imageToWidget(const QPointF &point) const
{
    return imageRect().topLeft() + point * displayScale();
}

QPointF Canvas::snappedLinePoint(const QPointF &start, const QPointF &raw) const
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

QPointF Canvas::squarePoint(const QPointF &start, const QPointF &raw) const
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

void Canvas::updatePreviewPoint(const QPointF &raw, Qt::KeyboardModifiers modifiers)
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

void Canvas::rebuildCache()
{
    cache_ = renderDocument(document_);
    update();
}

void Canvas::pushUndo(const Document &before)
{
    undo_.append(before);
    if (undo_.size() > 60)
        undo_.removeFirst();
    redo_.clear();
}

void Canvas::notifyChanged()
{
    if (historyChanged)
        historyChanged();
}

void Canvas::addAnnotation(const Annotation &annotation)
{
    pushUndo(document_);
    document_.annotations.append(annotation);
    selected_ = -1;
    rebuildCache();
    notifyChanged();
}

void Canvas::applyCrop(const QRectF &requested)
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

int Canvas::nextMarkerNumber() const
{
    int largest = 0;
    for (const Annotation &annotation : document_.annotations) {
        if (annotation.type == Tool::Marker)
            largest = std::max(largest, annotation.number);
    }
    return largest + 1;
}

void Canvas::beginText(const QPointF &imagePoint)
{
    textPosition_ = imagePoint;
    textEditor_->clear();
    positionTextEditor();
    textEditor_->show();
    textEditor_->raise();
    textEditor_->setFocus(Qt::MouseFocusReason);
}

void Canvas::positionTextEditor()
{
    const QPointF widgetPoint = imageToWidget(textPosition_);
    const int editorWidth = std::min(360, std::max(180, width() - 24));
    const int editorHeight = 112;
    const int x = std::clamp(qRound(widgetPoint.x()), 12, std::max(12, width() - editorWidth - 12));
    const int y = std::clamp(qRound(widgetPoint.y()), 12, std::max(12, height() - editorHeight - 12));
    textEditor_->setGeometry(x, y, editorWidth, editorHeight);
}

void Canvas::finishText(bool accept)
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

void Canvas::drawPreview(QPainter &painter, const Annotation &annotation)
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

void Canvas::drawSelection(QPainter &painter, const QRectF &imageBounds)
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
