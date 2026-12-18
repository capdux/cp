// SuperJSON path escaping, parsing, validation, and fast ISO-8601 Date formatting/parsing.
// Mirrors upstream `pathstringifier.js`, `date.js`, and path validation from `accessDeep.js`.
const std = @import("std");

pub const PathError = error {
    InvalidPath,
    PrototypePollution,
    InvalidDate,
    OutOfMemory,
};

/// Escape backslashes and dots in a single SuperJSON annotation path key.
pub fn escapeKey(alloc: std.mem.Allocator, key: []const u8): ![]u8 {
    let needs_escape = false;
    for (c of key) {
        if (c == '\\' or c == '.') {
            needs_escape = true;
            break;
        }
    }
    if (!needs_escape) {
        return try alloc.dupe(u8, key);
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of key) {
        if (c == '\\' or c == '.') {
            try out.append(alloc, '\\');
        }
        try out.append(alloc, c);
    }
    return try out.toOwnedSlice(alloc);
}

/// Join path segments with `.` after escaping each segment.
pub fn stringifyPath(alloc: std.mem.Allocator, path: []const []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..path.len) {
        if (i > 0) try out.append(alloc, '.');
        const esc = try escapeKey(alloc, path[i]);
        defer alloc.free(esc);
        try out.appendSlice(alloc, esc);
    }
    return try out.toOwnedSlice(alloc);
}

/// Fast path for splitting dot-separated paths containing no backslashes.
fn splitOnDots(alloc: std.mem.Allocator, input: []const u8): ![][]u8 {
    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (s of result.items) alloc.free(s);
        result.deinit(alloc);
    }
    let start: usize = 0;
    while (true) {
        if (dot := std.mem.indexOfScalarPos(u8, input, start, '.')) {
            try result.append(alloc, try alloc.dupe(u8, input[start..dot]));
            start = dot + 1;
        } else {
            try result.append(alloc, try alloc.dupe(u8, input[start..]));
            return try result.toOwnedSlice(alloc);
        }
    }
}

/// Parse an escaped dot-separated SuperJSON path string into owned segments.
pub fn parsePath(alloc: std.mem.Allocator, input: []const u8, legacy_paths: bool): ![][]u8 {
    if (std.mem.indexOfScalar(u8, input, '\\') == null) {
        return splitOnDots(alloc, input);
    }
    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (s of result.items) alloc.free(s);
        result.deinit(alloc);
    }
    let seg: std.ArrayListUnmanaged(u8) = .empty;
    defer seg.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (!legacy_paths and ch == '\\') {
            if (i + 1 >= input.len) return PathError.InvalidPath;
            const escaped = input[i + 1];
            if (escaped == '\\') {
                try seg.append(alloc, '\\');
                i += 2;
                continue;
            } else if (escaped != '.') {
                return PathError.InvalidPath;
            }
        }
        if (ch == '\\' and i + 1 < input.len and input[i + 1] == '.') {
            try seg.append(alloc, '.');
            i += 2;
            continue;
        }
        if (ch == '.') {
            try result.append(alloc, try alloc.dupe(u8, seg.items));
            seg.clearRetainingCapacity();
            i += 1;
            continue;
        }
        try seg.append(alloc, ch);
        i += 1;
    }
    try result.append(alloc, try alloc.dupe(u8, seg.items));
    return try result.toOwnedSlice(alloc);
}

/// Free a slice of owned path segments returned by `parsePath`.
pub fn freePath(alloc: std.mem.Allocator, segments: [][]u8) {
    for (s of segments) alloc.free(s);
    alloc.free(segments);
}

/// Reject dangerous prototype-pollution property names (`__proto__`, `prototype`, `constructor`).
pub fn isForbiddenKey(key: []const u8): bool {
    return std.mem.eql(u8, key, "__proto__") or
        std.mem.eql(u8, key, "prototype") or
        std.mem.eql(u8, key, "constructor");
}

/// Validate that no segment in `path` is a prototype-pollution property name.
pub fn validatePath(path: []const []const u8): !void {
    for (key of path) {
        if (isForbiddenKey(key)) return PathError.PrototypePollution;
    }
}

/// Return true if `key` is a canonical JS array index (`0` .. `4294967294`).
pub fn isArrayIndex(key: []const u8): bool {
    if (key.len == 0 or key.len > 10) return false;
    for (c of key) {
        if (c < '0' or c > '9') return false;
    }
    if (key[0] == '0') return key.len == 1;
    if (key.len < 10) return true;
    const val = std.fmt.parseInt(u64, key, 10) catch return false;
    return val < 4294967295;
}

/// Convert UTC epoch milliseconds to an ISO-8601 string (`YYYY-MM-DDTHH:MM:SS.sssZ`).
/// Mirrors `date.js:toISOString`.
pub fn toISOString(alloc: std.mem.Allocator, epoch_ms: i64): ![]u8 {
    const ms_per_day: i64 = 86_400_000;
    const day_num = @divFloor(epoch_ms, ms_per_day);
    let rem_ms = @mod(epoch_ms, ms_per_day);
    if (rem_ms < 0) rem_ms += ms_per_day;

    const hours: u64 = @intCast(@divTrunc(rem_ms, 3_600_000));
    rem_ms = @mod(rem_ms, 3_600_000);
    const minutes: u64 = @intCast(@divTrunc(rem_ms, 60_000));
    rem_ms = @mod(rem_ms, 60_000);
    const seconds: u64 = @intCast(@divTrunc(rem_ms, 1000));
    const ms: u64 = @intCast(@mod(rem_ms, 1000));

    // Civil date from days since 1970-01-01 (Howard Hinnant algorithm)
    const z = day_num + 719468;
    const era = if (z >= 0) @divTrunc(z, 146097) else @divTrunc(z - 146096, 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const y_signed: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const day: u64 = doy - (153 * mp + 2) / 5 + 1;
    const month: u64 = if (mp < 10) mp + 3 else mp - 9;
    const year: i64 = y_signed + (if (month <= 2) @as(i64, 1) else @as(i64, 0));

    if (year >= 0 and year <= 9999) {
        const yu: u64 = @intCast(year);
        return try std.fmt.allocPrint(
            alloc,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
            .{ yu, month, day, hours, minutes, seconds, ms },
        );
    }
    const sign: u8 = if (year < 0) '-' else '+';
    const abs_y: u64 = @intCast(if (year < 0) -year else year);
    return try std.fmt.allocPrint(
        alloc,
        "{c}{d:0>6}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
        .{ sign, abs_y, month, day, hours, minutes, seconds, ms },
    );
}

fn parseDigits(s: []const u8, start: usize, count: usize): i64 {
    let n: i64 = 0;
    for (i of start..(start + count)) {
        const c = s[i];
        if (c < '0' or c > '9') return -1;
        n = n * 10 + @as(i64, c - '0');
    }
    return n;
}

/// Convert civil UTC date/time to epoch milliseconds.
fn civilToEpochMs(year: i64, month: i64, day: i64, hour: i64, min: i64, sec: i64, ms: i64): i64 {
    const y = if (month <= 2) year - 1 else year;
    const era = if (y >= 0) @divTrunc(y, 400) else @divTrunc(y - 399, 400);
    const yoe = y - era * 400;
    const m_adj = if (month > 2) month - 3 else month + 9;
    const doy = @divTrunc(153 * m_adj + 2, 5) + day - 1;
    const doe = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    const days = era * 146097 + doe - 719468;
    return days * 86_400_000 + hour * 3_600_000 + min * 60_000 + sec * 1000 + ms;
}

/// Parse an ISO-8601 UTC timestamp (`YYYY-MM-DDTHH:MM:SS(.sss)?Z`) to epoch milliseconds.
pub fn parseISOString(value: []const u8): !i64 {
    const has_ms = value.len == 24 and value[19] == '.' and value[23] == 'Z';
    const no_ms = value.len == 20 and value[19] == 'Z';
    if ((has_ms or no_ms) and value[4] == '-' and value[7] == '-' and value[10] == 'T' and value[13] == ':' and value[16] == ':') {
        const year = parseDigits(value, 0, 4);
        const month = parseDigits(value, 5, 2);
        const day = parseDigits(value, 8, 2);
        const hours = parseDigits(value, 11, 2);
        const minutes = parseDigits(value, 14, 2);
        const seconds = parseDigits(value, 17, 2);
        const ms = if (has_ms) parseDigits(value, 20, 3) else 0;
        if (year >= 0 and month >= 1 and month <= 12 and day >= 1 and day <= 31 and
            hours >= 0 and hours <= 23 and minutes >= 0 and minutes <= 59 and
            seconds >= 0 and seconds <= 59 and ms >= 0)
        {
            return civilToEpochMs(year, month, day, hours, minutes, seconds, ms);
        }
    }
    return PathError.InvalidDate;
}
