// packages/epaint/src/text/styled_metrics.cp — StyledMetrics & LocationHash (epaint::text::styled_metrics)
import { roundUiF32 } from "../../../emath/src/index.cp";
import { VariationCoords } from "./font_tweak.cp";

/// Precomputed hash of variation coordinates for fast per-glyph cache lookups.
pub struct LocationHash {
    value: u64 = 0,

    pub const DEFAULT: LocationHash = LocationHash{ value: 0 };

    pub static fn new(coords: VariationCoords): LocationHash {
        return LocationHash{ value: coords.hash() };
    }

    pub fn eq(other: LocationHash): bool {
        return _.value == other.value;
    }
}

/// Metrics for a font at a specific screen-space scale.
pub struct StyledMetrics {
    /// DPI scale factor.
    pixels_per_point: f32 = 1.0,
    /// Scale factor relative to the font's units-per-em (translates unscaled units to screen pixels).
    px_scale_factor: f32 = 0.0,
    /// Absolute scale in screen pixels (`font_size * pixels_per_point`).
    scale: f32 = 14.0,
    /// Vertical offset in logical UI points.
    y_offset_in_points: f32 = 0.0,
    /// Distance from top of line to baseline, in logical points.
    ascent: f32 = 11.2,
    /// Height of one row of text in points (rounded to `GUI_ROUNDING`).
    row_height: f32 = 16.8,
    /// Resolved variation coordinates.
    location: VariationCoords = VariationCoords{ items: undefined, len: 0 },
    /// Precomputed hash of `location`.
    location_hash: LocationHash = LocationHash.DEFAULT,

    pub static fn default(): StyledMetrics {
        return StyledMetrics.withoutFont(1.0, 14.0);
    }

    /// Fallback metrics modeled on a typical Latin font (ascent 80%, row height 120%).
    pub static fn withoutFont(pixels_per_point: f32, font_size: f32): StyledMetrics {
        const ascent = roundUiF32(0.8 * font_size);
        const row_h = @max(roundUiF32(1.2 * font_size), ascent);
        return StyledMetrics{
            pixels_per_point: pixels_per_point,
            px_scale_factor: 0.0,
            scale: font_size * pixels_per_point,
            y_offset_in_points: 0.0,
            ascent: ascent,
            row_height: row_h,
            location: VariationCoords.default(),
            location_hash: LocationHash.DEFAULT,
        };
    }

    pub fn eq(other: StyledMetrics): bool {
        return _.pixels_per_point == other.pixels_per_point
            && _.px_scale_factor == other.px_scale_factor
            && _.scale == other.scale
            && _.y_offset_in_points == other.y_offset_in_points
            && _.ascent == other.ascent
            && _.row_height == other.row_height
            && _.location.eq(other.location)
            && _.location_hash.eq(other.location_hash);
    }
}
