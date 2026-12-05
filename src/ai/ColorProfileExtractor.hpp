#pragma once

#include <QImage>
#include <QStringList>

namespace folio {

struct ColorProfile {
    QStringList tags;
    double brightness = 0.5;
    double saturation = 0.5;
};

class ColorProfileExtractor {
public:
    static ColorProfile extract(const QImage& image);
    static QString bucketNameForHue(double hue);
};

} // namespace folio
