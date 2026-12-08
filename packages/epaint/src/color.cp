// packages/epaint/src/color.cp — Path coloring mode (epaint::ColorMode)
import { Pos2, Rect } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";

/// Function pointer type for UV-based path coloring.
pub type ColorUvFn = fn (rect: Rect, pos: Pos2) Color32;

/// How paths will be colored.
pub enum ColorMode {
    /// The entire path is one solid color (default).
    Solid(Color32),
    /// Callback taking the path's bounding box and a vertex position to produce a color.
    UV(ColorUvFn),

    /// Transparent solid color mode.
    pub const TRANSPARENT: ColorMode = ColorMode{ Solid: Color32.TRANSPARENT };

    /// Default color mode (transparent solid).
    pub static fn default(): ColorMode {
        return ColorMode.TRANSPARENT;
    }

    /// Create a solid color mode.
    pub static fn solid(color: Color32): ColorMode {
        return ColorMode{ Solid: color };
    }

    /// Create a UV callback color mode.
    pub static fn uv(cb: ColorUvFn): ColorMode {
        return ColorMode{ UV: cb };
    }

    /// Evaluate the color at a given position within `rect`.
    pub fn eval(rect: Rect, pos: Pos2): Color32 {
        switch (_) {
            .Solid c => return c,
            .UV cb => return cb(rect, pos),
        }
    }

    /// Returns true if this is a solid transparent color.
    pub fn isTransparent(): bool {
        switch (_) {
            .Solid c => return c.eql(Color32.TRANSPARENT),
            .UV => return false,
        }
    }

    /// Equality comparison (matches upstream: UV callbacks compare unequal).
    pub fn eq(other: ColorMode): bool {
        switch (_) {
            .Solid l => {
                switch (other) {
                    .Solid r => return l.eql(r),
                    .UV => return false,
                }
            },
            .UV => return false,
        }
    }
}
