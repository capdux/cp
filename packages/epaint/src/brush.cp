// packages/epaint/src/brush.cp — Texture brush for RectShape (epaint::Brush)
import { Rect, pos2 } from "../../emath/src/index.cp";
import { TextureId } from "./mesh.cp";

/// Controls texturing of a `RectShape`.
pub struct Brush {
    /// If the rect should be filled with a texture, which one?
    /// The texture is multiplied with `RectShape.fill`.
    fill_texture_id: TextureId = TextureId{ Managed: 0 },

    /// What UV coordinates to use for the texture?
    /// To display a texture, set `fill_texture_id`, and set `uv` to `Rect.fromMinMax(pos2(0, 0), pos2(1, 1))`.
    /// Use `Rect.ZERO` to turn off texturing.
    uv: Rect = Rect.ZERO,

    /// Create a brush covering the full `[0, 1] x [0, 1]` UV range.
    pub static fn full(texture_id: TextureId): Brush {
        return Brush{
            fill_texture_id: texture_id,
            uv: Rect.fromMinMax(pos2(0.0, 0.0), pos2(1.0, 1.0)),
        };
    }

    /// Create a brush with custom UV rectangle.
    pub static fn new(texture_id: TextureId, uv: Rect): Brush {
        return Brush{
            fill_texture_id: texture_id,
            uv: uv,
        };
    }

    /// Equality comparison.
    pub fn eq(other: Brush): bool {
        return _.fill_texture_id.eq(other.fill_texture_id) && _.uv.eq(other.uv);
    }
}
