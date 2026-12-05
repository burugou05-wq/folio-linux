#pragma once

namespace folio {

struct ViewerGestureHelper {
    static constexpr double MinZoomScale = 0.5;
    static constexpr double MaxZoomScale = 4.0;
    static constexpr double WheelZoomSensitivity = 0.004;
    static constexpr double PageTurnSwipeThreshold = 52.0;

    static double clampZoom(double scale);
    static double computeWheelZoomScale(double currentScale, double wheelDeltaY);
    static int computeSwipePageTurnDirection(double deltaX, double deltaY, double zoomScale);
};

} // namespace folio
