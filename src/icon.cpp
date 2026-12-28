#include <QtCore>
#include <QtGui>
#include <QtSvg/QSvgRenderer>

// Build a multi-resolution ICO with PNG payloads for Windows shell and taskbar.
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc != 3)
        return 1;
    QSvgRenderer svg(app.arguments()[1]);
    if (!svg.isValid())
        return 2;
    QFile output(app.arguments()[2]);
    if (!output.open(QFile::WriteOnly))
        return 3;
    QDataStream ico(&output);
    ico.setByteOrder(QDataStream::LittleEndian);
    const QList<int> sizes{16, 20, 24, 32, 40, 48, 64, 96, 128, 256};
    ico << quint16(0) << quint16(1) << quint16(sizes.size());
    quint32 offset = quint32(6 + sizes.size() * 16);
    QByteArray payload;
    for (auto n : sizes) {
        QImage image(n * 4, n * 4, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter p(&image);
        svg.render(&p);
        p.end();
        QBuffer png;
        png.open(QIODevice::WriteOnly);
        if (!image.scaled(n, n, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).save(&png, "PNG"))
            return 4;
        ico << quint8(n) << quint8(n) << quint8(0) << quint8(0) << quint16(1) << quint16(32)
            << quint32(png.size()) << offset;
        payload += png.data();
        offset += quint32(png.size());
    }
    return output.write(payload) == payload.size() ? 0 : 5;
}
