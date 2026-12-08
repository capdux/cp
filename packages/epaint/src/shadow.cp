// packages/epaint/src/shadow.cp — Box drop-shadow (epaint::Shadow)
import { Rect, Vec2 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { CornerRadius } from "./corner_radius.cp";
import { MarginF32 } from "./margin_f32.cp";
import { RoundedRect } from "./rounded_rect.cp";
import { RectShape } from "./shapes/rect_shape.cp";

/// The color, offset, spread, and blur width of a rectangular drop-shadow (CSS box-shadow).
pub struct Shadow {
    /// `[dx, dy]` offset in logical points.
    offset: [2]i8 = [0, 0],
    /// Width of the fuzzy blur penumbra (0 = sharp shadow).
    blur: u8 = 0,
    /// Expand the shadow in all directions by this many points.
    spread: u8 = 0,
    /// Color of the opaque center of the shadow.
    color: Color32 = Color32.TRANSPARENT,

    /// No shadow at all.
    pub const NONE: Shadow = Shadow{
        offset: [0, 0],
        blur: 0,
        spread: 0,
        color: Color32.TRANSPARENT,
    };

    pub static fn default(): Shadow {
        return Shadow.NONE;
    }

    pub static fn new(offset: [2]i8, blur: u8, spread: u8, color: Color32): Shadow {
        return Shadow{
            offset: offset,
            blur: blur,
            spread: spread,
            color: color,
        };
    }

    /// Convert this shadow for a shadow-casting `rect` and `corner_radius` into a blurred `RectShape`.
    pub fn asShape(rect: Rect, corner_radius: CornerRadius): RectShape {
        const translated = rect.translate(Vec2.new(f32(_.offset[0]), f32(_.offset[1])));
        const expanded = RoundedRect.fromCornerRadius(translated, corner_radius).expand(f32(_.spread));
        const parts = expanded.intoParts();
        return RectShape.filled(parts.rect, parts.corner_radius.toCornerRadius(), _.color)
            .withBlurWidth(f32(_.blur));
    }

    /// How much larger than the parent rect this shadow extends in each direction.
    pub fn margin(): MarginF32 {
        const spread_f = f32(_.spread);
        const half_blur = 0.5 * f32(_.blur);
        const ox = f32(_.offset[0]);
        const oy = f32(_.offset[1]);
        return MarginF32{
            left: spread_f + half_blur - ox,
            right: spread_f + half_blur + ox,
            top: spread_f + half_blur - oy,
            bottom: spread_f + half_blur + oy,
        };
    }

    pub fn eq(other: Shadow): bool {
        return _.offset[0] == other.offset[0]
            && _.offset[1] == other.offset[1]
            && _.blur == other.blur
            && _.spread == other.spread
            && _.color.eql(other.color);
    }
}
