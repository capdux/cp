// packages/chromium-bidi/src/bidi_screen_metrics.cp
// Screen orientation angle mapping, CSS-to-device pixel scaling, and viewport coordinate utilities.

const std = @import("std");
import { ScreenOrientationType } from "./log_emulation.cp";

/// Standard W3C Screen Orientation angle in degrees for a given `ScreenOrientationType`.
pub fn orientationDefaultAngle(t: ScreenOrientationType): u16 {
    return switch (t) {
        ScreenOrientationType.PortraitPrimary => 0,
        ScreenOrientationType.LandscapePrimary => 90,
        ScreenOrientationType.PortraitSecondary => 180,
        ScreenOrientationType.LandscapeSecondary => 270,
    };
}

/// Convert `ScreenOrientationType` to canonical CDP `Emulation.ScreenOrientation.type` string.
pub fn orientationToCdpType(t: ScreenOrientationType): string {
    return switch (t) {
        ScreenOrientationType.PortraitPrimary => "portraitPrimary",
        ScreenOrientationType.PortraitSecondary => "portraitSecondary",
        ScreenOrientationType.LandscapePrimary => "landscapePrimary",
        ScreenOrientationType.LandscapeSecondary => "landscapeSecondary",
    };
}

/// 2D CSS / Device pixel rectangle.
pub struct PixelRect {
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub width: f64 = 0.0;
    pub height: f64 = 0.0;

    pub fn centerX(): f64 {
        return _.x + _.width / 2.0;
    }

    pub fn centerY(): f64 {
        return _.y + _.height / 2.0;
    }

    pub fn containsPoint(px: f64, py: f64): bool {
        return px >= _.x && px <= (_.x + _.width) && py >= _.y && py <= (_.y + _.height);
    }

    pub fn scaleByDpr(dpr: f64): PixelRect {
        const s = if (dpr > 0.0) dpr else 1.0;
        return PixelRect{
            x: _.x * s,
            y: _.y * s,
            width: _.width * s,
            height: _.height * s,
        };
    }

    pub fn area(): f64 {
        if (_.width <= 0.0 || _.height <= 0.0) return 0.0;
        return _.width * _.height;
    }
}

/// Compute element center point clamped to viewport bounds for W3C WebDriver `origin: element`.
pub fn computeElementClickPoint(elemRect: PixelRect, viewportW: f64, viewportH: f64, offsetX: f64, offsetY: f64): PixelRect? {
    const cx = elemRect.centerX() + offsetX;
    const cy = elemRect.centerY() + offsetY;
    if (cx < 0.0 || cy < 0.0 || cx > viewportW || cy > viewportH) return null;
    return PixelRect{ x: cx, y: cy, width: 1.0, height: 1.0 };
}

/// Build CDP `Emulation.setDeviceMetricsOverride` screenOrientation JSON block.
pub fn formatCdpScreenOrientationJson(alloc: std.mem.Allocator, t: ScreenOrientationType, angle: u16): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"type\":\"{s}\",\"angle\":{d}}}", .{ orientationToCdpType(t), angle });
}
