#pragma once

#include "document.h"
#include <QPlainTextEdit>
#include <QWidget>
#include <functional>
#include <optional>

class Canvas final : public QWidget {
public:
    explicit Canvas(QImage image, QWidget *parent = nullptr);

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
    std::optional<Annotation> lastAnnotationForTest() const;
    void setTool(Tool tool);
    void setEyedropperActive(bool active);
    void setColor(const QColor &color);
    void setStrokeWidth(qreal width);
    void applyStrokeWidthToSelection();
    void setFillShapes(bool enabled);
    QImage renderedImage();
    void undo();
    void redo();
    void deleteSelection();
    bool cancelTransient();
    void zoomBy(qreal factor, const QPointF &anchor = {});
    void resetView();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    QCursor desiredCursor() const;
    bool pickColorAtWidgetPos(const QPointF &position);
    qreal fitScale() const;
    qreal displayScale() const { return fitScale() * zoom_; }

    QRectF imageRect() const;
    QPointF widgetToImage(const QPointF &point, bool clamp) const;
    QPointF imageToWidget(const QPointF &point) const;
    QPointF snappedLinePoint(const QPointF &start, const QPointF &raw) const;
    QPointF squarePoint(const QPointF &start, const QPointF &raw) const;
    void updatePreviewPoint(const QPointF &raw, Qt::KeyboardModifiers modifiers);
    void rebuildCache();
    void pushUndo(const Document &before);
    void notifyChanged();
    void addAnnotation(const Annotation &annotation);
    void applyCrop(const QRectF &requested);
    int nextMarkerNumber() const;
    void beginText(const QPointF &imagePoint);
    void positionTextEditor();
    void finishText(bool accept);
    void drawPreview(QPainter &painter, const Annotation &annotation);
    void drawSelection(QPainter &painter, const QRectF &imageBounds);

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
