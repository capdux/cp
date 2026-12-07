// Port of `parse-zoneinfo/src/line.rs` — Parsing individual IANA tzdata text lines.
//
// Handles `Rule`, `Zone`, zone continuation lines, `Link`, and blank/comment lines
// according to the zic(8) / IANA tzdata text format specification.

const std = @import("std");

/// Errors that can occur while parsing a zoneinfo text line.
export const LineError = error {
    FailedYearParse,
    FailedMonthParse,
    FailedWeekdayParse,
    InvalidLineType,
    InvalidTimeSpecAndType,
    InvalidDaySpec,
    NonAsciiInput,
    UnexpectedToken,
    MissingField,
    InvalidInteger,
    OutOfMemory,
};

/// Returns a human-readable diagnostic message for a `LineError`.
export fn lineErrorMessage(err: LineError) -> []const u8 {
    return switch (err) {
        LineError.FailedYearParse => "Failed to parse as year",
        LineError.FailedMonthParse => "Failed to parse as month",
        LineError.FailedWeekdayParse => "Failed to parse as weekday",
        LineError.InvalidLineType => "Line did not match any valid zoneinfo line type",
        LineError.InvalidTimeSpecAndType => "Invalid time specification or type suffix",
        LineError.InvalidDaySpec => "Invalid day specification",
        LineError.NonAsciiInput => "Input contains non-ASCII bytes",
        LineError.UnexpectedToken => "Unexpected trailing token on line",
        LineError.MissingField => "Missing required field on line",
        LineError.InvalidInteger => "Invalid integer value",
        LineError.OutOfMemory => "Out of memory",
    };
}

/// Checks whether a Gregorian year is a leap year.
export fn isLeap(year: i64) -> bool {
    return ((year & 3) == 0) and ((@rem(year, 25) != 0) or ((year & 15) == 0));
}

/// A year definition field in a `Rule` or `Zone` line.
export union(enum) Year {
    /// The earliest year possible (`min` / `minimum`).
    Minimum,
    /// The latest year possible (`max` / `maximum`).
    Maximum,
    /// A specific concrete year number (e.g. `1970`, `2025`).
    Number: i64,

    /// Parses a year token (case-insensitive `min`/`minimum`/`max`/`maximum` or signed integer).
    pub static fn parse(input: []const u8) -> !Year {
        if (input.len == 0) return LineError.FailedYearParse;
        if (asciiEqlIgnoreCase(input, "min") or asciiEqlIgnoreCase(input, "minimum")) {
            return Year.Minimum;
        }
        if (asciiEqlIgnoreCase(input, "max") or asciiEqlIgnoreCase(input, "maximum")) {
            return Year.Maximum;
        }
        const n = std.fmt.parseInt(i64, input, 10) catch return LineError.FailedYearParse;
        return Year { Number: n };
    }

    pub fn eql(other: Year) -> bool {
        return switch (_) {
            .Minimum => other == .Minimum,
            .Maximum => other == .Maximum,
            .Number => |a| switch (other) {
                .Number => |b| a == b,
                else => false,
            },
        };
    }

    pub fn asNumber() -> i64? {
        return switch (_) {
            .Number => |n| n,
            else => null,
        };
    }
}

/// A Gregorian calendar month (`January` = 1 .. `December` = 12).
export enum Month : u8 {
    January = 1,
    February = 2,
    March = 3,
    April = 4,
    May = 5,
    June = 6,
    July = 7,
    August = 8,
    September = 9,
    October = 10,
    November = 11,
    December = 12,

    /// Returns the 1-based month number (1..=12).
    pub fn toNumber() -> i8 {
        return @intCast(@intFromEnum(_));
    }

    /// Returns the number of days in this month, accounting for leap years.
    pub fn length(leap: bool) -> i8 {
        return switch (_) {
            .January => 31,
            .February => if (leap) 29 else 28,
            .March => 31,
            .April => 30,
            .May => 31,
            .June => 30,
            .July => 31,
            .August => 31,
            .September => 30,
            .October => 31,
            .November => 30,
            .December => 31,
        };
    }

    /// Returns the previous month within the same calendar year, or `null` for January.
    pub fn prevInYear() -> Month? {
        return switch (_) {
            .January => null,
            .February => Month.January,
            .March => Month.February,
            .April => Month.March,
            .May => Month.April,
            .June => Month.May,
            .July => Month.June,
            .August => Month.July,
            .September => Month.August,
            .October => Month.September,
            .November => Month.October,
            .December => Month.November,
        };
    }

    /// Returns the next month within the same calendar year, or `null` for December.
    pub fn nextInYear() -> Month? {
        return switch (_) {
            .January => Month.February,
            .February => Month.March,
            .March => Month.April,
            .April => Month.May,
            .May => Month.June,
            .June => Month.July,
            .July => Month.August,
            .August => Month.September,
            .September => Month.October,
            .October => Month.November,
            .November => Month.December,
            .December => null,
        };
    }

    /// Parses an IANA month name or standard abbreviation (case-insensitive).
    pub static fn parse(input: []const u8) -> !Month {
        if (input.len < 3) return LineError.FailedMonthParse;
        if (matchesMonth(input, "jan", "january")) return Month.January;
        if (matchesMonth(input, "feb", "february")) return Month.February;
        if (matchesMonth(input, "mar", "march")) return Month.March;
        if (matchesMonth(input, "apr", "april")) return Month.April;
        if (matchesMonth(input, "may", "may")) return Month.May;
        if (matchesMonth(input, "jun", "june")) return Month.June;
        if (matchesMonth(input, "jul", "july")) return Month.July;
        if (matchesMonth(input, "aug", "august")) return Month.August;
        if (matchesMonth(input, "sep", "september")) return Month.September;
        if (matchesMonth(input, "oct", "october")) return Month.October;
        if (matchesMonth(input, "nov", "november")) return Month.November;
        if (matchesMonth(input, "dec", "december")) return Month.December;
        return LineError.FailedMonthParse;
    }
}

fn matchesMonth(input: []const u8, short_name: []const u8, full_name: []const u8) -> bool {
    if (input.len < short_name.len or input.len > full_name.len) return false;
    for (i of 0..input.len) {
        if (toAsciiLower(input[i]) != full_name[i]) return false;
    }
    return true;
}

/// Day of the week (`Sunday` = 0 .. `Saturday` = 6).
export enum Weekday : u8 {
    Sunday = 0,
    Monday = 1,
    Tuesday = 2,
    Wednesday = 3,
    Thursday = 4,
    Friday = 5,
    Saturday = 6,

    /// Calculates the weekday for a concrete Gregorian `(year, month, day)`
    /// using Sakamoto's algorithm.
    pub static fn calculate(year: i64, month: Month, day: i8) -> Weekday {
        const m = month.toNumber();
        const t: [12]i64 = [ 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 ];
        const y: i64 = if (m < 3) year - 1 else year;
        const d: i64 = @as(i64, day);
        const idx: usize = @intCast(m - 1);
        const w = @mod(y + @divFloor(y, 4) - @divFloor(y, 100) + @divFloor(y, 400) + t[idx] + d, 7);
        return @enumFromInt(@as(u8, @intCast(w)));
    }

    /// Parses an IANA weekday name or 3-letter abbreviation (case-insensitive).
    pub static fn parse(input: []const u8) -> !Weekday {
        if (input.len < 3) return LineError.FailedWeekdayParse;
        if (matchesMonth(input, "sun", "sunday")) return Weekday.Sunday;
        if (matchesMonth(input, "mon", "monday")) return Weekday.Monday;
        if (matchesMonth(input, "tue", "tuesday")) return Weekday.Tuesday;
        if (matchesMonth(input, "wed", "wednesday")) return Weekday.Wednesday;
        if (matchesMonth(input, "thu", "thursday")) return Weekday.Thursday;
        if (matchesMonth(input, "fri", "friday")) return Weekday.Friday;
        if (matchesMonth(input, "sat", "saturday")) return Weekday.Saturday;
        return LineError.FailedWeekdayParse;
    }
}

/// Concrete `(month, day)` pair resolved from a `DaySpec`.
export struct ConcreteDay {
    month: Month,
    day: i8,
}

/// Payload for `DaySpec.LastOnOrBefore` and `DaySpec.FirstOnOrAfter`.
export struct WeekdayDay {
    weekday: Weekday,
    day: i8,
}

/// A day-of-month specification in an IANA `Rule` or `Zone` UNTIL clause.
export union(enum) DaySpec {
    /// A specific ordinal day of the month (1..=31).
    Ordinal: i8,
    /// The last occurrence of a weekday in the month (e.g. `lastSun`).
    Last: Weekday,
    /// The last occurrence of a weekday on or before a day number (e.g. `Fri<=1`).
    LastOnOrBefore: WeekdayDay,
    /// The first occurrence of a weekday on or after a day number (e.g. `Sun>=8`).
    FirstOnOrAfter: WeekdayDay,

    /// Resolves this `DaySpec` to a concrete `(Month, day)` in `year` and `month`.
    pub fn toConcreteDay(year: i64, month: Month) -> ConcreteDay {
        const leap = isLeap(year);
        const length = month.length(leap);
        const prev_month = month.prevInYear();
        const prev_length: i8 = if (pm := prev_month) pm.length(leap) else 0;

        switch (_) {
            .Ordinal => |d| return ConcreteDay { month: month, day: d },
            .Last => |wd| {
                let d: i8 = length;
                while (d >= 1) {
                    if (Weekday.calculate(year, month, d) == wd) {
                        return ConcreteDay { month: month, day: d };
                    }
                    d -= 1;
                }
                return ConcreteDay { month: month, day: length };
            },
            .LastOnOrBefore => |spec| {
                let d: i8 = spec.day;
                while (d >= -7) {
                    if (d >= 1) {
                        if (Weekday.calculate(year, month, d) == spec.weekday) {
                            return ConcreteDay { month: month, day: d };
                        }
                    } else if (pm := prev_month) {
                        const pd: i8 = prev_length + d;
                        if (Weekday.calculate(year, pm, pd) == spec.weekday) {
                            return ConcreteDay { month: pm, day: pd };
                        }
                    }
                    d -= 1;
                }
                return ConcreteDay { month: month, day: spec.day };
            },
            .FirstOnOrAfter => |spec| {
                let d: i8 = spec.day;
                const limit: i8 = spec.day + 8;
                while (d < limit) {
                    if (d <= length) {
                        if (Weekday.calculate(year, month, d) == spec.weekday) {
                            return ConcreteDay { month: month, day: d };
                        }
                    } else if (nm := month.nextInYear()) {
                        const nd: i8 = d - length;
                        if (Weekday.calculate(year, nm, nd) == spec.weekday) {
                            return ConcreteDay { month: nm, day: nd };
                        }
                    }
                    d += 1;
                }
                return ConcreteDay { month: month, day: spec.day };
            },
        }
    }

    /// Parses a day specification (`15`, `lastSun`, `Sun>=8`, `Fri<=1`).
    pub static fn parse(input: []const u8) -> !DaySpec {
        if (input.len == 0) return LineError.InvalidDaySpec;

        if (isAllAsciiDigits(input)) {
            const d = std.fmt.parseInt(i8, input, 10) catch return LineError.InvalidDaySpec;
            return DaySpec { Ordinal: d };
        }

        if (input.len > 4 and asciiEqlIgnoreCase(input[0..4], "last")) {
            const wd = try Weekday.parse(input[4..]);
            return DaySpec { Last: wd };
        }

        if (input.len < 6) return LineError.InvalidDaySpec;
        const wd = try Weekday.parse(input[0..3]);
        const op = input[3..5];
        const is_after = if (std.mem.eql(u8, op, ">="))
            true
        else if (std.mem.eql(u8, op, "<="))
            false
        else
            return LineError.InvalidDaySpec;

        const day_num = std.fmt.parseInt(u8, input[5..], 10) catch return LineError.InvalidDaySpec;
        const d: i8 = @intCast(day_num);
        if (is_after) {
            return DaySpec { FirstOnOrAfter: WeekdayDay { weekday: wd, day: d } };
        }
        return DaySpec { LastOnOrBefore: WeekdayDay { weekday: wd, day: d } };
    }
}

/// Payload for `TimeSpec.HoursMinutes`.
export struct HoursMinutesVal {
    hours: i8,
    minutes: i8,
}

/// Payload for `TimeSpec.HoursMinutesSeconds`.
export struct HoursMinutesSecondsVal {
    hours: i8,
    minutes: i8,
    seconds: i8,
}

/// A time-of-day or offset specification (`0`, `2:00`, `-5:00`, `1:30:45`).
export union(enum) TimeSpec {
    Zero,
    Hours: i8,
    HoursMinutes: HoursMinutesVal,
    HoursMinutesSeconds: HoursMinutesSecondsVal,

    /// Converts this `TimeSpec` into a total signed number of seconds.
    pub fn asSeconds() -> i64 {
        return switch (_) {
            .Zero => 0,
            .Hours => |h| @as(i64, h) * 3600,
            .HoursMinutes => |hm| @as(i64, hm.hours) * 3600 + @as(i64, hm.minutes) * 60,
            .HoursMinutesSeconds => |hms| @as(i64, hms.hours) * 3600 + @as(i64, hms.minutes) * 60 + @as(i64, hms.seconds),
        };
    }

    /// Parses a signed or unsigned time spec (`-`, `0`, `2`, `-5:00`, `0:19:32`, `24:00`).
    pub static fn parse(input: []const u8) -> !TimeSpec {
        if (input.len == 0) return LineError.InvalidTimeSpecAndType;
        if (std.mem.eql(u8, input, "-") or std.mem.eql(u8, input, "0")) {
            return TimeSpec.Zero;
        }

        let neg = false;
        let rest = input;
        if (rest[0] == '-') {
            neg = true;
            rest = rest[1..];
        } else if (rest[0] == '+') {
            rest = rest[1..];
        }
        if (rest.len == 0) return LineError.InvalidTimeSpecAndType;

        const sign: i8 = if (neg) -1 else 1;
        let it = std.mem.splitScalar(u8, rest, ':');
        const h_str = it.next() orelse return LineError.InvalidTimeSpecAndType;
        const h_raw = std.fmt.parseInt(i8, h_str, 10) catch return LineError.InvalidTimeSpecAndType;
        const h: i8 = h_raw * sign;

        if (m_str := it.next()) {
            const m_raw = std.fmt.parseInt(i8, m_str, 10) catch return LineError.InvalidTimeSpecAndType;
            const m: i8 = m_raw * sign;
            if (s_str := it.next()) {
                if (it.next() != null) return LineError.InvalidTimeSpecAndType;
                // Truncate fractional seconds if present (e.g. `1:23:45.678`)
                const dot_idx = std.mem.indexOfScalar(u8, s_str, '.');
                const sec_part = if (di := dot_idx) s_str[0..di] else s_str;
                const s_raw = std.fmt.parseInt(i8, sec_part, 10) catch return LineError.InvalidTimeSpecAndType;
                const s: i8 = s_raw * sign;
                return TimeSpec {
                    HoursMinutesSeconds: HoursMinutesSecondsVal { hours: h, minutes: m, seconds: s },
                };
            }
            return TimeSpec {
                HoursMinutes: HoursMinutesVal { hours: h, minutes: m },
            };
        }
        return TimeSpec { Hours: h };
    }
}

/// Reference clock frame for a rule or UNTIL time (`w` = Wall, `s` = Standard, `u`/`g`/`z` = UTC).
export enum TimeType {
    /// Wall clock time (`w` or omitted).
    Wall,
    /// Local standard time (`s`).
    Standard,
    /// Universal Coordinated Time (`u`, `g`, `z`).
    UTC,

    pub static fn fromChar(c: u8) -> TimeType? {
        return switch (c) {
            'w' => TimeType.Wall,
            's' => TimeType.Standard,
            'u', 'g', 'z' => TimeType.UTC,
            else => null,
        };
    }
}

/// Combined `TimeSpec` and `TimeType` suffix (e.g. `2:00s`, `1:00u`, `0:00`).
export struct TimeSpecAndType {
    spec: TimeSpec,
    time_type: TimeType,

    pub static fn parse(input: []const u8) -> !TimeSpecAndType {
        if (input.len == 0) return LineError.InvalidTimeSpecAndType;
        const last = input[input.len - 1];
        if (tt := TimeType.fromChar(last)) {
            const spec = try TimeSpec.parse(input[0 .. input.len - 1]);
            return TimeSpecAndType { spec: spec, time_type: tt };
        }
        const spec = try TimeSpec.parse(input);
        return TimeSpecAndType { spec: spec, time_type: TimeType.Wall };
    }
}

/// Payload for `ChangeTime.UntilMonth`.
export struct UntilMonthVal {
    year: Year,
    month: Month,
}

/// Payload for `ChangeTime.UntilDay`.
export struct UntilDayVal {
    year: Year,
    month: Month,
    day: DaySpec,
}

/// Payload for `ChangeTime.UntilTime`.
export struct UntilTimeVal {
    year: Year,
    month: Month,
    day: DaySpec,
    time: TimeSpecAndType,
}

/// The `UNTIL` timestamp specification of a `Zone` line.
export union(enum) ChangeTime {
    UntilYear: Year,
    UntilMonth: UntilMonthVal,
    UntilDay: UntilDayVal,
    UntilTime: UntilTimeVal,

    /// Converts this `ChangeTime` to a Unix epoch timestamp in seconds, given
    /// the prevailing `utc_offset` and `dst_offset` (both in seconds).
    pub fn toTimestamp(utc_offset: i64, dst_offset: i64) -> i64 {
        switch (_) {
            .UntilYear => |yr| {
                const y = yr.asNumber() orelse 1970;
                return ymdHmsToTimestamp(y, 1, 1, 0, 0, 0) - (utc_offset + dst_offset);
            },
            .UntilMonth => |um| {
                const y = um.year.asNumber() orelse 1970;
                return ymdHmsToTimestamp(y, um.month.toNumber(), 1, 0, 0, 0) - (utc_offset + dst_offset);
            },
            .UntilDay => |ud| {
                const y = ud.year.asNumber() orelse 1970;
                const cd = ud.day.toConcreteDay(y, ud.month);
                return ymdHmsToTimestamp(y, cd.month.toNumber(), cd.day, 0, 0, 0) - (utc_offset + dst_offset);
            },
            .UntilTime => |ut| {
                const y = ut.year.asNumber() orelse 1970;
                const cd = ut.day.toConcreteDay(y, ut.month);
                const base = switch (ut.time.spec) {
                    .Zero => ymdHmsToTimestamp(y, cd.month.toNumber(), cd.day, 0, 0, 0),
                    .Hours => |h| ymdHmsToTimestamp(y, cd.month.toNumber(), cd.day, h, 0, 0),
                    .HoursMinutes => |hm| ymdHmsToTimestamp(y, cd.month.toNumber(), cd.day, hm.hours, hm.minutes, 0),
                    .HoursMinutesSeconds => |hms| ymdHmsToTimestamp(y, cd.month.toNumber(), cd.day, hms.hours, hms.minutes, hms.seconds),
                };
                const off: i64 = switch (ut.time.time_type) {
                    .UTC => 0,
                    .Standard => utc_offset,
                    .Wall => utc_offset + dst_offset,
                };
                return base - off;
            },
        }
    }

    /// Returns the concrete year of this `ChangeTime`.
    pub fn year() -> i64 {
        return switch (_) {
            .UntilYear => |yr| yr.asNumber() orelse 1970,
            .UntilMonth => |um| um.year.asNumber() orelse 1970,
            .UntilDay => |ud| ud.year.asNumber() orelse 1970,
            .UntilTime => |ut| ut.year.asNumber() orelse 1970,
        };
    }
}

fn secondsInYear(year: i64) -> i64 {
    return if (isLeap(year)) 366 * 86400 else 365 * 86400;
}

fn secondsUntilStartOfYear(year: i64) -> i64 {
    if (year >= 1970) {
        let total: i64 = 0;
        let y: i64 = 1970;
        while (y < year) {
            total += secondsInYear(y);
            y += 1;
        }
        return total;
    } else {
        let total: i64 = 0;
        let y: i64 = year;
        while (y < 1970) {
            total += secondsInYear(y);
            y += 1;
        }
        return -total;
    }
}

/// Converts Gregorian `(year, month 1..12, day 1..31, hour, minute, second)` to
/// Unix epoch seconds.
export fn ymdHmsToTimestamp(
    year: i64,
    month: i8,
    day: i8,
    hour: i8,
    minute: i8,
    second: i8,
) -> i64 {
    const months_non_leap: [12]i64 = [
        0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334,
    ];
    const months_leap: [12]i64 = [
        0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335,
    ];
    const m_idx: usize = @intCast(month - 1);
    const month_days = if (isLeap(year)) months_leap[m_idx] else months_non_leap[m_idx];
    return secondsUntilStartOfYear(year)
        + month_days * 86400
        + (@as(i64, day) - 1) * 86400
        + @as(i64, hour) * 3600
        + @as(i64, minute) * 60
        + @as(i64, second);
}

/// The `RULES` column of a `Zone` line (borrowed slice version).
export union(enum) LineSaving {
    /// `-` (no daylight saving rules).
    NoSaving,
    /// Fixed one-off DST offset (e.g. `1:00`).
    OneOff: TimeSpec,
    /// Name of a named ruleset (e.g. `US`, `EU`).
    Multiple: []const u8,
}

/// Parsed fields of a `Zone` or zone-continuation line (borrowed slices).
export struct LineZoneInfo {
    /// Standard offset from UTC (`STDOFF`).
    utc_offset: TimeSpec,
    /// DST rules or fixed saving (`RULES`).
    saving: LineSaving,
    /// Time zone abbreviation format (`FORMAT`, e.g. `EST`, `E%sT`, `PST/PDT`, `%z`).
    format: []const u8,
    /// Optional end time (`UNTIL`).
    time: ChangeTime?,
}

/// A parsed `Rule` line (borrowed slices).
export struct Rule {
    name: []const u8,
    from_year: Year,
    to_year: Year?,
    rule_type: ([]const u8)?,
    month: Month,
    day: DaySpec,
    time: TimeSpecAndType,
    time_to_add: TimeSpec,
    letters: ([]const u8)?,
}

/// A parsed `Zone` header line (borrowed slices).
export struct Zone {
    name: []const u8,
    info: LineZoneInfo,
}

/// A parsed `Link` line (borrowed slices).
export struct Link {
    existing: []const u8,
    new: []const u8,
}

/// A parsed zoneinfo text file line.
export union(enum) Line {
    Space,
    Zone: Zone,
    Continuation: LineZoneInfo,
    Rule: Rule,
    Link: Link,
}

/// Stateless parser for IANA tzdata text lines (`LineParser::new().parse_str(line)`).
export struct LineParser {
    pub static fn init() -> LineParser {
        return LineParser {};
    }

    /// Parses a single line of an IANA tzdata file into a `Line`.
    pub fn parseStr(input: []const u8) -> !Line {
        // Validate ASCII and strip comments starting with `#`
        const uncommented = stripComment(input);
        const trimmed = std.mem.trim(u8, uncommented, " \t\r\n");
        if (trimmed.len == 0) {
            return Line.Space;
        }

        // Check if this is a Zone continuation line (starts with leading whitespace)
        const starts_with_ws = input.len > 0 and (input[0] == ' ' or input[0] == '\t');
        if (starts_with_ws) {
            const info = try parseZoneInfoFields(trimmed);
            return Line { Continuation: info };
        }

        // Read the first keyword token
        let scanner = TokenScanner.init(trimmed);
        const kw = scanner.next() orelse return Line.Space;

        if (std.mem.eql(u8, kw, "Rule")) {
            const rule = try parseRuleFields(&scanner);
            return Line { Rule: rule };
        }
        if (std.mem.eql(u8, kw, "Zone")) {
            const zone_name = scanner.next() orelse return LineError.MissingField;
            const info = try parseZoneInfoFromScanner(&scanner);
            return Line { Zone: Zone { name: zone_name, info: info } };
        }
        if (std.mem.eql(u8, kw, "Link")) {
            const existing = scanner.next() orelse return LineError.MissingField;
            const new_name = scanner.next() orelse return LineError.MissingField;
            if (scanner.next() != null) return LineError.UnexpectedToken;
            return Line { Link: Link { existing: existing, new: new_name } };
        }
        return LineError.InvalidLineType;
    }
}

/// Whitespace tokenizer for IANA tzdata fields (handles spaces and tabs).
struct TokenScanner {
    input: []const u8,
    pos: usize,

    pub static fn init(input: []const u8) -> TokenScanner {
        return TokenScanner { input: input, pos: 0 };
    }

    pub fn next(*_) -> ([]const u8)? {
        while (_.pos < _.input.len and (_.input[_.pos] == ' ' or _.input[_.pos] == '\t')) {
            _.pos += 1;
        }
        if (_.pos >= _.input.len) return null;
        const start = _.pos;
        while (_.pos < _.input.len and _.input[_.pos] != ' ' and _.input[_.pos] != '\t') {
            _.pos += 1;
        }
        return _.input[start.._.pos];
    }
}

fn stripComment(input: []const u8) -> []const u8 {
    if (idx := std.mem.indexOfScalar(u8, input, '#')) {
        return input[0..idx];
    }
    return input;
}

fn parseZoneInfoFields(trimmed: []const u8) -> !LineZoneInfo {
    let scanner = TokenScanner.init(trimmed);
    return try parseZoneInfoFromScanner(&scanner);
}

fn parseZoneInfoFromScanner(scanner: *TokenScanner) -> !LineZoneInfo {
    const off_tok = scanner.next() orelse return LineError.MissingField;
    const utc_offset = try TimeSpec.parse(off_tok);

    const rules_tok = scanner.next() orelse return LineError.MissingField;
    const saving: LineSaving = if (std.mem.eql(u8, rules_tok, "-"))
        LineSaving.NoSaving
    else if (looksLikeTimeSpec(rules_tok))
        LineSaving { OneOff: try TimeSpec.parse(rules_tok) }
    else
        LineSaving { Multiple: rules_tok };

    const format_tok = scanner.next() orelse return LineError.MissingField;

    // Optional UNTIL clause: [YEAR [MONTH [DAY [TIME]]]]
    let change_time: ChangeTime? = null;
    if (yr_tok := scanner.next()) {
        const yr = try Year.parse(yr_tok);
        if (mo_tok := scanner.next()) {
            const mo = try Month.parse(mo_tok);
            if (day_tok := scanner.next()) {
                const day = try DaySpec.parse(day_tok);
                if (time_tok := scanner.next()) {
                    const tt = try TimeSpecAndType.parse(time_tok);
                    if (scanner.next() != null) return LineError.UnexpectedToken;
                    change_time = ChangeTime {
                        UntilTime: UntilTimeVal { year: yr, month: mo, day: day, time: tt },
                    };
                } else {
                    change_time = ChangeTime {
                        UntilDay: UntilDayVal { year: yr, month: mo, day: day },
                    };
                }
            } else {
                change_time = ChangeTime {
                    UntilMonth: UntilMonthVal { year: yr, month: mo },
                };
            }
        } else {
            change_time = ChangeTime { UntilYear: yr };
        }
    }

    return LineZoneInfo {
        utc_offset: utc_offset,
        saving: saving,
        format: format_tok,
        time: change_time,
    };
}

fn parseRuleFields(scanner: *TokenScanner) -> !Rule {
    // Rule NAME FROM TO TYPE IN ON AT SAVE LETTER/S
    const name = scanner.next() orelse return LineError.MissingField;
    const from_tok = scanner.next() orelse return LineError.MissingField;
    const to_tok = scanner.next() orelse return LineError.MissingField;
    const type_tok = scanner.next() orelse return LineError.MissingField;
    const in_tok = scanner.next() orelse return LineError.MissingField;
    const on_tok = scanner.next() orelse return LineError.MissingField;
    const at_tok = scanner.next() orelse return LineError.MissingField;
    const save_tok = scanner.next() orelse return LineError.MissingField;
    const letters_tok = scanner.next() orelse return LineError.MissingField;
    if (scanner.next() != null) return LineError.UnexpectedToken;

    const from_year = try Year.parse(from_tok);
    const to_year: Year? = if (asciiEqlIgnoreCase(to_tok, "only"))
        null
    else
        try Year.parse(to_tok);

    const rule_type: ([]const u8)? = if (std.mem.eql(u8, type_tok, "-"))
        null
    else
        type_tok;

    const month = try Month.parse(in_tok);
    const day = try DaySpec.parse(on_tok);
    const time = try TimeSpecAndType.parse(at_tok);

    // Strip optional trailing 'd'/'s' from SAVE (modern tzdata e.g. `1:00d` or `0`)
    const save_clean = if (save_tok.len > 1 and (save_tok[save_tok.len - 1] == 'd' or save_tok[save_tok.len - 1] == 's'))
        save_tok[0 .. save_tok.len - 1]
    else
        save_tok;
    const time_to_add = try TimeSpec.parse(save_clean);

    const letters: ([]const u8)? = if (std.mem.eql(u8, letters_tok, "-"))
        null
    else
        letters_tok;

    return Rule {
        name: name,
        from_year: from_year,
        to_year: to_year,
        rule_type: rule_type,
        month: month,
        day: day,
        time: time,
        time_to_add: time_to_add,
        letters: letters,
    };
}

fn looksLikeTimeSpec(tok: []const u8) -> bool {
    if (tok.len == 0) return false;
    const c0 = tok[0];
    if (c0 >= '0' and c0 <= '9') return true;
    if ((c0 == '-' or c0 == '+') and tok.len > 1 and tok[1] >= '0' and tok[1] <= '9') return true;
    return false;
}

fn isAllAsciiDigits(s: []const u8) -> bool {
    if (s.len == 0) return false;
    for (i of 0..s.len) {
        if (s[i] < '0' or s[i] > '9') return false;
    }
    return true;
}

fn toAsciiLower(c: u8) -> u8 {
    if (c >= 'A' and c <= 'Z') return c + 32;
    return c;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) return false;
    }
    return true;
}
