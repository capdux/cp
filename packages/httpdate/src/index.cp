// Source: crates.io/httpdate (https://github.com/pyfisch/httpdate)
// @cap/http-date — Zero-allocation RFC 9110 §5.6.7 HTTP-date Parser & Formatter.
//
// Provides both the Rust `httpdate` 1:1 API (`HttpDate`, `SystemTime`, `Error`,
// `parse_http_date`, `fmt_http_date`, `From`, `FromStr`, `Ord`, `PartialOrd`,
// `Display`) and the legacy `HttpDateTime` helpers (`parseHttpDate`,
// `toUnixSeconds`, `fromUnixSeconds`, `formatImfFixdate`, `formatUnixHttpDate`,
// `parseUnixSeconds`).

import { isDigit, strEq, findByte } from "cap:ascii";

/// Exclusive upper bound on Unix seconds supported by `HttpDate` (year 9999-12-31 23:59:59).
pub const MAX_HTTP_DATE_SECS: u64 = 253402300800;

/// Fixed byte length of a canonical RFC 9110 IMF-fixdate string.
pub const IMF_FIXDATE_LEN: usize = 29;

/// Comparison ordering result mirroring `core::cmp::Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Ordering {
    /// Left-hand side is less than right-hand side.
    Less,
    /// Left-hand side is equal to right-hand side.
    Equal,
    /// Left-hand side is greater than right-hand side.
    Greater,
}

/// An opaque error type for all HTTP-date parsing errors, mirroring `httpdate::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct Error {
    _unused: u8,

    /// Creates a new opaque HTTP-date parse error.
    static fn new(): Error {
        return Error { _unused: 0 };
    }

    /// Returns the human-readable error message matching `httpdate::Error::fmt`.
    fn message(): string {
        return "string contains no or an invalid date";
    }
}

/// UTC wall-clock timestamp since `UNIX_EPOCH` (1970-01-01 00:00:00 UTC),
/// mirroring `std::time::SystemTime` for zero-dependency HTTP-date conversions.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct SystemTime {
    /// Whole seconds elapsed since `1970-01-01 00:00:00 UTC`.
    pub secs: u64,
    /// Sub-second nanoseconds in `[0, 999_999_999]`.
    pub nanos: u32,

    /// Constructs a `SystemTime` from whole Unix epoch seconds.
    static fn fromUnixSecs(secs: u64): SystemTime {
        return SystemTime { secs: secs, nanos: 0 };
    }

    /// Constructs a `SystemTime` from whole seconds and sub-second nanoseconds.
    static fn fromUnixDuration(secs: u64, nanos: u32): SystemTime {
        const extra_secs: u64 = (nanos / 1000000000) as u64;
        const rem_nanos: u32 = nanos % 1000000000;
        return SystemTime {
            secs: secs +% extra_secs,
            nanos: rem_nanos,
        };
    }

    /// Returns whole seconds elapsed since `UNIX_EPOCH`.
    fn durationSinceEpoch(): u64 {
        return _.secs;
    }

    /// Returns a new `SystemTime` advanced by `delta` seconds.
    fn addSecs(delta: u64): SystemTime {
        return SystemTime {
            secs: _.secs +% delta,
            nanos: _.nanos,
        };
    }

    /// Returns a new `SystemTime` moved backwards by `delta` seconds, or `null` if before `UNIX_EPOCH`.
    fn subSecs(delta: u64): SystemTime? {
        if (delta > _.secs) {
            return null;
        }
        return SystemTime {
            secs: _.secs - delta,
            nanos: _.nanos,
        };
    }

    /// Compares two `SystemTime` values chronologically.
    fn cmp(other: SystemTime): Ordering {
        if (_.secs < other.secs) {
            return Ordering.Less;
        }
        if (_.secs > other.secs) {
            return Ordering.Greater;
        }
        if (_.nanos < other.nanos) {
            return Ordering.Less;
        }
        if (_.nanos > other.nanos) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Partial comparison delegating to total `cmp`.
    fn partialCmp(other: SystemTime): Ordering? {
        return _.cmp(other);
    }
}

/// The Unix epoch anchor (`1970-01-01 00:00:00 UTC`), mirroring `std::time::UNIX_EPOCH`.
pub const UNIX_EPOCH: SystemTime = SystemTime { secs: 0, nanos: 0 };

/// Typed result for `parse_http_date_result`, carrying either a `SystemTime` or an `Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct ParseDateResult {
    /// `true` when parsing succeeded and `time` is valid.
    pub ok: bool,
    /// Parsed UTC timestamp when `ok == true`.
    pub time: SystemTime,
    /// Opaque parse error when `ok == false`.
    pub err: Error,
}

/// Value-to-value conversion trait mirroring `core::convert::From<T>`.
pub trait From<T> {
    /// Converts `val` into `Self`.
    static fn from(val: T): Self;
}

/// Fallible value-to-value conversion trait mirroring `core::convert::TryFrom<T>`.
pub trait TryFrom<T> {
    /// Attempts to convert `val` into `Self`, returning `null` on failure.
    static fn tryFrom(val: T): Self?;
}

/// String parsing trait mirroring `core::str::FromStr`.
pub trait FromStr {
    /// Parses a value of type `Self` from `s`, returning `null` on error.
    static fn fromStr(s: string): Self?;
}

/// Total ordering trait mirroring `core::cmp::Ord`.
pub trait Ord {
    /// Compares `self` with `other`.
    fn cmp(other: Self): Ordering;
}

/// Partial ordering trait mirroring `core::cmp::PartialOrd`.
pub trait PartialOrd {
    /// Partially compares `self` with `other`.
    fn partialCmp(other: Self): Ordering?;
}

/// Human-readable formatting trait mirroring `core::fmt::Display`.
pub trait Display {
    /// Returns a human-readable string slice representation.
    fn fmt(): []const u8;
}

/// Default value trait mirroring `core::default::Default`.
pub trait Default {
    /// Returns the default value for `Self`.
    static fn default(): Self;
}

/// Compact 8-byte HTTP timestamp type mirroring `httpdate::HttpDate`.
///
/// Parse using `HttpDate.fromStr` (`FromStr`), format using `formatInto` or
/// `formatFixed`, convert to/from `SystemTime` via `From`, and compare via
/// `Ord` / `PartialOrd`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HttpDate {
    /// Seconds past the minute (`0...59`).
    pub sec: u8,
    /// Minutes past the hour (`0...59`).
    pub min: u8,
    /// Hour of the day (`0...23`).
    pub hour: u8,
    /// Day of the month (`1...31`).
    pub day: u8,
    /// Month of the year (`1...12`).
    pub mon: u8,
    /// Gregorian year (`1970...9999`).
    pub year: u16,
    /// ISO weekday (`1=Mon, 2=Tue, 3=Wed, 4=Thu, 5=Fri, 6=Sat, 7=Sun`).
    pub wday: u8,

    /// Returns `true` if all fields are identical to `other`.
    fn eq(other: HttpDate): bool {
        return _.sec == other.sec
            && _.min == other.min
            && _.hour == other.hour
            && _.day == other.day
            && _.mon == other.mon
            && _.year == other.year
            && _.wday == other.wday;
    }

    /// Validates all calendar bounds and verifies the weekday by round-tripping
    /// through `SystemTime`, matching Rust `HttpDate::is_valid`.
    fn isValid(): bool {
        if (_.sec >= 60
            || _.min >= 60
            || _.hour >= 24
            || _.day == 0
            || _.day >= 32
            || _.mon == 0
            || _.mon > 12
            || _.year < 1970
            || _.year > 9999
            || _.wday == 0
            || _.wday > 7)
        {
            return false;
        }
        const roundtrip = HttpDate.fromSystemTime(_.toSystemTime());
        return roundtrip.eq(_);
    }

    /// Converts a `SystemTime` (at or after `UNIX_EPOCH` and before year 10000)
    /// into an `HttpDate`, mirroring `impl From<SystemTime> for HttpDate`.
    static fn fromSystemTime(v: SystemTime): HttpDate {
        let secs_since_epoch: u64 = v.secs;
        if (secs_since_epoch >= MAX_HTTP_DATE_SECS) {
            secs_since_epoch = MAX_HTTP_DATE_SECS - 1;
        }

        // 2000-03-01 (mod 400 year, immediately after Feb 29)
        const LEAPOCH: i64 = 11017;
        const DAYS_PER_400Y: i64 = 365 * 400 + 97;
        const DAYS_PER_100Y: i64 = 365 * 100 + 24;
        const DAYS_PER_4Y: i64 = 365 * 4 + 1;

        const days: i64 = ((secs_since_epoch / 86400) as i64) - LEAPOCH;
        const secs_of_day: u64 = secs_since_epoch % 86400;

        let qc_cycles: i64 = @divTrunc(days, DAYS_PER_400Y);
        let remdays: i64 = @rem(days, DAYS_PER_400Y);

        if (remdays < 0) {
            remdays += DAYS_PER_400Y;
            qc_cycles -= 1;
        }

        let c_cycles: i64 = @divTrunc(remdays, DAYS_PER_100Y);
        if (c_cycles == 4) {
            c_cycles -= 1;
        }
        remdays -= c_cycles * DAYS_PER_100Y;

        let q_cycles: i64 = @divTrunc(remdays, DAYS_PER_4Y);
        if (q_cycles == 25) {
            q_cycles -= 1;
        }
        remdays -= q_cycles * DAYS_PER_4Y;

        let remyears: i64 = @divTrunc(remdays, 365);
        if (remyears == 4) {
            remyears -= 1;
        }
        remdays -= remyears * 365;

        let year: i64 = 2000 + remyears + 4 * q_cycles + 100 * c_cycles + 400 * qc_cycles;

        const months: [12]i64 = [31, 30, 31, 30, 31, 31, 30, 31, 30, 31, 31, 29];
        let mon: i64 = 0;
        let idx: usize = 0;
        while (idx < 12) {
            mon += 1;
            if (remdays < months[idx]) {
                break;
            }
            remdays -= months[idx];
            idx += 1;
        }
        const mday: i64 = remdays + 1;
        let final_mon: i64 = mon + 2;
        if (final_mon > 12) {
            year += 1;
            final_mon = mon - 10;
        }

        let wday: i64 = @rem(3 + days, 7);
        if (wday <= 0) {
            wday += 7;
        }

        return HttpDate {
            sec: (secs_of_day % 60) as u8,
            min: ((secs_of_day % 3600) / 60) as u8,
            hour: (secs_of_day / 3600) as u8,
            day: mday as u8,
            mon: final_mon as u8,
            year: year as u16,
            wday: wday as u8,
        };
    }

    /// Converts this `HttpDate` into a `SystemTime`, mirroring `impl From<HttpDate> for SystemTime`.
    fn toSystemTime(): SystemTime {
        const y_prev: i64 = (_.year as i64) - 1;
        const leap_years: i64 = @divTrunc(y_prev - 1968, 4)
            - @divTrunc(y_prev - 1900, 100)
            + @divTrunc(y_prev - 1600, 400);
        let ydays: u64 = monthCumulativeDays(_.mon) + (_.day as u64) - 1;
        if (isLeapYear(_.year) && _.mon > 2) {
            ydays += 1;
        }
        const days: u64 = ((_.year as u64) - 1970) * 365 + (leap_years as u64) + ydays;
        const total_secs: u64 = (_.sec as u64)
            + (_.min as u64) * 60
            + (_.hour as u64) * 3600
            + days * 86400;
        return SystemTime.fromUnixSecs(total_secs);
    }

    /// Parses an `HttpDate` from an ASCII HTTP-date string in IMF-fixdate,
    /// obsolete RFC 850, or ANSI C `asctime()` format, mirroring `impl FromStr for HttpDate`.
    static fn fromStr(s: string): HttpDate? {
        if (!isAsciiStr(s)) {
            return null;
        }
        const trimmed = trimAsciiWhitespace(s);
        let parsed: HttpDate? = parseImfFixdateStrict(trimmed);
        if (parsed == null) {
            parsed = parseRfc850Strict(trimmed);
        }
        if (parsed == null) {
            parsed = parseAsctimeStrict(trimmed);
        }
        if (date := parsed) {
            if (!date.isValid()) {
                return null;
            }
            return date;
        }
        return null;
    }

    /// Formats this `HttpDate` as a 29-byte IMF-fixdate into `out`.
    /// Returns `29` on success, or `0` if `out.len < 29` or `self` is invalid.
    fn formatInto(out: []u8): usize {
        if (out.len < 29 || _.wday < 1 || _.wday > 7 || _.mon < 1 || _.mon > 12) {
            return 0;
        }
        const wd = isoWeekdayName(_.wday);
        const mon = monthName(_.mon);

        out[0] = wd[0];
        out[1] = wd[1];
        out[2] = wd[2];
        out[3] = 44; // ','
        out[4] = 32; // ' '
        out[5] = (48 + (_.day / 10)) as u8;
        out[6] = (48 + (_.day % 10)) as u8;
        out[7] = 32;
        out[8] = mon[0];
        out[9] = mon[1];
        out[10] = mon[2];
        out[11] = 32;
        out[12] = (48 + ((_.year / 1000) % 10)) as u8;
        out[13] = (48 + ((_.year / 100) % 10)) as u8;
        out[14] = (48 + ((_.year / 10) % 10)) as u8;
        out[15] = (48 + (_.year % 10)) as u8;
        out[16] = 32;
        out[17] = (48 + (_.hour / 10)) as u8;
        out[18] = (48 + (_.hour % 10)) as u8;
        out[19] = 58; // ':'
        out[20] = (48 + (_.min / 10)) as u8;
        out[21] = (48 + (_.min % 10)) as u8;
        out[22] = 58; // ':'
        out[23] = (48 + (_.sec / 10)) as u8;
        out[24] = (48 + (_.sec % 10)) as u8;
        out[25] = 32;
        out[26] = 71; // 'G'
        out[27] = 77; // 'M'
        out[28] = 84; // 'T'
        return 29;
    }

    /// Formats this `HttpDate` into a stack-allocated 29-byte IMF-fixdate buffer.
    fn formatFixed(): [29]u8 {
        let buf: [29]u8 = [
            32, 32, 32, 44, 32, 48, 48, 32, 32, 32,
            32, 32, 48, 48, 48, 48, 32, 48, 48, 58,
            48, 48, 58, 48, 48, 32, 71, 77, 84,
        ];
        * = _.formatInto(buf[0..29]);
        return buf;
    }

    /// Compares two `HttpDate` values chronologically, mirroring `impl Ord for HttpDate`.
    fn cmp(other: HttpDate): Ordering {
        return _.toSystemTime().cmp(other.toSystemTime());
    }

    /// Partial comparison delegating to `cmp`, mirroring `impl PartialOrd for HttpDate`.
    fn partialCmp(other: HttpDate): Ordering? {
        return _.cmp(other);
    }

    /// Converts this `HttpDate` into the legacy `HttpDateTime` struct (`weekday: 0=Sun..6=Sat`).
    fn toHttpDateTime(): HttpDateTime {
        let wd: u8 = _.wday;
        if (wd == 7) {
            wd = 0;
        }
        return HttpDateTime {
            year: _.year,
            month: _.mon,
            day: _.day,
            hour: _.hour,
            minute: _.min,
            second: _.sec,
            weekday: wd,
            valid: _.isValid(),
        };
    }

    /// Converts a valid `HttpDateTime` into an `HttpDate`, or `null` if invalid.
    static fn fromHttpDateTime(dt: HttpDateTime): HttpDate? {
        if (!dt.valid) {
            return null;
        }
        let wday: u8 = dt.weekday;
        if (wday == 0) {
            wday = 7;
        }
        const d = HttpDate {
            sec: dt.second,
            min: dt.minute,
            hour: dt.hour,
            day: dt.day,
            mon: dt.month,
            year: dt.year,
            wday: wday,
        };
        if (!d.isValid()) {
            return null;
        }
        return d;
    }
}

/// Legacy calendar breakdown returned by `parseHttpDate` and `fromUnixSeconds`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HttpDateTime {
    /// Four-digit Gregorian year (`1970...9999`).
    pub year: u16,
    /// Month of the year (`1...12`).
    pub month: u8,
    /// Day of the month (`1...31`).
    pub day: u8,
    /// Hour of the day (`0...23`).
    pub hour: u8,
    /// Minute of the hour (`0...59`).
    pub minute: u8,
    /// Second of the minute (`0...59`).
    pub second: u8,
    /// Weekday (`0=Sun, 1=Mon, 2=Tue, 3=Wed, 4=Thu, 5=Fri, 6=Sat`).
    pub weekday: u8,
    /// `true` if parsing or conversion succeeded.
    pub valid: bool,
}

fn invalidDateTime() -> HttpDateTime {
    return HttpDateTime {
        year: 0,
        month: 0,
        day: 0,
        hour: 0,
        minute: 0,
        second: 0,
        weekday: 0,
        valid: false,
    };
}

fn isOws(b: u8) -> bool {
    return b == 32 || b == 9;
}

fn isAsciiWhitespace(b: u8) -> bool {
    return b == 32 || b == 9 || b == 10 || b == 13 || b == 11 || b == 12;
}

fn isAsciiStr(s: string) -> bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] >= 128) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn trimAsciiWhitespace(input: string) -> string {
    let a: usize = 0;
    let b: usize = input.len;
    while (a < b && isAsciiWhitespace(input[a])) {
        a += 1;
    }
    while (b > a && isAsciiWhitespace(input[b - 1])) {
        b -= 1;
    }
    return input[a..b];
}

fn isLeapYear(y: u16) -> bool {
    const yu = y as u64;
    return (yu % 4 == 0) && ((yu % 100 != 0) || (yu % 400 == 0));
}

fn monthCumulativeDays(mon: u8) -> u64 {
    if (mon == 1) { return 0; }
    if (mon == 2) { return 31; }
    if (mon == 3) { return 59; }
    if (mon == 4) { return 90; }
    if (mon == 5) { return 120; }
    if (mon == 6) { return 151; }
    if (mon == 7) { return 181; }
    if (mon == 8) { return 212; }
    if (mon == 9) { return 243; }
    if (mon == 10) { return 273; }
    if (mon == 11) { return 304; }
    return 334;
}

fn daysInMonth(y: u16, m: u8) -> u8 {
    if (m == 2) {
        if (isLeapYear(y)) {
            return 29;
        }
        return 28;
    }
    if (m == 4 || m == 6 || m == 9 || m == 11) {
        return 30;
    }
    if (m >= 1 && m <= 12) {
        return 31;
    }
    return 0;
}

fn daysFromCivil(year: u16, month: u8, day: u8) -> u64 {
    let y = year as u64;
    const m = month as u64;
    const d = day as u64;
    if (m <= 2) {
        y -= 1;
    }
    const era = y / 400;
    const yoe = y - era * 400;
    let mp: u64 = 0;
    if (m > 2) {
        mp = m - 3;
    } else {
        mp = m + 9;
    }
    const doy: u64 = (mp * 153 + 2) / 5 + d - 1;
    const doe: u64 = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

fn buildValidated(year: i32, month: i32, day: i32, hour: i32, minute: i32, second: i32) -> HttpDateTime {
    if (year < 1970 || year > 9999 || month < 1 || month > 12) {
        return invalidDateTime();
    }
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
        return invalidDateTime();
    }
    const max_d = daysInMonth(year as u16, month as u8) as i32;
    if (day < 1 || day > max_d) {
        return invalidDateTime();
    }
    const days = daysFromCivil(year as u16, month as u8, day as u8);
    const wd = ((days + 4) % 7) as u8; // 1970-01-01 was Thursday (4)
    return HttpDateTime {
        year: year as u16,
        month: month as u8,
        day: day as u8,
        hour: hour as u8,
        minute: minute as u8,
        second: second as u8,
        weekday: wd,
        valid: true,
    };
}

fn parse2Digits(s: string, pos: usize) -> i32 {
    const c0 = s[pos];
    const c1 = s[pos + 1];
    if (!isDigit(c0) || !isDigit(c1)) {
        return -1;
    }
    return ((c0 - 48) as i32) * 10 + ((c1 - 48) as i32);
}

fn parse4Digits(s: string, pos: usize) -> i32 {
    const hi = parse2Digits(s, pos);
    const lo = parse2Digits(s, pos + 2);
    if (hi < 0 || lo < 0) {
        return -1;
    }
    return hi * 100 + lo;
}

fn parseMonth(s: string, pos: usize) -> i32 {
    const c0 = s[pos];
    const c1 = s[pos + 1];
    const c2 = s[pos + 2];
    if (c0 == 74 && c1 == 97 && c2 == 110) { return 1; }  // Jan
    if (c0 == 70 && c1 == 101 && c2 == 98) { return 2; }  // Feb
    if (c0 == 77 && c1 == 97 && c2 == 114) { return 3; }  // Mar
    if (c0 == 65 && c1 == 112 && c2 == 114) { return 4; } // Apr
    if (c0 == 77 && c1 == 97 && c2 == 121) { return 5; }  // May
    if (c0 == 74 && c1 == 117 && c2 == 110) { return 6; } // Jun
    if (c0 == 74 && c1 == 117 && c2 == 108) { return 7; } // Jul
    if (c0 == 65 && c1 == 117 && c2 == 103) { return 8; } // Aug
    if (c0 == 83 && c1 == 101 && c2 == 112) { return 9; } // Sep
    if (c0 == 79 && c1 == 99 && c2 == 116) { return 10; } // Oct
    if (c0 == 78 && c1 == 111 && c2 == 118) { return 11; }// Nov
    if (c0 == 68 && c1 == 101 && c2 == 99) { return 12; } // Dec
    return -1;
}

fn parseShortWeekdayIso(s: string, pos: usize) -> u8 {
    const c0 = s[pos];
    const c1 = s[pos + 1];
    const c2 = s[pos + 2];
    if (c0 == 77 && c1 == 111 && c2 == 110) { return 1; } // Mon
    if (c0 == 84 && c1 == 117 && c2 == 101) { return 2; } // Tue
    if (c0 == 87 && c1 == 101 && c2 == 100) { return 3; } // Wed
    if (c0 == 84 && c1 == 104 && c2 == 117) { return 4; } // Thu
    if (c0 == 70 && c1 == 114 && c2 == 105) { return 5; } // Fri
    if (c0 == 83 && c1 == 97 && c2 == 116) { return 6; }  // Sat
    if (c0 == 83 && c1 == 117 && c2 == 110) { return 7; } // Sun
    return 0;
}

fn parseLongWeekdayIso(s: string) -> u8 {
    if (strEq(s, "Monday")) { return 1; }
    if (strEq(s, "Tuesday")) { return 2; }
    if (strEq(s, "Wednesday")) { return 3; }
    if (strEq(s, "Thursday")) { return 4; }
    if (strEq(s, "Friday")) { return 5; }
    if (strEq(s, "Saturday")) { return 6; }
    if (strEq(s, "Sunday")) { return 7; }
    return 0;
}

fn isShortWeekday(s: string, pos: usize) -> bool {
    return parseShortWeekdayIso(s, pos) != 0;
}

fn isLongWeekday(s: string) -> bool {
    return parseLongWeekdayIso(s) != 0;
}

fn parseImfFixdateStrict(s: string) -> HttpDate? {
    // Example: `Sun, 06 Nov 1994 08:49:37 GMT` (29 bytes)
    if (s.len != 29) {
        return null;
    }
    const wday = parseShortWeekdayIso(s, 0);
    if (wday == 0) {
        return null;
    }
    if (s[3] != 44 || s[4] != 32 || s[7] != 32 || s[11] != 32 || s[16] != 32
        || s[19] != 58 || s[22] != 58
        || s[25] != 32 || s[26] != 71 || s[27] != 77 || s[28] != 84)
    {
        return null;
    }
    const day = parse2Digits(s, 5);
    const mon = parseMonth(s, 8);
    const year = parse4Digits(s, 12);
    const hour = parse2Digits(s, 17);
    const min = parse2Digits(s, 20);
    const sec = parse2Digits(s, 23);
    if (day < 0 || mon < 0 || year < 0 || hour < 0 || min < 0 || sec < 0) {
        return null;
    }
    return HttpDate {
        sec: sec as u8,
        min: min as u8,
        hour: hour as u8,
        day: day as u8,
        mon: mon as u8,
        year: year as u16,
        wday: wday,
    };
}

fn parseRfc850Strict(s: string) -> HttpDate? {
    // Example: `Sunday, 06-Nov-94 08:49:37 GMT`
    if (s.len < 23) {
        return null;
    }
    let comma: usize = 0;
    if (cpos := findByte(s, 44, 0)) {
        comma = cpos;
    } else {
        return null;
    }
    const wday = parseLongWeekdayIso(s[0..comma]);
    if (wday == 0 || s.len - comma != 24 || s[comma + 1] != 32) {
        return null;
    }
    const p = comma + 2;
    if (s[p + 2] != 45 || s[p + 6] != 45 || s[p + 9] != 32
        || s[p + 12] != 58 || s[p + 15] != 58
        || s[p + 18] != 32 || s[p + 19] != 71 || s[p + 20] != 77 || s[p + 21] != 84)
    {
        return null;
    }
    const day = parse2Digits(s, p);
    const mon = parseMonth(s, p + 3);
    const yy = parse2Digits(s, p + 7);
    const hour = parse2Digits(s, p + 10);
    const min = parse2Digits(s, p + 13);
    const sec = parse2Digits(s, p + 16);
    if (day < 0 || mon < 0 || yy < 0 || hour < 0 || min < 0 || sec < 0) {
        return null;
    }
    let year: u16 = (2000 + yy) as u16;
    if (yy >= 70) {
        year = (1900 + yy) as u16;
    }
    return HttpDate {
        sec: sec as u8,
        min: min as u8,
        hour: hour as u8,
        day: day as u8,
        mon: mon as u8,
        year: year,
        wday: wday,
    };
}

fn parseAsctimeStrict(s: string) -> HttpDate? {
    // Example: `Sun Nov  6 08:49:37 1994` (24 bytes)
    if (s.len != 24) {
        return null;
    }
    const wday = parseShortWeekdayIso(s, 0);
    if (wday == 0) {
        return null;
    }
    if (s[3] != 32 || s[7] != 32 || s[10] != 32
        || s[13] != 58 || s[16] != 58 || s[19] != 32)
    {
        return null;
    }
    const mon = parseMonth(s, 4);
    let day: i32 = -1;
    if (s[8] == 32) {
        if (isDigit(s[9])) {
            day = (s[9] - 48) as i32;
        }
    } else {
        day = parse2Digits(s, 8);
    }
    const hour = parse2Digits(s, 11);
    const min = parse2Digits(s, 14);
    const sec = parse2Digits(s, 17);
    const year = parse4Digits(s, 20);
    if (day < 0 || mon < 0 || year < 0 || hour < 0 || min < 0 || sec < 0) {
        return null;
    }
    return HttpDate {
        sec: sec as u8,
        min: min as u8,
        hour: hour as u8,
        day: day as u8,
        mon: mon as u8,
        year: year as u16,
        wday: wday,
    };
}

fn parseImfFixdate(s: string) -> HttpDateTime {
    // "Sun, 06 Nov 1994 08:49:37 GMT" (29 bytes)
    if (s.len != 29 || !isShortWeekday(s, 0)) {
        return invalidDateTime();
    }
    if (s[3] != 44 || s[4] != 32 || s[7] != 32 || s[11] != 32 || s[16] != 32
        || s[19] != 58 || s[22] != 58
        || s[25] != 32 || s[26] != 71 || s[27] != 77 || s[28] != 84)
    {
        return invalidDateTime();
    }
    const day = parse2Digits(s, 5);
    const month = parseMonth(s, 8);
    const year = parse4Digits(s, 12);
    const hour = parse2Digits(s, 17);
    const minute = parse2Digits(s, 20);
    const second = parse2Digits(s, 23);
    return buildValidated(year, month, day, hour, minute, second);
}

fn parseRfc850(s: string) -> HttpDateTime {
    // "Sunday, 06-Nov-94 08:49:37 GMT"
    let comma: usize = 0;
    if (cpos := findByte(s, 44, 0)) {
        comma = cpos;
    } else {
        return invalidDateTime();
    }
    if (!isLongWeekday(s[0..comma])) {
        return invalidDateTime();
    }
    if (s.len - comma != 24 || s[comma + 1] != 32) {
        return invalidDateTime();
    }
    const p = comma + 2; // "06-Nov-94 08:49:37 GMT" (22 bytes)
    if (s[p + 2] != 45 || s[p + 6] != 45 || s[p + 9] != 32
        || s[p + 12] != 58 || s[p + 15] != 58
        || s[p + 18] != 32 || s[p + 19] != 71 || s[p + 20] != 77 || s[p + 21] != 84)
    {
        return invalidDateTime();
    }
    const day = parse2Digits(s, p);
    const month = parseMonth(s, p + 3);
    const yy = parse2Digits(s, p + 7);
    if (yy < 0) {
        return invalidDateTime();
    }
    let year: i32 = 2000 + yy;
    if (yy >= 70) {
        year = 1900 + yy;
    }
    const hour = parse2Digits(s, p + 10);
    const minute = parse2Digits(s, p + 13);
    const second = parse2Digits(s, p + 16);
    return buildValidated(year, month, day, hour, minute, second);
}

fn parseAsctime(s: string) -> HttpDateTime {
    // "Sun Nov  6 08:49:37 1994" (24 bytes)
    if (s.len != 24 || !isShortWeekday(s, 0)) {
        return invalidDateTime();
    }
    if (s[3] != 32 || s[7] != 32 || s[10] != 32
        || s[13] != 58 || s[16] != 58 || s[19] != 32)
    {
        return invalidDateTime();
    }
    const month = parseMonth(s, 4);
    let day: i32 = -1;
    if (s[8] == 32) {
        if (isDigit(s[9])) {
            day = (s[9] - 48) as i32;
        }
    } else {
        day = parse2Digits(s, 8);
    }
    const hour = parse2Digits(s, 11);
    const minute = parse2Digits(s, 14);
    const second = parse2Digits(s, 17);
    const year = parse4Digits(s, 20);
    return buildValidated(year, month, day, hour, minute, second);
}

/// Parses a date from an HTTP header field into a `SystemTime`, mirroring
/// `httpdate::parse_http_date`.
///
/// Supports the preferred IMF-fixdate and the legacy RFC 850 and asctime
/// formats. Two-digit years are mapped to dates between 1970 and 2069.
/// Returns `null` if the string contains no valid HTTP-date (including weekday mismatch).
pub fn parse_http_date(s: string) -> SystemTime? {
    if (date := HttpDate.fromStr(s)) {
        return date.toSystemTime();
    }
    return null;
}

/// Parses an HTTP header date and returns a `ParseDateResult` carrying either
/// the parsed `SystemTime` or an opaque `Error`.
pub fn parse_http_date_result(s: string) -> ParseDateResult {
    if (date := HttpDate.fromStr(s)) {
        return ParseDateResult {
            ok: true,
            time: date.toSystemTime(),
            err: Error.new(),
        };
    }
    return ParseDateResult {
        ok: false,
        time: UNIX_EPOCH,
        err: Error.new(),
    };
}

/// Formats a `SystemTime` as a 29-byte IMF-fixdate array (`Fri, 15 May 2015 15:34:21 GMT`),
/// mirroring `httpdate::fmt_http_date` without heap allocation.
pub fn fmt_http_date(d: SystemTime) -> [29]u8 {
    return HttpDate.fromSystemTime(d).formatFixed();
}

/// Formats a `SystemTime` as a 29-byte IMF-fixdate into `out`.
/// Returns `29`, or `0` if `out.len < 29`.
pub fn fmt_http_date_into(d: SystemTime, out: []u8) -> usize {
    return HttpDate.fromSystemTime(d).formatInto(out);
}

/// Parses an RFC 9110 §5.6.7 HTTP-date string in any of the 3 standard formats:
/// IMF-fixdate, obsolete RFC 850, or ANSI C `asctime()`.
pub fn parseHttpDate(input: string) -> HttpDateTime {
    let a: usize = 0;
    let b: usize = input.len;
    while (a < b && isOws(input[a])) {
        a += 1;
    }
    while (b > a && isOws(input[b - 1])) {
        b -= 1;
    }
    const s = input[a..b];
    if (s.len == 29) {
        return parseImfFixdate(s);
    }
    if (s.len == 24) {
        return parseAsctime(s);
    }
    if (s.len >= 30 && s.len <= 33) {
        return parseRfc850(s);
    }
    return invalidDateTime();
}

/// Converts a valid `HttpDateTime` (>= 1970-01-01) into UTC Unix epoch seconds.
/// Returns `-1` if `dt` is invalid.
pub fn toUnixSeconds(dt: HttpDateTime) -> i64 {
    if (!dt.valid || dt.year < 1970 || dt.month < 1 || dt.month > 12) {
        return -1;
    }
    if (dt.day < 1 || dt.day > daysInMonth(dt.year, dt.month)) {
        return -1;
    }
    if (dt.hour > 23 || dt.minute > 59 || dt.second > 59) {
        return -1;
    }
    const days = daysFromCivil(dt.year, dt.month, dt.day);
    const secs = days * 86400 + (dt.hour as u64) * 3600 + (dt.minute as u64) * 60 + (dt.second as u64);
    return secs as i64;
}

/// Converts UTC Unix epoch seconds (`ts >= 0`) into `HttpDateTime` using Hinnant's algorithm.
pub fn fromUnixSeconds(ts: i64) -> HttpDateTime {
    if (ts < 0) {
        return invalidDateTime();
    }
    const uts = ts as u64;
    const days = uts / 86400;
    const rem = uts % 86400;

    const z: u64 = days + 719468;
    const era: u64 = z / 146097;
    const doe: u64 = z - era * 146097;
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y: u64 = yoe + era * 400;
    const doy: u64 = doe - (yoe * 365 + yoe / 4 - yoe / 100);
    const mp: u64 = (doy * 5 + 2) / 153;
    const d: u64 = doy - (mp * 153 + 2) / 5 + 1;
    let m: u64 = 0;
    if (mp < 10) {
        m = mp + 3;
    } else {
        m = mp - 9;
    }
    if (m <= 2) {
        y += 1;
    }
    if (y > 9999) {
        return invalidDateTime();
    }

    return HttpDateTime {
        year: y as u16,
        month: m as u8,
        day: d as u8,
        hour: (rem / 3600) as u8,
        minute: ((rem % 3600) / 60) as u8,
        second: (rem % 60) as u8,
        weekday: ((days + 4) % 7) as u8,
        valid: true,
    };
}

fn weekdayName(wd: u8) -> string {
    if (wd == 0) { return "Sun"; }
    if (wd == 1) { return "Mon"; }
    if (wd == 2) { return "Tue"; }
    if (wd == 3) { return "Wed"; }
    if (wd == 4) { return "Thu"; }
    if (wd == 5) { return "Fri"; }
    return "Sat";
}

fn isoWeekdayName(wday: u8) -> string {
    if (wday == 1) { return "Mon"; }
    if (wday == 2) { return "Tue"; }
    if (wday == 3) { return "Wed"; }
    if (wday == 4) { return "Thu"; }
    if (wday == 5) { return "Fri"; }
    if (wday == 6) { return "Sat"; }
    return "Sun";
}

fn monthName(m: u8) -> string {
    if (m == 1) { return "Jan"; }
    if (m == 2) { return "Feb"; }
    if (m == 3) { return "Mar"; }
    if (m == 4) { return "Apr"; }
    if (m == 5) { return "May"; }
    if (m == 6) { return "Jun"; }
    if (m == 7) { return "Jul"; }
    if (m == 8) { return "Aug"; }
    if (m == 9) { return "Sep"; }
    if (m == 10) { return "Oct"; }
    if (m == 11) { return "Nov"; }
    return "Dec";
}

/// Formats a valid `HttpDateTime` as a strict 29-byte RFC 9110 IMF-fixdate
/// (e.g. `"Sun, 06 Nov 1994 08:49:37 GMT"`). Returns `29`, or `0` if invalid or `out.len < 29`.
pub fn formatImfFixdate(dt: HttpDateTime, out: []u8) -> usize {
    if (!dt.valid || out.len < 29 || dt.year < 1970 || dt.month < 1 || dt.month > 12) {
        return 0;
    }
    const days = daysFromCivil(dt.year, dt.month, dt.day);
    const wd = weekdayName(((days + 4) % 7) as u8);
    const mon = monthName(dt.month);

    out[0] = wd[0];
    out[1] = wd[1];
    out[2] = wd[2];
    out[3] = 44; // ','
    out[4] = 32; // ' '
    out[5] = (48 + (dt.day / 10)) as u8;
    out[6] = (48 + (dt.day % 10)) as u8;
    out[7] = 32;
    out[8] = mon[0];
    out[9] = mon[1];
    out[10] = mon[2];
    out[11] = 32;
    out[12] = (48 + ((dt.year / 1000) % 10)) as u8;
    out[13] = (48 + ((dt.year / 100) % 10)) as u8;
    out[14] = (48 + ((dt.year / 10) % 10)) as u8;
    out[15] = (48 + (dt.year % 10)) as u8;
    out[16] = 32;
    out[17] = (48 + (dt.hour / 10)) as u8;
    out[18] = (48 + (dt.hour % 10)) as u8;
    out[19] = 58; // ':'
    out[20] = (48 + (dt.minute / 10)) as u8;
    out[21] = (48 + (dt.minute % 10)) as u8;
    out[22] = 58; // ':'
    out[23] = (48 + (dt.second / 10)) as u8;
    out[24] = (48 + (dt.second % 10)) as u8;
    out[25] = 32;
    out[26] = 71; // 'G'
    out[27] = 77; // 'M'
    out[28] = 84; // 'T'
    return 29;
}

/// Formats a UTC Unix timestamp directly into a 29-byte IMF-fixdate string.
pub fn formatUnixHttpDate(ts: i64, out: []u8) -> usize {
    const dt = fromUnixSeconds(ts);
    return formatImfFixdate(dt, out);
}

/// Parses an RFC 9110 HTTP-date string directly into UTC Unix seconds, or `-1` on error.
pub fn parseUnixSeconds(input: string) -> i64 {
    const dt = parseHttpDate(input);
    return toUnixSeconds(dt);
}

impl From<SystemTime> for HttpDate {
    static fn from(val: SystemTime): HttpDate {
        return HttpDate.fromSystemTime(val);
    }
}

impl From<HttpDate> for SystemTime {
    static fn from(val: HttpDate): SystemTime {
        return val.toSystemTime();
    }
}

impl From<HttpDate> for HttpDateTime {
    static fn from(val: HttpDate): HttpDateTime {
        return val.toHttpDateTime();
    }
}

impl TryFrom<HttpDateTime> for HttpDate {
    static fn tryFrom(val: HttpDateTime): HttpDate? {
        return HttpDate.fromHttpDateTime(val);
    }
}

impl FromStr for HttpDate {
    static fn fromStr(s: string): HttpDate? {
        return HttpDate.fromStr(s);
    }
}

impl Ord for HttpDate {
    pub fn cmp(other: HttpDate): Ordering {
        return _.cmp(other);
    }
}

impl PartialOrd for HttpDate {
    pub fn partialCmp(other: HttpDate): Ordering? {
        return _.partialCmp(other);
    }
}

impl Ord for SystemTime {
    pub fn cmp(other: SystemTime): Ordering {
        return _.cmp(other);
    }
}

impl PartialOrd for SystemTime {
    pub fn partialCmp(other: SystemTime): Ordering? {
        return _.partialCmp(other);
    }
}

impl Display for Error {
    pub fn fmt(): []const u8 {
        return _.message();
    }
}

impl Default for Error {
    static fn default(): Error {
        return Error.new();
    }
}

impl Default for SystemTime {
    static fn default(): SystemTime {
        return UNIX_EPOCH;
    }
}

impl Default for HttpDate {
    static fn default(): HttpDate {
        return HttpDate.fromSystemTime(UNIX_EPOCH);
    }
}

impl Default for HttpDateTime {
    static fn default(): HttpDateTime {
        return fromUnixSeconds(0);
    }
}
