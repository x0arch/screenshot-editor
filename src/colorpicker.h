#pragma once

#include <QColor>
#include <QDialog>
#include <QToolButton>
#include <functional>

class ColorPlane;
class HueBar;
class QLabel;

class ColorSwatchButton final : public QToolButton {
public:
    explicit ColorSwatchButton(QWidget *parent = nullptr);
    void setColor(const QColor &color);
    QColor color() const { return color_; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QColor color_ = QColor("#e06c75");
};

class ColorPopup final : public QDialog {
public:
    explicit ColorPopup(QWidget *parent = nullptr);

    std::function<void(const QColor &)> colorSelected;
    std::function<void()> eyedropperRequested;
    void showFor(QWidget *anchor, const QColor &color);

private:
    void applyColor(const QColor &color, bool notify);
    void updatePresentation(const QColor &color);

    ColorPlane *plane_ = nullptr;
    HueBar *hue_ = nullptr;
    ColorSwatchButton *preview_ = nullptr;
    QLabel *hex_ = nullptr;
    QToolButton *eyedropperButton_ = nullptr;
};
