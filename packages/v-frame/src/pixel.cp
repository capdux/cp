// packages/v-frame/src/pixel.cp
// Pixel data type abstractions supporting 8-bit (`u8`) and high bit-depth (`u16`, 9-16 bit) pixels.
const std = @import("std");

pub const PixelError = error{
    ValueOutOfRange,
    UnsupportedBitDepth,
};

/// Returns true at compile time if `T` is a valid `v-frame` Pixel type (`u8` or `u16`).
pub fn isPixelType(comptime T: type): bool {
    return T == u8 or T == u16;
}

/// Compile-time assertion enforcing `T: Pixel` (`u8` or `u16`).
pub fn assertPixelType(comptime T: type) {
    comptime {
        if (T != u8 and T != u16) {
            @compileError("v-frame Pixel type must be u8 or u16");
        }
    }
}

/// Byte width of a pixel type (`1` for `u8`, `2` for `u16`).
pub fn pixelByteWidth(comptime T: type): usize {
    assertPixelType(T);
    return @sizeOf(T);
}

/// Validate whether `bit_depth` (8..=16) is supported.
pub fn isValidBitDepth(bit_depth: u8): bool {
    return bit_depth >= 8 and bit_depth <= 16;
}

/// Check whether pixel type `T` matches the given `bit_depth`:
/// - 8-bit frames must use `u8`
/// - 9-16 bit frames must use `u16`
pub fn matchesBitDepth(comptime T: type, bit_depth: u8): bool {
    assertPixelType(T);
    if (!isValidBitDepth(bit_depth)) return false;
    if (T == u8) return bit_depth == 8;
    return bit_depth > 8 and bit_depth <= 16;
}

/// Maximum representable sample value for `bit_depth` (e.g. 255 for 8-bit, 1023 for 10-bit).
pub fn bitDepthMax(bit_depth: u8): !u16 {
    if (!isValidBitDepth(bit_depth)) return error.UnsupportedBitDepth;
    if (bit_depth == 16) return 65535;
    const shift: u4 = @intCast(bit_depth);
    return (@as(u16, 1) << shift) - 1;
}

/// Neutral midpoint sample value (`1 << (bit_depth - 1)`), used for chroma zero (128 / 512 / 2048).
pub fn bitDepthMidpoint(bit_depth: u8): !u16 {
    if (!isValidBitDepth(bit_depth)) return error.UnsupportedBitDepth;
    const shift: u4 = @intCast(bit_depth - 1);
    return @as(u16, 1) << shift;
}

/// Convert any `Pixel` value (`u8` or `u16`) into `u16` losslessly.
pub fn pixelToU16(comptime T: type, val: T): u16 {
    assertPixelType(T);
    return @as(u16, val);
}

/// Convert a `u8` value into `Pixel` `T` losslessly.
pub fn pixelFromU8(comptime T: type, val: u8): T {
    assertPixelType(T);
    return @as(T, val);
}

/// Try to convert a `Pixel` value into `u8`, returning `error.ValueOutOfRange` if > 255.
pub fn pixelTryToU8(comptime T: type, val: T): !u8 {
    assertPixelType(T);
    if (T == u8) return val;
    if (val > 255) return error.ValueOutOfRange;
    return @intCast(val);
}

/// Try to convert a `u16` value into `Pixel` `T`, returning `error.ValueOutOfRange` if `T == u8` and `val > 255`.
pub fn pixelTryFromU16(comptime T: type, val: u16): !T {
    assertPixelType(T);
    if (T == u16) return val;
    if (val > 255) return error.ValueOutOfRange;
    return @intCast(val);
}

/// Clamp a signed integer sample value to `[0, (1 << bit_depth) - 1]`.
pub fn clampToBitDepth(value: i32, bit_depth: u8): !u16 {
    const max_v: i32 = @as(i32, bitDepthMax(bit_depth)?);
    if (value <= 0) return 0;
    if (value >= max_v) return @intCast(max_v);
    return @intCast(value);
}

/// Absolute difference between two pixel values as `u32`.
pub fn pixelAbsDiff(comptime T: type, a: T, b: T): u32 {
    assertPixelType(T);
    const ua: u32 = @as(u32, a);
    const ub: u32 = @as(u32, b);
    return if (ua >= ub) ua - ub else ub - ua;
}

/// Convert a pixel to its little-endian byte representation (1 byte for `u8`, 2 bytes for `u16`).
pub fn pixelToLeBytes(comptime T: type, val: T): [2]u8 {
    assertPixelType(T);
    const v: u16 = @as(u16, val);
    let out: [2]u8 = [0, 0];
    out[0] = @truncate(v & 0xFF);
    out[1] = @truncate((v >> 8) & 0xFF);
    return out;
}

/// Decode a pixel from little-endian bytes.
pub fn pixelFromLeBytes(comptime T: type, bytes: []const u8): T {
    assertPixelType(T);
    if (T == u8) return bytes[0];
    return @as(u16, bytes[0]) | (@as(u16, bytes[1]) << 8);
}

/// Shift a sample from `src_depth` to `dst_depth` (up-shift or rounded down-shift).
pub fn convertBitDepth(val: u16, src_depth: u8, dst_depth: u8): !u16 {
    if (!isValidBitDepth(src_depth) or !isValidBitDepth(dst_depth)) {
        return error.UnsupportedBitDepth;
    }
    if (src_depth == dst_depth) return val;
    if (dst_depth > src_depth) {
        const diff: u4 = @intCast(dst_depth - src_depth);
        return val << diff;
    }
    const diff: u4 = @intCast(src_depth - dst_depth);
    const half: u32 = @as(u32, 1) << (diff - 1);
    const rounded: u32 = (@as(u32, val) + half) >> diff;
    const max_v: u32 = @as(u32, bitDepthMax(dst_depth)?);
    return @intCast(@min(rounded, max_v));
}
