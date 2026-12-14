#pragma once

#include <QHash>
#include <QImage>
#include <QMainWindow>
#include <QSettings>

enum class Tool;
class Canvas;
class ColorPopup;
class ColorSwatchButton;
class QActionGroup;
class QLabel;
class QPushButton;
class QSlider;
class QToolButton;

class EditorWindow final : public QMainWindow {
public:
    EditorWindow(QImage image, QString outputPath, bool saveAfterCopy);
    QPixmap colorPopupPreview();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void selectTool(Tool tool);
    void showToast(const QString &message);
    void restoreAfterFailedExport();
    void exportImage(bool copy);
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
