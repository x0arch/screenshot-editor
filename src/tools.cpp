#include "tools.h"
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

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

namespace {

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

} // namespace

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

namespace {

// Keep the strokes on the same 22-unit grid at normal and HiDPI sizes.
QIcon makeIcon(const QPainterPath &path, int size = toolbarIconSize, Qt::BrushStyle fill = Qt::NoBrush)
{
    QIcon icon;
    for (qreal scale : {1.0, 1.25, 1.5, 2.0, 3.0}) {
        const int pixels = qRound(size * scale);
        QPixmap pixmap(pixels, pixels);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(pixels / 22.0, pixels / 22.0);
        const QColor ink("#dedede");
        painter.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(QBrush(ink, fill));
        painter.drawPath(path);
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

} // namespace

QIcon actionIcon(EditorAction action)
{
    QPainterPath path;
    switch (action) {
    case EditorAction::Undo:
    case EditorAction::Redo:
        path.moveTo(8, 4);
        path.lineTo(3, 9);
        path.lineTo(8, 14);
        path.moveTo(3, 9);
        path.lineTo(13, 9);
        path.quadTo(19, 9, 19, 15);
        path.lineTo(19, 18);
        if (action == EditorAction::Redo)
            path = QTransform().translate(22, 0).scale(-1, 1).map(path);
        break;
    case EditorAction::Copy:
        path.addRoundedRect(QRectF(8, 8, 11, 11), 2.5, 2.5);
        path.moveTo(3, 14);
        path.lineTo(3, 5.5);
        path.quadTo(3, 3, 5.5, 3);
        path.lineTo(14, 3);
        break;
    case EditorAction::Save:
        path.moveTo(11, 3);
        path.lineTo(11, 14);
        path.moveTo(6.5, 9.5);
        path.lineTo(11, 14);
        path.lineTo(15.5, 9.5);
        path.moveTo(3, 15);
        path.lineTo(3, 17);
        path.quadTo(3, 19, 5, 19);
        path.lineTo(17, 19);
        path.quadTo(19, 19, 19, 17);
        path.lineTo(19, 15);
        break;
    case EditorAction::Close:
        path.moveTo(5, 5);
        path.lineTo(17, 17);
        path.moveTo(17, 5);
        path.lineTo(5, 17);
        break;
    }
    QIcon icon = makeIcon(path);
    if (action == EditorAction::Undo || action == EditorAction::Redo) {
        for (const QSize &size : icon.availableSizes()) {
            QPixmap disabled = icon.pixmap(size, 1.0);
            QPainter painter(&disabled);
            painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            painter.fillRect(disabled.rect(), QColor(0, 0, 0, 96));
            painter.end();
            icon.addPixmap(disabled, QIcon::Disabled);
        }
    }
    return icon;
}

QIcon toolIcon(Tool tool)
{
    QPainterPath path;
    switch (tool) {
    case Tool::Pointer:
        path.moveTo(3, 3);
        path.lineTo(19, 9.5);
        path.lineTo(12.5, 11.5);
        path.quadTo(11.8, 11.8, 11.5, 12.5);
        path.lineTo(9.5, 19);
        path.closeSubpath();
        return makeIcon(path, toolbarIconSize, Qt::SolidPattern);
    case Tool::Crop:
        path.moveTo(6, 3);
        path.lineTo(6, 13);
        path.quadTo(6, 16, 9, 16);
        path.lineTo(19, 16);
        path.moveTo(3, 6);
        path.lineTo(13, 6);
        path.quadTo(16, 6, 16, 9);
        path.lineTo(16, 19);
        break;
    case Tool::Brush:
        path.moveTo(3, 19);
        path.lineTo(4, 15);
        path.lineTo(12.5, 6.5);
        path.lineTo(15.5, 9.5);
        path.lineTo(7, 18);
        path.closeSubpath();
        path.moveTo(15, 4);
        path.lineTo(15.5, 3.5);
        path.quadTo(17, 2, 18.5, 3.5);
        path.quadTo(20, 5, 18.5, 6.5);
        path.lineTo(18, 7);
        path.closeSubpath();
        return makeIcon(path, toolbarIconSize, Qt::SolidPattern);
    case Tool::Highlight:
        path.moveTo(14.5, 3);
        path.lineTo(19, 7.5);
        path.lineTo(11.5, 15);
        path.lineTo(7, 10.5);
        path.closeSubpath();
        path.moveTo(8, 11.5);
        path.lineTo(4.5, 15);
        path.lineTo(8.5, 15);
        path.lineTo(10, 13.5);
        path.closeSubpath();
        path.moveTo(3, 19);
        path.lineTo(19, 19);
        return makeIcon(path, toolbarIconSize, Qt::SolidPattern);
    case Tool::Line:
        path.moveTo(3, 19);
        path.lineTo(19, 3);
        break;
    case Tool::Arrow:
        path.moveTo(3, 19);
        path.lineTo(18.5, 3.5);
        path.moveTo(8, 3);
        path.lineTo(17.5, 3);
        path.quadTo(19, 3, 19, 4.5);
        path.lineTo(19, 14);
        break;
    case Tool::Rectangle:
        path.addRoundedRect(QRectF(3, 3, 16, 16), 3.5, 3.5);
        break;
    case Tool::Ellipse:
        path.addEllipse(QRectF(3, 3, 16, 16));
        break;
    case Tool::Text:
        path.moveTo(3, 6);
        path.lineTo(3, 4.5);
        path.quadTo(3, 3, 4.5, 3);
        path.lineTo(17.5, 3);
        path.quadTo(19, 3, 19, 4.5);
        path.lineTo(19, 6);
        path.moveTo(11, 3);
        path.lineTo(11, 19);
        path.moveTo(8, 19);
        path.lineTo(14, 19);
        break;
    case Tool::Marker:
        path.addEllipse(QRectF(3, 3, 16, 16));
        path.moveTo(9, 9);
        path.lineTo(11.5, 7.5);
        path.lineTo(11.5, 14.5);
        break;
    case Tool::Blur:
        path.moveTo(11, 3);
        path.cubicTo(8, 6, 3, 9, 3, 13);
        path.cubicTo(3, 21, 19, 21, 19, 13);
        path.cubicTo(19, 9, 14, 6, 11, 3);
        path.closeSubpath();
        path.moveTo(8, 13);
        path.quadTo(8, 15, 10, 15.5);
        break;
    case Tool::Pixelate:
        for (int y : {3, 13})
            for (int x : {3, 13})
                path.addRoundedRect(QRectF(x, y, 6, 6), 1.6, 1.6);
        break;
    }
    return makeIcon(path);
}

QIcon fillIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(3, 3, 16, 16), 3.5, 3.5);
    path.moveTo(3, 11);
    path.lineTo(19, 11);
    path.moveTo(4, 15);
    path.lineTo(8, 11);
    path.moveTo(6, 19);
    path.lineTo(14, 11);
    path.moveTo(12, 19);
    path.lineTo(19, 12);
    return makeIcon(path);
}

QIcon eyedropperIcon()
{
    QPainterPath path;
    path.moveTo(3, 19);
    path.lineTo(4, 15);
    path.lineTo(12, 7);
    path.lineTo(15, 10);
    path.lineTo(7, 18);
    path.closeSubpath();
    path.moveTo(10, 5);
    path.lineTo(17, 12);
    path.moveTo(12, 7);
    path.lineTo(15, 4);
    path.cubicTo(17.5, 1.5, 20.5, 4.5, 18, 7);
    path.lineTo(15, 10);
    return makeIcon(path, 18);
}
