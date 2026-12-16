#include "selftest.h"
#include "canvas.h"
#include "editorwindow.h"
#include "export.h"
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QSlider>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>
#include <cmath>

int runSelfTest(const QString &outputPath)
{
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
    for (const Annotation &shape : {rectangle, ellipse}) {
        const QPoint center = shape.rect.center().toPoint();
        const QPoint edge(center.x(), qRound(shape.rect.top()));
        if (result.pixelColor(center) != shape.color || result.pixelColor(edge) != shape.color)
            return 4;

        Annotation outline = shape;
        outline.filled = false;
        const QImage unfilled = renderDocument({base, {outline}});
        if (unfilled.pixelColor(center) != base.pixelColor(center)
            || unfilled.pixelColor(edge) != shape.color)
            return 5;
    }
    if (!outputPath.isEmpty() && !result.save(outputPath, "PNG"))
        return 3;
    return 0;
}

static void sendMouse(QWidget *widget, QEvent::Type type, const QPointF &position,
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

    auto *undo = window.findChild<QToolButton *>(QStringLiteral("undoButton"));
    auto *redo = window.findChild<QToolButton *>(QStringLiteral("redoButton"));
    if (!undo || !redo || undo->isEnabled() || redo->isEnabled())
        return 44;
    const QImage initial = canvas->renderedImage();
    canvas->setTool(Tool::Rectangle);
    sendMouse(canvas, QEvent::MouseButtonPress, {220, 170}, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, {520, 360}, Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, {520, 360}, Qt::LeftButton, Qt::NoButton);
    const QImage rectangleResult = canvas->renderedImage();
    if (!undo->isEnabled() || redo->isEnabled() || rectangleResult == initial)
        return 11;

    undo->click();
    if (canvas->renderedImage() != initial || !redo->isEnabled() || undo->isEnabled())
        return 12;
    redo->click();
    if (canvas->renderedImage() != rectangleResult || !undo->isEnabled() || redo->isEnabled())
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
