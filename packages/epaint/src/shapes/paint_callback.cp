// packages/epaint/src/shapes/paint_callback.cp — PaintCallback and PaintCallbackInfo (epaint::shapes::paint_callback)
import { Rect } from "../../../emath/src/index.cp";
import { ViewportInPixels } from "../viewport.cp";

/// Information passed along with `PaintCallback` (`Shape.Callback`).
pub struct PaintCallbackInfo {
    /// Viewport in logical points.
    viewport: Rect = Rect.ZERO,
    /// Clip rectangle in logical points.
    clip_rect: Rect = Rect.ZERO,
    /// DPI scale factor.
    pixels_per_point: f32 = 1.0,
    /// Full screen size in physical pixels.
    screen_size_px: [2]u32 = [0, 0],

    /// The viewport rectangle in physical pixels (for `glViewport`).
    pub fn viewportInPixels(): ViewportInPixels {
        return ViewportInPixels.fromPoints(_.viewport, _.pixels_per_point, _.screen_size_px);
    }

    /// The scissor/clip rectangle in physical pixels (for `glScissor`).
    pub fn clipRectInPixels(): ViewportInPixels {
        return ViewportInPixels.fromPoints(_.clip_rect, _.pixels_per_point, _.screen_size_px);
    }
}

/// Function pointer type for backend-specific custom paint callbacks.
pub type PaintCallbackFn = fn (info: PaintCallbackInfo, user_data: usize) void;

/// Custom backend rendering callback (e.g. 3D viewport or custom shader pass inside a UI rect).
pub struct PaintCallback {
    /// Where to paint (becomes `PaintCallbackInfo.viewport`).
    rect: Rect = Rect.ZERO,
    /// Callback function pointer (null = no-op).
    callback_fn: PaintCallbackFn? = null,
    /// Opaque user data token forwarded to `callback_fn`.
    user_data: usize = 0,

    pub static fn new(rect: Rect, callback_fn: PaintCallbackFn?, user_data: usize): PaintCallback {
        return PaintCallback{
            rect: rect,
            callback_fn: callback_fn,
            user_data: user_data,
        };
    }

    pub fn invoke(info: PaintCallbackInfo) {
        if (cb := _.callback_fn) {
            cb(info, _.user_data);
        }
    }

    pub fn eq(other: PaintCallback): bool {
        return _.rect.eq(other.rect) && _.user_data == other.user_data;
    }
}
