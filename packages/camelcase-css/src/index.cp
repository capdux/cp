// Source: npm/camelcase-css@2.0.1 (https://github.com/stevenvachon/camelcase-css, MIT) | Upstream LOC: 30 -> CP LOC: 36 (120.0%)
const std = @import("std");
pub fn camelCaseCssBuf(property: []const u8, out: []u8) -> []const u8 {
    if (std.mem.startsWith(u8, property, "--")) {
        const n = @min(property.len, out.len);
        @memcpy(out[0..n], property[0..n]);
        return out[0..n];
    }
    if (std.ascii.eqlIgnoreCase(property, "float")) {
        const n = @min(8, out.len);
        @memcpy(out[0..n], "cssFloat"[0..n]);
        return out[0..n];
    }
    let i: usize = if (std.ascii.startsWithIgnoreCase(property, "-ms-")) { 1 } else { 0 };
    let pos: usize = 0;
    while (i < property.len && pos < out.len) {
        const ch = std.ascii.toLower(property[i]);
        if (ch == '-') {
            if (i + 1 >= property.len) break;
            const next = std.ascii.toLower(property[i + 1]);
            if (std.ascii.isAlphanumeric(next) || next == '_') {
                out[pos] = std.ascii.toUpper(next);
                pos += 1; i += 2; continue;
            }
        }
        out[pos] = ch;
        pos += 1; i += 1;
    }
    return out[0..pos];
}
pub fn camelCaseCss(allocator: std.mem.Allocator, property: []const u8) -> ![]u8 {
    const buf = try unsafe { allocator.alloc(u8, @max(property.len, 8)) };
    const n = camelCaseCssBuf(property, buf).len;
    return if (n == buf.len) { buf } else { try unsafe { allocator.realloc(buf, n) } };
}
pub fn camelCaseCSS(allocator: std.mem.Allocator, property: []const u8) -> ![]u8 { return camelCaseCss(allocator, property); }
