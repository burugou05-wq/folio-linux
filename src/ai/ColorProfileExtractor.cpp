#include "ai/ColorProfileExtractor.hpp"

#include <QMap>
#include <QPair>
#include <QSet>
#include <QVector>

#include <algorithm>
#include <cmath>

namespace folio {

QString ColorProfileExtractor::bucketNameForHue(double hue) {
    if ((hue >= 0.0 && hue < 18.0) || (hue >= 342.0 && hue <= 360.0)) return QStringLiteral("赤");
    if (hue >= 18.0 && hue < 44.0) return QStringLiteral("橙");
    if (hue >= 44.0 && hue < 72.0) return QStringLiteral("黄");
    if (hue >= 72.0 && hue < 162.0) return QStringLiteral("緑");
    if (hue >= 162.0 && hue < 202.0) return QStringLiteral("水色");
    if (hue >= 202.0 && hue < 255.0) return QStringLiteral("青");
    if (hue >= 255.0 && hue < 300.0) return QStringLiteral("紫");
    return QStringLiteral("桃");
}

ColorProfile ColorProfileExtractor::extract(const QImage& image) {
    if (image.isNull()) {
        return {};
    }

    constexpr int Size = 24;
    const QImage sampled = image
        .scaled(Size, Size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_RGBA8888);

    double totalBrightness = 0.0;
    double totalSaturation = 0.0;
    int count = 0;

    QMap<QString, int> hueBuckets;
    int neutralDark = 0;
    int neutralMid = 0;
    int neutralLight = 0;

    for (int y = 0; y < sampled.height(); ++y) {
        const uchar* row = sampled.constScanLine(y);
        for (int x = 0; x < sampled.width(); ++x) {
            const int off = x * 4;
            const double a = row[off + 3] / 255.0;
            if (a < 0.15) continue;

            const double r = row[off + 0] / 255.0;
            const double g = row[off + 1] / 255.0;
            const double b = row[off + 2] / 255.0;

            const double maxC = std::max({r, g, b});
            const double minC = std::min({r, g, b});
            const double delta = maxC - minC;

            const double brightness = maxC;
            const double saturation = maxC > 0.0 ? (delta / maxC) : 0.0;

            totalBrightness += brightness;
            totalSaturation += saturation;
            count += 1;

            if (saturation < 0.14) {
                if (brightness < 0.25) {
                    neutralDark += 1;
                } else if (brightness > 0.80) {
                    neutralLight += 1;
                } else {
                    neutralMid += 1;
                }
            } else if (delta > 0.0) {
                double hue = 0.0;
                if (maxC == r) {
                    hue = std::fmod((g - b) / delta, 6.0);
                } else if (maxC == g) {
                    hue = (b - r) / delta + 2.0;
                } else {
                    hue = (r - g) / delta + 4.0;
                }
                hue *= 60.0;
                if (hue < 0.0) hue += 360.0;

                const QString name = bucketNameForHue(hue);
                hueBuckets[name] = hueBuckets.value(name, 0) + 1;
            }
        }
    }

    if (count == 0) {
        return {};
    }

    const double avgBrightness = totalBrightness / count;
    const double avgSaturation = totalSaturation / count;
    QStringList tags;
    auto addUnique = [&tags](const QString& t) {
        if (!tags.contains(t)) tags.append(t);
    };

    QVector<QPair<QString, int>> sortedHues;
    for (auto it = hueBuckets.constBegin(); it != hueBuckets.constEnd(); ++it) {
        sortedHues.append({it.key(), it.value()});
    }
    std::sort(sortedHues.begin(), sortedHues.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.second > rhs.second;
    });

    for (int i = 0; i < std::min<int>(2, sortedHues.size()); ++i) {
        if (static_cast<double>(sortedHues[i].second) / count >= 0.10) {
            addUnique(sortedHues[i].first);
        }
    }

    const double neutralRatio = static_cast<double>(neutralDark + neutralMid + neutralLight) / count;
    if (avgSaturation < 0.15 && neutralRatio > 0.72) {
        addUnique(QStringLiteral("モノクロ"));
    }
    if (avgBrightness < 0.34) {
        addUnique(QStringLiteral("暗い"));
        addUnique(QStringLiteral("夜"));
    } else if (avgBrightness > 0.75) {
        addUnique(QStringLiteral("明るい"));
    }

    if (avgSaturation > 0.55) {
        addUnique(QStringLiteral("鮮やか"));
    } else if (avgSaturation < 0.25) {
        addUnique(QStringLiteral("淡い"));
    }

    const int warmCount = hueBuckets.value(QStringLiteral("赤"))
        + hueBuckets.value(QStringLiteral("橙"))
        + hueBuckets.value(QStringLiteral("黄"))
        + hueBuckets.value(QStringLiteral("桃"));
    const int coolCount = hueBuckets.value(QStringLiteral("青"))
        + hueBuckets.value(QStringLiteral("水色"))
        + hueBuckets.value(QStringLiteral("紫"));

    if (warmCount > coolCount * 2 && static_cast<double>(warmCount) / count > 0.18) {
        addUnique(QStringLiteral("暖色"));
    } else if (coolCount > warmCount * 2 && static_cast<double>(coolCount) / count > 0.18) {
        addUnique(QStringLiteral("寒色"));
    }

    return ColorProfile{tags, avgBrightness, avgSaturation};
}

} // namespace folio
