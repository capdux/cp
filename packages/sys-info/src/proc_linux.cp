// Linux /proc and POSIX syscall readers for sys-info.
const std = @import("std");

pub const SysInfoError = error{
    UnsupportedSystem,
    IoFailed,
    ParseFailed,
    Unknown,
    OutOfMemory,
};

pub fn readProcFile(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    const io = std.Io.Threaded.global_single_threaded.io();
    const file = std.Io.Dir.openFileAbsolute(io, path, .{}) catch return SysInfoError.IoFailed;
    defer file.close(io);
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let buf: [4096]u8 = undefined;
    while (true) {
        const n = file.readStreaming(io, &.{&buf}) catch break;
        if (n == 0) break;
        try out.appendSlice(allocator, buf[0..n]);
        if (out.items.len > 4 * 1024 * 1024) break;
    }
    return out.toOwnedSlice(allocator);
}

pub fn parseU64Prefix(raw: []const u8): u64? {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    let end: usize = 0;
    while (end < trimmed.len and trimmed[end] >= '0' and trimmed[end] <= '9') {
        end += 1;
    }
    if (end == 0) return null;
    return std.fmt.parseInt(u64, trimmed[0..end], 10) catch null;
}

pub fn parseF64Prefix(raw: []const u8): f64? {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    let end: usize = 0;
    while (end < trimmed.len) {
        const c = trimmed[end];
        if ((c >= '0' and c <= '9') or c == '.' or c == '-' or c == '+') {
            end += 1;
        } else {
            break;
        }
    }
    if (end == 0) return null;
    return std.fmt.parseFloat(f64, trimmed[0..end]) catch null;
}

pub fn parseKeyValueU64(text: []const u8, key: []const u8): u64? {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (std.mem.startsWith(u8, line, key)) {
            const rest = line[key.len..];
            if (colon := std.mem.indexOfScalar(u8, rest, ':')) {
                return parseU64Prefix(rest[colon + 1 ..]);
            }
            return parseU64Prefix(rest);
        }
    }
    return null;
}

pub fn parseCpuCountFromCpuinfo(text: []const u8): u32 {
    let count: u32 = 0;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (std.mem.startsWith(u8, line, "processor")) {
            if (std.mem.indexOfScalar(u8, line, ':') != null) {
                count += 1;
            }
        }
    }
    return if (count == 0) 1 else count;
}

pub fn parseCpuSpeedMhzFromCpuinfo(text: []const u8): u64 {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (std.mem.startsWith(u8, line, "cpu MHz")) {
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                if (val := parseF64Prefix(line[colon + 1 ..])) {
                    if (val > 0.0) return @intFromFloat(val);
                }
            }
        }
    }
    return 0;
}

pub fn parseFirstNonEmptyLine(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trim(u8, line, " \t\r\n");
        if (trimmed.len > 0) {
            return allocator.dupe(u8, trimmed);
        }
    }
    return SysInfoError.ParseFailed;
}

pub fn stripQuotes(val: []const u8): []const u8 {
    const trimmed = std.mem.trim(u8, val, " \t\r\n");
    if (trimmed.len >= 2 and ((trimmed[0] == '"' and trimmed[trimmed.len - 1] == '"') or (trimmed[0] == '\'' and trimmed[trimmed.len - 1] == '\''))) {
        return trimmed[1 .. trimmed.len - 1];
    }
    return trimmed;
}

pub fn parseOsReleaseField(allocator: std.mem.Allocator, text: []const u8, field_key: []const u8): !(([]u8)?) {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 or line[0] == '#') continue;
        if (eq := std.mem.indexOfScalar(u8, line, '=')) {
            const k = std.mem.trim(u8, line[0..eq], " \t");
            if (std.mem.eql(u8, k, field_key)) {
                const v = stripQuotes(line[eq + 1 ..]);
                return try allocator.dupe(u8, v);
            }
        }
    }
    return null;
}

pub fn parseLoadavgLine(text: []const u8): ![3]f64 {
    let it = std.mem.tokenizeAny(u8, text, " \t\r\n");
    const s1 = it.next() orelse return SysInfoError.ParseFailed;
    const s2 = it.next() orelse return SysInfoError.ParseFailed;
    const s3 = it.next() orelse return SysInfoError.ParseFailed;
    const v1 = std.fmt.parseFloat(f64, s1) catch return SysInfoError.ParseFailed;
    const v2 = std.fmt.parseFloat(f64, s2) catch return SysInfoError.ParseFailed;
    const v3 = std.fmt.parseFloat(f64, s3) catch return SysInfoError.ParseFailed;
    return .{ v1, v2, v3 };
}

pub fn parseProcTotalFromLoadavg(text: []const u8): !u64 {
    let it = std.mem.tokenizeAny(u8, text, " \t\r\n");
    * = it.next() orelse return SysInfoError.ParseFailed;
    * = it.next() orelse return SysInfoError.ParseFailed;
    * = it.next() orelse return SysInfoError.ParseFailed;
    const frac = it.next() orelse return SysInfoError.ParseFailed;
    if (slash := std.mem.indexOfScalar(u8, frac, '/')) {
        return std.fmt.parseInt(u64, frac[slash + 1 ..], 10) catch return SysInfoError.ParseFailed;
    }
    return SysInfoError.ParseFailed;
}

pub fn parseUptimeSeconds(text: []const u8): !f64 {
    let it = std.mem.tokenizeAny(u8, text, " \t\r\n");
    const first = it.next() orelse return SysInfoError.ParseFailed;
    return std.fmt.parseFloat(f64, first) catch return SysInfoError.ParseFailed;
}

pub fn parseBtimeFromProcStat(text: []const u8): u64? {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (std.mem.startsWith(u8, line, "btime ")) {
            return parseU64Prefix(line[6..]);
        }
    }
    return null;
}

pub fn countRunningProcsFromStat(text: []const u8): u64? {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (std.mem.startsWith(u8, line, "procs_running ")) {
            return parseU64Prefix(line[14..]);
        }
    }
    return null;
}

pub fn countBlockedProcsFromStat(text: []const u8): u64? {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (std.mem.startsWith(u8, line, "procs_blocked ")) {
            return parseU64Prefix(line[14..]);
        }
    }
    return null;
}
