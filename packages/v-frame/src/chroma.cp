// packages/v-frame/src/chroma.cp
// Chroma subsampling formats for YUV video frames.
const std = @import("std");

/// Dimensions of a chroma plane computed from luma dimensions.
pub struct ChromaDimensions {
    pub width: usize,
    pub height: usize,

    pub fn eql(other: ChromaDimensions): bool {
        return _.width == other.width and _.height == other.height;
    }

    pub fn pixelCount(): usize {
        return _.width * _.height;
    }
}

/// Horizontal and vertical chroma subsampling divisors (always >= 1).
pub struct SubsampleRatio {
    pub x: u8,
    pub y: u8,

    pub fn eql(other: SubsampleRatio): bool {
        return _.x == other.x and _.y == other.y;
    }

    pub fn isSubsampled(): bool {
        return _.x > 1 or _.y > 1;
    }
}

/// Specifies the chroma subsampling for a YUV video frame.
pub const ChromaSubsampling = enum {
    /// Chroma at half width, half height (4:2:0).
    Yuv420,
    /// Chroma at half width, full height (4:2:2).
    Yuv422,
    /// Chroma at full resolution (4:4:4).
    Yuv444,
    /// No chroma planes (grayscale / 4:0:0).
    Monochrome,

    /// Whether the specified chroma subsampling has chroma planes.
    pub fn hasChroma(): bool {
        return _ != .Monochrome;
    }

    /// Number of planes in a frame with this subsampling (1 for Monochrome, 3 otherwise).
    pub fn planeCount(): usize {
        return if (_ == .Monochrome) 1 else 3;
    }

    /// Returns the divisor `(x, y)` for chroma dimensions, or `null` for `Monochrome`.
    pub fn subsampleRatio(): SubsampleRatio? {
        return switch (_) {
            .Yuv420 => SubsampleRatio{ .x = 2, .y = 2 },
            .Yuv422 => SubsampleRatio{ .x = 2, .y = 1 },
            .Yuv444 => SubsampleRatio{ .x = 1, .y = 1 },
            .Monochrome => null,
        };
    }

    /// Computes the chroma plane dimensions for the given luma width and height.
    /// Returns `null` if Monochrome or if luma dimensions are not exact multiples
    /// of the subsampling divisors.
    pub fn chromaDimensions(luma_width: usize, luma_height: usize): ChromaDimensions? {
        const ratio = _.subsampleRatio() orelse return null;
        const ss_x: usize = ratio.x;
        const ss_y: usize = ratio.y;
        if ((luma_width % ss_x) != 0 or (luma_height % ss_y) != 0) {
            return null;
        }
        return ChromaDimensions{
            .width = luma_width / ss_x,
            .height = luma_height / ss_y,
        };
    }

    /// Checks whether the given luma dimensions are valid for this subsampling format.
    pub fn isCompatible(luma_width: usize, luma_height: usize): bool {
        if (luma_width == 0 or luma_height == 0) return false;
        if (_ == .Monochrome) return true;
        return _.chromaDimensions(luma_width, luma_height) != null;
    }

    /// Canonical short name (e.g. "420", "422", "444", "400").
    pub fn shortName(): []const u8 {
        return switch (_) {
            .Yuv420 => "420",
            .Yuv422 => "422",
            .Yuv444 => "444",
            .Monochrome => "400",
        };
    }

    /// Parse a subsampling format from a canonical name or Y4M tag.
    pub static fn parse(s: []const u8): ChromaSubsampling? {
        if (std.ascii.eqlIgnoreCase(s, "420") or std.ascii.eqlIgnoreCase(s, "yuv420") or std.ascii.eqlIgnoreCase(s, "4:2:0")) {
            return .Yuv420;
        }
        if (std.ascii.eqlIgnoreCase(s, "422") or std.ascii.eqlIgnoreCase(s, "yuv422") or std.ascii.eqlIgnoreCase(s, "4:2:2")) {
            return .Yuv422;
        }
        if (std.ascii.eqlIgnoreCase(s, "444") or std.ascii.eqlIgnoreCase(s, "yuv444") or std.ascii.eqlIgnoreCase(s, "4:4:4")) {
            return .Yuv444;
        }
        if (std.ascii.eqlIgnoreCase(s, "400") or std.ascii.eqlIgnoreCase(s, "mono") or std.ascii.eqlIgnoreCase(s, "monochrome") or std.ascii.eqlIgnoreCase(s, "4:0:0")) {
            return .Monochrome;
        }
        return null;
    }
};
