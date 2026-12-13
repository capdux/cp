// standback::v1_58_format — Rust 1.58+ formatting, padding, radix, and debug helper backports
const std = @import("std");

/// Alignment mode for formatted padding (`core::fmt::Alignment`).
pub enum FmtAlign {
    left,
    right,
    center,
}

/// Formatting specification (`width`, `fill`, `align`, `alternate`, `sign_plus`).
pub struct FmtSpec {
    pub width: usize,
    pub fill: u8,
    pub align_mode: FmtAlign,
    pub alternate: bool,
    pub sign_plus: bool,

    pub static fn defaultSpec(): FmtSpec {
        return FmtSpec{
            width: 0,
            fill: ' ',
            align_mode: .left,
            alternate: false,
            sign_plus: false,
        };
    }

    pub static fn zeroPad(width: usize): FmtSpec {
        return FmtSpec{
            width: width,
            fill: '0',
            align_mode: .right,
            alternate: false,
            sign_plus: false,
        };
    }
}

/// Reusable growable formatting buffer (`fmt::Write` style).
pub struct FmtBuf {
    pub buf: std.ArrayList(u8),

    pub static fn init(): FmtBuf {
        return FmtBuf{ buf: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buf.deinit(allocator);
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn writeByte(*_, allocator: std.mem.Allocator, b: u8): !void {
        try _.buf.append(allocator, b);
    }

    pub fn writeStr(*_, allocator: std.mem.Allocator, s: []const u8): !void {
        try _.buf.appendSlice(allocator, s);
    }

    pub fn writeRepeat(*_, allocator: std.mem.Allocator, b: u8, count: usize): !void {
        let i: usize = 0;
        while (i < count) : (i += 1) {
            try _.buf.append(allocator, b);
        }
    }

    pub fn writePadded(*_, allocator: std.mem.Allocator, s: []const u8, spec: FmtSpec): !void {
        if (s.len >= spec.width) {
            try _.buf.appendSlice(allocator, s);
            return;
        }
        let pad = spec.width - s.len;
        switch (spec.align_mode) {
            .left => {
                try _.buf.appendSlice(allocator, s);
                try _.writeRepeat(allocator, spec.fill, pad);
            },
            .right => {
                try _.writeRepeat(allocator, spec.fill, pad);
                try _.buf.appendSlice(allocator, s);
            },
            .center => {
                let left_pad = pad / 2;
                let right_pad = pad - left_pad;
                try _.writeRepeat(allocator, spec.fill, left_pad);
                try _.buf.appendSlice(allocator, s);
                try _.writeRepeat(allocator, spec.fill, right_pad);
            },
        }
    }

    pub fn writeU64Radix(*_, allocator: std.mem.Allocator, value: u64, radix: u8, uppercase: bool): !void {
        if (radix < 2 or radix > 36) return;
        let digits = if (uppercase) "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ" else "0123456789abcdefghijklmnopqrstuvwxyz";
        if (value == 0) {
            try _.buf.append(allocator, '0');
            return;
        }
        let tmp: [64]u8 = std.mem.zeroes([64]u8);
        let n: usize = 0;
        let cur = value;
        let base: u64 = @as(u64, radix);
        while (cur > 0) {
            let rem: usize = @intCast(cur % base);
            tmp[n] = digits[rem];
            n += 1;
            cur /= base;
        }
        while (n > 0) {
            n -= 1;
            try _.buf.append(allocator, tmp[n]);
        }
    }

    pub fn writeI64Decimal(*_, allocator: std.mem.Allocator, value: i64, sign_plus: bool): !void {
        if (value < 0) {
            try _.buf.append(allocator, '-');
            let mag: u64 = @intCast(-@as(i128, value));
            try _.writeU64Radix(allocator, mag, 10, false);
        } else {
            if (sign_plus) try _.buf.append(allocator, '+');
            try _.writeU64Radix(allocator, @intCast(value), 10, false);
        }
    }

    pub fn writeHexLower(*_, allocator: std.mem.Allocator, value: u64, alternate: bool): !void {
        if (alternate) try _.buf.appendSlice(allocator, "0x");
        try _.writeU64Radix(allocator, value, 16, false);
    }

    pub fn writeHexUpper(*_, allocator: std.mem.Allocator, value: u64, alternate: bool): !void {
        if (alternate) try _.buf.appendSlice(allocator, "0x");
        try _.writeU64Radix(allocator, value, 16, true);
    }

    pub fn writeBinary(*_, allocator: std.mem.Allocator, value: u64, alternate: bool): !void {
        if (alternate) try _.buf.appendSlice(allocator, "0b");
        try _.writeU64Radix(allocator, value, 2, false);
    }

    pub fn writeOctal(*_, allocator: std.mem.Allocator, value: u64, alternate: bool): !void {
        if (alternate) try _.buf.appendSlice(allocator, "0o");
        try _.writeU64Radix(allocator, value, 8, false);
    }

    pub fn writeBool(*_, allocator: std.mem.Allocator, v: bool): !void {
        try _.buf.appendSlice(allocator, if (v) "true" else "false");
    }

    pub fn writeQuotedString(*_, allocator: std.mem.Allocator, s: []const u8): !void {
        try _.buf.append(allocator, '"');
        for (b of s) {
            switch (b) {
                '"' => try _.buf.appendSlice(allocator, "\\\""),
                '\\' => try _.buf.appendSlice(allocator, "\\\\"),
                '\n' => try _.buf.appendSlice(allocator, "\\n"),
                '\r' => try _.buf.appendSlice(allocator, "\\r"),
                '\t' => try _.buf.appendSlice(allocator, "\\t"),
                0 => try _.buf.appendSlice(allocator, "\\0"),
                else => {
                    if (b >= 0x20 and b <= 0x7E) {
                        try _.buf.append(allocator, b);
                    } else {
                        let hex = "0123456789abcdef";
                        try _.buf.appendSlice(allocator, "\\x");
                        try _.buf.append(allocator, hex[(b >> 4) & 0xF]);
                        try _.buf.append(allocator, hex[b & 0xF]);
                    }
                },
            }
        }
        try _.buf.append(allocator, '"');
    }

    pub fn toOwnedSlice(*_, allocator: std.mem.Allocator): ![]u8 {
        return try _.buf.toOwnedSlice(allocator);
    }
}

/// Rust `fmt::DebugList` builder.
pub struct DebugListFmt {
    pub out: FmtBuf,
    pub count: usize,

    pub static fn init(allocator: std.mem.Allocator): !DebugListFmt {
        let f = DebugListFmt{ out: FmtBuf.init(), count: 0 };
        try f.out.writeByte(allocator, '[');
        return f;
    }

    pub fn entryI64(*_, allocator: std.mem.Allocator, v: i64): !void {
        if (_.count > 0) try _.out.writeStr(allocator, ", ");
        try _.out.writeI64Decimal(allocator, v, false);
        _.count += 1;
    }

    pub fn entryStr(*_, allocator: std.mem.Allocator, s: []const u8): !void {
        if (_.count > 0) try _.out.writeStr(allocator, ", ");
        try _.out.writeQuotedString(allocator, s);
        _.count += 1;
    }

    pub fn finish(*_, allocator: std.mem.Allocator): ![]u8 {
        try _.out.writeByte(allocator, ']');
        return try _.out.toOwnedSlice(allocator);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.out.deinit(allocator);
    }
}

/// Rust `fmt::DebugStruct` builder.
pub struct DebugStructFmt {
    pub out: FmtBuf,
    pub count: usize,

    pub static fn init(allocator: std.mem.Allocator, name: []const u8): !DebugStructFmt {
        let f = DebugStructFmt{ out: FmtBuf.init(), count: 0 };
        try f.out.writeStr(allocator, name);
        try f.out.writeStr(allocator, " { ");
        return f;
    }

    pub fn fieldI64(*_, allocator: std.mem.Allocator, key: []const u8, val: i64): !void {
        if (_.count > 0) try _.out.writeStr(allocator, ", ");
        try _.out.writeStr(allocator, key);
        try _.out.writeStr(allocator, ": ");
        try _.out.writeI64Decimal(allocator, val, false);
        _.count += 1;
    }

    pub fn fieldStr(*_, allocator: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.count > 0) try _.out.writeStr(allocator, ", ");
        try _.out.writeStr(allocator, key);
        try _.out.writeStr(allocator, ": ");
        try _.out.writeQuotedString(allocator, val);
        _.count += 1;
    }

    pub fn fieldBool(*_, allocator: std.mem.Allocator, key: []const u8, val: bool): !void {
        if (_.count > 0) try _.out.writeStr(allocator, ", ");
        try _.out.writeStr(allocator, key);
        try _.out.writeStr(allocator, ": ");
        try _.out.writeBool(allocator, val);
        _.count += 1;
    }

    pub fn finish(*_, allocator: std.mem.Allocator): ![]u8 {
        try _.out.writeStr(allocator, " }");
        return try _.out.toOwnedSlice(allocator);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.out.deinit(allocator);
    }
}

/// Format an integer byte size into IEC human units (`B`, `KiB`, `MiB`, `GiB`).
pub fn formatBytesIec(allocator: std.mem.Allocator, bytes: u64): ![]u8 {
    let f = FmtBuf.init();
    errdefer f.deinit(allocator);
    if (bytes < 1024) {
        try f.writeU64Radix(allocator, bytes, 10, false);
        try f.writeStr(allocator, " B");
    } else if (bytes < 1024 * 1024) {
        try f.writeU64Radix(allocator, bytes / 1024, 10, false);
        try f.writeStr(allocator, " KiB");
    } else if (bytes < 1024 * 1024 * 1024) {
        try f.writeU64Radix(allocator, bytes / (1024 * 1024), 10, false);
        try f.writeStr(allocator, " MiB");
    } else {
        try f.writeU64Radix(allocator, bytes / (1024 * 1024 * 1024), 10, false);
        try f.writeStr(allocator, " GiB");
    }
    return try f.toOwnedSlice(allocator);
}
