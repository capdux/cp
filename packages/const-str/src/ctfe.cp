// Zero-allocation fixed-capacity compile-time & stack string evaluation (`FixedStr(N)`) matching `const-str/__ctfe`.

const std = @import("std");
import { asciiToLower, asciiToUpper, isAsciiWhitespace, equal, find } from "./bytes.cp";

/// Error returned when a fixed-capacity buffer overflows.
pub error FixedBufError {
    BufferOverflow,
}

/// Fixed-capacity stack-allocated string buffer supporting zero-allocation compile-time and runtime transforms.
pub fn FixedStr(comptime CAP: usize): type {
    return struct {
        const Self = @This();

        data: [CAP]u8 = undefined;
        len: usize = 0;

        pub static fn empty(): Self {
            return .{ .data = undefined, .len = 0 };
        }

        pub static fn fromSlice(s: []const u8): FixedBufError!Self {
            if (s.len > CAP) return FixedBufError.BufferOverflow;
            let out = empty();
            for (i of 0..s.len) out.data[i] = s[i];
            out.len = s.len;
            return out;
        }

        pub fn asSlice(): []const u8 {
            return _.data[0.._.len];
        }

        pub fn capacity(): usize {
            return CAP;
        }

        pub fn remaining(): usize {
            return CAP - _.len;
        }

        pub fn isEmpty(): bool {
            return _.len == 0;
        }

        pub fn clear(*_) {
            _.len = 0;
        }

        pub fn pushByte(*_, b: u8): FixedBufError!void {
            if (_.len >= CAP) return FixedBufError.BufferOverflow;
            _.data[_.len] = b;
            _.len += 1;
        }

        pub fn pushSlice(*_, s: []const u8): FixedBufError!void {
            if (_.len + s.len > CAP) return FixedBufError.BufferOverflow;
            for (i of 0..s.len) {
                _.data[_.len + i] = s[i];
            }
            _.len += s.len;
        }

        pub fn pushRepeat(*_, s: []const u8, count: usize): FixedBufError!void {
            if (s.len == 0 or count == 0) return;
            if (_.len + s.len * count > CAP) return FixedBufError.BufferOverflow;
            for (_c of 0..count) {
                * = _c;
                try _.pushSlice(s);
            }
        }

        pub fn pushUnsigned(*_, val: u128): FixedBufError!void {
            if (val == 0) {
                try _.pushByte('0');
                return;
            }
            let tmp: [48]u8 = undefined;
            let pos: usize = tmp.len;
            let n = val;
            while (n > 0) {
                pos -= 1;
                tmp[pos] = @as(u8, @intCast(n % 10)) + '0';
                n /= 10;
            }
            try _.pushSlice(tmp[pos..]);
        }

        pub fn pushSigned(*_, val: i128): FixedBufError!void {
            if (val < 0) {
                try _.pushByte('-');
                const mag: u128 = @intCast(-(val + 1));
                try _.pushUnsigned(mag + 1);
            } else {
                try _.pushUnsigned(@intCast(val));
            }
        }

        pub fn pushBool(*_, b: bool): FixedBufError!void {
            try _.pushSlice(if (b) "true" else "false");
        }

        pub fn pushHexLower(*_, bytes: []const u8): FixedBufError!void {
            const tbl: []const u8 = "0123456789abcdef";
            if (_.len + bytes.len * 2 > CAP) return FixedBufError.BufferOverflow;
            for (b of bytes) {
                _.data[_.len] = tbl[b >> 4];
                _.data[_.len + 1] = tbl[b & 0x0F];
                _.len += 2;
            }
        }

        pub fn pushHexUpper(*_, bytes: []const u8): FixedBufError!void {
            const tbl: []const u8 = "0123456789ABCDEF";
            if (_.len + bytes.len * 2 > CAP) return FixedBufError.BufferOverflow;
            for (b of bytes) {
                _.data[_.len] = tbl[b >> 4];
                _.data[_.len + 1] = tbl[b & 0x0F];
                _.len += 2;
            }
        }

        pub fn pushLowercase(*_, s: []const u8): FixedBufError!void {
            if (_.len + s.len > CAP) return FixedBufError.BufferOverflow;
            for (c of s) {
                _.data[_.len] = asciiToLower(c);
                _.len += 1;
            }
        }

        pub fn pushUppercase(*_, s: []const u8): FixedBufError!void {
            if (_.len + s.len > CAP) return FixedBufError.BufferOverflow;
            for (c of s) {
                _.data[_.len] = asciiToUpper(c);
                _.len += 1;
            }
        }

        pub fn pushReplace(*_, s: []const u8, needle: []const u8, to: []const u8): FixedBufError!void {
            if (needle.len == 0) {
                try _.pushSlice(to);
                for (c of s) {
                    try _.pushByte(c);
                    try _.pushSlice(to);
                }
                return;
            }
            let pos: usize = 0;
            while (pos <= s.len) {
                if (rel := find(s[pos..], needle)) {
                    try _.pushSlice(s[pos .. pos + rel]);
                    try _.pushSlice(to);
                    pos += rel + needle.len;
                } else {
                    try _.pushSlice(s[pos..]);
                    break;
                }
            }
        }

        pub fn pushSquished(*_, s: []const u8): FixedBufError!void {
            let i: usize = 0;
            let need_space = false;
            let wrote_any = false;
            while (i < s.len) {
                if (isAsciiWhitespace(s[i])) {
                    if (wrote_any) need_space = true;
                    while (i < s.len and isAsciiWhitespace(s[i])) : (i += 1) {}
                } else {
                    if (need_space) {
                        try _.pushByte(' ');
                        need_space = false;
                    }
                    try _.pushByte(s[i]);
                    wrote_any = true;
                    i += 1;
                }
            }
        }

        pub fn pushJoined(*_, parts: []const []const u8, sep: []const u8): FixedBufError!void {
            for (i of 0..parts.len) {
                if (i > 0) try _.pushSlice(sep);
                try _.pushSlice(parts[i]);
            }
        }

        pub fn pushNul(*_): FixedBufError!void {
            try _.pushByte(0);
        }

        pub fn eqlSlice(other: []const u8): bool {
            return equal(_.asSlice(), other);
        }
    };
}

/// Zero-allocation stack concatenation into `FixedStr(CAP)`.
pub fn fixedConcat(comptime CAP: usize, parts: []const []const u8): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    for (p of parts) try buf.pushSlice(p);
    return buf;
}

/// Zero-allocation stack repetition into `FixedStr(CAP)`.
pub fn fixedRepeat(comptime CAP: usize, s: []const u8, count: usize): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushRepeat(s, count);
    return buf;
}

/// Zero-allocation stack replace into `FixedStr(CAP)`.
pub fn fixedReplace(comptime CAP: usize, s: []const u8, needle: []const u8, to: []const u8): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushReplace(s, needle, to);
    return buf;
}

/// Zero-allocation stack squish into `FixedStr(CAP)`.
pub fn fixedSquish(comptime CAP: usize, s: []const u8): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushSquished(s);
    return buf;
}

/// Zero-allocation stack ASCII lowercase into `FixedStr(CAP)`.
pub fn fixedLowercase(comptime CAP: usize, s: []const u8): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushLowercase(s);
    return buf;
}

/// Zero-allocation stack ASCII uppercase into `FixedStr(CAP)`.
pub fn fixedUppercase(comptime CAP: usize, s: []const u8): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushUppercase(s);
    return buf;
}

/// Zero-allocation stack hex encoding into `FixedStr(CAP)`.
pub fn fixedHexLower(comptime CAP: usize, bytes: []const u8): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushHexLower(bytes);
    return buf;
}

/// Zero-allocation stack signed integer formatting into `FixedStr(CAP)`.
pub fn fixedIntToStr(comptime CAP: usize, val: i128): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushSigned(val);
    return buf;
}

/// Zero-allocation stack unsigned integer formatting into `FixedStr(CAP)`.
pub fn fixedUintToStr(comptime CAP: usize, val: u128): FixedBufError!FixedStr(CAP) {
    let buf = FixedStr(CAP).empty();
    try buf.pushUnsigned(val);
    return buf;
}
