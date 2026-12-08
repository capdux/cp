// packages/epaint/src/viewport.cp — Physical pixel viewport (epaint::ViewportInPixels)
const std = @import("std");
import { Rect } from "../../emath/src/index.cp";

/// Size of the viewport in whole, physical pixels.
pub struct ViewportInPixels {
    /// Physical pixel offset for left side of the viewport.
    left_px: i32 = 0,
    /// Physical pixel offset for top side of the viewport.
    top_px: i32 = 0,
    /// Physical pixel offset for bottom side of the viewport (`glViewport`/`glScissor` Y axis).
    from_bottom_px: i32 = 0,
    /// Viewport width in physical pixels.
    width_px: i32 = 0,
    /// Viewport height in physical pixels.
    height_px: i32 = 0,

    /// Convert from logical UI points to physical pixel coordinates.
    pub static fn fromPoints(rect: Rect, pixels_per_point: f32, screen_size_px: [2]u32): ViewportInPixels {
        const raw_left: i32 = @round(pixels_per_point * rect.min.x) as i32;
        const raw_top: i32 = @round(pixels_per_point * rect.min.y) as i32;
        const raw_right: i32 = @round(pixels_per_point * rect.max.x) as i32;
        const raw_bottom: i32 = @round(pixels_per_point * rect.max.y) as i32;

        const screen_width: i32 = screen_size_px[0] as i32;
        const screen_height: i32 = screen_size_px[1] as i32;

        const left_px = clampI32(raw_left, 0, screen_width);
        const right_px = clampI32(raw_right, left_px, screen_width);
        const top_px = clampI32(raw_top, 0, screen_height);
        const bottom_px = clampI32(raw_bottom, top_px, screen_height);

        const width_px = right_px - left_px;
        const height_px = bottom_px - top_px;

        return ViewportInPixels{
            left_px: left_px,
            top_px: top_px,
            from_bottom_px: screen_height - height_px - top_px,
            width_px: width_px,
            height_px: height_px,
        };
    }

    /// Equality comparison.
    pub fn eq(other: ViewportInPixels): bool {
        return _.left_px == other.left_px
            && _.top_px == other.top_px
            && _.from_bottom_px == other.from_bottom_px
            && _.width_px == other.width_px
            && _.height_px == other.height_px;
    }

    /// Returns true if the viewport has zero width or height.
    pub fn isEmpty(): bool {
        return _.width_px <= 0 || _.height_px <= 0;
    }
}

fn clampI32(v: i32, lo: i32, hi: i32): i32 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}
