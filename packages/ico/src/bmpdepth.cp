// packages/ico/src/bmpdepth.cp — Supported BMP color depths for ICO entries

/// Supported bits-per-pixel color depths for BMP-encoded ICO images.
pub enum BmpDepth {
    One,
    Four,
    Eight,
    Sixteen,
    TwentyFour,
    ThirtyTwo,

    /// Converts a raw `bits_per_pixel` header value into a `BmpDepth`, or `null` if unsupported.
    pub static fn fromBitsPerPixel(bits_per_pixel: u16): BmpDepth? {
        return switch (bits_per_pixel) {
            1 => BmpDepth.One,
            4 => BmpDepth.Four,
            8 => BmpDepth.Eight,
            16 => BmpDepth.Sixteen,
            24 => BmpDepth.TwentyFour,
            32 => BmpDepth.ThirtyTwo,
            else => null,
        };
    }

    /// Returns the numeric bits-per-pixel value for this depth.
    pub fn bitsPerPixel(): u16 {
        return switch (_) {
            .One => 1,
            .Four => 4,
            .Eight => 8,
            .Sixteen => 16,
            .TwentyFour => 24,
            .ThirtyTwo => 32,
        };
    }

    /// Returns the maximum number of palette entries for indexed depths, or `0` for direct-color depths.
    pub fn maxNumColors(): usize {
        return switch (_) {
            .One => 2,
            .Four => 16,
            .Eight => 256,
            else => 0,
        };
    }
}
