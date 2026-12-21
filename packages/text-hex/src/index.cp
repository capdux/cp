// Source: npm/text-hex@1.0.0 (https://github.com/3rd-Eden/text-hex, MIT) | Upstream LOC: 24 -> CP LOC: 27 (112.5%)
const std = @import("std");
pub fn hashText(str: []const u8): f64 {
    let hash: f64 = 0.0;
    let i: usize = 0;
    while (i < str.len) {
        let h32: i32 = 0;
        if (std.math.isFinite(hash) and hash != 0.0) {
            let rem = @rem(@trunc(hash), 4294967296.0);
            if (rem < 0.0) { rem += 4294967296.0; }
            h32 = @bitCast(@as(u32, @intFromFloat(rem)));
        }
        hash = @as(f64, @floatFromInt(str[i])) + (@as(f64, @floatFromInt(h32 << 5)) - hash);
        i += 1;
    }
    return hash;
}
pub fn colorValue(str: []const u8): u32 {
    return @as(u32, @intFromFloat(@floor(@abs(@rem(@sin(hashText(str)) * 10000.0, 1.0) * 16777216.0))));
}
pub fn hexBuf(str: []const u8): [7]u8 {
    const val = colorValue(str);
    const h = "0123456789abcdef";
    return ['#', h[@as(usize, @intCast((val >> 20) & 0xf))], h[@as(usize, @intCast((val >> 16) & 0xf))], h[@as(usize, @intCast((val >> 12) & 0xf))], h[@as(usize, @intCast((val >> 8) & 0xf))], h[@as(usize, @intCast((val >> 4) & 0xf))], h[@as(usize, @intCast(val & 0xf))]];
}
pub fn hex(allocator: std.mem.Allocator, str: []const u8): ![]u8 { const b = hexBuf(str); return unsafe { allocator.dupe(u8, b[0..7]) }; }
pub fn textHex(allocator: std.mem.Allocator, str: []const u8): ![]u8 { return hex(allocator, str); }
