// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_datetime` (`Datetime`, `Date`, `Time`, `Offset`, `DatetimeParseError`, serde hooks).

const std = @import("std");

/// Compile-time feature gate for `toml_datetime` core types and RFC 3339 parser/formatter.
const FEATURE_TOML_DATETIME: bool = true;

/// Compile-time feature gate for serde sentinel compatibility (`$__toml_private_Datetime`).
const FEATURE_TOML_DATETIME_SERDE: bool = true;

/// Compile-time feature gate for TOML 1.1 optional seconds in local/offset times.
const FEATURE_TOML_1_1_DATETIME: bool = true;

/// Internal serde sentinel field name used by `toml_datetime`.
@cfg(FEATURE_TOML_DATETIME_SERDE)
pub const DATETIME_SERDE_FIELD: []const u8 = "$__toml_private_datetime";

/// Internal serde sentinel struct name used by `toml_datetime`.
@cfg(FEATURE_TOML_DATETIME_SERDE)
pub const DATETIME_SERDE_NAME: []const u8 = "$__toml_private_Datetime";

/// Returns `true` if `name` matches the internal serde datetime sentinel struct name.
@cfg(FEATURE_TOML_DATETIME_SERDE)
pub fn isDatetimeSerdeName(name: []const u8): bool {
    return std.mem.eql(u8, name, DATETIME_SERDE_NAME);
}

/// Ordering result for TOML datetime comparisons (non-negative discriminants for CP safety).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DatetimeOrdering: u8 {
    /// Left operand is strictly less than right operand.
    Less = 0,
    /// Operands are equal.
    Equal = 1,
    /// Left operand is strictly greater than right operand.
    Greater = 2,
}

/// Trait for types that can be formatted into a TOML-compliant RFC 3339 representation.
pub trait TomlDatetimeDisplay {
    /// Formats this value into an allocator-owned byte slice.
    fn toTomlString(allocator: std.mem.Allocator): ![]u8;
}

/// Error kind returned when parsing a TOML datetime, date, time, or offset string.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DatetimeParseErrorKind: u8 {
    /// Input string is empty or shorter than required.
    UnexpectedEnd = 0,
    /// Expected a specific ASCII delimiter (`-`, `:`, `T`, `t`, ` `, `Z`, `z`, `+`, `-`, `.`).
    UnexpectedChar = 1,
    /// Year field is invalid (must be 4 ASCII digits `0000..=9999`).
    InvalidYear = 2,
    /// Month field is out of range (`01..=12`).
    InvalidMonth = 3,
    /// Day field is out of range for the given year and month.
    InvalidDay = 4,
    /// Hour field is out of range (`00..=23`).
    InvalidHour = 5,
    /// Minute field is out of range (`00..=59`).
    InvalidMinute = 6,
    /// Second field is out of range (`00..=60`).
    InvalidSecond = 7,
    /// Fractional second digits are missing or malformed.
    InvalidNanosecond = 8,
    /// Timezone offset hours or minutes are out of range (`-23:59..=+23:59`).
    InvalidOffset = 9,
    /// Unexpected trailing characters after a valid datetime.
    TrailingCharacters = 10,
    /// Offset was present without a date or time component.
    OffsetWithoutDateTime = 11,
    /// Neither date nor time component was present.
    EmptyDatetime = 12,
}

/// Detailed parse error returned by `Datetime.fromStr`, `Date.fromStr`, `Time.fromStr`, and `Offset.fromStr`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DatetimeParseError {
    /// Structured error category.
    pub kind: DatetimeParseErrorKind = DatetimeParseErrorKind.UnexpectedEnd,
    /// Byte offset in the input where the error occurred.
    pub position: usize = 0,
    /// Human-readable error message.
    pub message: []const u8 = "invalid datetime",

    /// Constructs a new `DatetimeParseError`.
    pub static fn new(kind: DatetimeParseErrorKind, position: usize, message: []const u8): DatetimeParseError {
        return DatetimeParseError{
            kind: kind,
            position: position,
            message: message,
        };
    }

    /// Formats the error message into an allocated string.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "datetime parse error at byte {d}: {s}", .{ _.position, _.message });
    }
}

/// Returns `true` if `year` is a Gregorian leap year.
pub fn isLeapYear(year: u16): bool {
    if (year % 4 != 0) {
        return false;
    }
    if (year % 100 != 0) {
        return true;
    }
    return (year % 400) == 0;
}

/// Returns the number of calendar days in `(year, month)` (1-based month `1..=12`), or `0` if `month` is invalid.
pub fn daysInMonth(year: u16, month: u8): u8 {
    if (month == 1 or month == 3 or month == 5 or month == 7 or month == 8 or month == 10 or month == 12) {
        return 31;
    }
    if (month == 4 or month == 6 or month == 9 or month == 11) {
        return 30;
    }
    if (month == 2) {
        if (isLeapYear(year)) {
            return 29;
        }
        return 28;
    }
    return 0;
}

/// Helper to parse an exact count of ASCII decimal digits into `u32`.
fn parseFixedDigits(input: []const u8, start: usize, count: usize): u32? {
    if (start + count > input.len) {
        return null;
    }
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < count) {
        let ch = input[start + i];
        if (ch < '0' or ch > '9') {
            return null;
        }
        acc = acc * 10 + ((ch - '0') as u32);
        i += 1;
    }
    return acc;
}

/// A parsed TOML local date value (`YYYY-MM-DD`).
///
/// Corresponds to a TOML Local Date from RFC 3339 / TOML v1.0.0 & v1.1.0.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Date {
    /// Four-digit year (`0000..=9999`).
    pub year: u16 = 0,
    /// Calendar month (`1..=12`).
    pub month: u8 = 1,
    /// Day of month (`1..=daysInMonth(year, month)`).
    pub day: u8 = 1,

    /// Constructs a `Date` directly without validation.
    pub static fn new(year: u16, month: u8, day: u8): Date {
        return Date{ year: year, month: month, day: day };
    }

    /// Constructs a validated `Date`, returning `null` if any field is out of calendar range.
    pub static fn fromYmd(year: u16, month: u8, day: u8): Date? {
        let d = Date{ year: year, month: month, day: day };
        if (!d.isValid()) {
            return null;
        }
        return d;
    }

    /// Returns `true` if `year`, `month`, and `day` form a valid Gregorian calendar date.
    pub fn isValid(): bool {
        if (_.year > 9999) {
            return false;
        }
        if (_.month < 1 or _.month > 12) {
            return false;
        }
        let max_day = daysInMonth(_.year, _.month);
        if (_.day < 1 or _.day > max_day) {
            return false;
        }
        return true;
    }

    /// Returns `true` if the date's year is a leap year.
    pub fn isLeap(): bool {
        return isLeapYear(_.year);
    }

    /// Returns the 1-based ordinal day of the year (`1..=366`).
    pub fn dayOfYear(): u16 {
        let total: u16 = 0;
        let m: u8 = 1;
        while (m < _.month) {
            total += (daysInMonth(_.year, m) as u16);
            m += 1;
        }
        return total + (_.day as u16);
    }

    /// Compares two `Date` values chronologically.
    pub fn cmp(other: Date): DatetimeOrdering {
        if (_.year < other.year) {
            return DatetimeOrdering.Less;
        }
        if (_.year > other.year) {
            return DatetimeOrdering.Greater;
        }
        if (_.month < other.month) {
            return DatetimeOrdering.Less;
        }
        if (_.month > other.month) {
            return DatetimeOrdering.Greater;
        }
        if (_.day < other.day) {
            return DatetimeOrdering.Less;
        }
        if (_.day > other.day) {
            return DatetimeOrdering.Greater;
        }
        return DatetimeOrdering.Equal;
    }

    /// Returns `true` if `self` equals `other`.
    pub fn eql(other: Date): bool {
        return _.year == other.year and _.month == other.month and _.day == other.day;
    }

    /// Formats the date into a fixed 10-byte buffer as `YYYY-MM-DD`.
    pub fn formatFixed(): [10]u8 {
        let buf: [10]u8 = ['0', '0', '0', '0', '-', '0', '0', '-', '0', '0'];
        buf[0] = (('0' as u16) + ((_.year / 1000) % 10)) as u8;
        buf[1] = (('0' as u16) + ((_.year / 100) % 10)) as u8;
        buf[2] = (('0' as u16) + ((_.year / 10) % 10)) as u8;
        buf[3] = (('0' as u16) + (_.year % 10)) as u8;
        buf[4] = '-';
        buf[5] = '0' + ((_.month / 10) % 10);
        buf[6] = '0' + (_.month % 10);
        buf[7] = '-';
        buf[8] = '0' + ((_.day / 10) % 10);
        buf[9] = '0' + (_.day % 10);
        return buf;
    }

    /// Parses a `YYYY-MM-DD` date prefix at `offset`, returning `(Date, next_offset)` or a parse error.
    pub static fn parseAt(input: []const u8, offset: usize): DateParseResult {
        if (offset + 10 > input.len) {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedEnd,
                offset,
                "expected YYYY-MM-DD date",
            ));
        }
        let year_opt = parseFixedDigits(input, offset, 4);
        let year: u16 = 0;
        if (y := year_opt) {
            year = y as u16;
        } else {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidYear,
                offset,
                "expected 4-digit year",
            ));
        }
        if (input[offset + 4] != '-') {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedChar,
                offset + 4,
                "expected '-' after year",
            ));
        }
        let month_opt = parseFixedDigits(input, offset + 5, 2);
        let month: u8 = 0;
        if (m := month_opt) {
            month = m as u8;
        } else {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidMonth,
                offset + 5,
                "expected 2-digit month",
            ));
        }
        if (month < 1 or month > 12) {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidMonth,
                offset + 5,
                "month out of range 01..=12",
            ));
        }
        if (input[offset + 7] != '-') {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedChar,
                offset + 7,
                "expected '-' after month",
            ));
        }
        let day_opt = parseFixedDigits(input, offset + 8, 2);
        let day: u8 = 0;
        if (d := day_opt) {
            day = d as u8;
        } else {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidDay,
                offset + 8,
                "expected 2-digit day",
            ));
        }
        let max_day = daysInMonth(year, month);
        if (day < 1 or day > max_day) {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidDay,
                offset + 8,
                "day out of range for month/year",
            ));
        }
        return DateParseResult.ok(Date.new(year, month, day), offset + 10);
    }

    /// Parses an entire string as a TOML Local Date (`YYYY-MM-DD`).
    pub static fn fromStr(input: []const u8): DateParseResult {
        let res = Date.parseAt(input, 0);
        if (!res.is_ok) {
            return res;
        }
        if (res.next_offset != input.len) {
            return DateParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.TrailingCharacters,
                res.next_offset,
                "unexpected trailing characters after date",
            ));
        }
        return res;
    }
}

impl TomlDatetimeDisplay for Date {
    pub fn toTomlString(allocator: std.mem.Allocator): ![]u8 {
        let fixed = _.formatFixed();
        let out = try allocator.alloc(u8, 10);
        @memcpy(out, fixed[0..10]);
        return out;
    }
}

/// Result wrapper for `Date` parsing.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DateParseResult {
    pub is_ok: bool = false,
    pub value: Date = Date{},
    pub next_offset: usize = 0,
    pub error_info: DatetimeParseError = DatetimeParseError{},

    pub static fn ok(value: Date, next_offset: usize): DateParseResult {
        return DateParseResult{ is_ok: true, value: value, next_offset: next_offset };
    }

    pub static fn err(err_info: DatetimeParseError): DateParseResult {
        return DateParseResult{ is_ok: false, error_info: err_info };
    }
}

/// A parsed TOML local time value (`HH:MM[:SS[.fffffffff]]`).
///
/// Supports both TOML 1.0 (required seconds) and TOML 1.1 (optional seconds).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Time {
    /// Hour (`0..=23`).
    pub hour: u8 = 0,
    /// Minute (`0..=59`).
    pub minute: u8 = 0,
    /// Second (`0..=60`, `null` permitted in TOML 1.1).
    pub second: u8? = 0,
    /// Nanosecond (`0..=999_999_999`).
    pub nanosecond: u32? = null,

    /// Constructs a `Time` with hour, minute, second, and optional nanosecond.
    pub static fn new(hour: u8, minute: u8, second: u8?, nanosecond: u32?): Time {
        return Time{
            hour: hour,
            minute: minute,
            second: second,
            nanosecond: nanosecond,
        };
    }

    /// Constructs a `Time` with `hour:minute:second` and zero nanoseconds.
    pub static fn fromHms(hour: u8, minute: u8, second: u8): Time {
        return Time{
            hour: hour,
            minute: minute,
            second: second,
            nanosecond: null,
        };
    }

    /// Constructs a TOML 1.1 `Time` with `hour:minute` and omitted seconds.
    @cfg(FEATURE_TOML_1_1_DATETIME)
    pub static fn fromHm(hour: u8, minute: u8): Time {
        return Time{
            hour: hour,
            minute: minute,
            second: null,
            nanosecond: null,
        };
    }

    /// Returns `true` if all time fields are within RFC 3339 / TOML bounds.
    pub fn isValid(): bool {
        if (_.hour > 23) {
            return false;
        }
        if (_.minute > 59) {
            return false;
        }
        if (sec := _.second) {
            if (sec > 60) {
                return false;
            }
        } else {
            if (_.nanosecond != null) {
                return false;
            }
        }
        if (ns := _.nanosecond) {
            if (ns > 999999999) {
                return false;
            }
        }
        return true;
    }

    /// Returns the effective second (`0` when omitted in TOML 1.1).
    pub fn secondOrZero(): u8 {
        if (s := _.second) {
            return s;
        }
        return 0;
    }

    /// Returns the effective nanosecond (`0` when omitted).
    pub fn nanosecondOrZero(): u32 {
        if (ns := _.nanosecond) {
            return ns;
        }
        return 0;
    }

    /// Compares two `Time` values chronologically.
    pub fn cmp(other: Time): DatetimeOrdering {
        if (_.hour < other.hour) {
            return DatetimeOrdering.Less;
        }
        if (_.hour > other.hour) {
            return DatetimeOrdering.Greater;
        }
        if (_.minute < other.minute) {
            return DatetimeOrdering.Less;
        }
        if (_.minute > other.minute) {
            return DatetimeOrdering.Greater;
        }
        let s1 = _.secondOrZero();
        let s2 = other.secondOrZero();
        if (s1 < s2) {
            return DatetimeOrdering.Less;
        }
        if (s1 > s2) {
            return DatetimeOrdering.Greater;
        }
        let n1 = _.nanosecondOrZero();
        let n2 = other.nanosecondOrZero();
        if (n1 < n2) {
            return DatetimeOrdering.Less;
        }
        if (n1 > n2) {
            return DatetimeOrdering.Greater;
        }
        return DatetimeOrdering.Equal;
    }

    /// Returns `true` if `self` equals `other` (including optional presence).
    pub fn eql(other: Time): bool {
        if (_.hour != other.hour or _.minute != other.minute) {
            return false;
        }
        let s1_has = _.second != null;
        let s2_has = other.second != null;
        if (s1_has != s2_has) {
            return false;
        }
        if (s1_has and _.secondOrZero() != other.secondOrZero()) {
            return false;
        }
        let n1_has = _.nanosecond != null;
        let n2_has = other.nanosecond != null;
        if (n1_has != n2_has) {
            return false;
        }
        if (n1_has and _.nanosecondOrZero() != other.nanosecondOrZero()) {
            return false;
        }
        return true;
    }

    /// Appends the RFC 3339 formatted time to `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        let hm: [5]u8 = [
            '0' + ((_.hour / 10) % 10),
            '0' + (_.hour % 10),
            ':',
            '0' + ((_.minute / 10) % 10),
            '0' + (_.minute % 10),
        ];
        try out.appendSlice(allocator, hm[0..5]);
        if (sec := _.second) {
            let sbuf: [3]u8 = [
                ':' as u8,
                ('0' + ((sec / 10) % 10)) as u8,
                ('0' + (sec % 10)) as u8,
            ];
            try out.appendSlice(allocator, sbuf[0..3]);
            if (ns := _.nanosecond) {
                if (ns > 0) {
                    try out.append(allocator, '.');
                    let digits: [9]u8 = ['0', '0', '0', '0', '0', '0', '0', '0', '0'];
                    let rem = ns;
                    let idx: usize = 9;
                    while (idx > 0) {
                        idx -= 1;
                        digits[idx] = ('0' + ((rem % 10) as u8));
                        rem = rem / 10;
                    }
                    let trim_len: usize = 9;
                    while (trim_len > 1 and digits[trim_len - 1] == '0') {
                        trim_len -= 1;
                    }
                    try out.appendSlice(allocator, digits[0..trim_len]);
                }
            }
        }
    }

    /// Parses a time at `offset`, returning `(Time, next_offset)` or a parse error.
    pub static fn parseAt(input: []const u8, offset: usize): TimeParseResult {
        if (offset + 5 > input.len) {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedEnd,
                offset,
                "expected HH:MM time",
            ));
        }
        let hour_opt = parseFixedDigits(input, offset, 2);
        let hour: u8 = 0;
        if (h := hour_opt) {
            hour = h as u8;
        } else {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidHour,
                offset,
                "expected 2-digit hour",
            ));
        }
        if (hour > 23) {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidHour,
                offset,
                "hour out of range 00..=23",
            ));
        }
        if (input[offset + 2] != ':') {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedChar,
                offset + 2,
                "expected ':' after hour",
            ));
        }
        let minute_opt = parseFixedDigits(input, offset + 3, 2);
        let minute: u8 = 0;
        if (m := minute_opt) {
            minute = m as u8;
        } else {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidMinute,
                offset + 3,
                "expected 2-digit minute",
            ));
        }
        if (minute > 59) {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidMinute,
                offset + 3,
                "minute out of range 00..=59",
            ));
        }
        let pos = offset + 5;
        let second: u8? = null;
        let nanosecond: u32? = null;
        if (pos < input.len and input[pos] == ':') {
            pos += 1;
            let sec_opt = parseFixedDigits(input, pos, 2);
            if (s := sec_opt) {
                let sec_u8 = s as u8;
                if (sec_u8 > 60) {
                    return TimeParseResult.err(DatetimeParseError.new(
                        DatetimeParseErrorKind.InvalidSecond,
                        pos,
                        "second out of range 00..=60",
                    ));
                }
                second = sec_u8;
                pos += 2;
            } else {
                return TimeParseResult.err(DatetimeParseError.new(
                    DatetimeParseErrorKind.InvalidSecond,
                    pos,
                    "expected 2-digit second",
                ));
            }
            if (pos < input.len and input[pos] == '.') {
                pos += 1;
                let frac_start = pos;
                let ns_acc: u32 = 0;
                let scale: u32 = 100000000;
                while (pos < input.len and input[pos] >= '0' and input[pos] <= '9') {
                    if (scale > 0) {
                        ns_acc += ((input[pos] - '0') as u32) * scale;
                        scale = scale / 10;
                    }
                    pos += 1;
                }
                if (pos == frac_start) {
                    return TimeParseResult.err(DatetimeParseError.new(
                        DatetimeParseErrorKind.InvalidNanosecond,
                        pos,
                        "expected at least one digit after '.' in time",
                    ));
                }
                nanosecond = ns_acc;
            }
        } else if (!FEATURE_TOML_1_1_DATETIME) {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidSecond,
                pos,
                "seconds required in TOML 1.0 time",
            ));
        }
        return TimeParseResult.ok(Time.new(hour, minute, second, nanosecond), pos);
    }

    /// Parses an entire string as a TOML Local Time.
    pub static fn fromStr(input: []const u8): TimeParseResult {
        let res = Time.parseAt(input, 0);
        if (!res.is_ok) {
            return res;
        }
        if (res.next_offset != input.len) {
            return TimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.TrailingCharacters,
                res.next_offset,
                "unexpected trailing characters after time",
            ));
        }
        return res;
    }
}

impl TomlDatetimeDisplay for Time {
    pub fn toTomlString(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);
        try _.writeTo(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }
}

/// Result wrapper for `Time` parsing.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TimeParseResult {
    pub is_ok: bool = false,
    pub value: Time = Time{},
    pub next_offset: usize = 0,
    pub error_info: DatetimeParseError = DatetimeParseError{},

    pub static fn ok(value: Time, next_offset: usize): TimeParseResult {
        return TimeParseResult{ is_ok: true, value: value, next_offset: next_offset };
    }

    pub static fn err(err_info: DatetimeParseError): TimeParseResult {
        return TimeParseResult{ is_ok: false, error_info: err_info };
    }
}

/// Discriminant for `Offset`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OffsetKind: u8 {
    /// UTC offset (`Z` or `z`).
    Z = 0,
    /// Custom signed offset in minutes (`+HH:MM` or `-HH:MM`).
    Custom = 1,
}

/// A parsed TOML timezone offset (`Z` or `±HH:MM`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Offset {
    /// Whether this offset is `Z` or `Custom`.
    pub kind: OffsetKind = OffsetKind.Z,
    /// Signed offset in minutes from UTC (`-1439..=+1439`, 0 when `kind == OffsetKind.Z`).
    pub minutes: i16 = 0,

    /// Constructs a UTC `Z` offset.
    pub static fn utc(): Offset {
        return Offset{ kind: OffsetKind.Z, minutes: 0 };
    }

    /// Constructs a custom signed offset in minutes (`-1439..=+1439`).
    pub static fn custom(minutes: i16): Offset {
        return Offset{ kind: OffsetKind.Custom, minutes: minutes };
    }

    /// Constructs a custom offset from sign, hours (`0..=23`), and minutes (`0..=59`).
    pub static fn fromHm(negative: bool, hours: u8, mins: u8): Offset? {
        if (hours > 23 or mins > 59) {
            return null;
        }
        let total: i16 = ((hours as i16) * 60) + (mins as i16);
        if (negative) {
            total = -total;
        }
        return Offset{ kind: OffsetKind.Custom, minutes: total };
    }

    /// Returns `true` if the offset is within `-23:59..=+23:59`.
    pub fn isValid(): bool {
        if (_.kind == OffsetKind.Z) {
            return _.minutes == 0;
        }
        return _.minutes >= -1439 and _.minutes <= 1439;
    }

    /// Returns the total signed minutes from UTC.
    pub fn totalMinutes(): i16 {
        if (_.kind == OffsetKind.Z) {
            return 0;
        }
        return _.minutes;
    }

    /// Compares two `Offset` values.
    pub fn cmp(other: Offset): DatetimeOrdering {
        let a = _.totalMinutes();
        let b = other.totalMinutes();
        if (a < b) {
            return DatetimeOrdering.Less;
        }
        if (a > b) {
            return DatetimeOrdering.Greater;
        }
        return DatetimeOrdering.Equal;
    }

    /// Returns `true` if `self` equals `other` (preserving `Z` vs `Custom(0)`).
    pub fn eql(other: Offset): bool {
        return _.kind == other.kind and _.minutes == other.minutes;
    }

    /// Appends the RFC 3339 formatted offset to `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.kind == OffsetKind.Z) {
            try out.append(allocator, 'Z');
            return;
        }
        let sign: u8 = '+';
        let abs_mins: u16 = 0;
        if (_.minutes < 0) {
            sign = '-';
            abs_mins = (-_.minutes) as u16;
        } else {
            abs_mins = _.minutes as u16;
        }
        let hh: u8 = (abs_mins / 60) as u8;
        let mm: u8 = (abs_mins % 60) as u8;
        let obuf: [6]u8 = [
            sign,
            '0' + ((hh / 10) % 10),
            '0' + (hh % 10),
            ':',
            '0' + ((mm / 10) % 10),
            '0' + (mm % 10),
        ];
        try out.appendSlice(allocator, obuf[0..6]);
    }

    /// Parses a timezone offset at `offset`.
    pub static fn parseAt(input: []const u8, offset: usize): OffsetParseResult {
        if (offset >= input.len) {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedEnd,
                offset,
                "expected timezone offset",
            ));
        }
        let ch = input[offset];
        if (ch == 'Z' or ch == 'z') {
            return OffsetParseResult.ok(Offset.utc(), offset + 1);
        }
        if (ch != '+' and ch != '-') {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidOffset,
                offset,
                "expected 'Z', 'z', '+', or '-' for offset",
            ));
        }
        if (offset + 6 > input.len) {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedEnd,
                offset,
                "expected ±HH:MM offset",
            ));
        }
        let h_opt = parseFixedDigits(input, offset + 1, 2);
        let hh: u8 = 0;
        if (h := h_opt) {
            hh = h as u8;
        } else {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidOffset,
                offset + 1,
                "expected 2-digit offset hours",
            ));
        }
        if (hh > 23) {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidOffset,
                offset + 1,
                "offset hours out of range 00..=23",
            ));
        }
        if (input[offset + 3] != ':') {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedChar,
                offset + 3,
                "expected ':' in timezone offset",
            ));
        }
        let m_opt = parseFixedDigits(input, offset + 4, 2);
        let mm: u8 = 0;
        if (m := m_opt) {
            mm = m as u8;
        } else {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidOffset,
                offset + 4,
                "expected 2-digit offset minutes",
            ));
        }
        if (mm > 59) {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.InvalidOffset,
                offset + 4,
                "offset minutes out of range 00..=59",
            ));
        }
        let total: i16 = ((hh as i16) * 60) + (mm as i16);
        if (ch == '-') {
            total = -total;
        }
        return OffsetParseResult.ok(Offset.custom(total), offset + 6);
    }

    /// Parses an entire string as a TOML timezone offset.
    pub static fn fromStr(input: []const u8): OffsetParseResult {
        let res = Offset.parseAt(input, 0);
        if (!res.is_ok) {
            return res;
        }
        if (res.next_offset != input.len) {
            return OffsetParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.TrailingCharacters,
                res.next_offset,
                "unexpected trailing characters after offset",
            ));
        }
        return res;
    }
}

impl TomlDatetimeDisplay for Offset {
    pub fn toTomlString(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);
        try _.writeTo(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }
}

/// Result wrapper for `Offset` parsing.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct OffsetParseResult {
    pub is_ok: bool = false,
    pub value: Offset = Offset{},
    pub next_offset: usize = 0,
    pub error_info: DatetimeParseError = DatetimeParseError{},

    pub static fn ok(value: Offset, next_offset: usize): OffsetParseResult {
        return OffsetParseResult{ is_ok: true, value: value, next_offset: next_offset };
    }

    pub static fn err(err_info: DatetimeParseError): OffsetParseResult {
        return OffsetParseResult{ is_ok: false, error_info: err_info };
    }
}

/// Classification of the four TOML datetime variants.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DatetimeKind: u8 {
    /// Offset Date-Time (`date`, `time`, and `offset` all present).
    OffsetDateTime = 0,
    /// Local Date-Time (`date` and `time` present, `offset` absent).
    LocalDateTime = 1,
    /// Local Date (only `date` present).
    LocalDate = 2,
    /// Local Time (only `time` present).
    LocalTime = 3,
    /// Invalid or empty combination.
    Invalid = 4,
}

/// A parsed TOML datetime value representing Offset Date-Time, Local Date-Time, Local Date, or Local Time.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Datetime {
    /// Optional calendar date component.
    pub date: Date? = null,
    /// Optional wall-clock time component.
    pub time: Time? = null,
    /// Optional timezone offset component.
    pub offset: Offset? = null,

    /// Constructs a `Datetime` from optional date, time, and offset.
    pub static fn new(date: Date?, time: Time?, offset: Offset?): Datetime {
        return Datetime{ date: date, time: time, offset: offset };
    }

    /// Constructs an Offset Date-Time.
    pub static fn fromOffsetDateTime(date: Date, time: Time, offset: Offset): Datetime {
        return Datetime{ date: date, time: time, offset: offset };
    }

    /// Constructs a Local Date-Time.
    pub static fn fromLocalDateTime(date: Date, time: Time): Datetime {
        return Datetime{ date: date, time: time, offset: null };
    }

    /// Constructs a Local Date.
    pub static fn fromDate(date: Date): Datetime {
        return Datetime{ date: date, time: null, offset: null };
    }

    /// Constructs a Local Time.
    pub static fn fromTime(time: Time): Datetime {
        return Datetime{ date: null, time: time, offset: null };
    }

    /// Classifies this `Datetime` into one of the four TOML datetime variants.
    pub fn kind(): DatetimeKind {
        let has_d = _.date != null;
        let has_t = _.time != null;
        let has_o = _.offset != null;
        if (has_d and has_t and has_o) {
            return DatetimeKind.OffsetDateTime;
        }
        if (has_d and has_t and !has_o) {
            return DatetimeKind.LocalDateTime;
        }
        if (has_d and !has_t and !has_o) {
            return DatetimeKind.LocalDate;
        }
        if (!has_d and has_t and !has_o) {
            return DatetimeKind.LocalTime;
        }
        return DatetimeKind.Invalid;
    }

    /// Returns `true` if this `Datetime` is a valid TOML datetime combination with valid fields.
    pub fn isValid(): bool {
        if (_.kind() == DatetimeKind.Invalid) {
            return false;
        }
        if (d := _.date) {
            if (!d.isValid()) {
                return false;
            }
        }
        if (t := _.time) {
            if (!t.isValid()) {
                return false;
            }
        }
        if (o := _.offset) {
            if (!o.isValid()) {
                return false;
            }
        }
        return true;
    }

    /// Compares two `Datetime` values structurally (date, then time, then offset).
    pub fn cmp(other: Datetime): DatetimeOrdering {
        if (d1 := _.date) {
            if (d2 := other.date) {
                let dc = d1.cmp(d2);
                if (dc != DatetimeOrdering.Equal) {
                    return dc;
                }
            } else {
                return DatetimeOrdering.Greater;
            }
        } else if (other.date != null) {
            return DatetimeOrdering.Less;
        }

        if (t1 := _.time) {
            if (t2 := other.time) {
                let tc = t1.cmp(t2);
                if (tc != DatetimeOrdering.Equal) {
                    return tc;
                }
            } else {
                return DatetimeOrdering.Greater;
            }
        } else if (other.time != null) {
            return DatetimeOrdering.Less;
        }

        if (o1 := _.offset) {
            if (o2 := other.offset) {
                return o1.cmp(o2);
            }
            return DatetimeOrdering.Greater;
        } else if (other.offset != null) {
            return DatetimeOrdering.Less;
        }
        return DatetimeOrdering.Equal;
    }

    /// Returns `true` if `self` and `other` are structurally identical.
    pub fn eql(other: Datetime): bool {
        if (d1 := _.date) {
            if (d2 := other.date) {
                if (!d1.eql(d2)) {
                    return false;
                }
            } else {
                return false;
            }
        } else if (other.date != null) {
            return false;
        }

        if (t1 := _.time) {
            if (t2 := other.time) {
                if (!t1.eql(t2)) {
                    return false;
                }
            } else {
                return false;
            }
        } else if (other.time != null) {
            return false;
        }

        if (o1 := _.offset) {
            if (o2 := other.offset) {
                if (!o1.eql(o2)) {
                    return false;
                }
            } else {
                return false;
            }
        } else if (other.offset != null) {
            return false;
        }
        return true;
    }

    /// Appends the RFC 3339 formatted datetime to `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (d := _.date) {
            let fixed = d.formatFixed();
            try out.appendSlice(allocator, fixed[0..10]);
            if (_.time != null) {
                try out.append(allocator, 'T');
            }
        }
        if (t := _.time) {
            try t.writeTo(allocator, out);
        }
        if (o := _.offset) {
            try o.writeTo(allocator, out);
        }
    }

    /// Parses any of the four TOML datetime formats (Offset Date-Time, Local Date-Time, Local Date, Local Time).
    pub static fn fromStr(input: []const u8): DatetimeParseResult {
        if (input.len == 0) {
            return DatetimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.EmptyDatetime,
                0,
                "empty datetime string",
            ));
        }

        // Detect Local Time: `HH:MM...` (colon at index 2)
        if (input.len >= 5 and input[2] == ':') {
            let t_res = Time.fromStr(input);
            if (!t_res.is_ok) {
                return DatetimeParseResult.err(t_res.error_info);
            }
            return DatetimeParseResult.ok(Datetime.fromTime(t_res.value));
        }

        // Otherwise must begin with a Date `YYYY-MM-DD`
        let d_res = Date.parseAt(input, 0);
        if (!d_res.is_ok) {
            return DatetimeParseResult.err(d_res.error_info);
        }
        let pos = d_res.next_offset;
        if (pos == input.len) {
            return DatetimeParseResult.ok(Datetime.fromDate(d_res.value));
        }

        // Date-Time separator: 'T', 't', or ' '
        let sep = input[pos];
        if (sep != 'T' and sep != 't' and sep != ' ') {
            return DatetimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.UnexpectedChar,
                pos,
                "expected 'T', 't', or ' ' separator between date and time",
            ));
        }
        pos += 1;

        let t_res = Time.parseAt(input, pos);
        if (!t_res.is_ok) {
            return DatetimeParseResult.err(t_res.error_info);
        }
        pos = t_res.next_offset;
        if (pos == input.len) {
            return DatetimeParseResult.ok(Datetime.fromLocalDateTime(d_res.value, t_res.value));
        }

        let o_res = Offset.parseAt(input, pos);
        if (!o_res.is_ok) {
            return DatetimeParseResult.err(o_res.error_info);
        }
        pos = o_res.next_offset;
        if (pos != input.len) {
            return DatetimeParseResult.err(DatetimeParseError.new(
                DatetimeParseErrorKind.TrailingCharacters,
                pos,
                "unexpected trailing characters after offset datetime",
            ));
        }
        return DatetimeParseResult.ok(Datetime.fromOffsetDateTime(d_res.value, t_res.value, o_res.value));
    }
}

impl TomlDatetimeDisplay for Datetime {
    pub fn toTomlString(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);
        try _.writeTo(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }
}

/// Result wrapper for `Datetime` parsing.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DatetimeParseResult {
    pub is_ok: bool = false,
    pub value: Datetime = Datetime{},
    pub error_info: DatetimeParseError = DatetimeParseError{},

    pub static fn ok(value: Datetime): DatetimeParseResult {
        return DatetimeParseResult{ is_ok: true, value: value };
    }

    pub static fn err(err_info: DatetimeParseError): DatetimeParseResult {
        return DatetimeParseResult{ is_ok: false, error_info: err_info };
    }
}

/// Serde envelope wrapper for serializing/deserializing `Datetime` via `$__toml_private_Datetime`.
@cfg(FEATURE_TOML_DATETIME_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DatetimeSerdeWrapper {
    /// Wrapped datetime value.
    pub value: Datetime = Datetime{},

    /// Wraps a `Datetime` for serde transport.
    pub static fn wrap(dt: Datetime): DatetimeSerdeWrapper {
        return DatetimeSerdeWrapper{ value: dt };
    }

    /// Unwraps the inner `Datetime`.
    pub fn intoInner(): Datetime {
        return _.value;
    }

    /// Returns the serde sentinel struct name.
    pub static fn structName(): []const u8 {
        return DATETIME_SERDE_NAME;
    }

    /// Returns the serde sentinel field name.
    pub static fn fieldName(): []const u8 {
        return DATETIME_SERDE_FIELD;
    }
}
