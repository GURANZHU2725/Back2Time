#include "brand.hpp"
#include <iterator>
#include <QBuffer>
#include <QCoreApplication>
#include <QDataStream>
#include <QImage>
#include <QPainter>
#include <QSaveFile>
#include <QSvgRenderer>

static QImage raster(QSvgRenderer &svg, int size)
{
    // Render each size from the vector to preserve the fox silhouette at menu scale.
    int n = size * (size <= 256 ? 4 : 2);
    QImage image(n, n, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    svg.render(&p);
    p.end();
    return image.scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 1 && argc != 4) return 1;
    const auto args = app.arguments();
    QSvgRenderer svg(args.value(1, "v2/Back2Time.svg"));
    if (!svg.isValid()) return 1;

    const int count = int(std::size(bt::brandSizes));
    QSaveFile file(args.value(2, "v2/Back2Time.ico"));
    if (!file.open(QIODevice::WriteOnly)) return 1;
    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << quint16(0) << quint16(1) << quint16(count);
    QByteArray frames;
    for (int size : bt::brandSizes) {
        const auto offset = frames.size();
        QBuffer png(&frames);
        if (!png.open(QIODevice::Append) || !raster(svg, size).save(&png, "PNG")) return 1;
        quint8 side = size == 256 ? 0 : quint8(size);
        stream << side << side << quint16(0) << quint16(1) << quint16(32)
               << quint32(frames.size() - offset) << quint32(6 + 16 * count + offset);
    }
    if (stream.status() != QDataStream::Ok || file.write(frames) != frames.size() || !file.commit()) return 1;
    if (argc == 4 && !raster(svg, 1024).save(args.at(3), "PNG")) return 1;
    return 0;
}
