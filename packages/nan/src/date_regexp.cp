// nan::date_regexp — V8 Date & RegExp value helpers and flag bitmasks
const std = @import("std");
import { NanValue } from "./value.cp";

pub const REGEXP_FLAG_NONE: u32 = 0;
pub const REGEXP_FLAG_GLOBAL: u32 = 1 << 0;
pub const REGEXP_FLAG_IGNORE_CASE: u32 = 1 << 1;
pub const REGEXP_FLAG_MULTILINE: u32 = 1 << 2;
pub const REGEXP_FLAG_STICKY: u32 = 1 << 3;
pub const REGEXP_FLAG_UNICODE: u32 = 1 << 4;
pub const REGEXP_FLAG_DOT_ALL: u32 = 1 << 5;
pub const REGEXP_FLAG_HAS_INDICES: u32 = 1 << 6;

/// Parsed `v8::RegExp` descriptor with pattern and flag bitmask.
pub struct NanRegExp {
    pub pattern: []const u8,
    pub flags: u32,
    pub last_index: usize,

    pub static fn init(pattern: []const u8, flags: u32): NanRegExp {
        return NanRegExp{
            pattern: pattern,
            flags: flags,
            last_index: 0,
        };
    }

    pub fn isGlobal(): bool { return (_.flags & REGEXP_FLAG_GLOBAL) != 0; }
    pub fn isIgnoreCase(): bool { return (_.flags & REGEXP_FLAG_IGNORE_CASE) != 0; }
    pub fn isMultiline(): bool { return (_.flags & REGEXP_FLAG_MULTILINE) != 0; }
    pub fn isSticky(): bool { return (_.flags & REGEXP_FLAG_STICKY) != 0; }
    pub fn isUnicode(): bool { return (_.flags & REGEXP_FLAG_UNICODE) != 0; }
    pub fn isDotAll(): bool { return (_.flags & REGEXP_FLAG_DOT_ALL) != 0; }

    pub fn formatFlags(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        if ((_.flags & REGEXP_FLAG_HAS_INDICES) != 0) try out.append(allocator, 'd');
        if (_.isGlobal()) try out.append(allocator, 'g');
        if (_.isIgnoreCase()) try out.append(allocator, 'i');
        if (_.isMultiline()) try out.append(allocator, 'm');
        if (_.isDotAll()) try out.append(allocator, 's');
        if (_.isUnicode()) try out.append(allocator, 'u');
        if (_.isSticky()) try out.append(allocator, 'y');
        return try out.toOwnedSlice(allocator);
    }

    /// Literal substring test respecting `ignoreCase` and `lastIndex`.
    pub fn testLiteral(*_, haystack: []const u8): bool {
        if (_.pattern.len == 0) return true;
        let start = if (_.isGlobal() or _.isSticky()) _.last_index else 0;
        if (start > haystack.len) return false;
        let sub = haystack[start..];
        if (!_.isIgnoreCase()) {
            if (idx := std.mem.indexOf(u8, sub, _.pattern)) {
                if (_.isSticky() and idx != 0) return false;
                if (_.isGlobal() or _.isSticky()) _.last_index = start + idx + _.pattern.len;
                return true;
            }
            return false;
        }
        let i: usize = 0;
        while (i + _.pattern.len <= sub.len) : (i += 1) {
            if (_.isSticky() and i != 0) return false;
            if (eqlAsciiIgnoreCase(sub[i .. i + _.pattern.len], _.pattern)) {
                if (_.isGlobal() or _.isSticky()) _.last_index = start + i + _.pattern.len;
                return true;
            }
        }
        return false;
    }

    pub fn reset(*_) {
        _.last_index = 0;
    }
}

fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = if (a[i] >= 'A' and a[i] <= 'Z') a[i] + 32 else a[i];
        let cb = if (b[i] >= 'A' and b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

/// Parse JavaScript RegExp flag string (`"gimsuy"`) into a flag bitmask.
pub fn parseRegExpFlags(flag_str: []const u8): u32? {
    let mask: u32 = 0;
    for (c of flag_str) {
        let bit: u32 = switch (c) {
            'g' => REGEXP_FLAG_GLOBAL,
            'i' => REGEXP_FLAG_IGNORE_CASE,
            'm' => REGEXP_FLAG_MULTILINE,
            'y' => REGEXP_FLAG_STICKY,
            'u' => REGEXP_FLAG_UNICODE,
            's' => REGEXP_FLAG_DOT_ALL,
            'd' => REGEXP_FLAG_HAS_INDICES,
            else => return null,
        };
        if ((mask & bit) != 0) return null;
        mask |= bit;
    }
    return mask;
}

/// `v8::Date` wrapper over epoch milliseconds (`f64`).
pub struct NanDate {
    pub epoch_ms: f64,

    pub static fn fromMillis(ms: f64): NanDate {
        return NanDate{ epoch_ms: ms };
    }

    pub static fn invalid(): NanDate {
        return NanDate{ epoch_ms: std.math.nan(f64) };
    }

    pub fn isValid(): bool {
        return std.math.isFinite(_.epoch_ms) and _.epoch_ms >= -8640000000000000.0 and _.epoch_ms <= 8640000000000000.0;
    }

    pub fn valueOf(): f64 {
        return _.epoch_ms;
    }

    pub fn toSeconds(): f64 {
        return _.epoch_ms / 1000.0;
    }

    pub fn addMillis(delta_ms: f64): NanDate {
        return NanDate{ epoch_ms: _.epoch_ms + delta_ms };
    }

    pub fn toValue(): NanValue {
        return NanValue.fromDate(_.epoch_ms);
    }
}
