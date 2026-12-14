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

QIcon toolIcon(Tool tool)
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor("#d7d7d7"), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    const QRectF box(10, 10, 28, 28);

    switch (tool) {
    case Tool::Pointer: {
        QPainterPath path;
        path.moveTo(10, 7);
        path.lineTo(38, 28);
        path.lineTo(27, 30);
        path.lineTo(22, 41);
        path.lineTo(17, 38);
        path.lineTo(21, 29);
        path.lineTo(10, 25);
        path.closeSubpath();
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#d7d7d7"));
        painter.drawPath(path);
        break;
    }
    case Tool::Crop:
        painter.drawLine(13, 8, 13, 34);
        painter.drawLine(13, 34, 39, 34);
        painter.drawLine(8, 14, 34, 14);
        painter.drawLine(34, 14, 34, 40);
        break;
    case Tool::Brush: {
        QPainterPath pencil;
        pencil.moveTo(10, 38);
        pencil.lineTo(14, 29);
        pencil.lineTo(31, 12);
        pencil.lineTo(37, 18);
        pencil.lineTo(20, 35);
        pencil.closeSubpath();
        painter.setBrush(QColor(215, 215, 215, 70));
        painter.drawPath(pencil);
        painter.drawLine(31, 12, 37, 18);
        break;
    }
    case Tool::Highlight:
        pen.setWidthF(7.5);
        pen.setColor(QColor(215, 215, 215, 150));
        pen.setCapStyle(Qt::FlatCap);
        painter.setPen(pen);
        painter.drawLine(12, 36, 36, 12);
        pen.setWidthF(2.2);
        pen.setColor(QColor("#d7d7d7"));
        painter.setPen(pen);
        painter.drawLine(9, 39, 16, 32);
        break;
    case Tool::Line:
        painter.drawLine(11, 37, 37, 11);
        break;
    case Tool::Arrow:
        painter.drawLine(11, 37, 37, 11);
        painter.drawLine(37, 11, 27, 13);
        painter.drawLine(37, 11, 35, 21);
        break;
    case Tool::Rectangle:
        painter.drawRoundedRect(box, 3, 3);
        break;
    case Tool::Ellipse:
        painter.drawEllipse(box);
        break;
    case Tool::Text: {
        QFont font = makeUiFont();
        font.setPixelSize(31);
        font.setBold(true);
        painter.setFont(font);
        painter.drawText(QRectF(5, 4, 38, 39), Qt::AlignCenter, QStringLiteral("T"));
        break;
    }
    case Tool::Marker:
        painter.setBrush(QColor("#d7d7d7"));
        painter.drawEllipse(box);
        painter.setPen(QColor("#202020"));
        painter.drawText(box, Qt::AlignCenter, QStringLiteral("1"));
        break;
    case Tool::Blur:
        for (int radius : {5, 10, 15})
            painter.drawEllipse(QPointF(24, 24), radius, radius);
        break;
    case Tool::Pixelate:
        pen.setWidthF(2.4);
        painter.setPen(pen);
        for (int y = 11; y <= 29; y += 9)
            for (int x = 11; x <= 29; x += 9)
                painter.drawRect(QRectF(x, y, 7, 7));
        break;
    }
    return QIcon(pixmap);
}

QIcon fillIcon()
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRectF shape(10, 10, 28, 28);
    painter.setPen(QPen(QColor("#d7d7d7"), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(shape, 4, 4);
    painter.setClipRect(QRectF(9, 24, 30, 15));
    painter.fillRect(shape, QColor(215, 215, 215, 150));
    return QIcon(pixmap);
}

QIcon eyedropperIcon()
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor("#d7d7d7"), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    // Bulb and collar (top-right)
    QPainterPath bulb;
    bulb.moveTo(27, 17);
    bulb.lineTo(33, 11);
    bulb.quadTo(37, 9, 39, 11);
    bulb.quadTo(41, 13, 39, 17);
    bulb.lineTo(33, 23);
    painter.setBrush(QColor(215, 215, 215, 70));
    painter.drawPath(bulb);
    painter.drawLine(QPointF(24, 14), QPointF(34, 24));

    // Pipette body and tip (bottom-left)
    QPainterPath tube;
    tube.moveTo(26, 18);
    tube.lineTo(13, 31);
    tube.lineTo(10, 38);
    tube.lineTo(17, 35);
    tube.lineTo(30, 22);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(tube);
    return QIcon(pixmap);
}
