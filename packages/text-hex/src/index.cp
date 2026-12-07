// Source: npm/text-hex@1.0.0 (https://github.com/3rd-Eden/text-hex, MIT) | Upstream LOC: 24 -> CP LOC: 70 (291.7%)
// Pure CP 1:1 port of text-hex: generate a deterministic 6-digit hex color from text.

const std = @import("std");

/// Emulate JavaScript's `ToInt32(x)` conversion for bitwise shift semantics.
fn toInt32(x: f64): i32 {
    if (!std.math.isFinite(x) or x == 0.0) {
        return 0;
    }
    const truncated = @trunc(x);
    const two32: f64 = 4294967296.0;
    let rem = @rem(truncated, two32);
    if (rem < 0.0) {
        rem += two32;
    }
    const u32_val = @as(u32, @intFromFloat(rem));
    return @bitCast(u32_val);
}

/// Compute the deterministic numeric hash used by `text-hex`.
/// Mirrors JS: `hash = str.charCodeAt(i++) + ((hash << 5) - hash)`.
pub fn hashText(str: []const u8): f64 {
    let hash: f64 = 0.0;
    let i: usize = 0;
    while (i < str.len) {
        const h32 = toInt32(hash);
        const shifted = h32 << 5;
        hash = @as(f64, @floatFromInt(str[i])) + (@as(f64, @floatFromInt(shifted)) - hash);
        i += 1;
    }
    return hash;
}

/// Compute the 24-bit color integer (`0x000000..0xffffff`) for `str`.
pub fn colorValue(str: []const u8): u32 {
    const hash = hashText(str);
    const scaled = @rem(@sin(hash) * 10000.0, 1.0) * 16777216.0;
    const floored = @floor(@abs(scaled));
    return @as(u32, @intFromFloat(floored));
}

/// Convert string to a 7-byte `#rrggbb` hex color in a fixed stack buffer (zero allocation).
pub fn hexBuf(str: []const u8): [7]u8 {
    const val = colorValue(str);
    const hex_chars = "0123456789abcdef";
    let out: [7]u8 = ['#', '0', '0', '0', '0', '0', '0'];
    out[1] = hex_chars[@as(usize, @intCast((val >> 20) & 0x0f))];
    out[2] = hex_chars[@as(usize, @intCast((val >> 16) & 0x0f))];
    out[3] = hex_chars[@as(usize, @intCast((val >> 12) & 0x0f))];
    out[4] = hex_chars[@as(usize, @intCast((val >> 8) & 0x0f))];
    out[5] = hex_chars[@as(usize, @intCast((val >> 4) & 0x0f))];
    out[6] = hex_chars[@as(usize, @intCast(val & 0x0f))];
    return out;
}

/// Convert string to hex color (`#rrggbb`).
///
/// @param allocator Allocator for the returned 7-byte string.
/// @param str Text to hash and convert to hex.
/// @returns Newly allocated `#rrggbb` string.
pub fn hex(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    const buf = hexBuf(str);
    return try allocator.dupe(u8, buf[0..7]);
}

/// Alias for `hex`, matching the package name `text-hex`.
pub fn textHex(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    return try hex(allocator, str);
}
