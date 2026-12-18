const std = @import("std");

pub enum DateErrorKind { Validation, TimezoneConversion, OutOfRange, InvalidCalendarDate, UnknownFormat, MissingCurrentTime, OffsetTooLarge }

pub struct DateError {
    pub kind: DateErrorKind,
    pub message: []const u8,
    pub input: ([]const u8)?,

    pub static fn validation(msg: []const u8): DateError { return DateError { kind: DateErrorKind.Validation, message: msg, input: null }; }
    pub static fn validationWithInput(msg: []const u8, raw_input: []const u8): DateError { return DateError { kind: DateErrorKind.Validation, message: msg, input: raw_input }; }
    pub static fn withKind(kind: DateErrorKind, msg: []const u8, raw_input: ([]const u8)?): DateError { return DateError { kind: kind, message: msg, input: raw_input }; }
    pub fn isValidation(): bool { return _.kind != DateErrorKind.OffsetTooLarge; }
}

pub const WEEKDAY_ABBR: [7][]const u8 = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
pub const WEEKDAY_NAMES_PLURAL: [7][]const u8 = ["Sundays", "Mondays", "Tuesdays", "Wednesdays", "Thursdays", "Fridays", "Saturdays"];
pub const MONTH_ABBR: [12][]const u8 = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
pub const MONTH_NAMES: [12][]const u8 = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
pub const MIN_OFFSET_SECONDS: i32 = -(99 * 3600 + 59 * 60 + 59);
pub const MAX_OFFSET_SECONDS: i32 = 99 * 3600 + 59 * 60 + 59;

pub fn isLeapYear(year: i32): bool { return (@mod(year, 4) == 0 && @mod(year, 100) != 0) || (@mod(year, 400) == 0); }

pub fn daysInMonth(year: i32, month: i8): i8 {
    if (month == 2) return if (isLeapYear(year)) 29 else 28;
    if (month == 4 || month == 6 || month == 9 || month == 11) return 30;
    if (month >= 1 && month <= 12) return 31;
    return 0;
}

pub fn daysFromCivil(year: i32, month: i8, day: i8): i64 {
    const m64: i64 = @intCast(month);
    const y64: i64 = @as(i64, @intCast(year)) - (if (m64 <= 2) @as(i64, 1) else @as(i64, 0));
    const era: i64 = @divFloor(y64, 400);
    const yoe: i64 = y64 - era * 400;
    const mp: i64 = m64 + (if (m64 > 2) @as(i64, -3) else @as(i64, 9));
    const doy: i64 = @divTrunc(153 * mp + 2, 5) + @as(i64, @intCast(day)) - 1;
    return era * 146097 + yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy - 719468;
}

pub struct CivilDate {
    pub year: i16,
    pub month: i8,
    pub day: i8,

    pub static fn new(year: i16, month: i8, day: i8): CivilDate? {
        if (year < -9999 || year > 9999 || month < 1 || month > 12) return null;
        if (day < 1 || day > daysInMonth(@as(i32, @intCast(year)), month)) return null;
        return CivilDate { year: year, month: month, day: day };
    }

    pub static fn fromDaysSinceEpoch(z_in: i64): CivilDate? {
        const z = z_in + 719468;
        const era: i64 = @divFloor(z, 146097);
        const doe: i64 = z - era * 146097;
        const yoe: i64 = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
        const doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
        const mp: i64 = @divTrunc(5 * doy + 2, 153);
        const d: i64 = doy - @divTrunc(153 * mp + 2, 5) + 1;
        const m: i64 = mp + (if (mp < 10) @as(i64, 3) else @as(i64, -9));
        const y: i64 = yoe + era * 400 + (if (m <= 2) @as(i64, 1) else @as(i64, 0));
        if (y < -9999 || y > 9999) return null;
        return CivilDate { year: @intCast(y), month: @intCast(m), day: @intCast(d) };
    }

    pub fn daysInThisMonth(): i8 { return daysInMonth(@as(i32, @intCast(_.year)), _.month); }
    pub fn weekdaySundayZero(): i8 { return @intCast(@mod(daysFromCivil(@as(i32, @intCast(_.year)), _.month, _.day) + 4, 7)); }
    pub fn at(hour: i8, minute: i8, second: i8, nanosecond: i32): CivilDateTime {
        return CivilDateTime {
            date: CivilDate { year: _.year, month: _.month, day: _.day },
            time: CivilTime { hour: hour, minute: minute, second: second, nanosecond: nanosecond },
        };
    }

    pub fn checkedSubMonths(months: i64): CivilDate? {
        const total_months: i64 = @as(i64, @intCast(_.year)) * 12 + (@as(i64, @intCast(_.month)) - 1);
        const target = std.math.sub(i64, total_months, months) catch return null;
        const new_year_64 = @divFloor(target, 12);
        if (new_year_64 < -9999 || new_year_64 > 9999) return null;
        const new_year: i16 = @intCast(new_year_64);
        const new_month: i8 = @intCast(@mod(target, 12) + 1);
        const max_day = daysInMonth(@as(i32, @intCast(new_year)), new_month);
        return CivilDate.new(new_year, new_month, if (_.day > max_day) max_day else _.day);
    }

    pub static fn parseShort(input: []const u8): CivilDate? {
        if (input.len != 10 || input[4] != '-' || input[7] != '-') return null;
        const y = parseFixedDigitsI32(input[0..4]) ?? return null;
        const m = parseFixedDigitsI32(input[5..7]) ?? return null;
        const d = parseFixedDigitsI32(input[8..10]) ?? return null;
        if (y < -9999 || y > 9999 || m < 1 || m > 12 || d < 1 || d > 31) return null;
        return CivilDate.new(@intCast(y), @intCast(m), @intCast(d));
    }
}

pub struct CivilTime {
    pub hour: i8,
    pub minute: i8,
    pub second: i8,
    pub nanosecond: i32,

    pub static fn midnight(): CivilTime { return CivilTime { hour: 0, minute: 0, second: 0, nanosecond: 0 }; }
    pub static fn new(hour: i8, minute: i8, second: i8, nanosecond: i32): CivilTime? {
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return null;
        return CivilTime { hour: hour, minute: minute, second: second, nanosecond: nanosecond };
    }
    pub fn eql(other: CivilTime): bool { return _.hour == other.hour && _.minute == other.minute && _.second == other.second && _.nanosecond == other.nanosecond; }
    pub fn secondsSinceMidnight(): i64 { return @as(i64, @intCast(_.hour)) * 3600 + @as(i64, @intCast(_.minute)) * 60 + @as(i64, @intCast(_.second)); }
}

pub struct CivilDateTime {
    pub date: CivilDate,
    pub time: CivilTime,

    pub fn checkedAddSeconds(delta_seconds: i64): CivilDateTime? {
        const base_days = daysFromCivil(@as(i32, @intCast(_.date.year)), _.date.month, _.date.day);
        const total = std.math.add(i64, _.time.secondsSinceMidnight(), delta_seconds) catch return null;
        const new_days = std.math.add(i64, base_days, @divFloor(total, 86400)) catch return null;
        const rem = @mod(total, 86400);
        const new_date = CivilDate.fromDaysSinceEpoch(new_days) ?? return null;
        return CivilDateTime {
            date: new_date,
            time: CivilTime { hour: @intCast(@divTrunc(rem, 3600)), minute: @intCast(@divTrunc(@mod(rem, 3600), 60)), second: @intCast(@mod(rem, 60)), nanosecond: _.time.nanosecond },
        };
    }
    pub fn checkedSubSeconds(delta_seconds: i64): CivilDateTime? {
        const neg = std.math.negate(delta_seconds) catch return null;
        return _.checkedAddSeconds(neg);
    }
    pub fn checkedSubMonths(months: i64): CivilDateTime? {
        const new_date = _.date.checkedSubMonths(months) ?? return null;
        return CivilDateTime { date: new_date, time: _.time };
    }
    pub fn toZonedDateTime(offset_seconds: i32): ZonedDateTime? {
        if (offset_seconds < MIN_OFFSET_SECONDS || offset_seconds > MAX_OFFSET_SECONDS) return null;
        const days = daysFromCivil(@as(i32, @intCast(_.date.year)), _.date.month, _.date.day);
        const day_secs = std.math.mul(i64, days, 86400) catch return null;
        const local_secs = std.math.add(i64, day_secs, _.time.secondsSinceMidnight()) catch return null;
        const utc_secs = std.math.sub(i64, local_secs, @as(i64, @intCast(offset_seconds))) catch return null;
        return ZonedDateTime { unix_seconds: utc_secs, offset_seconds: offset_seconds, nanosecond: _.time.nanosecond, civil: CivilDateTime { date: _.date, time: _.time } };
    }
}

pub struct ZonedDateTime {
    pub unix_seconds: i64,
    pub offset_seconds: i32,
    pub nanosecond: i32,
    pub civil: CivilDateTime,

    pub static fn fromTimestampAndOffset(unix_seconds: i64, offset_seconds: i32): ZonedDateTime? {
        if (offset_seconds < MIN_OFFSET_SECONDS || offset_seconds > MAX_OFFSET_SECONDS) return null;
        const local_secs = std.math.add(i64, unix_seconds, @as(i64, @intCast(offset_seconds))) catch return null;
        const date = CivilDate.fromDaysSinceEpoch(@divFloor(local_secs, 86400)) ?? return null;
        const rem = @mod(local_secs, 86400);
        return ZonedDateTime {
            unix_seconds: unix_seconds, offset_seconds: offset_seconds, nanosecond: 0,
            civil: CivilDateTime { date: date, time: CivilTime { hour: @intCast(@divTrunc(rem, 3600)), minute: @intCast(@divTrunc(@mod(rem, 3600), 60)), second: @intCast(@mod(rem, 60)), nanosecond: 0 } },
        };
    }
    pub static fn unixEpochWithOffset(offset_seconds: i32): ZonedDateTime {
        return ZonedDateTime.fromTimestampAndOffset(0, offset_seconds) ?? ZonedDateTime {
            unix_seconds: 0, offset_seconds: 0, nanosecond: 0,
            civil: CivilDateTime { date: CivilDate { year: 1970, month: 1, day: 1 }, time: CivilTime.midnight() },
        };
    }

    pub fn timestampSeconds(): i64 { return _.unix_seconds; }
    pub fn offsetSeconds(): i32 { return _.offset_seconds; }
    pub fn year(): i16 { return _.civil.date.year; }
    pub fn month(): i8 { return _.civil.date.month; }
    pub fn day(): i8 { return _.civil.date.day; }
    pub fn time(): CivilTime { return _.civil.time; }
    pub fn datetime(): CivilDateTime { return _.civil; }
    pub fn weekdaySundayZero(): i8 { return _.civil.date.weekdaySundayZero(); }

    pub fn strftime(allocator: std.mem.Allocator, fmt: []const u8): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let buf: [32]u8 = undefined;
        let i: usize = 0;
        while (i < fmt.len) {
            if (fmt[i] != '%') { try out.append(allocator, fmt[i]); i += 1; continue; }
            if (i + 1 >= fmt.len) { try out.append(allocator, '%'); break; }
            const next = fmt[i + 1];
            if (next == '%') { try out.append(allocator, '%'); i += 2; }
            else if (next == '-' && i + 2 < fmt.len && fmt[i + 2] == 'd') { try out.appendSlice(allocator, std.fmt.bufPrint(&buf, "{d}", .{_.civil.date.day}) catch unreachable); i += 3; }
            else if (next == ':' && i + 2 < fmt.len && fmt[i + 2] == 'z') { try appendFormattedOffset(allocator, &out, _.offset_seconds, true); i += 3; }
            else if (next == 'Y') {
                const abs_y: u32 = @intCast(@abs(@as(i32, @intCast(_.civil.date.year))));
                const s = if (_.civil.date.year < 0) (std.fmt.bufPrint(&buf, "-{d:0>4}", .{abs_y}) catch unreachable) else (std.fmt.bufPrint(&buf, "{d:0>4}", .{abs_y}) catch unreachable);
                try out.appendSlice(allocator, s); i += 2;
            } else if (next == 'm') { try out.appendSlice(allocator, std.fmt.bufPrint(&buf, "{d:0>2}", .{@as(u8, @intCast(_.civil.date.month))}) catch unreachable); i += 2; }
            else if (next == 'd') { try out.appendSlice(allocator, std.fmt.bufPrint(&buf, "{d:0>2}", .{@as(u8, @intCast(_.civil.date.day))}) catch unreachable); i += 2; }
            else if (next == 'H') { try out.appendSlice(allocator, std.fmt.bufPrint(&buf, "{d:0>2}", .{@as(u8, @intCast(_.civil.time.hour))}) catch unreachable); i += 2; }
            else if (next == 'M') { try out.appendSlice(allocator, std.fmt.bufPrint(&buf, "{d:0>2}", .{@as(u8, @intCast(_.civil.time.minute))}) catch unreachable); i += 2; }
            else if (next == 'S') { try out.appendSlice(allocator, std.fmt.bufPrint(&buf, "{d:0>2}", .{@as(u8, @intCast(_.civil.time.second))}) catch unreachable); i += 2; }
            else if (next == 'a') { try out.appendSlice(allocator, WEEKDAY_ABBR[@as(usize, @intCast(_.civil.date.weekdaySundayZero()))]); i += 2; }
            else if (next == 'b') { try out.appendSlice(allocator, MONTH_ABBR[@as(usize, @intCast(_.civil.date.month - 1))]); i += 2; }
            else if (next == 'z') { try appendFormattedOffset(allocator, &out, _.offset_seconds, false); i += 2; }
            else { try out.append(allocator, '%'); try out.append(allocator, next); i += 2; }
        }
        return out.toOwnedSlice(allocator);
    }
}

fn appendFormattedOffset(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), offset_seconds: i32, with_colon: bool) !void {
    const sign: u8 = if (offset_seconds < 0) '-' else '+';
    const abs_off: u32 = @intCast(@abs(offset_seconds));
    let buf: [16]u8 = undefined;
    const s = if (with_colon) (std.fmt.bufPrint(&buf, "{c}{d:0>2}:{d:0>2}", .{ sign, abs_off / 3600, (abs_off % 3600) / 60 }) catch unreachable)
        else (std.fmt.bufPrint(&buf, "{c}{d:0>2}{d:0>2}", .{ sign, abs_off / 3600, (abs_off % 3600) / 60 }) catch unreachable);
    try out.appendSlice(allocator, s);
}

pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool { return std.ascii.eqlIgnoreCase(a, b); }

pub fn parseFixedDigitsI32(slice: []const u8): i32? {
    if (slice.len == 0) return null;
    let val: i32 = 0;
    for (b of slice) {
        if (b < '0' || b > '9') return null;
        val = std.math.mul(i32, val, 10) catch return null;
        val = std.math.add(i32, val, @as(i32, @intCast(b - '0'))) catch return null;
    }
    return val;
}

pub fn parseUnsignedI64(slice: []const u8): i64? {
    if (slice.len == 0) return null;
    let val: i64 = 0;
    for (b of slice) {
        if (b < '0' || b > '9') return null;
        val = std.math.mul(i64, val, 10) catch return null;
        val = std.math.add(i64, val, @as(i64, @intCast(b - '0'))) catch return null;
    }
    return val;
}

pub fn parseSignedI64(slice: []const u8): i64? {
    if (slice.len == 0) return null;
    return std.fmt.parseInt(i64, slice, 10) catch return null;
}

pub fn parseRfc2822Relaxed(input: []const u8): ZonedDateTime? {
    let s = std.mem.trim(u8, input, " \t\r\n");
    if (s.len == 0) return null;
    if (comma := std.mem.indexOfScalar(u8, s, ',')) {
        if (!isValidWeekdayAbbr(std.mem.trim(u8, s[0..comma], " \t"))) return null;
        s = std.mem.trimStart(u8, s[comma + 1 .. s.len], " \t");
    }
    const day_end = scanDigits(s);
    if (day_end == 0 || day_end > 2) return null;
    const day = parseFixedDigitsI32(s[0..day_end]) ?? return null;
    s = skipAsciiWs(s[day_end..s.len]) ?? return null;
    if (s.len < 3) return null;
    const month = parseMonthAbbr(s[0..3]) ?? return null;
    s = skipAsciiWs(s[3..s.len]) ?? return null;
    const year_end = scanDigits(s);
    if (year_end != 2 && year_end != 4) return null;
    let year = parseFixedDigitsI32(s[0..year_end]) ?? return null;
    if (year_end == 2) year = if (year < 50) year + 2000 else year + 1900;
    s = skipAsciiWs(s[year_end..s.len]) ?? return null;
    const h_end = scanDigits(s);
    if (h_end == 0 || h_end > 2 || h_end >= s.len || s[h_end] != ':') return null;
    const hour = parseFixedDigitsI32(s[0..h_end]) ?? return null;
    s = s[h_end + 1 .. s.len];
    if (scanDigits(s) != 2) return null;
    const minute = parseFixedDigitsI32(s[0..2]) ?? return null;
    s = s[2..s.len];
    let second: i32 = 0;
    if (s.len > 0 && s[0] == ':') {
        s = s[1..s.len];
        if (scanDigits(s) != 2) return null;
        second = parseFixedDigitsI32(s[0..2]) ?? return null;
        s = s[2..s.len];
    }
    s = skipAsciiWs(s) ?? return null;
    const offset = parseRfc2822Offset(s) ?? return null;
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return null;
    const date = CivilDate.new(@intCast(year), month, @intCast(day)) ?? return null;
    return date.at(@intCast(hour), @intCast(minute), @intCast(second), 0).toZonedDateTime(offset);
}

pub fn strptimeRelaxed(fmt: []const u8, input: []const u8): ZonedDateTime? {
    let fi: usize = 0; let ii: usize = 0;
    let year: i32? = null; let month: i8? = null; let day: i8? = null;
    let hour: i8? = null; let minute: i8? = null; let second: i8? = null; let offset: i32? = null;

    while (fi < fmt.len) {
        if (fmt[fi] != '%') {
            if (ii >= input.len || input[ii] != fmt[fi]) return null;
            fi += 1; ii += 1; continue;
        }
        if (fi + 1 >= fmt.len) return null;
        const spec = fmt[fi + 1];
        if ((spec == '-' && fi + 2 < fmt.len && fmt[fi + 2] == 'd') || spec == 'd') {
            const rest = input[ii..input.len];
            let n = scanDigits(rest);
            if (n == 0) return null;
            if (n > 2) n = 2;
            const d = parseFixedDigitsI32(rest[0..n]) ?? return null;
            if (d < 1 || d > 31) return null;
            day = @intCast(d); ii += n; fi += if (spec == '-') 3 else 2;
        } else if (spec == ':' && fi + 2 < fmt.len && fmt[fi + 2] == 'z') {
            const po = scanOffsetColon(input[ii..input.len]) ?? return null;
            offset = po.seconds; ii += po.consumed; fi += 3;
        } else if (spec == 'Y') {
            if (ii + 4 > input.len) return null;
            year = parseFixedDigitsI32(input[ii .. ii + 4]) ?? return null; ii += 4; fi += 2;
        } else if (spec == 'm' || spec == 'H' || spec == 'M' || spec == 'S') {
            if (ii + 2 > input.len) return null;
            const v = parseFixedDigitsI32(input[ii .. ii + 2]) ?? return null;
            if (spec == 'm') { if (v < 1 || v > 12) return null; month = @intCast(v); }
            else if (spec == 'H') { if (v < 0 || v > 23) return null; hour = @intCast(v); }
            else if (spec == 'M') { if (v < 0 || v > 59) return null; minute = @intCast(v); }
            else { if (v < 0 || v > 59) return null; second = @intCast(v); }
            ii += 2; fi += 2;
        } else if (spec == 'a') {
            if (ii + 3 > input.len || !isValidWeekdayAbbr(input[ii .. ii + 3])) return null;
            ii += 3; fi += 2;
        } else if (spec == 'b') {
            if (ii + 3 > input.len) return null;
            month = parseMonthAbbr(input[ii .. ii + 3]) ?? return null; ii += 3; fi += 2;
        } else if (spec == 'z') {
            const po = scanOffsetPlain(input[ii..input.len]) ?? return null;
            offset = po.seconds; ii += po.consumed; fi += 2;
        } else return null;
    }
    if (ii != input.len) return null;
    const y = year ?? return null;
    if (y < -9999 || y > 9999) return null;
    const date = CivilDate.new(@intCast(y), month ?? return null, day ?? return null) ?? return null;
    return date.at(hour ?? 0, minute ?? 0, second ?? 0, 0).toZonedDateTime(offset ?? return null);
}

struct ScannedOffset { seconds: i32, consumed: usize }

fn scanOffsetPlain(s: []const u8): ScannedOffset? {
    if (s.len < 5) return null;
    const sign: i32 = if (s[0] == '+') 1 else if (s[0] == '-') -1 else return null;
    const h = parseFixedDigitsI32(s[1..3]) ?? return null;
    const m = parseFixedDigitsI32(s[3..5]) ?? return null;
    if (h > 25 || m > 59) return null;
    if (s.len >= 7 && std.ascii.isDigit(s[5]) && std.ascii.isDigit(s[6])) {
        const sec = parseFixedDigitsI32(s[5..7]) ?? return null;
        if (sec > 59) return null;
        return ScannedOffset { seconds: sign * (h * 3600 + m * 60 + sec), consumed: 7 };
    }
    return ScannedOffset { seconds: sign * (h * 3600 + m * 60), consumed: 5 };
}

fn scanOffsetColon(s: []const u8): ScannedOffset? {
    if (s.len >= 1 && (s[0] == 'Z' || s[0] == 'z')) return ScannedOffset { seconds: 0, consumed: 1 };
    if (s.len < 6 || s[3] != ':') return null;
    const sign: i32 = if (s[0] == '+') 1 else if (s[0] == '-') -1 else return null;
    const h = parseFixedDigitsI32(s[1..3]) ?? return null;
    const m = parseFixedDigitsI32(s[4..6]) ?? return null;
    if (h > 25 || m > 59) return null;
    if (s.len >= 9 && s[6] == ':' && std.ascii.isDigit(s[7]) && std.ascii.isDigit(s[8])) {
        const sec = parseFixedDigitsI32(s[7..9]) ?? return null;
        if (sec > 59) return null;
        return ScannedOffset { seconds: sign * (h * 3600 + m * 60 + sec), consumed: 9 };
    }
    return ScannedOffset { seconds: sign * (h * 3600 + m * 60), consumed: 6 };
}

fn parseRfc2822Offset(s: []const u8): i32? {
    const t = std.mem.trim(u8, s, " \t\r\n");
    if (t.len == 5 && (t[0] == '+' || t[0] == '-')) {
        const sc = scanOffsetPlain(t) ?? return null;
        return if (sc.consumed == 5) sc.seconds else null;
    }
    if (eqIgnoreAsciiCase(t, "UT") || eqIgnoreAsciiCase(t, "GMT") || eqIgnoreAsciiCase(t, "UTC")) return 0;
    if (eqIgnoreAsciiCase(t, "EST") || eqIgnoreAsciiCase(t, "CDT")) return -5 * 3600;
    if (eqIgnoreAsciiCase(t, "EDT")) return -4 * 3600;
    if (eqIgnoreAsciiCase(t, "CST") || eqIgnoreAsciiCase(t, "MDT")) return -6 * 3600;
    if (eqIgnoreAsciiCase(t, "MST") || eqIgnoreAsciiCase(t, "PDT")) return -7 * 3600;
    if (eqIgnoreAsciiCase(t, "PST")) return -8 * 3600;
    return null;
}

fn isValidWeekdayAbbr(s: []const u8): bool {
    for (wd of WEEKDAY_ABBR) { if (eqIgnoreAsciiCase(s, wd)) return true; }
    return false;
}

fn parseMonthAbbr(s: []const u8): i8? {
    for (idx of 0..MONTH_ABBR.len) { if (eqIgnoreAsciiCase(s, MONTH_ABBR[idx])) return @intCast(idx + 1); }
    return null;
}

fn scanDigits(s: []const u8): usize {
    let i: usize = 0;
    while (i < s.len && std.ascii.isDigit(s[i])) i += 1;
    return i;
}

fn skipAsciiWs(s: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t')) i += 1;
    return if (i == 0) null else s[i..s.len];
}
