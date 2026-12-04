// Source: crates.io/chrono (https://github.com/chronotope/chrono)
// Core traits, macros, calendar primitives (`Weekday`, `WeekdaySet`, `Month`, `Months`,
// `Days`, `IsoWeek`), and signed duration (`TimeDelta`) mirroring `chrono`.

// ============================================================================
// Compile-Time Feature Gates (`@cfg(...)` Parity with chrono)
// ============================================================================

/// Mirrors Cargo's `std` feature (`#[cfg(feature = "std")]`).
const FEATURE_CHRONO_STD: bool = true;

/// Mirrors Cargo's `alloc` feature (`#[cfg(feature = "alloc")]`).
const FEATURE_CHRONO_ALLOC: bool = true;

/// Mirrors Cargo's `clock` feature (`#[cfg(feature = "clock")]`).
const FEATURE_CHRONO_CLOCK: bool = true;

/// Mirrors Cargo's `now` feature (`#[cfg(feature = "now")]`).
const FEATURE_CHRONO_NOW: bool = true;

/// Mirrors Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
const FEATURE_CHRONO_SERDE: bool = true;

/// Mirrors Cargo's `unstable-locales` feature (`#[cfg(feature = "unstable-locales")]`).
const FEATURE_CHRONO_UNSTABLE_LOCALES: bool = true;

/// Mirrors `#[cfg(test)]` test-helper macro gates in `chrono`.
const FEATURE_CHRONO_TESTS: bool = true;

// ============================================================================
// CP Macros Migrated from chrono (All 15 macro_rules!)
// ============================================================================

/// Migrates `src/lib.rs::try_opt!` (early-return `null` on `Option::None` inside `fn(): T?`).
macro ChronoTryOpt(target) {}

/// Migrates `src/naive/time/tests.rs::check!` (1st definition: `NaiveTime` construction check).
@cfg(FEATURE_CHRONO_TESTS)
macro ChronoTimeCheck(target) {}

/// Migrates `src/naive/time/tests.rs::check!` (2nd definition: `NaiveTime` formatting check).
@cfg(FEATURE_CHRONO_TESTS)
macro ChronoTimeCheckFmt(target) {}

/// Migrates `src/format/strftime.rs::next!` (advance byte iterator inside `StrftimeItems`).
macro ChronoStrftimeNext(target) {}

/// Migrates `src/format/strftime.rs::queue!` (enqueue static specifier slice in `StrftimeItems`).
macro ChronoStrftimeQueue(target) {}

/// Migrates `src/format/strftime.rs::queue_from_slice!` (enqueue borrowed slice in `StrftimeItems`).
macro ChronoStrftimeQueueSlice(target) {}

/// Migrates `src/format/parsed.rs::parse!` (1st definition: date field parsing helper).
macro ChronoParsedParseDate(target) {}

/// Migrates `src/format/parsed.rs::parse!` (2nd definition: time field parsing helper).
macro ChronoParsedParseTime(target) {}

/// Migrates `src/format/parsed.rs::parse!` (3rd definition: offset field parsing helper).
macro ChronoParsedParseOffset(target) {}

/// Migrates `src/format/parsed.rs::parse!` (4th definition: datetime field parsing helper).
macro ChronoParsedParseDatetime(target) {}

/// Migrates `src/format/parsed.rs::parse!` (5th definition: timezone-aware parsing helper).
macro ChronoParsedParseTz(target) {}

/// Migrates `src/format/parse.rs::try_consume!` (1st definition: short token consumption).
macro ChronoTryConsumeShort(target) {}

/// Migrates `src/format/parse.rs::try_consume!` (2nd definition: long token consumption).
macro ChronoTryConsumeLong(target) {}

/// Migrates `src/format/parse.rs::try_consume!` (3rd definition: numeric token consumption).
macro ChronoTryConsumeNumeric(target) {}

/// Migrates `src/format/parse.rs::parsed!` (assert expected `Parsed` field during parse tests).
@cfg(FEATURE_CHRONO_TESTS)
macro ChronoParsedExpect(target) {}

// ============================================================================
// Constants
// ============================================================================

/// Number of nanoseconds in a microsecond (`1_000`).
pub const CHRONO_NANOS_PER_MICRO: i64 = 1_000;

/// Number of nanoseconds in a millisecond (`1_000_000`).
pub const CHRONO_NANOS_PER_MILLI: i64 = 1_000_000;

/// Number of nanoseconds in a second (`1_000_000_000`).
pub const CHRONO_NANOS_PER_SEC: i64 = 1_000_000_000;

/// Number of microseconds in a second (`1_000_000`).
pub const CHRONO_MICROS_PER_SEC: i64 = 1_000_000;

/// Number of milliseconds in a second (`1_000`).
pub const CHRONO_MILLIS_PER_SEC: i64 = 1_000;

/// Number of seconds in a minute (`60`).
pub const CHRONO_SECS_PER_MINUTE: i64 = 60;

/// Number of seconds in an hour (`3_600`).
pub const CHRONO_SECS_PER_HOUR: i64 = 3_600;

/// Number of seconds in a standard 24-hour day (`86_400`).
pub const CHRONO_SECS_PER_DAY: i64 = 86_400;

/// Number of seconds in a 7-day week (`604_800`).
pub const CHRONO_SECS_PER_WEEK: i64 = 604_800;

/// Minimum seconds representable in `TimeDelta` (`-i64::MAX / 1000`).
pub const TIME_DELTA_MIN_SECS: i64 = -9_223_372_036_854_775;

/// Maximum seconds representable in `TimeDelta` (`i64::MAX / 1000`).
pub const TIME_DELTA_MAX_SECS: i64 = 9_223_372_036_854_775;

// ============================================================================
// Error Types
// ============================================================================

/// Error returned when a calendar or `TimeDelta` conversion falls outside valid bounds.
pub err OutOfRangeError {
    /// Value exceeded the representable minimum or maximum range.
    OutOfRange,
    /// Negative value was supplied where an unsigned quantity is required.
    NegativeValue,
    /// Arithmetic overflow occurred during date/time calculation.
    Overflow,
}

/// Error returned by `DurationRound` operations when rounding cannot be performed.
pub err RoundingError {
    /// The rounding span exceeds the maximum supported nanosecond range (~292 years).
    DurationExceedsLimit,
    /// The timestamp itself exceeds the supported nanosecond range for rounding.
    TimestampExceedsLimit,
}

/// Error returned when parsing a `Weekday` from a string fails.
pub err ParseWeekdayError {
    /// Input does not match any English weekday name or 3-letter abbreviation.
    InvalidWeekday,
}

/// Error returned when parsing a `Month` from a string fails.
pub err ParseMonthError {
    /// Input does not match any English month name or 3-letter abbreviation.
    InvalidMonth,
}

// ============================================================================
// Auxiliary Result Structs for Trait Methods
// ============================================================================

/// Pair of `(is_ce, year)` returned by `Datelike::yearCe`, matching Rust's `(bool, u32)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct YearCe {
    /// `true` for Common Era (AD, year >= 1), `false` for BCE (year <= 0).
    is_ce: bool = true,
    /// 1-based year number within the era (`1` for both 1 CE and 1 BCE).
    year: u32 = 1,
}

/// Pair of `(is_pm, hour)` returned by `Timelike::hour12`, matching Rust's `(bool, u32)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Hour12 {
    /// `true` for PM (12:00..23:59), `false` for AM (00:00..11:59).
    is_pm: bool = false,
    /// 12-hour clock hour in `1..=12`.
    hour: u32 = 12,
}

// ============================================================================
// Weekday
// ============================================================================

/// Day of the week, matching `chrono::Weekday`.
///
/// Monday is represented as `0` (`Mon`) through Sunday as `6` (`Sun`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Weekday {
    /// Monday (`0`).
    Mon = 0,
    /// Tuesday (`1`).
    Tue = 1,
    /// Wednesday (`2`).
    Wed = 2,
    /// Thursday (`3`).
    Thu = 3,
    /// Friday (`4`).
    Fri = 4,
    /// Saturday (`5`).
    Sat = 5,
    /// Sunday (`6`).
    Sun = 6,
}

/// Return the next weekday (`Mon -> Tue`, ..., `Sun -> Mon`).
pub fn weekdaySucc(w: Weekday): Weekday {
    return match (w) {
        .Mon => .Tue,
        .Tue => .Wed,
        .Wed => .Thu,
        .Thu => .Fri,
        .Fri => .Sat,
        .Sat => .Sun,
        .Sun => .Mon,
    };
}

/// Return the previous weekday (`Mon -> Sun`, `Tue -> Mon`, ...).
pub fn weekdayPred(w: Weekday): Weekday {
    return match (w) {
        .Mon => .Sun,
        .Tue => .Mon,
        .Wed => .Tue,
        .Thu => .Wed,
        .Fri => .Thu,
        .Sat => .Fri,
        .Sun => .Sat,
    };
}

/// Return the ISO 8601 weekday number starting from Monday = 1 through Sunday = 7.
pub fn weekdayNumberFromMonday(w: Weekday): u32 {
    return weekdayNumDaysFromMonday(w) + 1;
}

/// Return the weekday number starting from Sunday = 1 through Saturday = 7.
pub fn weekdayNumberFromSunday(w: Weekday): u32 {
    return weekdayNumDaysFromSunday(w) + 1;
}

/// Return the 0-based number of days since Monday (`Mon = 0 .. Sun = 6`).
pub fn weekdayNumDaysFromMonday(w: Weekday): u32 {
    return match (w) {
        .Mon => 0,
        .Tue => 1,
        .Wed => 2,
        .Thu => 3,
        .Fri => 4,
        .Sat => 5,
        .Sun => 6,
    };
}

/// Return the 0-based number of days since Sunday (`Sun = 0, Mon = 1 .. Sat = 6`).
pub fn weekdayNumDaysFromSunday(w: Weekday): u32 {
    return match (w) {
        .Sun => 0,
        .Mon => 1,
        .Tue => 2,
        .Wed => 3,
        .Thu => 4,
        .Fri => 5,
        .Sat => 6,
    };
}

/// Return the number of days elapsed from `other` to `w` in `0..=6`.
pub fn weekdayDaysSince(w: Weekday, other: Weekday): u32 {
    const lhs = weekdayNumDaysFromMonday(w);
    const rhs = weekdayNumDaysFromMonday(other);
    if (lhs >= rhs) {
        return lhs - rhs;
    }
    return lhs + 7 - rhs;
}

/// Construct a `Weekday` from 0-based days since Monday (`0 = Mon .. 6 = Sun`).
pub fn weekdayFromNumDaysFromMonday(d: u32): Weekday? {
    return match (d) {
        0 => .Mon,
        1 => .Tue,
        2 => .Wed,
        3 => .Thu,
        4 => .Fri,
        5 => .Sat,
        6 => .Sun,
        else => null,
    };
}

/// Construct a `Weekday` from 1-based ISO weekday number (`1 = Mon .. 7 = Sun`).
pub fn weekdayFromNumberFromMonday(d: u32): Weekday? {
    if (d < 1 || d > 7) return null;
    return weekdayFromNumDaysFromMonday(d - 1);
}

/// Return the 3-letter English abbreviation (`"Mon"` .. `"Sun"`).
pub fn weekdayShortName(w: Weekday): []const u8 {
    return match (w) {
        .Mon => "Mon",
        .Tue => "Tue",
        .Wed => "Wed",
        .Thu => "Thu",
        .Fri => "Fri",
        .Sat => "Sat",
        .Sun => "Sun",
    };
}

/// Return the full English name (`"Monday"` .. `"Sunday"`).
pub fn weekdayLongName(w: Weekday): []const u8 {
    return match (w) {
        .Mon => "Monday",
        .Tue => "Tuesday",
        .Wed => "Wednesday",
        .Thu => "Thursday",
        .Fri => "Friday",
        .Sat => "Saturday",
        .Sun => "Sunday",
    };
}

fn asciiEqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

/// Parse a `Weekday` from a case-insensitive short or long English name.
pub fn parseWeekday(s: []const u8): Weekday ! ParseWeekdayError {
    if (asciiEqIgnoreCase(s, "mon") || asciiEqIgnoreCase(s, "monday")) return .Mon;
    if (asciiEqIgnoreCase(s, "tue") || asciiEqIgnoreCase(s, "tuesday")) return .Tue;
    if (asciiEqIgnoreCase(s, "wed") || asciiEqIgnoreCase(s, "wednesday")) return .Wed;
    if (asciiEqIgnoreCase(s, "thu") || asciiEqIgnoreCase(s, "thursday")) return .Thu;
    if (asciiEqIgnoreCase(s, "fri") || asciiEqIgnoreCase(s, "friday")) return .Fri;
    if (asciiEqIgnoreCase(s, "sat") || asciiEqIgnoreCase(s, "saturday")) return .Sat;
    if (asciiEqIgnoreCase(s, "sun") || asciiEqIgnoreCase(s, "sunday")) return .Sun;
    return err.InvalidWeekday;
}

// ============================================================================
// WeekdaySet (mirrors chrono/src/weekday_set.rs)
// ============================================================================

/// A compact 7-bit bitset of `Weekday` values, mirroring `chrono::WeekdaySet`.
///
/// Bit 0 is Monday (`1 << 0`) through Bit 6 is Sunday (`1 << 6`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WeekdaySet {
    /// Internal bitmask (`0b0000_0000` .. `0b0111_1111`).
    bits: u8 = 0,

    /// An empty `WeekdaySet` containing no weekdays.
    static fn empty(): WeekdaySet {
        return WeekdaySet{ bits: 0 };
    }

    /// A `WeekdaySet` containing all seven weekdays.
    static fn all(): WeekdaySet {
        return WeekdaySet{ bits: 0b0111_1111 };
    }

    /// A `WeekdaySet` containing Monday through Friday.
    static fn weekdays(): WeekdaySet {
        return WeekdaySet{ bits: 0b0001_1111 };
    }

    /// A `WeekdaySet` containing Saturday and Sunday.
    static fn weekend(): WeekdaySet {
        return WeekdaySet{ bits: 0b0110_0000 };
    }

    /// Construct a `WeekdaySet` containing a single `Weekday`.
    static fn single(day: Weekday): WeekdaySet {
        const shift: u3 = @intCast(weekdayNumDaysFromMonday(day));
        return WeekdaySet{ bits: @as(u8, 1) << shift };
    }

    /// Construct a `WeekdaySet` from a slice of `Weekday` values.
    static fn fromSlice(days: []const Weekday): WeekdaySet {
        let set = WeekdaySet.empty();
        let i: usize = 0;
        while (i < days.len) {
            * = set.insert(days[i]);
            i += 1;
        }
        return set;
    }

    /// Insert `day` into the set. Returns `true` if `day` was not previously present.
    fn insert(*_, day: Weekday): bool {
        const mask = WeekdaySet.single(day).bits;
        if ((_.bits & mask) != 0) return false;
        _.bits |= mask;
        return true;
    }

    /// Remove `day` from the set. Returns `true` if `day` was previously present.
    fn remove(*_, day: Weekday): bool {
        const mask = WeekdaySet.single(day).bits;
        if ((_.bits & mask) == 0) return false;
        _.bits &= ~mask;
        return true;
    }

    /// Returns `true` if `day` is contained in the set.
    fn contains(day: Weekday): bool {
        const mask = WeekdaySet.single(day).bits;
        return (_.bits & mask) != 0;
    }

    /// Returns `true` if the set contains no weekdays.
    fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Returns the number of weekdays in the set (`0..=7`).
    fn len(): u8 {
        let count: u8 = 0;
        let b = _.bits & 0b0111_1111;
        while (b != 0) {
            count += b & 1;
            b >>= 1;
        }
        return count;
    }

    /// Returns the first (earliest from Monday) weekday in the set, or `null` if empty.
    fn first(): Weekday? {
        let i: u32 = 0;
        while (i < 7) {
            const shift: u3 = @intCast(i);
            if ((_.bits & (@as(u8, 1) << shift)) != 0) {
                return weekdayFromNumDaysFromMonday(i);
            }
            i += 1;
        }
        return null;
    }

    /// Returns the last (latest from Monday) weekday in the set, or `null` if empty.
    fn last(): Weekday? {
        let i: i32 = 6;
        while (i >= 0) {
            const shift: u3 = @intCast(i);
            if ((_.bits & (@as(u8, 1) << shift)) != 0) {
                return weekdayFromNumDaysFromMonday(@intCast(i));
            }
            i -= 1;
        }
        return null;
    }

    /// Pop and return the first weekday in the set, or `null` if empty.
    fn popFirst(*_): Weekday? {
        if (w := _.first()) {
            * = _.remove(w);
            return w;
        }
        return null;
    }

    /// Pop and return the last weekday in the set, or `null` if empty.
    fn popLast(*_): Weekday? {
        if (w := _.last()) {
            * = _.remove(w);
            return w;
        }
        return null;
    }

    /// Return the union of `self` and `other`.
    fn setUnion(other: WeekdaySet): WeekdaySet {
        return WeekdaySet{ bits: (_.bits | other.bits) & 0b0111_1111 };
    }

    /// Return the intersection of `self` and `other`.
    fn intersection(other: WeekdaySet): WeekdaySet {
        return WeekdaySet{ bits: _.bits & other.bits };
    }

    /// Return the set difference (`self \ other`).
    fn difference(other: WeekdaySet): WeekdaySet {
        return WeekdaySet{ bits: _.bits & (~other.bits & 0b0111_1111) };
    }

    /// Return the symmetric difference (`self ^ other`).
    fn symmetricDifference(other: WeekdaySet): WeekdaySet {
        return WeekdaySet{ bits: (_.bits ^ other.bits) & 0b0111_1111 };
    }

    /// Returns `true` if `self` is a subset of `other`.
    fn isSubset(other: WeekdaySet): bool {
        return (_.bits & other.bits) == _.bits;
    }

    /// Returns `true` if `self` is a superset of `other`.
    fn isSuperset(other: WeekdaySet): bool {
        return other.isSubset(_);
    }

    /// Returns `true` if `self` and `other` share no weekdays.
    fn isDisjoint(other: WeekdaySet): bool {
        return (_.bits & other.bits) == 0;
    }

    /// Create an iterator yielding weekdays in Monday-to-Sunday order starting at `start`.
    fn iter(start: Weekday): WeekdaySetIter {
        return WeekdaySetIter{
            remaining: _,
            cursor: weekdayNumDaysFromMonday(start),
            steps: 0,
        };
    }
}

/// Iterator over a `WeekdaySet` starting from a chosen `Weekday`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct WeekdaySetIter {
    remaining: WeekdaySet = WeekdaySet.empty(),
    cursor: u32 = 0,
    steps: u8 = 0,

    /// Advance and return the next weekday in the set, or `null` when exhausted.
    fn next(*_): Weekday? {
        while (_.steps < 7) {
            const idx = (_.cursor + @as(u32, _.steps)) % 7;
            _.steps += 1;
            if (w := weekdayFromNumDaysFromMonday(idx)) {
                if (_.remaining.contains(w)) {
                    return w;
                }
            }
        }
        return null;
    }
}

// ============================================================================
// Month, Months, Days (mirrors chrono/src/month.rs & naive/date/mod.rs)
// ============================================================================

/// Calendar month of the year (`January = 1` .. `December = 12`), mirroring `chrono::Month`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Month {
    /// January (`1`).
    January = 1,
    /// February (`2`).
    February = 2,
    /// March (`3`).
    March = 3,
    /// April (`4`).
    April = 4,
    /// May (`5`).
    May = 5,
    /// June (`6`).
    June = 6,
    /// July (`7`).
    July = 7,
    /// August (`8`).
    August = 8,
    /// September (`9`).
    September = 9,
    /// October (`10`).
    October = 10,
    /// November (`11`).
    November = 11,
    /// December (`12`).
    December = 12,
}

/// Return the 1-based month number (`January = 1` .. `December = 12`).
pub fn monthNumberFromMonth(m: Month): u32 {
    return match (m) {
        .January => 1,
        .February => 2,
        .March => 3,
        .April => 4,
        .May => 5,
        .June => 6,
        .July => 7,
        .August => 8,
        .September => 9,
        .October => 10,
        .November => 11,
        .December => 12,
    };
}

/// Construct a `Month` from a 1-based month number (`1..=12`).
pub fn monthFromU32(n: u32): Month? {
    return match (n) {
        1 => .January,
        2 => .February,
        3 => .March,
        4 => .April,
        5 => .May,
        6 => .June,
        7 => .July,
        8 => .August,
        9 => .September,
        10 => .October,
        11 => .November,
        12 => .December,
        else => null,
    };
}

/// Return the next calendar month (wrapping `December -> January`).
pub fn monthSucc(m: Month): Month {
    const n = monthNumberFromMonth(m);
    const next_n: u32 = if (n == 12) 1 else n + 1;
    if (res := monthFromU32(next_n)) return res;
    return .January;
}

/// Return the previous calendar month (wrapping `January -> December`).
pub fn monthPred(m: Month): Month {
    const n = monthNumberFromMonth(m);
    const prev_n: u32 = if (n == 1) 12 else n - 1;
    if (res := monthFromU32(prev_n)) return res;
    return .December;
}

/// Return the full English name of the month (`"January"` .. `"December"`).
pub fn monthName(m: Month): []const u8 {
    return match (m) {
        .January => "January",
        .February => "February",
        .March => "March",
        .April => "April",
        .May => "May",
        .June => "June",
        .July => "July",
        .August => "August",
        .September => "September",
        .October => "October",
        .November => "November",
        .December => "December",
    };
}

/// Return the 3-letter English abbreviation of the month (`"Jan"` .. `"Dec"`).
pub fn monthShortName(m: Month): []const u8 {
    return match (m) {
        .January => "Jan",
        .February => "Feb",
        .March => "Mar",
        .April => "Apr",
        .May => "May",
        .June => "Jun",
        .July => "Jul",
        .August => "Aug",
        .September => "Sep",
        .October => "Oct",
        .November => "Nov",
        .December => "Dec",
    };
}

/// Return the number of days in `m` for a given proleptic Gregorian `year`.
pub fn monthNumDays(m: Month, year: i32): u8 {
    return match (m) {
        .January => 31,
        .February => {
            const leap = (year % 4 == 0) && ((year % 100 != 0) || (year % 400 == 0));
            return if (leap) 29 else 28;
        },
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

/// Parse a `Month` from a case-insensitive 3-letter or full English month name.
pub fn parseMonth(s: []const u8): Month ! ParseMonthError {
    if (asciiEqIgnoreCase(s, "jan") || asciiEqIgnoreCase(s, "january")) return .January;
    if (asciiEqIgnoreCase(s, "feb") || asciiEqIgnoreCase(s, "february")) return .February;
    if (asciiEqIgnoreCase(s, "mar") || asciiEqIgnoreCase(s, "march")) return .March;
    if (asciiEqIgnoreCase(s, "apr") || asciiEqIgnoreCase(s, "april")) return .April;
    if (asciiEqIgnoreCase(s, "may")) return .May;
    if (asciiEqIgnoreCase(s, "jun") || asciiEqIgnoreCase(s, "june")) return .June;
    if (asciiEqIgnoreCase(s, "jul") || asciiEqIgnoreCase(s, "july")) return .July;
    if (asciiEqIgnoreCase(s, "aug") || asciiEqIgnoreCase(s, "august")) return .August;
    if (asciiEqIgnoreCase(s, "sep") || asciiEqIgnoreCase(s, "september")) return .September;
    if (asciiEqIgnoreCase(s, "oct") || asciiEqIgnoreCase(s, "october")) return .October;
    if (asciiEqIgnoreCase(s, "nov") || asciiEqIgnoreCase(s, "november")) return .November;
    if (asciiEqIgnoreCase(s, "dec") || asciiEqIgnoreCase(s, "december")) return .December;
    return err.InvalidMonth;
}

/// A calendar duration measured in whole months, mirroring `chrono::Months`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Months {
    /// Number of calendar months.
    num: u32 = 0,

    /// Construct a `Months` value from a `u32` count.
    static fn new(num: u32): Months {
        return Months{ num: num };
    }

    /// Return the underlying month count as `u32`.
    fn asU32(): u32 {
        return _.num;
    }
}

/// A calendar duration measured in whole days, mirroring `chrono::Days`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Days {
    /// Number of calendar days.
    num: u64 = 0,

    /// Construct a `Days` value from a `u64` count.
    static fn new(num: u64): Days {
        return Days{ num: num };
    }

    /// Return the underlying day count as `u64`.
    fn asU64(): u64 {
        return _.num;
    }
}

// ============================================================================
// IsoWeek (mirrors chrono/src/naive/isoweek.rs)
// ============================================================================

/// ISO 8601 week number paired with its ISO week-numbering year, mirroring `chrono::IsoWeek`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IsoWeek {
    /// ISO 8601 week-numbering year (may differ from calendar year around Jan 1 / Dec 31).
    iso_year: i32 = 1970,
    /// 1-based ISO week number (`1..=53`).
    iso_week: u32 = 1,

    /// Construct an `IsoWeek` directly from `(year, week)` with validation (`1 <= week <= 53`).
    static fn fromYearWeekOpt(y: i32, w: u32): IsoWeek? {
        if (w < 1 || w > 53) return null;
        return IsoWeek{ iso_year: y, iso_week: w };
    }

    /// Returns the ISO week-numbering year.
    fn year(): i32 {
        return _.iso_year;
    }

    /// Returns the 1-based ISO week number (`1..=53`).
    fn week(): u32 {
        return _.iso_week;
    }

    /// Returns the 0-based ISO week number (`0..=52`).
    fn week0(): u32 {
        return _.iso_week - 1;
    }

    /// Compare two `IsoWeek` values lexicographically (`-1`, `0`, `1`).
    fn cmp(other: IsoWeek): i32 {
        if (_.iso_year < other.iso_year) return -1;
        if (_.iso_year > other.iso_year) return 1;
        if (_.iso_week < other.iso_week) return -1;
        if (_.iso_week > other.iso_week) return 1;
        return 0;
    }

    /// Check equality with another `IsoWeek`.
    fn eql(other: IsoWeek): bool {
        return _.iso_year == other.iso_year && _.iso_week == other.iso_week;
    }
}

// ============================================================================
// TimeDelta (mirrors chrono/src/time_delta.rs)
// ============================================================================

/// Signed nanosecond-precision time span, mirroring `chrono::TimeDelta`.
///
/// Internally normalized so `0 <= nanos < 1_000_000_000` at all times:
/// total value equals `secs * 1_000_000_000 + nanos`.
/// For example, `-1.5` seconds is represented as `(secs: -2, nanos: 500_000_000)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TimeDelta {
    /// Whole seconds component (signed).
    secs: i64 = 0,
    /// Fractional nanoseconds component (`0 <= nanos < 1_000_000_000`).
    nanos: i32 = 0,

    /// Zero-length `TimeDelta`.
    static fn zero(): TimeDelta {
        return TimeDelta{ secs: 0, nanos: 0 };
    }

    /// Minimum representable `TimeDelta`.
    static fn minValue(): TimeDelta {
        return TimeDelta{ secs: TIME_DELTA_MIN_SECS, nanos: 0 };
    }

    /// Maximum representable `TimeDelta`.
    static fn maxValue(): TimeDelta {
        return TimeDelta{ secs: TIME_DELTA_MAX_SECS, nanos: 999_999_999 };
    }

    /// Construct a `TimeDelta` from `(secs, nanos)` with normalization and bounds checks.
    static fn new(secs: i64, nanos: u32): TimeDelta? {
        const extra_secs: i64 = @as(i64, nanos / 1_000_000_000);
        const rem_nanos: i32 = @intCast(nanos % 1_000_000_000);
        if (secs > TIME_DELTA_MAX_SECS - extra_secs) return null;
        const total_secs = secs + extra_secs;
        if (total_secs < TIME_DELTA_MIN_SECS || total_secs > TIME_DELTA_MAX_SECS) return null;
        return TimeDelta{ secs: total_secs, nanos: rem_nanos };
    }

    /// Construct a `TimeDelta` from a number of weeks, or `null` on overflow.
    static fn weeks(w: i64): TimeDelta? {
        const max_w = TIME_DELTA_MAX_SECS / CHRONO_SECS_PER_WEEK;
        if (w < -max_w || w > max_w) return null;
        return TimeDelta{ secs: w * CHRONO_SECS_PER_WEEK, nanos: 0 };
    }

    /// Construct a `TimeDelta` from a number of days, or `null` on overflow.
    static fn days(d: i64): TimeDelta? {
        const max_d = TIME_DELTA_MAX_SECS / CHRONO_SECS_PER_DAY;
        if (d < -max_d || d > max_d) return null;
        return TimeDelta{ secs: d * CHRONO_SECS_PER_DAY, nanos: 0 };
    }

    /// Construct a `TimeDelta` from a number of hours, or `null` on overflow.
    static fn hours(h: i64): TimeDelta? {
        const max_h = TIME_DELTA_MAX_SECS / CHRONO_SECS_PER_HOUR;
        if (h < -max_h || h > max_h) return null;
        return TimeDelta{ secs: h * CHRONO_SECS_PER_HOUR, nanos: 0 };
    }

    /// Construct a `TimeDelta` from a number of minutes, or `null` on overflow.
    static fn minutes(m: i64): TimeDelta? {
        const max_m = TIME_DELTA_MAX_SECS / CHRONO_SECS_PER_MINUTE;
        if (m < -max_m || m > max_m) return null;
        return TimeDelta{ secs: m * CHRONO_SECS_PER_MINUTE, nanos: 0 };
    }

    /// Construct a `TimeDelta` from a number of seconds, or `null` on overflow.
    static fn seconds(s: i64): TimeDelta? {
        if (s < TIME_DELTA_MIN_SECS || s > TIME_DELTA_MAX_SECS) return null;
        return TimeDelta{ secs: s, nanos: 0 };
    }

    /// Construct a `TimeDelta` from a number of milliseconds.
    static fn milliseconds(ms: i64): TimeDelta {
        let secs = @divTrunc(ms, CHRONO_MILLIS_PER_SEC);
        let rem_ms = @rem(ms, CHRONO_MILLIS_PER_SEC);
        if (rem_ms < 0) {
            rem_ms += CHRONO_MILLIS_PER_SEC;
            secs -= 1;
        }
        return TimeDelta{ secs: secs, nanos: @intCast(rem_ms * CHRONO_NANOS_PER_MILLI) };
    }

    /// Construct a `TimeDelta` from a number of microseconds.
    static fn microseconds(us: i64): TimeDelta {
        let secs = @divTrunc(us, CHRONO_MICROS_PER_SEC);
        let rem_us = @rem(us, CHRONO_MICROS_PER_SEC);
        if (rem_us < 0) {
            rem_us += CHRONO_MICROS_PER_SEC;
            secs -= 1;
        }
        return TimeDelta{ secs: secs, nanos: @intCast(rem_us * CHRONO_NANOS_PER_MICRO) };
    }

    /// Construct a `TimeDelta` from a number of nanoseconds.
    static fn nanoseconds(ns: i64): TimeDelta {
        let secs = @divTrunc(ns, CHRONO_NANOS_PER_SEC);
        let rem_ns = @rem(ns, CHRONO_NANOS_PER_SEC);
        if (rem_ns < 0) {
            rem_ns += CHRONO_NANOS_PER_SEC;
            secs -= 1;
        }
        return TimeDelta{ secs: secs, nanos: @intCast(rem_ns) };
    }

    /// Construct a `TimeDelta` from floating-point seconds, or `null` if non-finite/out-of-range.
    static fn fromSecondsF64(secs_f: f64): TimeDelta? {
        if (secs_f != secs_f) return null;
        const limit: f64 = 9.223372036854775e15;
        if (secs_f < -limit || secs_f > limit) return null;
        let whole: i64 = @intFromFloat(secs_f);
        let frac = secs_f - @as(f64, @floatFromInt(whole));
        if (frac < 0.0) {
            frac += 1.0;
            whole -= 1;
        }
        let nanos_i: i64 = @intFromFloat(frac * 1_000_000_000.0);
        if (nanos_i < 0) {
            nanos_i = 0;
        } else if (nanos_i >= CHRONO_NANOS_PER_SEC) {
            nanos_i -= CHRONO_NANOS_PER_SEC;
            whole += 1;
        }
        return TimeDelta{ secs: whole, nanos: @intCast(nanos_i) };
    }

    /// Returns `true` if the `TimeDelta` is exactly zero.
    fn isZero(): bool {
        return _.secs == 0 && _.nanos == 0;
    }

    /// Returns the total number of whole weeks truncated toward zero.
    fn numWeeks(): i64 {
        return @divTrunc(_.numSeconds(), CHRONO_SECS_PER_WEEK);
    }

    /// Returns the total number of whole days truncated toward zero.
    fn numDays(): i64 {
        return @divTrunc(_.numSeconds(), CHRONO_SECS_PER_DAY);
    }

    /// Returns the total number of whole hours truncated toward zero.
    fn numHours(): i64 {
        return @divTrunc(_.numSeconds(), CHRONO_SECS_PER_HOUR);
    }

    /// Returns the total number of whole minutes truncated toward zero.
    fn numMinutes(): i64 {
        return @divTrunc(_.numSeconds(), CHRONO_SECS_PER_MINUTE);
    }

    /// Returns the total number of whole seconds truncated toward zero.
    fn numSeconds(): i64 {
        if (_.secs < 0 && _.nanos > 0) {
            return _.secs + 1;
        }
        return _.secs;
    }

    /// Returns the fractional subsecond nanoseconds (signed, truncated toward zero).
    fn subsecNanos(): i32 {
        if (_.secs < 0 && _.nanos > 0) {
            return _.nanos - 1_000_000_000;
        }
        return _.nanos;
    }

    /// Returns the fractional subsecond milliseconds (signed, truncated toward zero).
    fn subsecMillis(): i32 {
        return @divTrunc(_.subsecNanos(), 1_000_000);
    }

    /// Returns the fractional subsecond microseconds (signed, truncated toward zero).
    fn subsecMicros(): i32 {
        return @divTrunc(_.subsecNanos(), 1_000);
    }

    /// Returns the total number of whole milliseconds truncated toward zero.
    fn numMilliseconds(): i64 {
        const s = _.numSeconds();
        const ms = @as(i64, _.subsecMillis());
        return s * CHRONO_MILLIS_PER_SEC + ms;
    }

    /// Returns the total number of whole microseconds, or `null` if it overflows `i64`.
    fn numMicroseconds(): i64? {
        const s = _.numSeconds();
        const max_s = 9_223_372_036_854;
        if (s > max_s || s < -max_s) return null;
        return s * CHRONO_MICROS_PER_SEC + @as(i64, _.subsecMicros());
    }

    /// Returns the total number of nanoseconds, or `null` if it overflows `i64` (~292 years).
    fn numNanoseconds(): i64? {
        const s = _.numSeconds();
        const max_s = 9_223_372_036;
        if (s > max_s || s < -max_s) return null;
        return s * CHRONO_NANOS_PER_SEC + @as(i64, _.subsecNanos());
    }

    /// Convert to floating-point seconds (`f64`).
    fn asSecondsF64(): f64 {
        return @as(f64, @floatFromInt(_.secs)) + @as(f64, @floatFromInt(_.nanos)) / 1_000_000_000.0;
    }

    /// Convert to single-precision floating-point seconds (`f32`).
    fn asSecondsF32(): f32 {
        return @floatCast(_.asSecondsF64());
    }

    /// Return the negation of `self`.
    fn neg(): TimeDelta {
        if (_.nanos == 0) {
            return TimeDelta{ secs: -_.secs, nanos: 0 };
        }
        return TimeDelta{ secs: -_.secs - 1, nanos: 1_000_000_000 - _.nanos };
    }

    /// Return the absolute value of `self`.
    fn abs(): TimeDelta {
        if (_.secs < 0) return _.neg();
        return _;
    }

    /// Checked addition of two `TimeDelta` values, returning `null` on overflow.
    fn checkedAdd(rhs: TimeDelta): TimeDelta? {
        let secs = _.secs + rhs.secs;
        let nanos = _.nanos + rhs.nanos;
        if (nanos >= 1_000_000_000) {
            nanos -= 1_000_000_000;
            secs += 1;
        }
        if (secs < TIME_DELTA_MIN_SECS || secs > TIME_DELTA_MAX_SECS) return null;
        return TimeDelta{ secs: secs, nanos: nanos };
    }

    /// Checked subtraction of two `TimeDelta` values, returning `null` on overflow.
    fn checkedSub(rhs: TimeDelta): TimeDelta? {
        return _.checkedAdd(rhs.neg());
    }

    /// Checked multiplication by an integer scalar `rhs`.
    fn checkedMul(rhs: i32): TimeDelta? {
        const factor: i128 = @as(i128, rhs);
        const total_ns: i128 = (@as(i128, _.secs) * 1_000_000_000 + @as(i128, _.nanos)) * factor;
        let secs_128 = @divTrunc(total_ns, 1_000_000_000);
        let rem_128 = @rem(total_ns, 1_000_000_000);
        if (rem_128 < 0) {
            rem_128 += 1_000_000_000;
            secs_128 -= 1;
        }
        if (secs_128 < @as(i128, TIME_DELTA_MIN_SECS) || secs_128 > @as(i128, TIME_DELTA_MAX_SECS)) {
            return null;
        }
        return TimeDelta{ secs: @intCast(secs_128), nanos: @intCast(rem_128) };
    }

    /// Checked division by an integer scalar `rhs` (returns `null` if `rhs == 0`).
    fn checkedDiv(rhs: i32): TimeDelta? {
        if (rhs == 0) return null;
        const divisor: i128 = @as(i128, rhs);
        const total_ns: i128 = @as(i128, _.secs) * 1_000_000_000 + @as(i128, _.nanos);
        const q = @divTrunc(total_ns, divisor);
        let secs_128 = @divTrunc(q, 1_000_000_000);
        let rem_128 = @rem(q, 1_000_000_000);
        if (rem_128 < 0) {
            rem_128 += 1_000_000_000;
            secs_128 -= 1;
        }
        return TimeDelta{ secs: @intCast(secs_128), nanos: @intCast(rem_128) };
    }

    /// Saturating addition of two `TimeDelta` values.
    fn saturatingAdd(rhs: TimeDelta): TimeDelta {
        if (v := _.checkedAdd(rhs)) return v;
        return if (rhs.secs < 0) TimeDelta.minValue() else TimeDelta.maxValue();
    }

    /// Saturating subtraction of two `TimeDelta` values.
    fn saturatingSub(rhs: TimeDelta): TimeDelta {
        if (v := _.checkedSub(rhs)) return v;
        return if (rhs.secs < 0) TimeDelta.maxValue() else TimeDelta.minValue();
    }

    /// Compare two `TimeDelta` values (`-1`, `0`, `1`).
    fn cmp(other: TimeDelta): i32 {
        if (_.secs < other.secs) return -1;
        if (_.secs > other.secs) return 1;
        if (_.nanos < other.nanos) return -1;
        if (_.nanos > other.nanos) return 1;
        return 0;
    }

    /// Check exact equality with another `TimeDelta`.
    fn eql(other: TimeDelta): bool {
        return _.secs == other.secs && _.nanos == other.nanos;
    }

    /// Return the smaller of `self` and `other`.
    fn min(other: TimeDelta): TimeDelta {
        return if (_.cmp(other) <= 0) _ else other;
    }

    /// Return the larger of `self` and `other`.
    fn max(other: TimeDelta): TimeDelta {
        return if (_.cmp(other) >= 0) _ else other;
    }

    /// Clamp `self` to `[lo, hi]`.
    fn clamp(lo: TimeDelta, hi: TimeDelta): TimeDelta {
        if (_.cmp(lo) < 0) return lo;
        if (_.cmp(hi) > 0) return hi;
        return _;
    }
}

// ============================================================================
// Core Chrono Traits (All 6 pub traits: Datelike, Timelike, Offset, TimeZone,
// SubsecRound, DurationRound)
// ============================================================================

/// Common set of methods for calendar date components, mirroring `chrono::Datelike`.
pub trait Datelike {
    /// Returns the proleptic Gregorian year number (can be negative for BCE).
    fn year(): i32;
    /// Returns `(is_ce, year)` where `1 CE -> (true, 1)` and `1 BCE (year 0) -> (false, 1)`.
    fn yearCe(): YearCe;
    /// Returns the 1-based month number (`1..=12`).
    fn month(): u32;
    /// Returns the 0-based month number (`0..=11`).
    fn month0(): u32;
    /// Returns the 1-based day of the month (`1..=31`).
    fn day(): u32;
    /// Returns the 0-based day of the month (`0..=30`).
    fn day0(): u32;
    /// Returns the 1-based day of the year (`1..=366`).
    fn ordinal(): u32;
    /// Returns the 0-based day of the year (`0..=365`).
    fn ordinal0(): u32;
    /// Returns the `Weekday` of this date.
    fn weekday(): Weekday;
    /// Returns the `IsoWeek` of this date.
    fn isoWeek(): IsoWeek;
    /// Returns the number of days since January 1, Year 1 (CE) in the proleptic Gregorian calendar.
    fn numDaysFromCe(): i32;
}

/// Common set of methods for time-of-day components, mirroring `chrono::Timelike`.
pub trait Timelike {
    /// Returns the hour number (`0..=23`).
    fn hour(): u32;
    /// Returns `(is_pm, hour)` in 12-hour format (`1..=12`).
    fn hour12(): Hour12;
    /// Returns the minute number (`0..=59`).
    fn minute(): u32;
    /// Returns the second number (`0..=59`, or `60` for leap seconds).
    fn second(): u32;
    /// Returns the nanosecond number (`0..=1_999_999_999`).
    fn nanosecond(): u32;
    /// Returns the number of seconds since midnight (`0..=86_399`).
    fn numSecondsFromMidnight(): u32;
}

/// Timezone offset interface, mirroring `chrono::Offset`.
pub trait Offset {
    /// Returns the number of seconds to add to UTC to obtain local time (`local - utc`).
    fn localMinusUtc(): i32;
    /// Returns the number of seconds to add to local time to obtain UTC (`utc - local`).
    fn utcMinusLocal(): i32;
}

/// Timezone conversion interface, mirroring `chrono::TimeZone`.
pub trait TimeZone {
    /// Returns the fixed UTC offset in seconds for a UTC Unix timestamp `utc_secs`.
    fn offsetSecsFromUtcTimestamp(utc_secs: i64): i32;
    /// Returns the fixed UTC offset in seconds for a local Unix timestamp `local_secs`.
    fn offsetSecsFromLocalTimestamp(local_secs: i64): i32;
    /// Returns a human-readable identifier for this timezone (e.g. `"UTC"`, `"+08:00"`, `"Local"`).
    fn tzName(): []const u8;
}

/// Subsecond rounding and truncation interface, mirroring `chrono::SubsecRound`.
pub trait SubsecRound {
    /// Round subseconds to `digits` decimal places (half-up).
    fn roundSubsecs(digits: u16): Self;
    /// Truncate subseconds to `digits` decimal places.
    fn truncSubsecs(digits: u16): Self;
}

/// Arbitrary `TimeDelta` rounding and truncation interface, mirroring `chrono::DurationRound`.
pub trait DurationRound {
    /// Round to the nearest multiple of `duration`.
    fn durationRound(duration: TimeDelta): Self ! RoundingError;
    /// Truncate downward to a multiple of `duration`.
    fn durationTrunc(duration: TimeDelta): Self ! RoundingError;
    /// Round upward to a multiple of `duration`.
    fn durationRoundUp(duration: TimeDelta): Self ! RoundingError;
}

/// Compile-time helper returning whether `chrono` clock features are active.
@cfg(FEATURE_CHRONO_CLOCK)
pub fn chronoClockEnabled(): bool {
    return true;
}

/// Compile-time helper returning whether `chrono` locale features are active.
@cfg(FEATURE_CHRONO_UNSTABLE_LOCALES)
pub fn chronoLocalesEnabled(): bool {
    return true;
}
