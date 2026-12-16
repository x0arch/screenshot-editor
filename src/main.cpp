#include "editorwindow.h"
#include "export.h"
#include "selftest.h"
#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QCommandLineParser>
#include <QFile>
#include <QImageReader>
#include <QTextStream>

namespace {

constexpr int kMaxImageDimension = 16384;
constexpr quint64 kMaxImagePixelBytes = 256ULL * 1024 * 1024;
constexpr qint64 kMaxStdinBytes = 128LL * 1024 * 1024;

bool validateImageBounds(const QSize &sz, QString *errOut)
{
    if (!sz.isValid())
        return true;
    if (sz.width() <= 0 || sz.height() <= 0 ||
        sz.width() > kMaxImageDimension || sz.height() > kMaxImageDimension) {
        if (errOut) {
            *errOut = QStringLiteral("Image dimensions (%1x%2) exceed the %3px limit")
                          .arg(sz.width())
                          .arg(sz.height())
                          .arg(kMaxImageDimension);
        }
        return false;
    }
    const quint64 rgbaBytes = static_cast<quint64>(sz.width()) * static_cast<quint64>(sz.height()) * 4ULL;
    if (rgbaBytes > kMaxImagePixelBytes) {
        if (errOut) {
            *errOut = QStringLiteral("Image pixel buffer exceeds 256 MiB limit");
        }
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    QImageReader::setAllocationLimit(256);
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("screenshot-editor"));
    app.setApplicationDisplayName(QStringLiteral("Screenshot Editor"));
    app.setApplicationVersion(QStringLiteral("0.1.1"));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.x0arch.ScreenshotEditor"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Fast native Linux screenshot annotation editor"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({{"i", "input"}, QStringLiteral("Source image path (or '-' for stdin)"), QStringLiteral("file")});
    parser.addOption({{"c", "clipboard"}, QStringLiteral("Load source image from system clipboard")});
    parser.addOption({{"o", "output"}, QStringLiteral("Output image path for saving"), QStringLiteral("file")});
    parser.addOption({"save-after-copy", QStringLiteral("Also save to --output after copying to clipboard")});
    parser.addOption({"self-test", QStringLiteral("Verify offscreen rendering without opening a window")});
    parser.addOption({"self-test-output", QStringLiteral("Save render self-test output image"), QStringLiteral("file")});
    parser.addOption({"ui-self-test", QStringLiteral("Run UI editor self-test without manual input")});
    parser.addOption({"ui-self-test-output", QStringLiteral("Save UI self-test window snapshot"), QStringLiteral("file")});
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Source image if --input is omitted"));
    parser.process(app);

    if (parser.isSet("self-test"))
        return runSelfTest(parser.value("self-test-output"));
    if (parser.isSet("ui-self-test"))
        return runUiSelfTest(parser.value("ui-self-test-output"));

    const bool fromClipboard = parser.isSet("clipboard");
    QString inputPath = parser.value("input");
    if (!fromClipboard && inputPath.isEmpty() && !parser.positionalArguments().isEmpty())
        inputPath = parser.positionalArguments().first();
    if (!fromClipboard && inputPath.isEmpty()) {
        QTextStream(stderr) << "Missing input file. Usage: screenshot-editor --input FILE | --clipboard\n";
        return 2;
    }

    QImage image;
    QString readError;
    if (fromClipboard) {
        image = QGuiApplication::clipboard()->image(QClipboard::Clipboard);
        if (image.isNull()) {
            readError = QStringLiteral("Clipboard does not contain an image");
        } else if (!validateImageBounds(image.size(), &readError)) {
            image = QImage();
        }
        if (inputPath.isEmpty())
            inputPath = QStringLiteral("-");
    } else if (inputPath == QStringLiteral("-")) {
        QFile input;
        if (!input.open(stdin, QIODevice::ReadOnly)) {
            QTextStream(stderr) << "Failed to open standard input\n";
            return 3;
        }
        QByteArray raw;
        while (!input.atEnd()) {
            QByteArray chunk = input.read(65536);
            if (chunk.isEmpty())
                break;
            if (raw.size() + chunk.size() > kMaxStdinBytes) {
                QTextStream(stderr) << "Failed to open image: stdin stream exceeds 128 MiB limit\n";
                return 3;
            }
            raw.append(chunk);
        }
        QBuffer buf(&raw);
        buf.open(QIODevice::ReadOnly);
        QImageReader reader(&buf);
        reader.setAutoTransform(true);
        if (!validateImageBounds(reader.size(), &readError)) {
            QTextStream(stderr) << "Failed to open image: " << readError << '\n';
            return 3;
        }
        image = reader.read();
        if (readError.isEmpty())
            readError = reader.errorString();
    } else {
        QImageReader reader(inputPath);
        reader.setAutoTransform(true);
        if (!validateImageBounds(reader.size(), &readError)) {
            QTextStream(stderr) << "Failed to open image: " << readError << '\n';
            return 3;
        }
        image = reader.read();
        if (readError.isEmpty())
            readError = reader.errorString();
    }
    if (!image.isNull() && !validateImageBounds(image.size(), &readError))
        image = QImage();
    if (image.isNull()) {
        QTextStream(stderr) << "Failed to open image: " << readError << '\n';
        return 3;
    }

    EditorWindow window(image, resolveOutputPath(inputPath, parser.value("output")),
                        parser.isSet("save-after-copy"));
    window.show();
    return app.exec();
}
