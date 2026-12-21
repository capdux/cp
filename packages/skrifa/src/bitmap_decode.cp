// Bitmap raster decoder for `EBDT`/`CBDT` (1/2/4/8-bit bit-aligned & byte-aligned
// grayscale + 32-bit BGRA), PNG header parser, and `sbix` `dupe` chain resolver.
//
// Companion to `skrifa::bitmap` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId, GlyphId16 } from "../../font-types/src/index.cp";
import { Sbix, SbixStrike, SbixGlyph, GraphicType } from "../../read-fonts/src/index.cp";
import { BitmapGlyph, BitmapData, BitmapDataKind } from "./bitmap.cp";

// ============================================================================
// DecodedRgbaImage
// ============================================================================

/// Unpacked RGBA8888 bitmap image buffer.
pub struct DecodedRgbaImage {
    width: u32,
    height: u32,
    pixels: []u8,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.pixels); }
    }

    /// Returns the `[r, g, b, a]` pixel at `(x, y)`, or `null` if out of bounds.
    pub fn pixelAt(x: u32, y: u32): ([4]u8)? {
        if (x >= _.width or y >= _.height) return null;
        const off = (@as(usize, y) * @as(usize, _.width) + @as(usize, x)) * 4;
        if (off + 4 > _.pixels.len) return null;
        return .{ _.pixels[off], _.pixels[off + 1], _.pixels[off + 2], _.pixels[off + 3] };
    }
}

// ============================================================================
// PNG Header Inspection
// ============================================================================

/// Metadata extracted from a PNG IHDR chunk inside an `sbix` or `CBDT` glyph.
pub struct PngHeaderInfo {
    width: u32,
    height: u32,
    bitDepth: u8,
    colorType: u8,

    /// Parses PNG signature + IHDR chunk from `bytes`, returning `null` if invalid.
    pub static fn parse(bytes: []const u8): PngHeaderInfo? {
        if (bytes.len < 29) return null;
        if (bytes[0] != 0x89 or bytes[1] != 'P' or bytes[2] != 'N' or bytes[3] != 'G' or
            bytes[4] != 0x0D or bytes[5] != 0x0A or bytes[6] != 0x1A or bytes[7] != 0x0A)
        {
            return null;
        }
        if (bytes[12] != 'I' or bytes[13] != 'H' or bytes[14] != 'D' or bytes[15] != 'R') {
            return null;
        }
        return PngHeaderInfo {
            .width = std.mem.readInt(u32, bytes[16..20], .big),
            .height = std.mem.readInt(u32, bytes[20..24], .big),
            .bitDepth = bytes[24],
            .colorType = bytes[25],
        };
    }
}

// ============================================================================
// Uncompressed EBDT/CBDT Raster Unpacker
// ============================================================================

/// Decodes an uncompressed `EBDT`/`CBDT` raster payload (1, 2, 4, 8-bit grayscale
/// or 32-bit BGRA) into a white-tinted RGBA8888 alpha mask (for grayscale) or
/// RGBA8888 color image (for 32-bit BGRA).
pub fn decodeRawBitmapToRgba(
    allocator: std.mem.Allocator,
    data: BitmapData,
    foregroundRgba: [4]u8,
): DecodedRgbaImage?! {
    if (data.kind != .rawRaster) return null;
    if (data.width == 0 or data.height == 0) return null;

    const totalPixels = @as(usize, data.width) * @as(usize, data.height);
    let out = try unsafe { allocator.alloc(u8, totalPixels * 4) };
    errdefer { unsafe { allocator.free(out); } }
    @memset(out, 0);

    const src = data.bytes;
    const w = @as(usize, data.width);
    const h = @as(usize, data.height);

    if (data.bitDepth == 32) {
        // 32-bit BGRA -> RGBA
        let y: usize = 0;
        while (y < h) : (y += 1) {
            let x: usize = 0;
            while (x < w) : (x += 1) {
                const pxIdx = y * w + x;
                const sOff = pxIdx * 4;
                if (sOff + 4 > src.len) break;
                out[sOff + 0] = src[sOff + 2]; // R
                out[sOff + 1] = src[sOff + 1]; // G
                out[sOff + 2] = src[sOff + 0]; // B
                out[sOff + 3] = src[sOff + 3]; // A
            }
        }
    } else if (data.bitDepth == 1 or data.bitDepth == 2 or data.bitDepth == 4 or data.bitDepth == 8) {
        const bpp: usize = @as(usize, data.bitDepth);
        const maxLevel: u32 = (@as(u32, 1) << @intCast(bpp)) - 1;
        const rowBits = w * bpp;
        const rowStrideBytes = (rowBits + 7) / 8;

        let bitCursor: usize = 0;
        let y: usize = 0;
        while (y < h) : (y += 1) {
            if (data.isAligned) {
                bitCursor = y * rowStrideBytes * 8;
            }
            let x: usize = 0;
            while (x < w) : (x += 1) {
                const byteIdx = bitCursor / 8;
                if (byteIdx >= src.len) break;
                const bitOffset: u3 = @intCast(8 - bpp - (bitCursor % 8));
                const rawVal: u32 = (@as(u32, src[byteIdx]) >> bitOffset) & maxLevel;
                const alphaU8: u8 = @intCast((rawVal * 255 + maxLevel / 2) / maxLevel);
                const dOff = (y * w + x) * 4;
                out[dOff + 0] = foregroundRgba[0];
                out[dOff + 1] = foregroundRgba[1];
                out[dOff + 2] = foregroundRgba[2];
                out[dOff + 3] = @intCast((@as(u32, alphaU8) * @as(u32, foregroundRgba[3])) / 255);
                bitCursor += bpp;
            }
        }
    }

    return DecodedRgbaImage {
        .width = data.width,
        .height = data.height,
        .pixels = out,
        .allocator = allocator,
    };
}

// ============================================================================
// sbix `dupe` Chain Resolver
// ============================================================================

/// Resolves an `sbix` glyph inside `strike`, following `dupe` indirections up
/// to 8 hops to guard against cyclic `dupe` references.
pub fn resolveSbixDupeGlyph(strike: SbixStrike, gid: GlyphId16): SbixGlyph? {
    let curGid = gid;
    let hops: usize = 0;
    while (hops < 8) : (hops += 1) {
        const gOpt = strike.glyphDataRaw(curGid) catch return null;
        const g = gOpt orelse return null;
        if (g.graphicType == .Dupe) {
            curGid = g.duplicateGlyphId() orelse return null;
            continue;
        }
        return g;
    }
    return null;
}
