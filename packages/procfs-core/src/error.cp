// Core error types, system info abstraction, and zero-copy /proc parsing helpers.
// Mirrors crates.io/procfs-core/src/lib.rs core infrastructure.

const std = @import("std");
import { isSpace, isDigit, hexVal } from "cap:ascii";

/// Categorization of procfs parsing and I/O errors.
pub enum ProcErrorKind: u8 {
    permission_denied,
    not_found,
    incomplete,
    io_error,
    other,
    internal_error,
}

/// Detailed internal parser error with file/line context.
pub struct InternalError {
    file: []const u8,
    line: u32,
    message: []const u8,

    pub static fn init(file: []const u8, line: u32, message: []const u8): InternalError {
        return InternalError {
            file: file,
            line: line,
            message: message,
        };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let buf: [32]u8 = undefined;
        try out.appendSlice(alloc, "InternalError(");
        try out.appendSlice(alloc, _.file);
        try out.append(alloc, ':');
        const ln_s = std.fmt.bufPrint(&buf, "{d}", .{_.line}) catch "?";
        try out.appendSlice(alloc, ln_s);
        try out.appendSlice(alloc, "): ");
        try out.appendSlice(alloc, _.message);
        return try out.toOwnedSlice(alloc);
    }
}

/// Unified procfs error value.
pub struct ProcError {
    kind: ProcErrorKind,
    path: ([]const u8)?,
    message: []const u8,

    pub static fn incomplete(path: ([]const u8)?, msg: []const u8): ProcError {
        return ProcError {
            kind: ProcErrorKind.incomplete,
            path: path,
            message: msg,
        };
    }

    pub static fn notFound(path: ([]const u8)?): ProcError {
        return ProcError {
            kind: ProcErrorKind.not_found,
            path: path,
            message: "procfs entry not found",
        };
    }

    pub static fn permissionDenied(path: ([]const u8)?): ProcError {
        return ProcError {
            kind: ProcErrorKind.permission_denied,
            path: path,
            message: "permission denied",
        };
    }

    pub static fn other(msg: []const u8): ProcError {
        return ProcError {
            kind: ProcErrorKind.other,
            path: null,
            message: msg,
        };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        const tag = switch (_.kind) {
            ProcErrorKind.permission_denied => "PermissionDenied",
            ProcErrorKind.not_found => "NotFound",
            ProcErrorKind.incomplete => "Incomplete",
            ProcErrorKind.io_error => "Io",
            ProcErrorKind.other => "Other",
            ProcErrorKind.internal_error => "InternalError",
        };
        try out.appendSlice(alloc, tag);
        if (p := _.path) {
            try out.appendSlice(alloc, " (");
            try out.appendSlice(alloc, p);
            try out.append(alloc, ')');
        }
        if (_.message.len > 0) {
            try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, _.message);
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// System-level constants used to interpret tick counts, pages, and boot time.
/// Mirrors `procfs_core::ExplicitSystemInfo`.
pub struct ExplicitSystemInfo {
    boot_time_secs: u64,
    ticks_per_second: u64,
    page_size: u64,
    is_little_endian: bool,

    pub static fn init(boot_time_secs: u64, ticks_per_second: u64, page_size: u64, is_little_endian: bool): ExplicitSystemInfo {
        return ExplicitSystemInfo {
            boot_time_secs: boot_time_secs,
            ticks_per_second: ticks_per_second,
            page_size: page_size,
            is_little_endian: is_little_endian,
        };
    }

    /// Typical Linux x86_64/aarch64 defaults (100 Hz USER_HZ, 4096-byte pages, little-endian).
    pub static fn defaultLinux(): ExplicitSystemInfo {
        return ExplicitSystemInfo {
            boot_time_secs: 0,
            ticks_per_second: 100,
            page_size: 4096,
            is_little_endian: true,
        };
    }

    pub fn ticksToMillis(ticks: u64): u64 {
        if (_.ticks_per_second == 0) {
            return 0;
        }
        return (ticks * 1000) / _.ticks_per_second;
    }

    pub fn ticksToSeconds(ticks: u64): f64 {
        if (_.ticks_per_second == 0) {
            return 0.0;
        }
        return @as(f64, @floatFromInt(ticks)) / @as(f64, @floatFromInt(_.ticks_per_second));
    }

    pub fn pagesToBytes(pages: u64): u64 {
        return pages * _.page_size;
    }
}

// ============================================================================
// Zero-copy Line / Token / Number Parsers for /proc text formats
// ============================================================================

/// Zero-copy line iterator over LF/CRLF-delimited text.
pub struct LineIter {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): LineIter {
        return LineIter { data: data, pos: 0 };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const start = _.pos;
        let end = start;
        while (end < _.data.len and _.data[end] != '\n') {
            end += 1;
        }
        _.pos = if (end < _.data.len) end + 1 else _.data.len;
        let line_end = end;
        if (line_end > start and _.data[line_end - 1] == '\r') {
            line_end -= 1;
        }
        return _.data[start..line_end];
    }

    pub fn rest(): []const u8 {
        if (_.pos >= _.data.len) {
            return "";
        }
        return _.data[_.pos..];
    }
}

/// Zero-copy ASCII whitespace token splitter.
pub struct SplitWhitespace {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): SplitWhitespace {
        return SplitWhitespace { data: data, pos: 0 };
    }

    pub fn next(*_): ([]const u8)? {
        while (_.pos < _.data.len and isSpace(_.data[_.pos])) {
            _.pos += 1;
        }
        if (_.pos >= _.data.len) {
            return null;
        }
        const start = _.pos;
        while (_.pos < _.data.len and !isSpace(_.data[_.pos])) {
            _.pos += 1;
        }
        return _.data[start.._.pos];
    }

    pub fn restTrimmed(*_): []const u8 {
        while (_.pos < _.data.len and isSpace(_.data[_.pos])) {
            _.pos += 1;
        }
        return trimAscii(_.data[_.pos..]);
    }
}

/// Trim leading and trailing ASCII whitespace.
pub fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and isSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start and isSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

/// Split `line` on the first occurrence of `delim` into `(key, value)`.
pub struct SplitPair {
    left: []const u8,
    right: []const u8,
}

pub fn splitOnce(s: []const u8, delim: u8): SplitPair? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == delim) {
            return SplitPair {
                left: s[0..i],
                right: s[i + 1..],
            };
        }
        i += 1;
    }
    return null;
}

/// Parse an unsigned 64-bit integer in base 10.
pub fn parseU64(s: []const u8): !u64 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u64, t, 10) catch return error.InvalidNumber;
}

/// Parse a signed 64-bit integer in base 10.
pub fn parseI64(s: []const u8): !i64 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(i64, t, 10) catch return error.InvalidNumber;
}

/// Parse an unsigned 32-bit integer in base 10.
pub fn parseU32(s: []const u8): !u32 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u32, t, 10) catch return error.InvalidNumber;
}

/// Parse a signed 32-bit integer in base 10.
pub fn parseI32(s: []const u8): !i32 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(i32, t, 10) catch return error.InvalidNumber;
}

/// Parse an unsigned 16-bit integer in base 10.
pub fn parseU16(s: []const u8): !u16 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u16, t, 10) catch return error.InvalidNumber;
}

/// Parse an unsigned 8-bit integer in base 10.
pub fn parseU8(s: []const u8): !u8 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u8, t, 10) catch return error.InvalidNumber;
}

/// Parse an unsigned 64-bit integer in base 16 (with optional `0x` / `0X` prefix).
pub fn parseHexU64(s: []const u8): !u64 {
    let t = trimAscii(s);
    if (t.len >= 2 and t[0] == '0' and (t[1] == 'x' or t[1] == 'X')) {
        t = t[2..];
    }
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u64, t, 16) catch return error.InvalidNumber;
}

/// Parse an unsigned 32-bit integer in base 16 (with optional `0x` / `0X` prefix).
pub fn parseHexU32(s: []const u8): !u32 {
    let t = trimAscii(s);
    if (t.len >= 2 and t[0] == '0' and (t[1] == 'x' or t[1] == 'X')) {
        t = t[2..];
    }
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u32, t, 16) catch return error.InvalidNumber;
}

/// Parse an unsigned 16-bit integer in base 16.
pub fn parseHexU16(s: []const u8): !u16 {
    let t = trimAscii(s);
    if (t.len >= 2 and t[0] == '0' and (t[1] == 'x' or t[1] == 'X')) {
        t = t[2..];
    }
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u16, t, 16) catch return error.InvalidNumber;
}

/// Parse an unsigned 8-bit integer in base 16.
pub fn parseHexU8(s: []const u8): !u8 {
    let t = trimAscii(s);
    if (t.len >= 2 and t[0] == '0' and (t[1] == 'x' or t[1] == 'X')) {
        t = t[2..];
    }
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseInt(u8, t, 16) catch return error.InvalidNumber;
}

/// Parse a 64-bit floating-point number.
pub fn parseF64(s: []const u8): !f64 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseFloat(f64, t) catch return error.InvalidNumber;
}

/// Parse a 32-bit floating-point number.
pub fn parseF32(s: []const u8): !f32 {
    const t = trimAscii(s);
    if (t.len == 0) {
        return error.InvalidNumber;
    }
    return std.fmt.parseFloat(f32, t) catch return error.InvalidNumber;
}

/// Parse a memory value like `"16384 kB"` or `"512"` into bytes (multiplying by 1024 if `"kB"`).
pub fn parseKiBToBytes(s: []const u8): !u64 {
    let sp = SplitWhitespace.init(s);
    const num_tok = sp.next() orelse return error.InvalidNumber;
    const val = try parseU64(num_tok);
    if (unit := sp.next()) {
        if (std.mem.eql(u8, unit, "kB") or std.mem.eql(u8, unit, "KB")) {
            return val * 1024;
        }
        if (std.mem.eql(u8, unit, "mB") or std.mem.eql(u8, unit, "MB")) {
            return val * 1024 * 1024;
        }
        if (std.mem.eql(u8, unit, "gB") or std.mem.eql(u8, unit, "GB")) {
            return val * 1024 * 1024 * 1024;
        }
    }
    return val;
}

/// Unescape octal escape sequences used in `/proc/mounts` and `/proc/<pid>/mountinfo`
/// (e.g. `\040` -> space, `\011` -> tab, `\012` -> newline, `\134` -> backslash).
pub fn unescapeOctalPath(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\\' and i + 3 < input.len) {
            const d1 = input[i + 1];
            const d2 = input[i + 2];
            const d3 = input[i + 3];
            if (d1 >= '0' and d1 <= '7' and d2 >= '0' and d2 <= '7' and d3 >= '0' and d3 <= '7') {
                const byte_val: u8 = @intCast(((d1 - '0') * 64) + ((d2 - '0') * 8) + (d3 - '0'));
                try out.append(alloc, byte_val);
                i += 4;
                continue;
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Helper to check whether a slice consists purely of ASCII decimal digits.
pub fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    for (b of s) {
        if (!isDigit(b)) {
            return false;
        }
    }
    return true;
}

/// Decode a single hex byte from two ASCII hex characters.
pub fn parseHexByte(hi: u8, lo: u8): !u8 {
    const h = hexVal(hi) orelse return error.InvalidHex;
    const l = hexVal(lo) orelse return error.InvalidHex;
    return (h << 4) | l;
}
