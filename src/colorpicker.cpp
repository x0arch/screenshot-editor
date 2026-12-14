#include "colorpicker.h"
#include "tools.h"
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

ColorSwatchButton::ColorSwatchButton(QWidget *parent)
    : QToolButton(parent)
{
    setCursor(Qt::PointingHandCursor);
    setFixedSize(34, 34);
    setToolTip(QStringLiteral("Color"));
}

void ColorSwatchButton::setColor(const QColor &color)
{
    color_ = color;
    update();
}

void ColorSwatchButton::paintEvent(QPaintEvent *)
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

ColorPopup::ColorPopup(QWidget *parent)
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

void ColorPopup::showFor(QWidget *anchor, const QColor &color)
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

void ColorPopup::applyColor(const QColor &color, bool notify)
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

void ColorPopup::updatePresentation(const QColor &color)
{
    preview_->setColor(color);
    hex_->setText(color.name().toUpper());
}
