#include "editorwindow.h"
#include "canvas.h"
#include "colorpicker.h"
#include "export.h"
#include "tools.h"
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QEventLoop>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMimeData>
#include <QScreen>
#include <QSlider>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <optional>
#include <utility>

EditorWindow::EditorWindow(QImage image, QString outputPath, bool saveAfterCopy)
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
    fillButton_->setIconSize(QSize(toolbarIconSize, toolbarIconSize));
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
        if (tool == Tool::Brush || tool == Tool::Line || tool == Tool::Text || tool == Tool::Blur)
            center->addSpacing(8);
        auto *action = new QAction(toolIcon(tool), toolName(tool), this);
        action->setCheckable(true);
        action->setData(static_cast<int>(tool));
        action->setToolTip(QStringLiteral("%1 (%2)").arg(toolName(tool), toolShortcut(tool)));
        toolGroup_->addAction(action);
        auto *button = new QToolButton;
        button->setDefaultAction(action);
        button->setIconSize(QSize(toolbarIconSize, toolbarIconSize));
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
    right->setSpacing(3);
    right->addStretch(1);
    auto addButton = [right](EditorAction action, const QString &name, const QString &tip) {
        auto *button = new QToolButton;
        button->setObjectName(name);
        button->setIcon(actionIcon(action));
        button->setIconSize(QSize(toolbarIconSize, toolbarIconSize));
        button->setProperty("toolButton", true);
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        right->addWidget(button);
        return button;
    };
    auto *undo = addButton(EditorAction::Undo, QStringLiteral("undoButton"), QStringLiteral("Undo (Ctrl+Z)"));
    auto *redo = addButton(EditorAction::Redo, QStringLiteral("redoButton"), QStringLiteral("Redo (Ctrl+Shift+Z)"));
    right->addSpacing(8);
    auto *copy = addButton(EditorAction::Copy, QStringLiteral("copyButton"),
                           saveAfterCopy_ ? QStringLiteral("Copy and save (Ctrl+C)")
                                          : QStringLiteral("Copy (Ctrl+C)"));
    auto *save = addButton(EditorAction::Save, QStringLiteral("saveButton"), QStringLiteral("Save (Enter)"));
    right->addSpacing(8);
    auto *closeButton = addButton(EditorAction::Close, QStringLiteral("closeButton"), QStringLiteral("Close (Esc)"));

    connect(undo, &QToolButton::clicked, canvas_, &Canvas::undo);
    connect(redo, &QToolButton::clicked, canvas_, &Canvas::redo);
    connect(copy, &QToolButton::clicked, this, &EditorWindow::copyImage);
    connect(save, &QToolButton::clicked, this, &EditorWindow::saveImage);
    connect(closeButton, &QToolButton::clicked, this, &QWidget::close);
    canvas_->historyChanged = [this, undo, redo] {
        undo->setEnabled(canvas_->canUndo());
        redo->setEnabled(canvas_->canRedo());
    };
    canvas_->historyChanged();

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
        QToolButton {
            background: transparent;
            color: #d7d7d7;
            border: 0;
            border-radius: 10px;
            min-height: 30px;
            padding: 2px 9px;
        }
        QToolButton[toolButton="true"] { min-width: 32px; padding: 2px; }
        QToolButton:enabled:hover {
            background: rgba(255, 255, 255, 31);
            color: #ededed;
        }
        QToolButton:checked {
            background: rgba(255, 255, 255, 41);
            color: #ededed;
        }
        QToolButton:pressed { background: rgba(255, 255, 255, 51); }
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

QPixmap EditorWindow::colorPopupPreview()
{
    colorPopup_->showFor(colorButton_, canvas_->color());
    QCoreApplication::processEvents();
    const QPixmap preview = colorPopup_->grab();
    colorPopup_->hide();
    return preview;
}

void EditorWindow::keyPressEvent(QKeyEvent *event)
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

void EditorWindow::selectTool(Tool tool)
{
    QAction *action = toolActions_.value(static_cast<int>(tool));
    if (action && !action->isChecked())
        action->setChecked(true);
    canvas_->setTool(tool);
    fillButton_->setVisible(tool == Tool::Rectangle || tool == Tool::Ellipse);
}

void EditorWindow::showToast(const QString &message)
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

void EditorWindow::restoreAfterFailedExport()
{
    exporting_ = false;
    show();
    raise();
    activateWindow();
}

void EditorWindow::exportImage(bool copy)
{
    if (exporting_)
        return;
    const bool save = !copy || saveAfterCopy_;
    QString path = outputPath_;
    if (save && path.isEmpty()) {
        QFileDialog dialog(this, QStringLiteral("Save screenshot"));
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix(QStringLiteral("png"));
        dialog.setNameFilter(QStringLiteral("Images (*.png *.jpg *.jpeg *.webp)"));
        dialog.selectFile(QStringLiteral("screenshot.png"));
        if (dialog.exec() != QDialog::Accepted)
            return;
        path = dialog.selectedFiles().value(0);
        if (path.isEmpty())
            return;
    }
    exporting_ = true;
    const QImage image = canvas_->renderedImage();
    hide();
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

    // Keep encoding and helper I/O off the GUI thread.
    const QString platform = QGuiApplication::platformName();
    auto *watcher = new QFutureWatcher<EncodedImage>(this);
    connect(watcher, &QFutureWatcher<EncodedImage>::finished, this, [this, watcher, image, copy, save, path] {
        const auto result = watcher->result();
        const QByteArray &png = result.png;
        watcher->deleteLater();
        if (copy && !result.handedOff) {
            if (!png.isEmpty()) {
                auto *mime = new QMimeData;
                mime->setData(QStringLiteral("image/png"), png);
                QGuiApplication::clipboard()->setMimeData(mime, QClipboard::Clipboard);
            } else {
                QGuiApplication::clipboard()->setImage(image, QClipboard::Clipboard);
            }
        }
        QString error;
        if (save && !savePreparedImage(path, image, png, &error)) {
            restoreAfterFailedExport();
            showToast(copy ? QStringLiteral("Copied, but failed to save file") : error);
            return;
        }
        QTimer::singleShot(copy && !result.handedOff ? 220 : 0, qApp, &QCoreApplication::quit);
    });
    watcher->setFuture(QtConcurrent::run([image, copy, platform] {
        return prepareImage(image, copy, platform);
    }));
}
