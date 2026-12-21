// built/src/build_time.cp — RFC 2822 timestamp parsing, formatting, and SOURCE_DATE_EPOCH
const std = @import("std");
import { BuiltError, SOURCE_DATE_EPOCH, writeStrVariable } from "./util.cp";
import { getOsEnv } from "./ci.cp";

const WEEKDAY_NAMES: [7][]const u8 = [ "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" ];
const MONTH_NAMES: [12][]const u8 = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

/// Calendar date and time broken down in UTC.
pub struct ZonedDateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    weekday: u8, // 0 = Sun .. 6 = Sat
}

/// UTC Unix timestamp (seconds since 1970-01-01T00:00:00Z).
pub struct Timestamp {
    unix_secs: i64,

    pub static fn fromSecond(secs: i64): !Timestamp {
        if (secs < -62135596800 || secs > 253402300799) {
            return BuiltError.InvalidTimestamp;
        }
        return Timestamp { unix_secs: secs };
    }

    pub static fn now(): Timestamp {
        let ts: std.os.linux.timespec = undefined;
        * = std.os.linux.clock_gettime(std.os.linux.CLOCK.REALTIME, &ts);
        return Timestamp { unix_secs: ts.sec };
    }

    pub fn asSecond(): i64 {
        return _.unix_secs;
    }

    /// Convert to UTC `ZonedDateTime` using Howard Hinnant's civil-from-days algorithm.
    pub fn toUtcDateTime(): ZonedDateTime {
        const secs = _.unix_secs;
        const day_secs: i64 = 86400;
        const days = @divFloor(secs, day_secs);
        const rem = @mod(secs, day_secs);
        const hour: u8 = @intCast(@divTrunc(rem, 3600));
        const minute: u8 = @intCast(@divTrunc(@mod(rem, 3600), 60));
        const second: u8 = @intCast(@mod(rem, 60));

        // 1970-01-01 was Thursday (4)
        const wd: u8 = @intCast(@mod(days + 4, 7));

        const z = days + 719468;
        const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: u64 = @intCast(z - era * 146097);
        const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
        const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const mp: u64 = (5 * doy + 2) / 153;
        const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
        const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
        if (m <= 2) y += 1;

        return ZonedDateTime {
            year: @intCast(y),
            month: m,
            day: d,
            hour: hour,
            minute: minute,
            second: second,
            weekday: wd,
        };
    }

    /// Format as RFC 2822 UTC string (e.g. `"Tue, 14 Feb 2017 05:21:41 +0000"`).
    pub fn toRfc2822Alloc(alloc: std.mem.Allocator): ![]u8 {
        const dt = _.toUtcDateTime();
        const wd = WEEKDAY_NAMES[dt.weekday];
        const mon = MONTH_NAMES[dt.month - 1];
        const year_u: u32 = @intCast(if (dt.year < 0) 0 else dt.year);
        return std.fmt.allocPrint(
            alloc,
            "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} +0000",
            .{ wd, dt.day, mon, year_u, dt.hour, dt.minute, dt.second },
        );
    }
}

fn daysFromCivil(year: i32, month: u8, day: u8): i64 {
    let y: i64 = @intCast(year);
    const m: i64 = @intCast(month);
    const d: i64 = @intCast(day);
    if (m <= 2) y -= 1;
    const era = @divFloor(if (y >= 0) y else y - 399, 400);
    const yoe: u64 = @intCast(y - era * 400);
    const m_adj: u64 = @intCast(if (m > 2) m - 3 else m + 9);
    const doy: u64 = (153 * m_adj + 2) / 5 + @as(u64, @intCast(d)) - 1;
    const doe: u64 = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + @as(i64, @intCast(doe)) - 719468;
}

fn parseMonthName(s: []const u8): !u8 {
    let i: usize = 0;
    while (i < MONTH_NAMES.len) {
        if (std.ascii.eqlIgnoreCase(s, MONTH_NAMES[i])) {
            return @intCast(i + 1);
        }
        i += 1;
    }
    return BuiltError.InvalidTimestamp;
}

fn parseTimezoneOffset(tz: []const u8): !i64 {
    if (std.ascii.eqlIgnoreCase(tz, "GMT") || std.ascii.eqlIgnoreCase(tz, "UTC") || std.ascii.eqlIgnoreCase(tz, "UT")) {
        return 0;
    }
    if (tz.len == 5 && (tz[0] == '+' || tz[0] == '-')) {
        const hh = std.fmt.parseInt(i64, tz[1..3], 10) catch return BuiltError.InvalidTimestamp;
        const mm = std.fmt.parseInt(i64, tz[3..5], 10) catch return BuiltError.InvalidTimestamp;
        if (hh > 23 || mm > 59) return BuiltError.InvalidTimestamp;
        const total = hh * 3600 + mm * 60;
        return if (tz[0] == '-') -total else total;
    }
    if (std.ascii.eqlIgnoreCase(tz, "EST")) return -5 * 3600;
    if (std.ascii.eqlIgnoreCase(tz, "EDT")) return -4 * 3600;
    if (std.ascii.eqlIgnoreCase(tz, "CST")) return -6 * 3600;
    if (std.ascii.eqlIgnoreCase(tz, "CDT")) return -5 * 3600;
    if (std.ascii.eqlIgnoreCase(tz, "MST")) return -7 * 3600;
    if (std.ascii.eqlIgnoreCase(tz, "MDT")) return -6 * 3600;
    if (std.ascii.eqlIgnoreCase(tz, "PST")) return -8 * 3600;
    if (std.ascii.eqlIgnoreCase(tz, "PDT")) return -7 * 3600;
    return BuiltError.InvalidTimestamp;
}

/// Parse an RFC 2822 build time string (e.g. `"Tue, 14 Feb 2017 05:21:41 GMT"`) as a `Timestamp`.
pub fn strptime(input: []const u8): !Timestamp {
    let s = std.mem.trim(u8, input, " \t\r\n");
    if (comma_idx := std.mem.indexOfScalar(u8, s, ',')) {
        s = std.mem.trimStart(u8, s[comma_idx + 1..], " \t");
    }
    let parts: [6][]const u8 = undefined;
    let count: usize = 0;
    let it = std.mem.tokenizeAny(u8, s, " \t");
    while (tok := it.next()) {
        if (count >= 6) break;
        parts[count] = tok;
        count += 1;
    }
    if (count < 5) return BuiltError.InvalidTimestamp;
    const day = std.fmt.parseInt(u8, parts[0], 10) catch return BuiltError.InvalidTimestamp;
    const month = try parseMonthName(parts[1]);
    let year = std.fmt.parseInt(i32, parts[2], 10) catch return BuiltError.InvalidTimestamp;
    if (year >= 0 && year < 50) {
        year += 2000;
    } else if (year >= 50 && year < 100) {
        year += 1900;
    }
    if (day < 1 || day > 31) return BuiltError.InvalidTimestamp;

    // Parse HH:MM:SS (or HH:MM)
    let time_it = std.mem.splitScalar(u8, parts[3], ':');
    const h_str = time_it.next() orelse return BuiltError.InvalidTimestamp;
    const m_str = time_it.next() orelse return BuiltError.InvalidTimestamp;
    const s_str = time_it.next() orelse "0";
    const hour = std.fmt.parseInt(u8, h_str, 10) catch return BuiltError.InvalidTimestamp;
    const minute = std.fmt.parseInt(u8, m_str, 10) catch return BuiltError.InvalidTimestamp;
    const second = std.fmt.parseInt(u8, s_str, 10) catch return BuiltError.InvalidTimestamp;
    if (hour > 23 || minute > 59 || second > 60) return BuiltError.InvalidTimestamp;

    const tz_offset = try parseTimezoneOffset(parts[4]);
    const days = daysFromCivil(year, month, day);
    const local_secs = days * 86400 + @as(i64, hour) * 3600 + @as(i64, minute) * 60 + @as(i64, second);
    return Timestamp.fromSecond(local_secs - tz_offset);
}

/// Read `SOURCE_DATE_EPOCH` from process environment if present and valid.
pub fn getSourceDateEpochFromEnv(): Timestamp? {
    const val = getOsEnv(SOURCE_DATE_EPOCH) orelse return null;
    const secs = std.fmt.parseInt(i64, val, 10) catch return null;
    return Timestamp.fromSecond(secs) catch null;
}

/// Resolve the build timestamp from an optional override string, `SOURCE_DATE_EPOCH`, or current time,
/// and emit `BUILT_TIME_UTC` into `out`.
pub fn writeTime(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    override_str: ([]const u8)?,
    source_date_epoch_str: ([]const u8)?,
): !void {
    let ts: Timestamp = Timestamp.now();
    if (ov := override_str) {
        ts = try strptime(ov);
    } else if (sde := source_date_epoch_str) {
        const secs = std.fmt.parseInt(i64, sde, 10) catch return BuiltError.InvalidTimestamp;
        ts = try Timestamp.fromSecond(secs);
    } else if (env_ts := getSourceDateEpochFromEnv()) {
        ts = env_ts;
    }
    const rfc = try ts.toRfc2822Alloc(alloc);
    defer { unsafe { alloc.free(rfc); } }
    try writeStrVariable(
        alloc,
        out,
        "BUILT_TIME_UTC",
        rfc,
        "The build time in RFC2822, UTC.",
    );
}
