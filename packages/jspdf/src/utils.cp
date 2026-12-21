// Pure CP port of jsPDF 4.2.1 utility functions: PDF escaping, hex, float formatting, RGBColor parser, dates, and PubSub.
const std = @import("std");
import { Color, ColorSpace, JsPdfError, clampF64 } from "./types.cp";

/// Format a floating-point number with 2 decimal places (jsPDF `f2`).
pub fn f2(alloc: std.mem.Allocator, number: f64): ![]u8 {
    if (std.math.isNan(number) or std.math.isInf(number)) return JsPdfError.InvalidArgument;
    let v = number;
    if (@abs(v) < 0.005) v = 0.0;
    return std.fmt.allocPrint(alloc, "{d:.2}", .{v});
}

/// Format a floating-point number with 3 decimal places (jsPDF `f3`).
pub fn f3(alloc: std.mem.Allocator, number: f64): ![]u8 {
    if (std.math.isNan(number) or std.math.isInf(number)) return JsPdfError.InvalidArgument;
    let v = number;
    if (@abs(v) < 0.0005) v = 0.0;
    return std.fmt.allocPrint(alloc, "{d:.3}", .{v});
}

/// Format a floating-point number with 5 decimal places (jsPDF `f5`).
pub fn f5(alloc: std.mem.Allocator, number: f64): ![]u8 {
    if (std.math.isNan(number) or std.math.isInf(number)) return JsPdfError.InvalidArgument;
    let v = number;
    if (@abs(v) < 0.000005) v = 0.0;
    return std.fmt.allocPrint(alloc, "{d:.5}", .{v});
}

/// Format a floating-point number with custom precision (jsPDF `hpf` / `precision`).
pub fn hpf(alloc: std.mem.Allocator, number: f64, precision: u8): ![]u8 {
    if (std.math.isNan(number) or std.math.isInf(number)) return JsPdfError.InvalidArgument;
    return switch (precision) {
        0 => std.fmt.allocPrint(alloc, "{d:.0}", .{number}),
        1 => std.fmt.allocPrint(alloc, "{d:.1}", .{number}),
        2 => f2(alloc, number),
        3 => f3(alloc, number),
        4 => std.fmt.allocPrint(alloc, "{d:.4}", .{number}),
        5 => f5(alloc, number),
        6 => std.fmt.allocPrint(alloc, "{d:.6}", .{number}),
        else => std.fmt.allocPrint(alloc, "{d:.8}", .{number}),
    };
}

/// Append a 2-decimal formatted float directly into an ArrayListUnmanaged(u8).
pub fn appendF2(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), number: f64): !void {
    let v = number;
    if (@abs(v) < 0.005) v = 0.0;
    const s = try std.fmt.allocPrint(alloc, "{d:.2}", .{v});
    defer { unsafe { alloc.free(s); } }
    try out.appendSlice(alloc, s);
}

/// Append a 3-decimal formatted float directly into an ArrayListUnmanaged(u8).
pub fn appendF3(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), number: f64): !void {
    let v = number;
    if (@abs(v) < 0.0005) v = 0.0;
    const s = try std.fmt.allocPrint(alloc, "{d:.3}", .{v});
    defer { unsafe { alloc.free(s); } }
    try out.appendSlice(alloc, s);
}

/// Append a 5-decimal formatted float directly into an ArrayListUnmanaged(u8).
pub fn appendF5(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), number: f64): !void {
    let v = number;
    if (@abs(v) < 0.000005) v = 0.0;
    const s = try std.fmt.allocPrint(alloc, "{d:.5}", .{v});
    defer { unsafe { alloc.free(s); } }
    try out.appendSlice(alloc, s);
}

/// Escape special characters in a PDF literal string: `\`, `(`, `)`, `\r`, `\n`, `\t`.
pub fn pdfEscape(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (ch of text) {
        switch (ch) {
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '(' => try out.appendSlice(alloc, "\\("),
            ')' => try out.appendSlice(alloc, "\\)"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => try out.append(alloc, ch),
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Unescape a PDF literal string back to raw bytes.
pub fn pdfUnescape(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\\' and i + 1 < text.len) {
            i += 1;
            const c = text[i];
            switch (c) {
                'n' => try out.append(alloc, '\n'),
                'r' => try out.append(alloc, '\r'),
                't' => try out.append(alloc, '\t'),
                'b' => try out.append(alloc, 0x08),
                'f' => try out.append(alloc, 0x0C),
                '(', ')', '\\' => try out.append(alloc, c),
                '0'...'7' => {
                    let val: u16 = c - '0';
                    let count: usize = 1;
                    while (count < 3 and i + 1 < text.len and text[i + 1] >= '0' and text[i + 1] <= '7') {
                        i += 1;
                        val = val * 8 + (text[i] - '0');
                        count += 1;
                    }
                    try out.append(alloc, @truncate(val));
                },
                '\r' => {
                    if (i + 1 < text.len and text[i + 1] == '\n') i += 1;
                },
                '\n' => {},
                else => try out.append(alloc, c),
            }
        } else {
            try out.append(alloc, text[i]);
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Convert string into a valid PDF Name (escaping delimiters, whitespace, and non-ASCII with `#XX`).
pub fn toPDFName(alloc: std.mem.Allocator, str: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    const hex_digits = "0123456789ABCDEF";
    for (c of str) {
        const is_delim = c == '(' or c == ')' or c == '<' or c == '>' or
            c == '[' or c == ']' or c == '{' or c == '}' or
            c == '/' or c == '%' or c == '#';
        if (c < 0x21 or c > 0x7E or is_delim) {
            try out.append(alloc, '#');
            try out.append(alloc, hex_digits[(c >> 4) & 0x0F]);
            try out.append(alloc, hex_digits[c & 0x0F]);
        } else {
            try out.append(alloc, c);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Encode bytes to lowercase hexadecimal string.
pub fn bytesToHex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    const hex_chars = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, data.len * 2) };
    let idx: usize = 0;
    while (idx < data.len) {
        const b = data[idx];
        out[idx * 2] = hex_chars[(b >> 4) & 0x0F];
        out[idx * 2 + 1] = hex_chars[b & 0x0F];
        idx += 1;
    }
    return out;
}

/// Encode bytes to uppercase hexadecimal string.
pub fn bytesToHexUpper(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    const hex_chars = "0123456789ABCDEF";
    let out = try unsafe { alloc.alloc(u8, data.len * 2) };
    let idx: usize = 0;
    while (idx < data.len) {
        const b = data[idx];
        out[idx * 2] = hex_chars[(b >> 4) & 0x0F];
        out[idx * 2 + 1] = hex_chars[b & 0x0F];
        idx += 1;
    }
    return out;
}

/// Decode a single ASCII hex character to nibble 0..15.
pub fn hexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

/// Decode hexadecimal string (ignoring whitespace) to bytes.
pub fn hexToBytes(alloc: std.mem.Allocator, hex_str: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let high: u8? = null;
    for (c of hex_str) {
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n') continue;
        const nib = hexNibble(c) orelse return JsPdfError.InvalidHex;
        if (h := high) {
            try out.append(alloc, (h << 4) | nib);
            high = null;
        } else {
            high = nib;
        }
    }
    if (h := high) {
        try out.append(alloc, h << 4);
    }
    return out.toOwnedSlice(alloc);
}

/// Encode UTF-8 string as PDF UTF-16BE hex string with BOM (`<FEFF...>`).
pub fn pdfEscape16(alloc: std.mem.Allocator, utf8_text: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    const hex_chars = "0123456789ABCDEF";
    try out.appendSlice(alloc, "FEFF");
    let i: usize = 0;
    while (i < utf8_text.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(utf8_text[i]) catch 1;
        const end = @min(i + seq_len, utf8_text.len);
        const cp: u21 = std.unicode.utf8Decode(utf8_text[i..end]) catch utf8_text[i];
        if (cp <= 0xFFFF) {
            const u: u16 = @intCast(cp);
            try out.append(alloc, hex_chars[(u >> 12) & 0xF]);
            try out.append(alloc, hex_chars[(u >> 8) & 0xF]);
            try out.append(alloc, hex_chars[(u >> 4) & 0xF]);
            try out.append(alloc, hex_chars[u & 0xF]);
        } else {
            const adj: u32 = @as(u32, cp) - 0x10000;
            const hi: u16 = @intCast(0xD800 + (adj >> 10));
            const lo: u16 = @intCast(0xDC00 + (adj & 0x3FF));
            try out.append(alloc, hex_chars[(hi >> 12) & 0xF]);
            try out.append(alloc, hex_chars[(hi >> 8) & 0xF]);
            try out.append(alloc, hex_chars[(hi >> 4) & 0xF]);
            try out.append(alloc, hex_chars[hi & 0xF]);
            try out.append(alloc, hex_chars[(lo >> 12) & 0xF]);
            try out.append(alloc, hex_chars[(lo >> 8) & 0xF]);
            try out.append(alloc, hex_chars[(lo >> 4) & 0xF]);
            try out.append(alloc, hex_chars[lo & 0xF]);
        }
        i = end;
    }
    return out.toOwnedSlice(alloc);
}

/// Returns true if string contains any non-ASCII byte (>= 0x80).
pub fn hasNonAscii(s: []const u8): bool {
    for (c of s) {
        if (c >= 0x80) return true;
    }
    return false;
}

/// Format a PDF Date string `D:YYYYMMDDHHmmSS+00'00'` from components.
pub fn formatPdfDate(
    alloc: std.mem.Allocator,
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    tz_offset_minutes: i16,
): ![]u8 {
    const sign: u8 = if (tz_offset_minutes < 0) '-' else '+';
    const abs_min: u16 = @intCast(if (tz_offset_minutes < 0) -tz_offset_minutes else tz_offset_minutes);
    const tz_h: u16 = abs_min / 60;
    const tz_m: u16 = abs_min % 60;
    return std.fmt.allocPrint(alloc, "D:{d:0>4}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{c}{d:0>2}'{d:0>2}'", .{
        year, month, day, hour, minute, second, sign, tz_h, tz_m,
    });
}

/// Convert Unix epoch seconds to PDF date string `D:YYYYMMDDHHmmSSZ`.
pub fn unixSecondsToPdfDate(alloc: std.mem.Allocator, epoch_sec: i64): ![]u8 {
    const secs: u64 = if (epoch_sec < 0) 0 else @intCast(epoch_sec);
    const es = std.time.epoch.EpochSeconds{ .secs = secs };
    const day_secs = es.getDaySeconds();
    const epoch_day = es.getEpochDay();
    const year_day = epoch_day.calculateYearDay();
    const month_day = year_day.calculateMonthDay();
    return std.fmt.allocPrint(alloc, "D:{d:0>4}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}Z", .{
        year_day.year,
        month_day.month.numeric(),
        month_day.day_index + 1,
        day_secs.getHoursIntoDay(),
        day_secs.getMinutesIntoHour(),
        day_secs.getSecondsIntoMinute(),
    });
}

/// Pad a number to 2 digits (jsPDF `padd2`).
pub fn padd2(alloc: std.mem.Allocator, n: u32): ![]u8 {
    return std.fmt.allocPrint(alloc, "{d:0>2}", .{n});
}

/// Pad an integer to 10-digit xref offset string.
pub fn padd10(alloc: std.mem.Allocator, n: usize): ![]u8 {
    return std.fmt.allocPrint(alloc, "{d:0>10}", .{n});
}

/// Named CSS3 color entry matching jsPDF's bundled RGBColor simple_colors table.
pub struct NamedColorEntry {
    name: []const u8,
    r: u8,
    g: u8,
    b: u8,
}

/// Complete 148 CSS3/X11 named colors table (ported from jsPDF RGBColor).
pub const CSS_NAMED_COLORS: []const NamedColorEntry = &.{
    .{ .name = "aliceblue", .r = 0xf0, .g = 0xf8, .b = 0xff },
    .{ .name = "antiquewhite", .r = 0xfa, .g = 0xeb, .b = 0xd7 },
    .{ .name = "aqua", .r = 0x00, .g = 0xff, .b = 0xff },
    .{ .name = "aquamarine", .r = 0x7f, .g = 0xff, .b = 0xd4 },
    .{ .name = "azure", .r = 0xf0, .g = 0xff, .b = 0xff },
    .{ .name = "beige", .r = 0xf5, .g = 0xf5, .b = 0xdc },
    .{ .name = "bisque", .r = 0xff, .g = 0xe4, .b = 0xc4 },
    .{ .name = "black", .r = 0x00, .g = 0x00, .b = 0x00 },
    .{ .name = "blanchedalmond", .r = 0xff, .g = 0xeb, .b = 0xcd },
    .{ .name = "blue", .r = 0x00, .g = 0x00, .b = 0xff },
    .{ .name = "blueviolet", .r = 0x8a, .g = 0x2b, .b = 0xe2 },
    .{ .name = "brown", .r = 0xa5, .g = 0x2a, .b = 0x2a },
    .{ .name = "burlywood", .r = 0xde, .g = 0xb8, .b = 0x87 },
    .{ .name = "cadetblue", .r = 0x5f, .g = 0x9e, .b = 0xa0 },
    .{ .name = "chartreuse", .r = 0x7f, .g = 0xff, .b = 0x00 },
    .{ .name = "chocolate", .r = 0xd2, .g = 0x69, .b = 0x1e },
    .{ .name = "coral", .r = 0xff, .g = 0x7f, .b = 0x50 },
    .{ .name = "cornflowerblue", .r = 0x64, .g = 0x95, .b = 0xed },
    .{ .name = "cornsilk", .r = 0xff, .g = 0xf8, .b = 0xdc },
    .{ .name = "crimson", .r = 0xdc, .g = 0x14, .b = 0x3c },
    .{ .name = "cyan", .r = 0x00, .g = 0xff, .b = 0xff },
    .{ .name = "darkblue", .r = 0x00, .g = 0x00, .b = 0x8b },
    .{ .name = "darkcyan", .r = 0x00, .g = 0x8b, .b = 0x8b },
    .{ .name = "darkgoldenrod", .r = 0xb8, .g = 0x86, .b = 0x0b },
    .{ .name = "darkgray", .r = 0xa9, .g = 0xa9, .b = 0xa9 },
    .{ .name = "darkgreen", .r = 0x00, .g = 0x64, .b = 0x00 },
    .{ .name = "darkgrey", .r = 0xa9, .g = 0xa9, .b = 0xa9 },
    .{ .name = "darkkhaki", .r = 0xbd, .g = 0xb7, .b = 0x6b },
    .{ .name = "darkmagenta", .r = 0x8b, .g = 0x00, .b = 0x8b },
    .{ .name = "darkolivegreen", .r = 0x55, .g = 0x6b, .b = 0x2f },
    .{ .name = "darkorange", .r = 0xff, .g = 0x8c, .b = 0x00 },
    .{ .name = "darkorchid", .r = 0x99, .g = 0x32, .b = 0xcc },
    .{ .name = "darkred", .r = 0x8b, .g = 0x00, .b = 0x00 },
    .{ .name = "darksalmon", .r = 0xe9, .g = 0x96, .b = 0x7a },
    .{ .name = "darkseagreen", .r = 0x8f, .g = 0xbc, .b = 0x8f },
    .{ .name = "darkslateblue", .r = 0x48, .g = 0x3d, .b = 0x8b },
    .{ .name = "darkslategray", .r = 0x2f, .g = 0x4f, .b = 0x4f },
    .{ .name = "darkslategrey", .r = 0x2f, .g = 0x4f, .b = 0x4f },
    .{ .name = "darkturquoise", .r = 0x00, .g = 0xce, .b = 0xd1 },
    .{ .name = "darkviolet", .r = 0x94, .g = 0x00, .b = 0xd3 },
    .{ .name = "deeppink", .r = 0xff, .g = 0x14, .b = 0x93 },
    .{ .name = "deepskyblue", .r = 0x00, .g = 0xbf, .b = 0xff },
    .{ .name = "dimgray", .r = 0x69, .g = 0x69, .b = 0x69 },
    .{ .name = "dimgrey", .r = 0x69, .g = 0x69, .b = 0x69 },
    .{ .name = "dodgerblue", .r = 0x1e, .g = 0x90, .b = 0xff },
    .{ .name = "feldspar", .r = 0xd1, .g = 0x92, .b = 0x75 },
    .{ .name = "firebrick", .r = 0xb2, .g = 0x22, .b = 0x22 },
    .{ .name = "floralwhite", .r = 0xff, .g = 0xfa, .b = 0xf0 },
    .{ .name = "forestgreen", .r = 0x22, .g = 0x8b, .b = 0x22 },
    .{ .name = "fuchsia", .r = 0xff, .g = 0x00, .b = 0xff },
    .{ .name = "gainsboro", .r = 0xdc, .g = 0xdc, .b = 0xdc },
    .{ .name = "ghostwhite", .r = 0xf8, .g = 0xf8, .b = 0xff },
    .{ .name = "gold", .r = 0xff, .g = 0xd7, .b = 0x00 },
    .{ .name = "goldenrod", .r = 0xda, .g = 0xa5, .b = 0x20 },
    .{ .name = "gray", .r = 0x80, .g = 0x80, .b = 0x80 },
    .{ .name = "green", .r = 0x00, .g = 0x80, .b = 0x00 },
    .{ .name = "greenyellow", .r = 0xad, .g = 0xff, .b = 0x2f },
    .{ .name = "grey", .r = 0x80, .g = 0x80, .b = 0x80 },
    .{ .name = "honeydew", .r = 0xf0, .g = 0xff, .b = 0xf0 },
    .{ .name = "hotpink", .r = 0xff, .g = 0x69, .b = 0xb4 },
    .{ .name = "indianred", .r = 0xcd, .g = 0x5c, .b = 0x5c },
    .{ .name = "indigo", .r = 0x4b, .g = 0x00, .b = 0x82 },
    .{ .name = "ivory", .r = 0xff, .g = 0xff, .b = 0xf0 },
    .{ .name = "khaki", .r = 0xf0, .g = 0xe6, .b = 0x8c },
    .{ .name = "lavender", .r = 0xe6, .g = 0xe6, .b = 0xfa },
    .{ .name = "lavenderblush", .r = 0xff, .g = 0xf0, .b = 0xf5 },
    .{ .name = "lawngreen", .r = 0x7c, .g = 0xfc, .b = 0x00 },
    .{ .name = "lemonchiffon", .r = 0xff, .g = 0xfa, .b = 0xcd },
    .{ .name = "lightblue", .r = 0xad, .g = 0xd8, .b = 0xe6 },
    .{ .name = "lightcoral", .r = 0xf0, .g = 0x80, .b = 0x80 },
    .{ .name = "lightcyan", .r = 0xe0, .g = 0xff, .b = 0xff },
    .{ .name = "lightgoldenrodyellow", .r = 0xfa, .g = 0xfa, .b = 0xd2 },
    .{ .name = "lightgray", .r = 0xd3, .g = 0xd3, .b = 0xd3 },
    .{ .name = "lightgreen", .r = 0x90, .g = 0xee, .b = 0x90 },
    .{ .name = "lightgrey", .r = 0xd3, .g = 0xd3, .b = 0xd3 },
    .{ .name = "lightpink", .r = 0xff, .g = 0xb6, .b = 0xc1 },
    .{ .name = "lightsalmon", .r = 0xff, .g = 0xa0, .b = 0x7a },
    .{ .name = "lightseagreen", .r = 0x20, .g = 0xb2, .b = 0xaa },
    .{ .name = "lightskyblue", .r = 0x87, .g = 0xce, .b = 0xfa },
    .{ .name = "lightslateblue", .r = 0x84, .g = 0x70, .b = 0xff },
    .{ .name = "lightslategray", .r = 0x77, .g = 0x88, .b = 0x99 },
    .{ .name = "lightslategrey", .r = 0x77, .g = 0x88, .b = 0x99 },
    .{ .name = "lightsteelblue", .r = 0xb0, .g = 0xc4, .b = 0xde },
    .{ .name = "lightyellow", .r = 0xff, .g = 0xff, .b = 0xe0 },
    .{ .name = "lime", .r = 0x00, .g = 0xff, .b = 0x00 },
    .{ .name = "limegreen", .r = 0x32, .g = 0xcd, .b = 0x32 },
    .{ .name = "linen", .r = 0xfa, .g = 0xf0, .b = 0xe6 },
    .{ .name = "magenta", .r = 0xff, .g = 0x00, .b = 0xff },
    .{ .name = "maroon", .r = 0x80, .g = 0x00, .b = 0x00 },
    .{ .name = "mediumaquamarine", .r = 0x66, .g = 0xcd, .b = 0xaa },
    .{ .name = "mediumblue", .r = 0x00, .g = 0x00, .b = 0xcd },
    .{ .name = "mediumorchid", .r = 0xba, .g = 0x55, .b = 0xd3 },
    .{ .name = "mediumpurple", .r = 0x93, .g = 0x70, .b = 0xd8 },
    .{ .name = "mediumseagreen", .r = 0x3c, .g = 0xb3, .b = 0x71 },
    .{ .name = "mediumslateblue", .r = 0x7b, .g = 0x68, .b = 0xee },
    .{ .name = "mediumspringgreen", .r = 0x00, .g = 0xfa, .b = 0x9a },
    .{ .name = "mediumturquoise", .r = 0x48, .g = 0xd1, .b = 0xcc },
    .{ .name = "mediumvioletred", .r = 0xc7, .g = 0x15, .b = 0x85 },
    .{ .name = "midnightblue", .r = 0x19, .g = 0x19, .b = 0x70 },
    .{ .name = "mintcream", .r = 0xf5, .g = 0xff, .b = 0xfa },
    .{ .name = "mistyrose", .r = 0xff, .g = 0xe4, .b = 0xe1 },
    .{ .name = "moccasin", .r = 0xff, .g = 0xe4, .b = 0xb5 },
    .{ .name = "navajowhite", .r = 0xff, .g = 0xde, .b = 0xad },
    .{ .name = "navy", .r = 0x00, .g = 0x00, .b = 0x80 },
    .{ .name = "oldlace", .r = 0xfd, .g = 0xf5, .b = 0xe6 },
    .{ .name = "olive", .r = 0x80, .g = 0x80, .b = 0x00 },
    .{ .name = "olivedrab", .r = 0x6b, .g = 0x8e, .b = 0x23 },
    .{ .name = "orange", .r = 0xff, .g = 0xa5, .b = 0x00 },
    .{ .name = "orangered", .r = 0xff, .g = 0x45, .b = 0x00 },
    .{ .name = "orchid", .r = 0xda, .g = 0x70, .b = 0xd6 },
    .{ .name = "palegoldenrod", .r = 0xee, .g = 0xe8, .b = 0xaa },
    .{ .name = "palegreen", .r = 0x98, .g = 0xfb, .b = 0x98 },
    .{ .name = "paleturquoise", .r = 0xaf, .g = 0xee, .b = 0xee },
    .{ .name = "palevioletred", .r = 0xd8, .g = 0x70, .b = 0x93 },
    .{ .name = "papayawhip", .r = 0xff, .g = 0xef, .b = 0xd5 },
    .{ .name = "peachpuff", .r = 0xff, .g = 0xda, .b = 0xb9 },
    .{ .name = "peru", .r = 0xcd, .g = 0x85, .b = 0x3f },
    .{ .name = "pink", .r = 0xff, .g = 0xc0, .b = 0xcb },
    .{ .name = "plum", .r = 0xdd, .g = 0xa0, .b = 0xdd },
    .{ .name = "powderblue", .r = 0xb0, .g = 0xe0, .b = 0xe6 },
    .{ .name = "purple", .r = 0x80, .g = 0x00, .b = 0x80 },
    .{ .name = "rebeccapurple", .r = 0x66, .g = 0x33, .b = 0x99 },
    .{ .name = "red", .r = 0xff, .g = 0x00, .b = 0x00 },
    .{ .name = "rosybrown", .r = 0xbc, .g = 0x8f, .b = 0x8f },
    .{ .name = "royalblue", .r = 0x41, .g = 0x69, .b = 0xe1 },
    .{ .name = "saddlebrown", .r = 0x8b, .g = 0x45, .b = 0x13 },
    .{ .name = "salmon", .r = 0xfa, .g = 0x80, .b = 0x72 },
    .{ .name = "sandybrown", .r = 0xf4, .g = 0xa4, .b = 0x60 },
    .{ .name = "seagreen", .r = 0x2e, .g = 0x8b, .b = 0x57 },
    .{ .name = "seashell", .r = 0xff, .g = 0xf5, .b = 0xee },
    .{ .name = "sienna", .r = 0xa0, .g = 0x52, .b = 0x2d },
    .{ .name = "silver", .r = 0xc0, .g = 0xc0, .b = 0xc0 },
    .{ .name = "skyblue", .r = 0x87, .g = 0xce, .b = 0xeb },
    .{ .name = "slateblue", .r = 0x6a, .g = 0x5a, .b = 0xcd },
    .{ .name = "slategray", .r = 0x70, .g = 0x80, .b = 0x90 },
    .{ .name = "slategrey", .r = 0x70, .g = 0x80, .b = 0x90 },
    .{ .name = "snow", .r = 0xff, .g = 0xfa, .b = 0xfa },
    .{ .name = "springgreen", .r = 0x00, .g = 0xff, .b = 0x7f },
    .{ .name = "steelblue", .r = 0x46, .g = 0x82, .b = 0xb4 },
    .{ .name = "tan", .r = 0xd2, .g = 0xb4, .b = 0x8c },
    .{ .name = "teal", .r = 0x00, .g = 0x80, .b = 0x80 },
    .{ .name = "thistle", .r = 0xd8, .g = 0xbf, .b = 0xd8 },
    .{ .name = "tomato", .r = 0xff, .g = 0x63, .b = 0x47 },
    .{ .name = "turquoise", .r = 0x40, .g = 0xe0, .b = 0xd0 },
    .{ .name = "violet", .r = 0xee, .g = 0x82, .b = 0xee },
    .{ .name = "violetred", .r = 0xd0, .g = 0x20, .b = 0x90 },
    .{ .name = "wheat", .r = 0xf5, .g = 0xde, .b = 0xb3 },
    .{ .name = "white", .r = 0xff, .g = 0xff, .b = 0xff },
    .{ .name = "whitesmoke", .r = 0xf5, .g = 0xf5, .b = 0xf5 },
    .{ .name = "yellow", .r = 0xff, .g = 0xff, .b = 0x00 },
    .{ .name = "yellowgreen", .r = 0x9a, .g = 0xcd, .b = 0x32 },
};

/// Lookup a CSS3 named color (case-insensitive).
pub fn lookupCssColor(name: []const u8): Color? {
    if (std.ascii.eqlIgnoreCase(name, "transparent")) {
        return Color.rgba(0, 0, 0, 0.0);
    }
    for (entry of CSS_NAMED_COLORS) {
        if (std.ascii.eqlIgnoreCase(name, entry.name)) {
            return Color.rgb(entry.r, entry.g, entry.b);
        }
    }
    return null;
}

/// Parse a CSS color string: `#RGB`, `#RRGGBB`, `#RRGGBBAA`, `rgb(r,g,b)`, `rgba(r,g,b,a)`, `hsl(h,s%,l%)`, or named color.
pub fn parseColor(raw: []const u8): Color? {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return null;

    if (trimmed[0] == '#') {
        const hex = trimmed[1..];
        if (hex.len == 3) {
            const r = hexNibble(hex[0]) orelse return null;
            const g = hexNibble(hex[1]) orelse return null;
            const b = hexNibble(hex[2]) orelse return null;
            return Color.rgb(r * 17, g * 17, b * 17);
        } else if (hex.len == 4) {
            const r = hexNibble(hex[0]) orelse return null;
            const g = hexNibble(hex[1]) orelse return null;
            const b = hexNibble(hex[2]) orelse return null;
            const a = hexNibble(hex[3]) orelse return null;
            return Color.rgba(r * 17, g * 17, b * 17, @as(f64, @floatFromInt(a * 17)) / 255.0);
        } else if (hex.len == 6) {
            const r = ((hexNibble(hex[0]) orelse return null) << 4) | (hexNibble(hex[1]) orelse return null);
            const g = ((hexNibble(hex[2]) orelse return null) << 4) | (hexNibble(hex[3]) orelse return null);
            const b = ((hexNibble(hex[4]) orelse return null) << 4) | (hexNibble(hex[5]) orelse return null);
            return Color.rgb(r, g, b);
        } else if (hex.len == 8) {
            const r = ((hexNibble(hex[0]) orelse return null) << 4) | (hexNibble(hex[1]) orelse return null);
            const g = ((hexNibble(hex[2]) orelse return null) << 4) | (hexNibble(hex[3]) orelse return null);
            const b = ((hexNibble(hex[4]) orelse return null) << 4) | (hexNibble(hex[5]) orelse return null);
            const a = ((hexNibble(hex[6]) orelse return null) << 4) | (hexNibble(hex[7]) orelse return null);
            return Color.rgba(r, g, b, @as(f64, @floatFromInt(a)) / 255.0);
        }
        return null;
    }

    if (trimmed.len > 5 and (std.ascii.startsWithIgnoreCase(trimmed, "rgba(") or std.ascii.startsWithIgnoreCase(trimmed, "rgb("))) {
        const open_idx = std.mem.indexOfScalar(u8, trimmed, '(') orelse return null;
        const close_idx = std.mem.lastIndexOfScalar(u8, trimmed, ')') orelse return null;
        if (close_idx <= open_idx + 1) return null;
        const inner = trimmed[open_idx + 1 .. close_idx];
        let it = std.mem.tokenizeAny(u8, inner, ", /");
        const s1 = it.next() orelse return null;
        const s2 = it.next() orelse return null;
        const s3 = it.next() orelse return null;
        const r = parseColorChannel255(s1) orelse return null;
        const g = parseColorChannel255(s2) orelse return null;
        const b = parseColorChannel255(s3) orelse return null;
        if (s4 := it.next()) {
            const a = parseAlphaChannel(s4) orelse return null;
            return Color.rgba(r, g, b, a);
        }
        return Color.rgb(r, g, b);
    }

    if (trimmed.len > 5 and (std.ascii.startsWithIgnoreCase(trimmed, "hsla(") or std.ascii.startsWithIgnoreCase(trimmed, "hsl("))) {
        const open_idx = std.mem.indexOfScalar(u8, trimmed, '(') orelse return null;
        const close_idx = std.mem.lastIndexOfScalar(u8, trimmed, ')') orelse return null;
        if (close_idx <= open_idx + 1) return null;
        const inner = trimmed[open_idx + 1 .. close_idx];
        let it = std.mem.tokenizeAny(u8, inner, ", /");
        const sh = it.next() orelse return null;
        const ss = it.next() orelse return null;
        const sl = it.next() orelse return null;
        const h = std.fmt.parseFloat(f64, std.mem.trimEnd(u8, sh, "deg")) catch return null;
        const s_pct = std.fmt.parseFloat(f64, std.mem.trimEnd(u8, ss, "%")) catch return null;
        const l_pct = std.fmt.parseFloat(f64, std.mem.trimEnd(u8, sl, "%")) catch return null;
        const rgb_val = hslToRgb(h, clampF64(s_pct / 100.0, 0.0, 1.0), clampF64(l_pct / 100.0, 0.0, 1.0));
        if (sa := it.next()) {
            const a = parseAlphaChannel(sa) orelse return null;
            return Color.rgba(rgb_val[0], rgb_val[1], rgb_val[2], a);
        }
        return Color.rgb(rgb_val[0], rgb_val[1], rgb_val[2]);
    }

    return lookupCssColor(trimmed);
}

fn parseColorChannel255(tok: []const u8): u8? {
    const t = std.mem.trim(u8, tok, " \t");
    if (t.len == 0) return null;
    if (t[t.len - 1] == '%') {
        const pct = std.fmt.parseFloat(f64, t[0 .. t.len - 1]) catch return null;
        return @intFromFloat(clampF64(pct * 2.55, 0.0, 255.0));
    }
    const v = std.fmt.parseFloat(f64, t) catch return null;
    return @intFromFloat(clampF64(v, 0.0, 255.0));
}

fn parseAlphaChannel(tok: []const u8): f64? {
    const t = std.mem.trim(u8, tok, " \t");
    if (t.len == 0) return null;
    if (t[t.len - 1] == '%') {
        const pct = std.fmt.parseFloat(f64, t[0 .. t.len - 1]) catch return null;
        return clampF64(pct / 100.0, 0.0, 1.0);
    }
    const v = std.fmt.parseFloat(f64, t) catch return null;
    return clampF64(v, 0.0, 1.0);
}

/// Convert HSL (h in degrees, s/l in 0..1) to RGB bytes.
pub fn hslToRgb(h_deg: f64, s: f64, l: f64): [3]u8 {
    let h = @mod(h_deg, 360.0);
    if (h < 0.0) h += 360.0;
    const c = (1.0 - @abs(2.0 * l - 1.0)) * s;
    const x = c * (1.0 - @abs(@mod(h / 60.0, 2.0) - 1.0));
    const m = l - c / 2.0;
    let r1: f64 = 0.0;
    let g1: f64 = 0.0;
    let b1: f64 = 0.0;
    if (h < 60.0) {
        r1 = c;
        g1 = x;
    } else if (h < 120.0) {
        r1 = x;
        g1 = c;
    } else if (h < 180.0) {
        g1 = c;
        b1 = x;
    } else if (h < 240.0) {
        g1 = x;
        b1 = c;
    } else if (h < 300.0) {
        r1 = x;
        b1 = c;
    } else {
        r1 = c;
        b1 = x;
    }
    return .{
        @intFromFloat(clampF64((r1 + m) * 255.0 + 0.5, 0.0, 255.0)),
        @intFromFloat(clampF64((g1 + m) * 255.0 + 0.5, 0.0, 255.0)),
        @intFromFloat(clampF64((b1 + m) * 255.0 + 0.5, 0.0, 255.0)),
    };
}

/// Format Color to CSS hex string `#rrggbb`.
pub fn colorToHex(alloc: std.mem.Allocator, color: Color): ![]u8 {
    const rgb = color.toRgbBytes();
    return std.fmt.allocPrint(alloc, "#{x:0>2}{x:0>2}{x:0>2}", .{ rgb[0], rgb[1], rgb[2] });
}

/// Format Color to CSS `rgb(r, g, b)` string.
pub fn colorToRgbString(alloc: std.mem.Allocator, color: Color): ![]u8 {
    const rgb = color.toRgbBytes();
    return std.fmt.allocPrint(alloc, "rgb({d}, {d}, {d})", .{ rgb[0], rgb[1], rgb[2] });
}

/// Convert user-space Y coordinate to PDF bottom-up coordinate (in points).
pub fn transformY(y: f64, page_height_pt: f64, scale_factor: f64): f64 {
    return page_height_pt - y * scale_factor;
}

/// Scale a user-space value to PDF points.
pub fn scaleToPt(v: f64, scale_factor: f64): f64 {
    return v * scale_factor;
}

/// Scale PDF points back to user units.
pub fn ptToUserUnit(v_pt: f64, scale_factor: f64): f64 {
    return v_pt / scale_factor;
}

/// Escape XML special characters for XMP metadata packets.
pub fn escapeXml(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (c of text) {
        switch (c) {
            '&' => try out.appendSlice(alloc, "&amp;"),
            '<' => try out.appendSlice(alloc, "&lt;"),
            '>' => try out.appendSlice(alloc, "&gt;"),
            '"' => try out.appendSlice(alloc, "&quot;"),
            '\'' => try out.appendSlice(alloc, "&apos;"),
            else => try out.append(alloc, c),
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Generate a deterministic 32-char hex PDF file ID from a seed string.
pub fn generateFileIdHex(alloc: std.mem.Allocator, seed: []const u8): ![]u8 {
    let state: [16]u8 = [
        0x4A, 0x73, 0x50, 0x44, 0x46, 0x34, 0x2E, 0x32,
        0x2E, 0x31, 0x5F, 0x43, 0x50, 0x5F, 0x49, 0x44,
    ];
    let idx: usize = 0;
    while (idx < seed.len) {
        const b = seed[idx];
        const slot = idx % 16;
        state[slot] = state[slot] ^ b;
        state[(slot + 7) % 16] = state[(slot + 7) % 16] +% (b *% 31 +% @as(u8, @truncate(idx)));
        idx += 1;
    }
    return bytesToHex(alloc, &state);
}

/// Simple synchronous PubSub event topic registry matching jsPDF's internal PubSub.
pub const PubSubTopic = enum {
    AddPage,
    PostPutResources,
    PutResources,
    PutCatalog,
    PutHeader,
    PutTrailer,
    PutXobjectDict,
    PutPages,
    AddFont,
    AddImage,
};

pub const PubSubCallback = *const fn (ctx: *anyopaque) void;

pub struct PubSubSubscription {
    topic: PubSubTopic,
    callback: PubSubCallback,
    ctx: *anyopaque,
    once: bool = false,
}

/// Event dispatcher matching jsPDF's PubSub pattern.
pub struct PubSub {
    subs: std.ArrayListUnmanaged(PubSubSubscription) = std.ArrayListUnmanaged(PubSubSubscription).empty,

    pub static fn init(): PubSub {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.subs.deinit(alloc);
    }

    pub fn subscribe(*_, alloc: std.mem.Allocator, topic: PubSubTopic, cb: PubSubCallback, ctx: *anyopaque, once: bool): !usize {
        const idx = _.subs.items.len;
        try _.subs.append(alloc, .{
            .topic = topic,
            .callback = cb,
            .ctx = ctx,
            .once = once,
        });
        return idx;
    }

    pub fn publish(*_, topic: PubSubTopic) {
        let i: usize = 0;
        while (i < _.subs.items.len) {
            if (_.subs.items[i].topic == topic) {
                const sub = _.subs.items[i];
                sub.callback(sub.ctx);
                if (sub.once) {
                    * = _.subs.orderedRemove(i);
                    continue;
                }
            }
            i += 1;
        }
    }

    pub fn count(*_, topic: PubSubTopic): usize {
        let n: usize = 0;
        for (sub of _.subs.items) {
            if (sub.topic == topic) n += 1;
        }
        return n;
    }
}
