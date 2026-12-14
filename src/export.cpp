#include "export.h"

#include <QDir>
#include <QFileInfo>
#include <QImageWriter>
#include <QProcess>
#include <QSaveFile>
#include <cstring>
#include <limits>
#include <zlib.h>

namespace {

void appendBigEndian32(QByteArray &target, quint32 value)
{
    const char bytes[] = {
        char((value >> 24) & 0xff),
        char((value >> 16) & 0xff),
        char((value >> 8) & 0xff),
        char(value & 0xff),
    };
    target.append(bytes, 4);
}

void appendPngChunk(QByteArray &target, const char type[4], const QByteArray &data)
{
    appendBigEndian32(target, quint32(data.size()));
    target.append(type, 4);
    target.append(data);
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, reinterpret_cast<const Bytef *>(type), 4);
    crc = crc32(crc, reinterpret_cast<const Bytef *>(data.constData()), uInt(data.size()));
    appendBigEndian32(target, quint32(crc));
}

QByteArray encodePng(const QImage &image, QString *error)
{
    if (image.isNull() || image.width() <= 0 || image.height() <= 0) {
        if (error)
            *error = QStringLiteral("Empty image");
        return {};
    }

    const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
    const qint64 rowBytes = qint64(rgba.width()) * 4;
    const qint64 rawSize = (rowBytes + 1) * rgba.height();
    if (rawSize <= 0 || rawSize > std::numeric_limits<int>::max()) {
        if (error)
            *error = QStringLiteral("Image too large for PNG");
        return {};
    }

    QByteArray raw;
    raw.resize(int(rawSize));
    char *destination = raw.data();
    for (int y = 0; y < rgba.height(); ++y) {
        *destination++ = 0; // PNG filter: None
        std::memcpy(destination, rgba.constScanLine(y), size_t(rowBytes));
        destination += rowBytes;
    }

    QByteArray deflate;
    uLongf compressedSize = compressBound(uLong(raw.size()));
    deflate.resize(qsizetype(compressedSize));
    const int result = compress2(reinterpret_cast<Bytef *>(deflate.data()), &compressedSize,
                                 reinterpret_cast<const Bytef *>(raw.constData()),
                                 uLong(raw.size()), Z_BEST_SPEED);
    if (result != Z_OK) {
        if (error)
            *error = QStringLiteral("PNG compression error (%1)").arg(result);
        return {};
    }
    deflate.resize(qsizetype(compressedSize));

    QByteArray ihdr;
    ihdr.reserve(13);
    appendBigEndian32(ihdr, quint32(rgba.width()));
    appendBigEndian32(ihdr, quint32(rgba.height()));
    ihdr.append(char(8)); // bit depth
    ihdr.append(char(6)); // RGBA
    ihdr.append(char(0)); // compression
    ihdr.append(char(0)); // filtering
    ihdr.append(char(0)); // no interlace

    QByteArray encoded;
    encoded.reserve(8 + 25 + deflate.size() + 12);
    static constexpr char signature[] = {'\x89', 'P', 'N', 'G', '\r', '\n', '\x1a', '\n'};
    encoded.append(signature, 8);
    appendPngChunk(encoded, "IHDR", ihdr);
    appendPngChunk(encoded, "IDAT", deflate);
    appendPngChunk(encoded, "IEND", {});
    return encoded;
}

// A selection needs a live owner after the editor exits.
bool handOffClipboard(const QByteArray &png, const QString &platform)
{
    QProcess helper;
    helper.setStandardOutputFile(QProcess::nullDevice());
    helper.setStandardErrorFile(QProcess::nullDevice());
    if (platform.startsWith(QStringLiteral("wayland")))
        helper.start(QStringLiteral("wl-copy"), {"--type", "image/png"});
    else if (platform == QStringLiteral("xcb"))
        helper.start(QStringLiteral("xclip"), {"-selection", "clipboard", "-t", "image/png", "-in"});
    else
        return false;
    if (!helper.waitForStarted() || helper.write(png) != png.size())
        return false;
    helper.closeWriteChannel();
    return helper.waitForFinished() && helper.exitStatus() == QProcess::NormalExit && helper.exitCode() == 0;
}

} // namespace

EncodedImage prepareImage(const QImage &image, bool copy, const QString &platform)
{
    QString error;
    const QByteArray png = encodePng(image, &error);
    if (png.isEmpty())
        qWarning("PNG: %s", qPrintable(error));
    return {png, copy && !png.isEmpty() && handOffClipboard(png, platform)};
}

bool savePreparedImage(const QString &path, const QImage &image, const QByteArray &png, QString *error)
{
    if (path.isEmpty()) {
        *error = QStringLiteral("No output file specified");
        return false;
    }
    const QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath())) {
        *error = QStringLiteral("Failed to create directory");
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        *error = file.errorString();
        return false;
    }
    const QString suffix = info.suffix().toLower();
    if (!png.isEmpty() && (suffix.isEmpty() || suffix == QStringLiteral("png"))) {
        if (file.write(png) != png.size()) {
            *error = file.errorString();
            return false;
        }
    } else {
        const QByteArray format = (suffix == QStringLiteral("jpg") || suffix == QStringLiteral("jpeg"))
            ? QByteArray("jpeg")
            : (suffix == QStringLiteral("webp") ? QByteArray("webp") : QByteArray("png"));
        QImageWriter writer(&file, format);
        if (format == "png")
            writer.setCompression(0);
        else
            writer.setQuality(95);
        writer.setOptimizedWrite(false);
        if (!writer.write(image)) {
            *error = writer.errorString();
            return false;
        }
    }
    if (!file.commit()) {
        *error = file.errorString();
        return false;
    }
    return true;
}

QString resolveOutputPath(const QString &inputPath, const QString &explicitOutput)
{
    if (!explicitOutput.isEmpty())
        return explicitOutput;
    if (inputPath != QStringLiteral("-"))
        return inputPath;
    return {};
}
