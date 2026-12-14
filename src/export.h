#pragma once

#include <QImage>

struct EncodedImage {
    QByteArray png;
    bool handedOff;
};

EncodedImage prepareImage(const QImage &image, bool copy, const QString &platform);
bool savePreparedImage(const QString &path, const QImage &image, const QByteArray &png, QString *error);
QString resolveOutputPath(const QString &inputPath, const QString &explicitOutput);
