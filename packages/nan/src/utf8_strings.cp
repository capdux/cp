// nan::utf8_strings — Nan::Utf8String, UTF-16/Latin1 conversion & StringBytes helpers
const std = @import("std");
import { NanValue } from "./value.cp";
import { nanToString } from "./converters.cp";

/// `Nan::Utf8String` owned NUL-terminated UTF-8 string view extracted from a `NanValue`.
pub struct NanUtf8String {
    pub buf: []u8,
    pub len: usize,

    pub static fn fromValue(allocator: std.mem.Allocator, val: NanValue): !NanUtf8String {
        let raw = try nanToString(allocator, val);
        return NanUtf8String{ buf: raw, len: raw.len };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, s: []const u8): !NanUtf8String {
        let raw = try allocator.dupe(u8, s);
        return NanUtf8String{ buf: raw, len: raw.len };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.buf.len > 0) {
            allocator.free(_.buf);
            _.buf = "";
            _.len = 0;
        }
    }

    pub fn asSlice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn length(): usize {
        return _.len;
    }
}

/// Owned UTF-16LE code unit string matching `v8::String::Value` / `ucs2`.
pub struct NanUtf16String {
    pub units: []u16,

    pub static fn fromUtf8(allocator: std.mem.Allocator, utf8: []const u8): !NanUtf16String {
        let out: std.ArrayList(u16) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < utf8.len) {
            let b0 = utf8[i];
            if (b0 < 0x80) {
                try out.append(allocator, @as(u16, b0));
                i += 1;
            } else if ((b0 & 0xE0) == 0xC0 and i + 1 < utf8.len) {
                let cp: u32 = (@as(u32, b0 & 0x1F) << 6) | @as(u32, utf8[i + 1] & 0x3F);
                try out.append(allocator, @intCast(cp));
                i += 2;
            } else if ((b0 & 0xF0) == 0xE0 and i + 2 < utf8.len) {
                let cp: u32 = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, utf8[i + 1] & 0x3F) << 6) | @as(u32, utf8[i + 2] & 0x3F);
                try out.append(allocator, @intCast(cp));
                i += 3;
            } else if ((b0 & 0xF8) == 0xF0 and i + 3 < utf8.len) {
                let cp: u32 = (@as(u32, b0 & 0x07) << 18) | (@as(u32, utf8[i + 1] & 0x3F) << 12) | (@as(u32, utf8[i + 2] & 0x3F) << 6) | @as(u32, utf8[i + 3] & 0x3F);
                let adj = cp - 0x10000;
                try out.append(allocator, @intCast(0xD800 | (adj >> 10)));
                try out.append(allocator, @intCast(0xDC00 | (adj & 0x3FF)));
                i += 4;
            } else {
                try out.append(allocator, 0xFFFD);
                i += 1;
            }
        }
        return NanUtf16String{ units: try out.toOwnedSlice(allocator) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.units.len > 0) {
            allocator.free(_.units);
            _.units = &.{};
        }
    }

    pub fn length(): usize {
        return _.units.len;
    }

    pub fn toUtf8(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.units.len) {
            let unit1 = _.units[i];
            if (unit1 >= 0xD800 and unit1 <= 0xDBFF and i + 1 < _.units.len) {
                let unit2 = _.units[i + 1];
                if (unit2 >= 0xDC00 and unit2 <= 0xDFFF) {
                    let cp: u32 = 0x10000 + ((@as(u32, unit1 - 0xD800) << 10) | @as(u32, unit2 - 0xDC00));
                    try out.append(allocator, @intCast(0xF0 | (cp >> 18)));
                    try out.append(allocator, @intCast(0x80 | ((cp >> 12) & 0x3F)));
                    try out.append(allocator, @intCast(0x80 | ((cp >> 6) & 0x3F)));
                    try out.append(allocator, @intCast(0x80 | (cp & 0x3F)));
                    i += 2;
                    continue;
                }
            }
            if (unit1 < 0x80) {
                try out.append(allocator, @intCast(unit1));
            } else if (unit1 < 0x800) {
                try out.append(allocator, @intCast(0xC0 | (unit1 >> 6)));
                try out.append(allocator, @intCast(0x80 | (unit1 & 0x3F)));
            } else {
                try out.append(allocator, @intCast(0xE0 | (unit1 >> 12)));
                try out.append(allocator, @intCast(0x80 | ((unit1 >> 6) & 0x3F)));
                try out.append(allocator, @intCast(0x80 | (unit1 & 0x3F)));
            }
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Latin-1 (ISO-8859-1) string encoder/decoder (`v8::String::NewFromOneByte`).
pub fn latin1ToUtf8(allocator: std.mem.Allocator, latin1: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (b of latin1) {
        if (b < 0x80) {
            try out.append(allocator, b);
        } else {
            try out.append(allocator, 0xC0 | (b >> 6));
            try out.append(allocator, 0x80 | (b & 0x3F));
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Count UTF-16 code units needed to represent a UTF-8 string (`v8::String::Length`).
pub fn utf8ToUtf16Length(utf8: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < utf8.len) {
        let b = utf8[i];
        if (b < 0x80) {
            count += 1;
            i += 1;
        } else if ((b & 0xE0) == 0xC0) {
            count += 1;
            i += 2;
        } else if ((b & 0xF0) == 0xE0) {
            count += 1;
            i += 3;
        } else if ((b & 0xF8) == 0xF0) {
            count += 2;
            i += 4;
        } else {
            count += 1;
            i += 1;
        }
    }
    return count;
}
