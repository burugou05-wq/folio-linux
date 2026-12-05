#include "core/ViewerGestureHelper.hpp"

#include <QtGlobal>
#include <cmath>

namespace folio {

double ViewerGestureHelper::clampZoom(double scale) {
    return qBound(MinZoomScale, scale, MaxZoomScale);
}

double ViewerGestureHelper::computeWheelZoomScale(double currentScale, double wheelDeltaY) {
    const double factor = std::exp(wheelDeltaY * WheelZoomSensitivity);
    return clampZoom(currentScale * factor);
}

int ViewerGestureHelper::computeSwipePageTurnDirection(double deltaX, double deltaY, double zoomScale) {
    if (zoomScale > 1.05) {
        return 0;
    }
    if (std::abs(deltaX) < PageTurnSwipeThreshold || std::abs(deltaX) <= std::abs(deltaY) * 1.25) {
        return 0;
    }
    return deltaX < 0 ? 1 : -1;
}

} // namespace folio
