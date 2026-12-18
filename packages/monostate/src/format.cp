// Stack-allocated formatting buffer and numeric/string/char formatting helpers.
// Mirrors crates.io/monostate@1.0.3 src/format.rs, binary.rs, octal.rs,
// lower_hex.rs, upper_hex.rs, lower_exp.rs, upper_exp.rs, debug.rs, display.rs.

const std = @import("std");

pub error MonostateErr {
    InvalidType,
    InvalidValue,
    InvalidCharLength,
    InvalidUtf8,
    OutOfRange,
    MissingField,
    ExpectedObject,
    BufferTooSmall,
    OutOfMemory,
}

/// Fixed-capacity stack formatting buffer (mirrors `monostate::format::Buf`).
pub struct FormatBuf {
    buf: [128]u8 = undefined;
    pos: usize = 0;

    pub static fn init(): FormatBuf {
        return .{ .buf = undefined, .pos = 0 };
    }

    pub fn len(): usize {
        return _.pos;
    }

    pub fn remaining(): usize {
        return _.buf.len - _.pos;
    }

    pub fn clear(*_) {
        _.pos = 0;
    }

    pub fn writeByte(*_, b: u8): void! {
        if (_.pos >= _.buf.len) return MonostateErr.BufferTooSmall;
        _.buf[_.pos] = b;
        _.pos += 1;
    }

    pub fn writeSlice(*_, s: []const u8): void! {
        if (_.pos + s.len > _.buf.len) return MonostateErr.BufferTooSmall;
        @memcpy(_.buf[_.pos..(_.pos + s.len)], s);
        _.pos += s.len;
    }

    pub fn asSlice(*_): []const u8 {
        return _.buf[0.._.pos];
    }

    pub fn toOwnedSlice(allocator: std.mem.Allocator): ([]u8)! {
        return allocator.dupe(u8, _.buf[0.._.pos]);
    }
}

/// Formats an unsigned 128-bit integer in base 2, 8, 10, or 16 into `out`.
pub fn formatUnsignedRadix(
    allocator: std.mem.Allocator,
    val: u128,
    radix: u8,
    uppercase: bool,
    prefix: []const u8,
): ([]u8)! {
    const digits_lower = "0123456789abcdef";
    const digits_upper = "0123456789ABCDEF";
    const alphabet = if (uppercase) digits_upper else digits_lower;

    let tmp: [130]u8 = undefined;
    let count: usize = 0;
    if (val == 0) {
        tmp[0] = '0';
        count = 1;
    } else {
        let cur = val;
        const base: u128 = radix;
        while (cur > 0) {
            const rem: usize = @intCast(cur % base);
            tmp[count] = alphabet[rem];
            count += 1;
            cur = cur / base;
        }
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    if (prefix.len > 0) {
        try out.appendSlice(allocator, prefix);
    }
    let idx = count;
    while (idx > 0) {
        idx -= 1;
        try out.append(allocator, tmp[idx]);
    }
    return out.toOwnedSlice(allocator);
}

/// Formats a signed 128-bit integer in decimal (base 10).
pub fn formatSignedDec(allocator: std.mem.Allocator, val: i128): ([]u8)! {
    if (val >= 0) {
        return formatUnsignedRadix(allocator, @intCast(val), 10, false, "");
    }
    const mag: u128 = @intCast(-val);
    return formatUnsignedRadix(allocator, mag, 10, false, "-");
}

/// Formats a signed 128-bit integer in binary, octal, or hex using two's complement of width `bits`.
pub fn formatSignedRadix(
    allocator: std.mem.Allocator,
    val: i128,
    bits: u8,
    radix: u8,
    uppercase: bool,
    prefix: []const u8,
): ([]u8)! {
    let raw: u128 = @bitCast(val);
    if (bits < 128) {
        const shift: u7 = @intCast(bits);
        const mask: u128 = (@as(u128, 1) << shift) - 1;
        raw = raw & mask;
    }
    return formatUnsignedRadix(allocator, raw, radix, uppercase, prefix);
}

/// Formats an unsigned 128-bit integer in scientific notation (`lower_exp` or `upper_exp`).
pub fn formatUnsignedExp(allocator: std.mem.Allocator, val: u128, uppercase: bool): ([]u8)! {
    const dec_buf = try formatUnsignedRadix(allocator, val, 10, false, "");
    defer allocator.free(dec_buf);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, dec_buf[0]);

    // Trim trailing zeros from fractional mantissa
    let end = dec_buf.len;
    while (end > 1 and dec_buf[end - 1] == '0') {
        end -= 1;
    }
    if (end > 1) {
        try out.append(allocator, '.');
        try out.appendSlice(allocator, dec_buf[1..end]);
    }
    try out.append(allocator, if (uppercase) 'E' else 'e');
    const exp: usize = dec_buf.len - 1;
    let exp_buf: [32]u8 = undefined;
    const exp_str = try std.fmt.bufPrint(&exp_buf, "{d}", .{exp});
    try out.appendSlice(allocator, exp_str);
    return out.toOwnedSlice(allocator);
}

/// Formats a signed 128-bit integer in scientific notation (`lower_exp` or `upper_exp`).
pub fn formatSignedExp(allocator: std.mem.Allocator, val: i128, uppercase: bool): ([]u8)! {
    if (val >= 0) {
        return formatUnsignedExp(allocator, @intCast(val), uppercase);
    }
    const mag: u128 = @intCast(-val);
    const body = try formatUnsignedExp(allocator, mag, uppercase);
    defer allocator.free(body);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '-');
    try out.appendSlice(allocator, body);
    return out.toOwnedSlice(allocator);
}

/// Writes a JSON-escaped quoted string into `out`.
pub fn writeJsonQuotedStr(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void! {
    try out.append(allocator, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            0x08 => try out.appendSlice(allocator, "\\b"),
            0x0C => try out.appendSlice(allocator, "\\f"),
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = undefined;
                    const formatted = try std.fmt.bufPrint(&esc, "\\u{x:0>4}", .{c});
                    try out.appendSlice(allocator, formatted);
                } else {
                    try out.append(allocator, c);
                }
            },
        }
    }
    try out.append(allocator, '"');
}

/// Formats a Unicode scalar value `cp: u21` as a Rust-style Debug literal (e.g. `'a'`, `'\n'`, `'\u{1f600}'`).
pub fn formatDebugChar(allocator: std.mem.Allocator, cp: u21): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '\'');
    switch (cp) {
        '\'' => try out.appendSlice(allocator, "\\'"),
        '\\' => try out.appendSlice(allocator, "\\\\"),
        '\n' => try out.appendSlice(allocator, "\\n"),
        '\r' => try out.appendSlice(allocator, "\\r"),
        '\t' => try out.appendSlice(allocator, "\\t"),
        0 => try out.appendSlice(allocator, "\\0"),
        else => {
            if (cp >= 0x20 and cp <= 0x7E) {
                try out.append(allocator, @intCast(cp));
            } else {
                let utf8_buf: [4]u8 = undefined;
                const n = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
                if (n > 0 and cp >= 0xA0) {
                    try out.appendSlice(allocator, utf8_buf[0..n]);
                } else {
                    let esc: [16]u8 = undefined;
                    const formatted = try std.fmt.bufPrint(&esc, "\\u{{{x}}}", .{cp});
                    try out.appendSlice(allocator, formatted);
                }
            }
        },
    }
    try out.append(allocator, '\'');
    return out.toOwnedSlice(allocator);
}

/// Encodes a single Unicode scalar value `cp: u21` into a UTF-8 string.
pub fn encodeCharUtf8(allocator: std.mem.Allocator, cp: u21): ([]u8)! {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &buf) catch return MonostateErr.InvalidUtf8;
    return allocator.dupe(u8, buf[0..n]);
}

/// Decodes a UTF-8 string containing exactly one Unicode scalar value.
pub fn decodeSingleCharUtf8(s: []const u8): u21! {
    if (s.len == 0) return MonostateErr.InvalidCharLength;
    const seq_len = std.unicode.utf8ByteSequenceLength(s[0]) catch return MonostateErr.InvalidUtf8;
    if (s.len != seq_len) return MonostateErr.InvalidCharLength;
    return std.unicode.utf8Decode(s) catch return MonostateErr.InvalidUtf8;
}
