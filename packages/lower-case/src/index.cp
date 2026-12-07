// Source: npm/lower-case@3.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 53 -> CP LOC: 60 (113.2%)
const std = @import("std");

pub enum SupportedLocale { tr, az, lt }

pub fn resolveLocale(locale: []const u8): SupportedLocale? {
    if (std.ascii.eqlIgnoreCase(locale, "tr")) return SupportedLocale.tr;
    if (std.ascii.eqlIgnoreCase(locale, "az")) return SupportedLocale.az;
    if (std.ascii.eqlIgnoreCase(locale, "lt")) return SupportedLocale.lt;
    return null;
}
pub fn isSupportedLocale(locale: []const u8): bool { return resolveLocale(locale) != null; }

pub fn toLowerCodepoint(cp: u21): u21 {
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) return cp + 32;
    if (cp == 0x0130) return 'i';
    if (cp == 0x0178) return 0x00FF;
    if ((cp >= 0x0100 && cp <= 0x012E && (cp & 1) == 0) || (cp >= 0x0132 && cp <= 0x0136 && (cp & 1) == 0) ||
        (cp >= 0x0139 && cp <= 0x0147 && (cp & 1) == 1) || (cp >= 0x014A && cp <= 0x0176 && (cp & 1) == 0) ||
        (cp >= 0x0179 && cp <= 0x017D && (cp & 1) == 1)) return cp + 1;
    if ((cp >= 0x0391 && cp <= 0x03A1) || (cp >= 0x03A3 && cp <= 0x03AB)) return cp + 32;
    if (cp >= 0x0410 && cp <= 0x042F) return cp + 32;
    return cp;
}

fn appendCp(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): !void {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &buf) catch return;
    try out.appendSlice(alloc, buf[0..n]);
}

pub fn lowerCaseBuf(str: []const u8, out: []u8): usize {
    const n = @min(str.len, out.len);
    for (i of 0..n) { out[i] = std.ascii.toLower(str[i]); }
    return n;
}

pub fn lowerCase(alloc: std.mem.Allocator, str: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let view = std.unicode.Utf8View.initUnchecked(str);
    let it = view.iterator();
    while (cp := it.nextCodepoint()) try appendCp(alloc, &out, toLowerCodepoint(cp));
    return out.toOwnedSlice(alloc);
}

pub fn localeLowerCase(alloc: std.mem.Allocator, str: []const u8, locale: []const u8): ![]u8 {
    const loc = resolveLocale(locale) orelse return lowerCase(alloc, str);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let view = std.unicode.Utf8View.initUnchecked(str);
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        if (loc == .tr && cp == 'I') { try appendCp(alloc, &out, 0x0131); continue; }
        if ((loc == .tr || loc == .az) && cp == 0x0130) { try out.append(alloc, 'i'); continue; }
        if (loc == .lt && (cp == 'I' || cp == 'J' || cp == 0x012E)) { try appendCp(alloc, &out, toLowerCodepoint(cp)); try appendCp(alloc, &out, 0x0307); continue; }
        try appendCp(alloc, &out, toLowerCodepoint(cp));
    }
    return out.toOwnedSlice(alloc);
}