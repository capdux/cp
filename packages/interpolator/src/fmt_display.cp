// Alignment/padding engine and Display / Debug / Hex-Debug formatters.
const std = @import("std");
import { Alignment, FormatSpec, Sign } from "./parser.cp";
import { Formattable } from "./formattable.cp";
import { ErrorDetail, Trait, recordDetail } from "./error.cp";

/// Resolved numeric formatting parameters after evaluating dynamic width/precision.
pub struct ResolvedSpec {
    pub fill: u21,
    pub alignment: Alignment,
    pub sign: Sign,
    pub alternate: bool,
    pub zero_pad: bool,
    pub width: usize?,
    pub precision: usize?,
    pub start_idx: usize,
}

/// Counts UTF-8 scalar codepoints in `s` for alignment width calculation.
pub fn utf8CharCount(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const step = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        i += @min(step, s.len - i);
        count += 1;
    }
    return count;
}

/// Truncates UTF-8 string `s` to at most `max_chars` Unicode scalar values.
pub fn truncateUtf8Chars(s: []const u8, max_chars: usize): []const u8 {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len and count < max_chars) {
        const step = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        i += @min(step, s.len - i);
        count += 1;
    }
    return s[0..i];
}

/// Appends a single Unicode scalar `cp` encoded as UTF-8.
pub fn appendCodepoint(allocator: std.mem.Allocator, out: *std.ArrayList(u8), cp: u21)! {
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(cp, &buf) catch {
        try out.append(allocator, ' ');
        return;
    };
    try out.appendSlice(allocator, buf[0..len]);
}

/// Appends `count` copies of fill codepoint `cp`.
pub fn appendFill(allocator: std.mem.Allocator, out: *std.ArrayList(u8), cp: u21, count: usize)! {
    if (count == 0) return;
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(cp, &buf) catch 1;
    if (len == 1) {
        try out.appendNTimes(allocator, buf[0], count);
        return;
    }
    for (i of 0..count) {
        * = i;
        try out.appendSlice(allocator, buf[0..len]);
    }
}

/// Writes `content` padded according to `spec` with `default_align` (`.left` for strings, `.right` for numbers).
pub fn writeAligned(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    content: []const u8,
    spec: ResolvedSpec,
    default_align: Alignment,
)! {
    const target_width = spec.width orelse {
        try out.appendSlice(allocator, content);
        return;
    };
    const content_chars = utf8CharCount(content);
    if (content_chars >= target_width) {
        try out.appendSlice(allocator, content);
        return;
    }
    const pad = target_width - content_chars;
    const align_mode = if (spec.alignment == .none) default_align else spec.alignment;
    switch (align_mode) {
        .left, .none => {
            try out.appendSlice(allocator, content);
            try appendFill(allocator, out, spec.fill, pad);
        },
        .right => {
            try appendFill(allocator, out, spec.fill, pad);
            try out.appendSlice(allocator, content);
        },
        .center => {
            const left_pad = pad / 2;
            const right_pad = pad - left_pad;
            try appendFill(allocator, out, spec.fill, left_pad);
            try out.appendSlice(allocator, content);
            try appendFill(allocator, out, spec.fill, right_pad);
        },
    }
}

/// Writes a numeric string with separate `prefix` (sign + radix prefix like `"-0x"`) and `digits`,
/// supporting zero-padding (`:05`, `:+05`, `:#08x`) between prefix and digits as in Rust `std::fmt`.
pub fn writeNumericAligned(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    prefix: []const u8,
    digits: []const u8,
    spec: ResolvedSpec,
)! {
    const total_len = prefix.len + digits.len;
    const target_width = spec.width orelse 0;
    if (spec.zero_pad and spec.alignment == .none and target_width > total_len) {
        try out.appendSlice(allocator, prefix);
        try out.appendNTimes(allocator, '0', target_width - total_len);
        try out.appendSlice(allocator, digits);
        return;
    }
    let combined = std.ArrayList(u8).empty;
    defer combined.deinit(allocator);
    try combined.ensureTotalCapacity(allocator, total_len);
    try combined.appendSlice(allocator, prefix);
    try combined.appendSlice(allocator, digits);
    try writeAligned(allocator, out, combined.items, spec, .right);
}

/// Formats a `Formattable` using the `Display` trait (`{}`).
pub fn formatDisplay(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.display)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .display, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    switch (value) {
        .str => |s| {
            const clipped = if (p := spec.precision) truncateUtf8Chars(s, p) else s;
            try writeAligned(allocator, out, clipped, spec, .left);
        },
        .display_only => |s| {
            const clipped = if (p := spec.precision) truncateUtf8Chars(s, p) else s;
            try writeAligned(allocator, out, clipped, spec, .left);
        },
        .boolean => |b| {
            const text = if (b) "true" else "false";
            const clipped = if (p := spec.precision) truncateUtf8Chars(text, p) else text;
            try writeAligned(allocator, out, clipped, spec, .left);
        },
        .char_val => |cp| {
            let buf: [4]u8 = undefined;
            const len = std.unicode.utf8Encode(cp, &buf) catch 0;
            try writeAligned(allocator, out, buf[0..len], spec, .left);
        },
        .int => |v| {
            try formatSignedDecimal(allocator, out, v, spec);
        },
        .uint => |v| {
            try formatUnsignedDecimal(allocator, out, v, spec);
        },
        .float => |v| {
            try formatFloatDecimal(allocator, out, v, spec);
        },
        else => {
            recordDetail(detail_out, ErrorDetail {
                .missing_trait_impl = .{ .trait = .display, .index = spec.start_idx },
            });
            return error.MissingTraitImpl;
        },
    }
}

/// Formats a signed 128-bit integer in base 10.
pub fn formatSignedDecimal(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    v: i128,
    spec: ResolvedSpec,
)! {
    const is_neg = v < 0;
    const mag: u128 = if (is_neg) @as(u128, @intCast(-(v + 1))) + 1 else @as(u128, @intCast(v));
    let digit_buf: [132]u8 = undefined;
    const digits = formatU128Radix(&digit_buf, mag, 10, false);
    const prefix: []const u8 = if (is_neg) "-" else if (spec.sign == .plus) "+" else "";
    try writeNumericAligned(allocator, out, prefix, digits, spec);
}

/// Formats an unsigned 128-bit integer in base 10.
pub fn formatUnsignedDecimal(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    v: u128,
    spec: ResolvedSpec,
)! {
    let digit_buf: [132]u8 = undefined;
    const digits = formatU128Radix(&digit_buf, v, 10, false);
    const prefix: []const u8 = if (spec.sign == .plus) "+" else "";
    try writeNumericAligned(allocator, out, prefix, digits, spec);
}

/// Formats a floating-point number in fixed or default decimal notation.
pub fn formatFloatDecimal(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    v: f64,
    spec: ResolvedSpec,
)! {
    if (std.math.isNan(v)) {
        try writeAligned(allocator, out, "NaN", spec, .right);
        return;
    }
    const is_neg = std.math.signbit(v);
    const abs_v = @abs(v);
    const prefix: []const u8 = if (is_neg) "-" else if (spec.sign == .plus) "+" else "";

    if (std.math.isInf(v)) {
        try writeNumericAligned(allocator, out, prefix, "inf", spec);
        return;
    }

    let tmp = std.ArrayList(u8).empty;
    defer tmp.deinit(allocator);
    if (prec := spec.precision) {
        try formatFixedFloat(allocator, &tmp, abs_v, prec);
    } else {
        let buf: [128]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{ abs_v }) catch return error.FmtError;
        try tmp.appendSlice(allocator, s);
    }
    try writeNumericAligned(allocator, out, prefix, tmp.items, spec);
}

/// Formats a non-negative finite `f64` with exact fixed decimal places `prec` (rounded half-away).
pub fn formatFixedFloat(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    abs_v: f64,
    prec: usize,
)! {
    const clamped_prec = @min(prec, 18);
    let scale: f64 = 1.0;
    for (i of 0..clamped_prec) {
        * = i;
        scale *= 10.0;
    }
    const scaled = @round(abs_v * scale);
    const int_part_f = @floor(scaled / scale);
    const frac_part_f = scaled - int_part_f * scale;

    if (int_part_f >= 1e18) {
        let buf: [128]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{ abs_v }) catch return error.FmtError;
        try out.appendSlice(allocator, s);
        return;
    }

    const int_u: u64 = @intFromFloat(int_part_f);
    let ibuf: [32]u8 = undefined;
    const is = std.fmt.bufPrint(&ibuf, "{d}", .{ int_u }) catch unreachable;
    try out.appendSlice(allocator, is);

    if (clamped_prec > 0) {
        try out.append(allocator, '.');
        let frac_u: u64 = @intFromFloat(@max(0.0, frac_part_f));
        let fbuf: [32]u8 = undefined;
        let idx: usize = clamped_prec;
        while (idx > 0) {
            idx -= 1;
            fbuf[idx] = '0' + @as(u8, @intCast(frac_u % 10));
            frac_u /= 10;
        }
        try out.appendSlice(allocator, fbuf[0..clamped_prec]);
    }
}

/// Shared radix formatter for `u128` into a caller-provided scratch buffer (radix 2, 8, 10, 16).
pub fn formatU128Radix(buf: *[132]u8, value: u128, radix: u128, upper: bool): []const u8 {
    const alphabet = if (upper) "0123456789ABCDEF" else "0123456789abcdef";
    if (value == 0) {
        buf[131] = '0';
        return buf[131..132];
    }
    let pos: usize = 132;
    let cur = value;
    while (cur > 0) {
        pos -= 1;
        const rem: usize = @intCast(cur % radix);
        buf[pos] = alphabet[rem];
        cur /= radix;
    }
    return buf[pos..132];
}

/// Formats a `Formattable` using `Debug` (`:?`), `LowerHexQuestion` (`:x?`), or `UpperHexQuestion` (`:X?`).
pub const DebugHexMode = enum { none, lower, upper };

pub fn formatDebug(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    spec: ResolvedSpec,
    hex_mode: DebugHexMode,
    detail_out: (*ErrorDetail)?,
)! {
    if (!value.supportsTrait(.debug)) {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .debug, .index = spec.start_idx },
        });
        return error.MissingTraitImpl;
    }
    let tmp = std.ArrayList(u8).empty;
    defer tmp.deinit(allocator);
    try writeDebugInner(allocator, &tmp, value, spec.alternate, hex_mode, 0);
    try writeAligned(allocator, out, tmp.items, spec, .left);
}

fn writeDebugInner(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    pretty: bool,
    hex_mode: DebugHexMode,
    indent: usize,
)! {
    switch (value) {
        .str => |s| try appendEscapedDebugString(allocator, out, s),
        .debug_only => |s| try out.appendSlice(allocator, s),
        .display_only => |s| try appendEscapedDebugString(allocator, out, s),
        .boolean => |b| try out.appendSlice(allocator, if (b) "true" else "false"),
        .char_val => |cp| {
            try out.append(allocator, '\'');
            try appendEscapedChar(allocator, out, cp);
            try out.append(allocator, '\'');
        },
        .int => |v| {
            let dbuf: [132]u8 = undefined;
            if (hex_mode == .none) {
                const is_neg = v < 0;
                const mag: u128 = if (is_neg) @as(u128, @intCast(-(v + 1))) + 1 else @as(u128, @intCast(v));
                if (is_neg) try out.append(allocator, '-');
                try out.appendSlice(allocator, formatU128Radix(&dbuf, mag, 10, false));
            } else {
                const mag: u128 = @bitCast(v);
                try out.appendSlice(allocator, formatU128Radix(&dbuf, mag, 16, hex_mode == .upper));
            }
        },
        .uint => |v| {
            let dbuf: [132]u8 = undefined;
            if (hex_mode == .none) {
                try out.appendSlice(allocator, formatU128Radix(&dbuf, v, 10, false));
            } else {
                try out.appendSlice(allocator, formatU128Radix(&dbuf, v, 16, hex_mode == .upper));
            }
        },
        .float => |v| {
            let fbuf: [128]u8 = undefined;
            const s = std.fmt.bufPrint(&fbuf, "{d}", .{ v }) catch return error.FmtError;
            try out.appendSlice(allocator, s);
            if (std.mem.indexOfScalar(u8, s, '.') == null and !std.math.isNan(v) and !std.math.isInf(v)) {
                try out.appendSlice(allocator, ".0");
            }
        },
        .pointer => |addr| {
            let dbuf: [132]u8 = undefined;
            try out.appendSlice(allocator, "0x");
            try out.appendSlice(allocator, formatU128Radix(&dbuf, @as(u128, addr), 16, false));
        },
        .list => |items| {
            if (items.len == 0) {
                try out.appendSlice(allocator, "[]");
                return;
            }
            if (pretty) {
                try out.appendSlice(allocator, "[\n");
                for (i of 0..items.len) {
                    try out.appendNTimes(allocator, ' ', indent + 4);
                    try writeDebugInner(allocator, out, items[i], pretty, hex_mode, indent + 4);
                    try out.appendSlice(allocator, ",\n");
                }
                try out.appendNTimes(allocator, ' ', indent);
                try out.append(allocator, ']');
            } else {
                try out.append(allocator, '[');
                for (i of 0..items.len) {
                    if (i > 0) try out.appendSlice(allocator, ", ");
                    try writeDebugInner(allocator, out, items[i], false, hex_mode, indent);
                }
                try out.append(allocator, ']');
            }
        },
    }
}

fn appendEscapedDebugString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8)! {
    try out.append(allocator, '"');
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == '\\') {
            try out.appendSlice(allocator, "\\\\");
            i += 1;
        } else if (b == '"') {
            try out.appendSlice(allocator, "\\\"");
            i += 1;
        } else if (b == '\n') {
            try out.appendSlice(allocator, "\\n");
            i += 1;
        } else if (b == '\r') {
            try out.appendSlice(allocator, "\\r");
            i += 1;
        } else if (b == '\t') {
            try out.appendSlice(allocator, "\\t");
            i += 1;
        } else if (b == 0) {
            try out.appendSlice(allocator, "\\0");
            i += 1;
        } else if (b < 0x20 or b == 0x7F) {
            let ebuf: [8]u8 = undefined;
            const es = std.fmt.bufPrint(&ebuf, "\\u{{{x}}}", .{ b }) catch unreachable;
            try out.appendSlice(allocator, es);
            i += 1;
        } else {
            try out.append(allocator, b);
            i += 1;
        }
    }
    try out.append(allocator, '"');
}

fn appendEscapedChar(allocator: std.mem.Allocator, out: *std.ArrayList(u8), cp: u21)! {
    if (cp == '\'') {
        try out.appendSlice(allocator, "\\'");
    } else if (cp == '\\') {
        try out.appendSlice(allocator, "\\\\");
    } else if (cp == '\n') {
        try out.appendSlice(allocator, "\\n");
    } else if (cp == '\r') {
        try out.appendSlice(allocator, "\\r");
    } else if (cp == '\t') {
        try out.appendSlice(allocator, "\\t");
    } else {
        try appendCodepoint(allocator, out, cp);
    }
}
