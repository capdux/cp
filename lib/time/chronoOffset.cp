// Source: crates.io/chrono (https://github.com/chronotope/chrono)
// Timezone offsets (`FixedOffset`, `Utc`, `Local`), `MappedLocalTime`, timezone-aware
// `DateTime`, RFC 2822 / RFC 3339 formatting & parsing, and TZif/POSIX `TzInfo` parser
// mirroring `chrono::offset` and `chrono::datetime`.

import {
    CHRONO_MICROS_PER_SEC,
    CHRONO_MILLIS_PER_SEC,
    CHRONO_NANOS_PER_SEC,
    CHRONO_SECS_PER_DAY,
    Datelike,
    Days,
    DurationRound,
    Hour12,
    IsoWeek,
    Months,
    Offset,
    RoundingError,
    SubsecRound,
    TimeDelta,
    TimeZone,
    Timelike,
    Weekday,
    YearCe,
    monthFromU32,
    monthShortName,
    parseMonth,
    parseWeekday,
    weekdayShortName,
} from "./chronoTraits.cp";

import {
    NaiveDate,
} from "./chronoNaiveDate.cp";

import {
    NaiveTime,
} from "./chronoNaiveTime.cp";

import {
    NaiveDateTime,
} from "./chronoNaiveDateTime.cp";

// ============================================================================
// Local Feature Gates
// ============================================================================

/// Mirrors Cargo's `std` feature (`#[cfg(feature = "std")]`).
const FEATURE_CHRONO_STD: bool = true;

/// Mirrors Cargo's `clock` feature (`#[cfg(feature = "clock")]`).
const FEATURE_CHRONO_CLOCK: bool = true;

/// Mirrors Cargo's `now` feature (`#[cfg(feature = "now")]`).
const FEATURE_CHRONO_NOW: bool = true;

/// Mirrors Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
const FEATURE_CHRONO_SERDE: bool = true;

// ============================================================================
// Constants & Enums
// ============================================================================

/// Maximum magnitude of a `FixedOffset` in seconds (`86_399`, i.e., `23:59:59`).
pub const FIXED_OFFSET_MAX_SECS: i32 = 86_399;

/// Maximum number of transitions stored in a fixed-capacity `TzInfo` table.
pub const TZINFO_MAX_TRANSITIONS: usize = 128;

/// Maximum number of local time types stored in a fixed-capacity `TzInfo` table.
pub const TZINFO_MAX_TYPES: usize = 16;

/// Subsecond precision selector for `DateTime::toRfc3339Opts`, mirroring `chrono::SecondsFormat`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SecondsFormat {
    /// Whole seconds only (`2025-01-01T00:00:00Z`).
    Secs = 0,
    /// Millisecond precision (`2025-01-01T00:00:00.000Z`).
    Millis = 1,
    /// Microsecond precision (`2025-01-01T00:00:00.000000Z`).
    Micros = 2,
    /// Nanosecond precision (`2025-01-01T00:00:00.000000000Z`).
    Nanos = 3,
    /// Automatic SI unit precision: 0, 3, 6, or 9 digits depending on non-zero subseconds.
    AutoSi = 4,
}

/// Discriminant for `MappedLocalTime`, mirroring `chrono::MappedLocalTime`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MappedLocalTimeKind {
    /// Unambiguous single local-to-UTC mapping.
    Single = 0,
    /// Ambiguous mapping (e.g. during fall-back DST transition) with earliest and latest candidates.
    Ambiguous = 1,
    /// Non-existent local time (e.g. during spring-forward DST gap).
    None = 2,
}

// ============================================================================
// FixedOffset (mirrors chrono/src/offset/fixed.rs)
// ============================================================================

/// Fixed timezone offset from UTC (`-23:59:59` .. `+23:59:59`), mirroring `chrono::FixedOffset`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FixedOffset {
    /// Signed seconds east of UTC (`local - utc`).
    local_minus_utc: i32 = 0,

    /// UTC (`+00:00`).
    static fn utc(): FixedOffset {
        return FixedOffset{ local_minus_utc: 0 };
    }

    /// Construct a `FixedOffset` from seconds east of UTC (`-86_399..=86_399`).
    static fn eastOpt(secs: i32): FixedOffset? {
        if (secs < -FIXED_OFFSET_MAX_SECS || secs > FIXED_OFFSET_MAX_SECS) return null;
        return FixedOffset{ local_minus_utc: secs };
    }

    /// Construct a `FixedOffset` from seconds west of UTC (`-86_399..=86_399`).
    static fn westOpt(secs: i32): FixedOffset? {
        if (secs < -FIXED_OFFSET_MAX_SECS || secs > FIXED_OFFSET_MAX_SECS) return null;
        return FixedOffset{ local_minus_utc: -secs };
    }

    /// Return the offset in seconds to add to UTC to obtain local time (`local - utc`).
    fn localMinusUtc(): i32 {
        return _.local_minus_utc;
    }

    /// Return the offset in seconds to add to local time to obtain UTC (`utc - local`).
    fn utcMinusLocal(): i32 {
        return -_.local_minus_utc;
    }

    /// Return `self` (parity with `chrono::Offset::fix`).
    fn fix(): FixedOffset {
        return _;
    }

    /// Compare two `FixedOffset` values (`-1`, `0`, `1`).
    fn cmp(other: FixedOffset): i32 {
        if (_.local_minus_utc < other.local_minus_utc) return -1;
        if (_.local_minus_utc > other.local_minus_utc) return 1;
        return 0;
    }

    /// Check exact equality with another `FixedOffset`.
    fn eql(other: FixedOffset): bool {
        return _.local_minus_utc == other.local_minus_utc;
    }

    /// Format offset as `+HH:MM` / `-HH:MM` (or `+HH:MM:SS` if seconds != 0) into `out`.
    fn formatIso(out: []u8, use_z: bool): ([]const u8)? {
        if (use_z && _.local_minus_utc == 0) {
            if (out.len < 1) return null;
            out[0] = 'Z';
            return out[0..1];
        }
        const neg = _.local_minus_utc < 0;
        const abs_s: u32 = @intCast(if (neg) -_.local_minus_utc else _.local_minus_utc);
        const h = abs_s / 3_600;
        const m = (abs_s / 60) % 60;
        const s = abs_s % 60;
        const need: usize = if (s != 0) 9 else 6;
        if (out.len < need) return null;
        out[0] = if (neg) '-' else '+';
        out[1] = @intCast('0' + (h / 10) % 10);
        out[2] = @intCast('0' + h % 10);
        out[3] = ':';
        out[4] = @intCast('0' + (m / 10) % 10);
        out[5] = @intCast('0' + m % 10);
        if (s != 0) {
            out[6] = ':';
            out[7] = @intCast('0' + (s / 10) % 10);
            out[8] = @intCast('0' + s % 10);
        }
        return out[0..need];
    }

    /// Parse an ISO 8601 timezone offset (`Z`, `+HH:MM`, `-HHMM`, `+HH:MM:SS`).
    static fn parseIso(s: []const u8): FixedOffset? {
        if (s.len == 0) return null;
        if (s.len == 1 && (s[0] == 'Z' || s[0] == 'z')) {
            return FixedOffset.utc();
        }
        let neg = false;
        if (s[0] == '-') {
            neg = true;
        } else if (s[0] != '+') {
            return null;
        }
        let idx: usize = 1;
        if (idx + 2 > s.len) return null;
        if (s[idx] < '0' || s[idx] > '9' || s[idx + 1] < '0' || s[idx + 1] > '9') return null;
        const h: i32 = @as(i32, s[idx] - '0') * 10 + @as(i32, s[idx + 1] - '0');
        idx += 2;
        if (h > 23) return null;
        let m: i32 = 0;
        let sec: i32 = 0;
        if (idx < s.len) {
            if (s[idx] == ':') idx += 1;
            if (idx + 2 > s.len) return null;
            if (s[idx] < '0' || s[idx] > '9' || s[idx + 1] < '0' || s[idx + 1] > '9') return null;
            m = @as(i32, s[idx] - '0') * 10 + @as(i32, s[idx + 1] - '0');
            idx += 2;
            if (m > 59) return null;
            if (idx < s.len) {
                if (s[idx] == ':') idx += 1;
                if (idx + 2 != s.len) return null;
                if (s[idx] < '0' || s[idx] > '9' || s[idx + 1] < '0' || s[idx + 1] > '9') return null;
                sec = @as(i32, s[idx] - '0') * 10 + @as(i32, s[idx + 1] - '0');
                if (sec > 59) return null;
            }
        }
        const total = h * 3_600 + m * 60 + sec;
        return FixedOffset.eastOpt(if (neg) -total else total);
    }

    /// Map a UTC `NaiveDateTime` to a `DateTime` with this `FixedOffset`.
    fn fromUtcDatetime(utc_dt: NaiveDateTime): DateTime {
        return DateTime.fromNaiveUtcAndOffset(utc_dt, _);
    }

    /// Map a local `NaiveDateTime` to a `MappedLocalTime` with this `FixedOffset`.
    fn fromLocalDatetime(local_dt: NaiveDateTime): MappedLocalTime {
        const delta = TimeDelta{ secs: @as(i64, _.local_minus_utc), nanos: 0 };
        if (utc_dt := local_dt.checkedSubSigned(delta)) {
            return MappedLocalTime.single(DateTime.fromNaiveUtcAndOffset(utc_dt, _));
        }
        return MappedLocalTime.none();
    }
}

impl Offset for FixedOffset {
    fn localMinusUtc(): i32 {
        return _.localMinusUtc();
    }
    fn utcMinusLocal(): i32 {
        return _.utcMinusLocal();
    }
}

impl TimeZone for FixedOffset {
    fn offsetSecsFromUtcTimestamp(utc_secs: i64): i32 {
        * = utc_secs;
        return _.local_minus_utc;
    }
    fn offsetSecsFromLocalTimestamp(local_secs: i64): i32 {
        * = local_secs;
        return _.local_minus_utc;
    }
    fn tzName(): []const u8 {
        return if (_.local_minus_utc == 0) "UTC" else "FixedOffset";
    }
}

// ============================================================================
// DateTime (mirrors chrono/src/datetime/mod.rs)
// ============================================================================

/// ISO 8601 combined date and time with timezone offset, mirroring `chrono::DateTime<Tz>`.
///
/// Internally stores the UTC `NaiveDateTime` alongside its resolved `FixedOffset`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DateTime {
    /// Underlying UTC `NaiveDateTime`.
    utc_dt: NaiveDateTime = NaiveDateTime.epoch(),
    /// Resolved timezone offset (`local - utc`).
    tz_offset: FixedOffset = FixedOffset.utc(),

    /// Earliest representable UTC `DateTime`.
    static fn minUtc(): DateTime {
        return DateTime{ utc_dt: NaiveDateTime.minValue(), tz_offset: FixedOffset.utc() };
    }

    /// Latest representable UTC `DateTime`.
    static fn maxUtc(): DateTime {
        return DateTime{ utc_dt: NaiveDateTime.maxValue(), tz_offset: FixedOffset.utc() };
    }

    /// Unix epoch (`1970-01-01T00:00:00Z`).
    static fn unixEpoch(): DateTime {
        return DateTime{ utc_dt: NaiveDateTime.epoch(), tz_offset: FixedOffset.utc() };
    }

    /// Construct a `DateTime` from a UTC `NaiveDateTime` and a `FixedOffset`.
    static fn fromNaiveUtcAndOffset(dt: NaiveDateTime, off: FixedOffset): DateTime {
        return DateTime{ utc_dt: dt, tz_offset: off };
    }

    /// Construct a UTC `DateTime` from Unix timestamp seconds and subsecond nanoseconds.
    static fn fromTimestamp(secs: i64, nsecs: u32): DateTime? {
        if (ndt := NaiveDateTime.fromTimestampSecs(secs, nsecs)) {
            return DateTime{ utc_dt: ndt, tz_offset: FixedOffset.utc() };
        }
        return null;
    }

    /// Construct a UTC `DateTime` from Unix timestamp milliseconds.
    static fn fromTimestampMillis(millis: i64): DateTime? {
        if (ndt := NaiveDateTime.fromTimestampMillis(millis)) {
            return DateTime{ utc_dt: ndt, tz_offset: FixedOffset.utc() };
        }
        return null;
    }

    /// Construct a UTC `DateTime` from Unix timestamp microseconds.
    static fn fromTimestampMicros(micros: i64): DateTime? {
        if (ndt := NaiveDateTime.fromTimestampMicros(micros)) {
            return DateTime{ utc_dt: ndt, tz_offset: FixedOffset.utc() };
        }
        return null;
    }

    /// Construct a UTC `DateTime` from Unix timestamp nanoseconds.
    static fn fromTimestampNanos(nanos: i64): DateTime? {
        if (ndt := NaiveDateTime.fromTimestampNanos(nanos)) {
            return DateTime{ utc_dt: ndt, tz_offset: FixedOffset.utc() };
        }
        return null;
    }

    /// Return the UTC `NaiveDateTime`.
    fn naiveUtc(): NaiveDateTime {
        return _.utc_dt;
    }

    /// Return the local `NaiveDateTime` (applying `offset`).
    fn naiveLocal(): NaiveDateTime {
        const delta = TimeDelta{ secs: @as(i64, _.tz_offset.local_minus_utc), nanos: 0 };
        if (loc := _.utc_dt.checkedAddSigned(delta)) return loc;
        return _.utc_dt;
    }

    /// Return the local calendar `NaiveDate`.
    fn dateNaive(): NaiveDate {
        return _.naiveLocal().date();
    }

    /// Return the local `NaiveTime`.
    fn time(): NaiveTime {
        return _.naiveLocal().time();
    }

    /// Return the `FixedOffset` associated with this `DateTime`.
    fn offset(): FixedOffset {
        return _.tz_offset;
    }

    /// Convert to another `FixedOffset` preserving the same UTC instant.
    fn withFixedOffset(new_off: FixedOffset): DateTime {
        return DateTime{ utc_dt: _.utc_dt, tz_offset: new_off };
    }

    /// Convert to UTC (`+00:00`) preserving the same instant.
    fn toUtc(): DateTime {
        return DateTime{ utc_dt: _.utc_dt, tz_offset: FixedOffset.utc() };
    }

    /// Return Unix timestamp in whole seconds.
    fn timestamp(): i64 {
        return _.utc_dt.timestamp();
    }

    /// Return Unix timestamp in milliseconds.
    fn timestampMillis(): i64 {
        return _.utc_dt.timestampMillis();
    }

    /// Return Unix timestamp in microseconds.
    fn timestampMicros(): i64 {
        return _.utc_dt.timestampMicros();
    }

    /// Return Unix timestamp in nanoseconds, or `null` on `i64` overflow.
    fn timestampNanosOpt(): i64? {
        return _.utc_dt.timestampNanosOpt();
    }

    /// Return millisecond part of subseconds (`0..=999`).
    fn timestampSubsecMillis(): u32 {
        return _.utc_dt.timestampSubsecMillis();
    }

    /// Return microsecond part of subseconds (`0..=999_999`).
    fn timestampSubsecMicros(): u32 {
        return _.utc_dt.timestampSubsecMicros();
    }

    /// Return nanosecond part of subseconds (`0..=1_999_999_999`).
    fn timestampSubsecNanos(): u32 {
        return _.utc_dt.timestampSubsecNanos();
    }

    // --- Datelike & Timelike on local view ---

    /// Return local proleptic Gregorian year.
    fn year(): i32 {
        return _.naiveLocal().year();
    }

    /// Return local `(is_ce, year)`.
    fn yearCe(): YearCe {
        return _.naiveLocal().yearCe();
    }

    /// Return local 1-based month (`1..=12`).
    fn month(): u32 {
        return _.naiveLocal().month();
    }

    /// Return local 0-based month (`0..=11`).
    fn month0(): u32 {
        return _.naiveLocal().month0();
    }

    /// Return local 1-based day (`1..=31`).
    fn day(): u32 {
        return _.naiveLocal().day();
    }

    /// Return local 0-based day (`0..=30`).
    fn day0(): u32 {
        return _.naiveLocal().day0();
    }

    /// Return local 1-based ordinal (`1..=366`).
    fn ordinal(): u32 {
        return _.naiveLocal().ordinal();
    }

    /// Return local 0-based ordinal (`0..=365`).
    fn ordinal0(): u32 {
        return _.naiveLocal().ordinal0();
    }

    /// Return local `Weekday`.
    fn weekday(): Weekday {
        return _.naiveLocal().weekday();
    }

    /// Return local `IsoWeek`.
    fn isoWeek(): IsoWeek {
        return _.naiveLocal().isoWeek();
    }

    /// Return local days since `0001-01-01` (CE).
    fn numDaysFromCe(): i32 {
        return _.naiveLocal().numDaysFromCe();
    }

    /// Return local hour (`0..=23`).
    fn hour(): u32 {
        return _.naiveLocal().hour();
    }

    /// Return local 12-hour clock `(is_pm, hour)`.
    fn hour12(): Hour12 {
        return _.naiveLocal().hour12();
    }

    /// Return local minute (`0..=59`).
    fn minute(): u32 {
        return _.naiveLocal().minute();
    }

    /// Return local second (`0..=59`).
    fn second(): u32 {
        return _.naiveLocal().second();
    }

    /// Return local nanosecond (`0..=1_999_999_999`).
    fn nanosecond(): u32 {
        return _.naiveLocal().nanosecond();
    }

    /// Return local seconds since midnight (`0..=86_399`).
    fn numSecondsFromMidnight(): u32 {
        return _.naiveLocal().numSecondsFromMidnight();
    }

    // --- Arithmetic ---

    /// Add a signed `TimeDelta` to `self`.
    fn checkedAddSigned(rhs: TimeDelta): DateTime? {
        if (next_utc := _.utc_dt.checkedAddSigned(rhs)) {
            return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
        }
        return null;
    }

    /// Subtract a signed `TimeDelta` from `self`.
    fn checkedSubSigned(rhs: TimeDelta): DateTime? {
        if (next_utc := _.utc_dt.checkedSubSigned(rhs)) {
            return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
        }
        return null;
    }

    /// Add calendar `Days` to `self`.
    fn checkedAddDays(days_delta: Days): DateTime? {
        if (next_utc := _.utc_dt.checkedAddDays(days_delta)) {
            return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
        }
        return null;
    }

    /// Subtract calendar `Days` from `self`.
    fn checkedSubDays(days_delta: Days): DateTime? {
        if (next_utc := _.utc_dt.checkedSubDays(days_delta)) {
            return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
        }
        return null;
    }

    /// Add calendar `Months` to `self`.
    fn checkedAddMonths(months_delta: Months): DateTime? {
        if (next_loc := _.naiveLocal().checkedAddMonths(months_delta)) {
            const delta = TimeDelta{ secs: @as(i64, _.tz_offset.local_minus_utc), nanos: 0 };
            if (next_utc := next_loc.checkedSubSigned(delta)) {
                return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
            }
        }
        return null;
    }

    /// Subtract calendar `Months` from `self`.
    fn checkedSubMonths(months_delta: Months): DateTime? {
        if (next_loc := _.naiveLocal().checkedSubMonths(months_delta)) {
            const delta = TimeDelta{ secs: @as(i64, _.tz_offset.local_minus_utc), nanos: 0 };
            if (next_utc := next_loc.checkedSubSigned(delta)) {
                return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
            }
        }
        return null;
    }

    /// Return the signed `TimeDelta` from `rhs` to `self` (`self - rhs`).
    fn signedDurationSince(rhs: DateTime): TimeDelta {
        return _.utc_dt.signedDurationSince(rhs.utc_dt);
    }

    /// Return full calendar years elapsed since `base`, or `null` if `base > self`.
    fn yearsSince(base: DateTime): u32? {
        return _.dateNaive().yearsSince(base.dateNaive());
    }

    // --- SubsecRound & DurationRound ---

    /// Round subseconds to `digits` decimal places.
    fn roundSubsecs(digits: u16): DateTime {
        return DateTime{ utc_dt: _.utc_dt.roundSubsecs(digits), tz_offset: _.tz_offset };
    }

    /// Truncate subseconds to `digits` decimal places.
    fn truncSubsecs(digits: u16): DateTime {
        return DateTime{ utc_dt: _.utc_dt.truncSubsecs(digits), tz_offset: _.tz_offset };
    }

    /// Round to nearest multiple of `duration`.
    fn durationRound(duration: TimeDelta): DateTime ! RoundingError {
        const next_utc = _.utc_dt.durationRound(duration)?;
        return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
    }

    /// Truncate downward to multiple of `duration`.
    fn durationTrunc(duration: TimeDelta): DateTime ! RoundingError {
        const next_utc = _.utc_dt.durationTrunc(duration)?;
        return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
    }

    /// Round upward to next multiple of `duration`.
    fn durationRoundUp(duration: TimeDelta): DateTime ! RoundingError {
        const next_utc = _.utc_dt.durationRoundUp(duration)?;
        return DateTime{ utc_dt: next_utc, tz_offset: _.tz_offset };
    }

    // --- Comparison ---

    /// Compare two `DateTime` instants by UTC timeline (`-1`, `0`, `1`).
    fn cmp(other: DateTime): i32 {
        return _.utc_dt.cmp(other.utc_dt);
    }

    /// Check instant equality with another `DateTime` (independent of timezone offset).
    fn eql(other: DateTime): bool {
        return _.utc_dt.eql(other.utc_dt);
    }

    // --- RFC 3339 & RFC 2822 Formatting / Parsing ---

    /// Format as RFC 3339 with configurable `SecondsFormat` and `use_z` flag.
    fn toRfc3339Opts(out: []u8, form: SecondsFormat, use_z: bool): ([]const u8)? {
        const loc = _.naiveLocal();
        if (d_slice := loc.date().formatIso(out)) {
            let pos = d_slice.len;
            if (out.len < pos + 9) return null;
            out[pos] = 'T';
            pos += 1;
            const h = loc.hour();
            const m = loc.minute();
            let s = loc.second();
            let frac = loc.nanosecond();
            if (frac >= 1_000_000_000) {
                s += 1;
                frac -= 1_000_000_000;
            }
            out[pos] = @intCast('0' + (h / 10) % 10);
            out[pos + 1] = @intCast('0' + h % 10);
            out[pos + 2] = ':';
            out[pos + 3] = @intCast('0' + (m / 10) % 10);
            out[pos + 4] = @intCast('0' + m % 10);
            out[pos + 5] = ':';
            out[pos + 6] = @intCast('0' + (s / 10) % 10);
            out[pos + 7] = @intCast('0' + s % 10);
            pos += 8;

            let frac_digits: usize = match (form) {
                .Secs => 0,
                .Millis => 3,
                .Micros => 6,
                .Nanos => 9,
                .AutoSi => {
                    if (frac == 0) {
                        if (off_s := _.tz_offset.formatIso(out[pos..], use_z)) {
                            return out[0..(pos + off_s.len)];
                        }
                        return null;
                    } else if (frac % 1_000_000 == 0) {
                        return _.writeFracAndOffset(out, pos, frac / 1_000_000, 3, use_z);
                    } else if (frac % 1_000 == 0) {
                        return _.writeFracAndOffset(out, pos, frac / 1_000, 6, use_z);
                    } else {
                        return _.writeFracAndOffset(out, pos, frac, 9, use_z);
                    }
                },
            };
            if (frac_digits == 3) {
                return _.writeFracAndOffset(out, pos, frac / 1_000_000, 3, use_z);
            } else if (frac_digits == 6) {
                return _.writeFracAndOffset(out, pos, frac / 1_000, 6, use_z);
            } else if (frac_digits == 9) {
                return _.writeFracAndOffset(out, pos, frac, 9, use_z);
            }
            if (off_s := _.tz_offset.formatIso(out[pos..], use_z)) {
                return out[0..(pos + off_s.len)];
            }
        }
        return null;
    }

    fn writeFracAndOffset(out: []u8, pos_in: usize, val_in: u32, digits: usize, use_z: bool): ([]const u8)? {
        if (out.len < pos_in + 1 + digits) return null;
        out[pos_in] = '.';
        let pos = pos_in + 1;
        let val = val_in;
        let i = digits;
        while (i > 0) {
            i -= 1;
            out[pos + i] = @intCast('0' + val % 10);
            val /= 10;
        }
        pos += digits;
        if (off_s := _.tz_offset.formatIso(out[pos..], use_z)) {
            return out[0..(pos + off_s.len)];
        }
        return null;
    }

    /// Format as RFC 3339 using `SecondsFormat.AutoSi` and `+00:00` (or `Z` for UTC).
    fn toRfc3339(out: []u8): ([]const u8)? {
        return _.toRfc3339Opts(out, .AutoSi, true);
    }

    /// Format as RFC 2822 (`"Tue, 01 Jul 2003 10:52:37 +0200"`) into `out`.
    fn toRfc2822(out: []u8): ([]const u8)? {
        if (out.len < 31) return null;
        const loc = _.naiveLocal();
        const wd_str = weekdayShortName(loc.weekday());
        out[0] = wd_str[0];
        out[1] = wd_str[1];
        out[2] = wd_str[2];
        out[3] = ',';
        out[4] = ' ';
        const d = loc.day();
        out[5] = @intCast('0' + (d / 10) % 10);
        out[6] = @intCast('0' + d % 10);
        out[7] = ' ';
        out[8] = 'J';
        out[9] = 'a';
        out[10] = 'n';
        if (me := monthFromU32(loc.month())) {
            const ms = monthShortName(me);
            out[8] = ms[0];
            out[9] = ms[1];
            out[10] = ms[2];
        }
        out[11] = ' ';
        const y_abs: u32 = @intCast(if (loc.year() < 0) -loc.year() else loc.year());
        out[12] = @intCast('0' + (y_abs / 1000) % 10);
        out[13] = @intCast('0' + (y_abs / 100) % 10);
        out[14] = @intCast('0' + (y_abs / 10) % 10);
        out[15] = @intCast('0' + y_abs % 10);
        out[16] = ' ';
        const h = loc.hour();
        const mi = loc.minute();
        const s = loc.second();
        out[17] = @intCast('0' + (h / 10) % 10);
        out[18] = @intCast('0' + h % 10);
        out[19] = ':';
        out[20] = @intCast('0' + (mi / 10) % 10);
        out[21] = @intCast('0' + mi % 10);
        out[22] = ':';
        out[23] = @intCast('0' + (s / 10) % 10);
        out[24] = @intCast('0' + s % 10);
        out[25] = ' ';
        const off_s = _.tz_offset.local_minus_utc;
        const neg = off_s < 0;
        const abs_off: u32 = @intCast(if (neg) -off_s else off_s);
        const oh = abs_off / 3_600;
        const om = (abs_off / 60) % 60;
        out[26] = if (neg) '-' else '+';
        out[27] = @intCast('0' + (oh / 10) % 10);
        out[28] = @intCast('0' + oh % 10);
        out[29] = @intCast('0' + (om / 10) % 10);
        out[30] = @intCast('0' + om % 10);
        return out[0..31];
    }

    /// Parse an RFC 3339 timestamp (`YYYY-MM-DDTHH:MM:SS[.fff](Z|±HH:MM)`) into a `DateTime`.
    static fn parseFromRfc3339(s: []const u8): DateTime? {
        if (s.len < 20) return null;
        // Locate timezone suffix starting from the right
        let tz_pos: usize = s.len;
        if (s[s.len - 1] == 'Z' || s[s.len - 1] == 'z') {
            tz_pos = s.len - 1;
        } else {
            let i: usize = s.len;
            while (i > 10) {
                i -= 1;
                if (s[i] == '+' || s[i] == '-') {
                    tz_pos = i;
                    break;
                }
            }
        }
        if (tz_pos >= s.len) return null;
        if (off := FixedOffset.parseIso(s[tz_pos..])) {
            if (local_dt := NaiveDateTime.parseIso(s[0..tz_pos])) {
                const delta = TimeDelta{ secs: @as(i64, off.local_minus_utc), nanos: 0 };
                if (utc_dt := local_dt.checkedSubSigned(delta)) {
                    return DateTime{ utc_dt: utc_dt, tz_offset: off };
                }
            }
        }
        return null;
    }
}

impl Datelike for DateTime {
    fn year(): i32 {
        return _.year();
    }
    fn yearCe(): YearCe {
        return _.yearCe();
    }
    fn month(): u32 {
        return _.month();
    }
    fn month0(): u32 {
        return _.month0();
    }
    fn day(): u32 {
        return _.day();
    }
    fn day0(): u32 {
        return _.day0();
    }
    fn ordinal(): u32 {
        return _.ordinal();
    }
    fn ordinal0(): u32 {
        return _.ordinal0();
    }
    fn weekday(): Weekday {
        return _.weekday();
    }
    fn isoWeek(): IsoWeek {
        return _.isoWeek();
    }
    fn numDaysFromCe(): i32 {
        return _.numDaysFromCe();
    }
}

impl Timelike for DateTime {
    fn hour(): u32 {
        return _.hour();
    }
    fn hour12(): Hour12 {
        return _.hour12();
    }
    fn minute(): u32 {
        return _.minute();
    }
    fn second(): u32 {
        return _.second();
    }
    fn nanosecond(): u32 {
        return _.nanosecond();
    }
    fn numSecondsFromMidnight(): u32 {
        return _.numSecondsFromMidnight();
    }
}

impl SubsecRound for DateTime {
    fn roundSubsecs(digits: u16): DateTime {
        return _.roundSubsecs(digits);
    }
    fn truncSubsecs(digits: u16): DateTime {
        return _.truncSubsecs(digits);
    }
}

impl DurationRound for DateTime {
    fn durationRound(duration: TimeDelta): DateTime ! RoundingError {
        return _.durationRound(duration);
    }
    fn durationTrunc(duration: TimeDelta): DateTime ! RoundingError {
        return _.durationTrunc(duration);
    }
    fn durationRoundUp(duration: TimeDelta): DateTime ! RoundingError {
        return _.durationRoundUp(duration);
    }
}

// ============================================================================
// MappedLocalTime (mirrors chrono/src/offset/mod.rs)
// ============================================================================

/// Result of converting a local `NaiveDateTime` into a timezone-aware `DateTime`,
/// handling unambiguous, ambiguous (DST fall-back), and non-existent (DST spring-forward) times.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MappedLocalTime {
    /// Classification of the mapping result.
    kind: MappedLocalTimeKind = .None,
    /// Primary (or earliest) resolved `DateTime`.
    first: DateTime = DateTime.unixEpoch(),
    /// Latest resolved `DateTime` (valid when `kind == .Ambiguous`).
    second: DateTime = DateTime.unixEpoch(),

    /// Construct an unambiguous single mapping.
    static fn single(dt: DateTime): MappedLocalTime {
        return MappedLocalTime{ kind: .Single, first: dt, second: dt };
    }

    /// Construct an ambiguous mapping with `early` and `late` candidates.
    static fn ambiguous(early: DateTime, late: DateTime): MappedLocalTime {
        return MappedLocalTime{ kind: .Ambiguous, first: early, second: late };
    }

    /// Construct an empty (non-existent) mapping.
    static fn none(): MappedLocalTime {
        return MappedLocalTime{ kind: .None, first: DateTime.unixEpoch(), second: DateTime.unixEpoch() };
    }

    /// Return the single mapped `DateTime` if unambiguous, otherwise `null`.
    fn singleOpt(): DateTime? {
        if (_.kind == .Single) return _.first;
        return null;
    }

    /// Return the earliest valid `DateTime` (`Single` or `Ambiguous.first`), or `null` for `None`.
    fn earliest(): DateTime? {
        if (_.kind == .None) return null;
        return _.first;
    }

    /// Return the latest valid `DateTime` (`Single` or `Ambiguous.second`), or `null` for `None`.
    fn latest(): DateTime? {
        if (_.kind == .None) return null;
        if (_.kind == .Ambiguous) return _.second;
        return _.first;
    }

    /// Return `true` if mapping is unambiguous.
    fn isSingle(): bool {
        return _.kind == .Single;
    }

    /// Return `true` if mapping is ambiguous.
    fn isAmbiguous(): bool {
        return _.kind == .Ambiguous;
    }

    /// Return `true` if local time does not exist in the target timezone.
    fn isNone(): bool {
        return _.kind == .None;
    }
}

// ============================================================================
// Utc & Local TimeZones (mirrors chrono/src/offset/utc.rs & local/mod.rs)
// ============================================================================

/// The Coordinated Universal Time (`UTC`) timezone, mirroring `chrono::Utc`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utc {
    /// Construct a `Utc` timezone token.
    static fn new(): Utc {
        return Utc{};
    }

    /// Construct a UTC `DateTime` from calendar `(year, month, day, hour, minute, second)`.
    static fn withYmdAndHms(y: i32, m: u32, d: u32, h: u32, mi: u32, s: u32): MappedLocalTime {
        if (ndt := NaiveDateTime.fromYmdHmsOpt(y, m, d, h, mi, s)) {
            return MappedLocalTime.single(DateTime.fromNaiveUtcAndOffset(ndt, FixedOffset.utc()));
        }
        return MappedLocalTime.none();
    }

    /// Construct a UTC `DateTime` from Unix timestamp seconds and subsecond nanoseconds.
    static fn timestampOpt(secs: i64, nsecs: u32): MappedLocalTime {
        if (dt := DateTime.fromTimestamp(secs, nsecs)) {
            return MappedLocalTime.single(dt);
        }
        return MappedLocalTime.none();
    }

    /// Map a UTC `NaiveDateTime` into a UTC `DateTime`.
    fn fromUtcDatetime(dt: NaiveDateTime): DateTime {
        return DateTime.fromNaiveUtcAndOffset(dt, FixedOffset.utc());
    }

    /// Map a local `NaiveDateTime` into a UTC `DateTime` (always unambiguous).
    fn fromLocalDatetime(dt: NaiveDateTime): MappedLocalTime {
        return MappedLocalTime.single(DateTime.fromNaiveUtcAndOffset(dt, FixedOffset.utc()));
    }
}

impl TimeZone for Utc {
    fn offsetSecsFromUtcTimestamp(utc_secs: i64): i32 {
        * = utc_secs;
        return 0;
    }
    fn offsetSecsFromLocalTimestamp(local_secs: i64): i32 {
        * = local_secs;
        return 0;
    }
    fn tzName(): []const u8 {
        return "UTC";
    }
}

/// System local timezone wrapper mirroring `chrono::Local`.
///
/// Supports configurable local UTC offset seconds (defaulting to `0` / UTC in pure deterministic mode)
/// or backing by a parsed `TzInfo` transition table.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Local {
    /// Configured local UTC offset in seconds (`local - utc`).
    default_offset_secs: i32 = 0,

    /// Construct a `Local` timezone with the given UTC offset in seconds.
    static fn withOffsetSecs(secs: i32): Local {
        return Local{ default_offset_secs: secs };
    }

    /// Construct a `Local` `DateTime` from calendar `(year, month, day, hour, minute, second)`.
    fn withYmdAndHms(y: i32, m: u32, d: u32, h: u32, mi: u32, s: u32): MappedLocalTime {
        if (ndt := NaiveDateTime.fromYmdHmsOpt(y, m, d, h, mi, s)) {
            return _.fromLocalDatetime(ndt);
        }
        return MappedLocalTime.none();
    }

    /// Map a UTC `NaiveDateTime` to a `Local` `DateTime`.
    fn fromUtcDatetime(dt: NaiveDateTime): DateTime {
        let off = FixedOffset.utc();
        if (fo := FixedOffset.eastOpt(_.default_offset_secs)) {
            off = fo;
        }
        return DateTime.fromNaiveUtcAndOffset(dt, off);
    }

    /// Map a local `NaiveDateTime` to a `MappedLocalTime`.
    fn fromLocalDatetime(dt: NaiveDateTime): MappedLocalTime {
        let off = FixedOffset.utc();
        if (fo := FixedOffset.eastOpt(_.default_offset_secs)) {
            off = fo;
        }
        return off.fromLocalDatetime(dt);
    }
}

impl TimeZone for Local {
    fn offsetSecsFromUtcTimestamp(utc_secs: i64): i32 {
        * = utc_secs;
        return _.default_offset_secs;
    }
    fn offsetSecsFromLocalTimestamp(local_secs: i64): i32 {
        * = local_secs;
        return _.default_offset_secs;
    }
    fn tzName(): []const u8 {
        return "Local";
    }
}

// ============================================================================
// TZif / POSIX TzInfo (mirrors chrono/src/offset/local/tz_info/)
// ============================================================================

/// Error set for TZif binary parsing and timezone lookup.
pub err TzInfoError {
    /// Input buffer is too short or truncated.
    Truncated,
    /// Missing `"TZif"` magic header.
    InvalidMagic,
    /// Unsupported TZif format version.
    UnsupportedVersion,
    /// Transition or type count exceeds static table capacity.
    CapacityExceeded,
    /// Invalid local time type index in transition table.
    InvalidTypeIndex,
}

/// A single local time type record in a TZif file (`chrono::offset::local::tz_info::LocalTimeType`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TzLocalTimeType {
    /// Signed UTC offset in seconds (`local - utc`).
    ut_offset: i32 = 0,
    /// `true` if Daylight Saving Time is active.
    is_dst: bool = false,
    /// Index into abbreviation string table.
    abbr_idx: u8 = 0,
}

/// A single UTC transition instant in a TZif file (`chrono::offset::local::tz_info::Transition`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TzTransition {
    /// Unix timestamp in seconds when this transition takes effect.
    unix_leap_time: i64 = 0,
    /// Index into `TzInfo.types`.
    local_time_type_index: u8 = 0,
}

/// Parsed TZif timezone table with binary search transition lookup,
/// mirroring `chrono::offset::local::tz_info::TimeZone`.
@[Clone, Debug]
pub struct TzInfo {
    /// Parsed transitions sorted in ascending order of `unix_leap_time`.
    transitions: [TZINFO_MAX_TRANSITIONS]TzTransition = undefined,
    /// Number of valid entries in `transitions`.
    transition_count: usize = 0,
    /// Parsed local time types.
    types: [TZINFO_MAX_TYPES]TzLocalTimeType = undefined,
    /// Number of valid entries in `types`.
    type_count: usize = 0,
    /// TZif version byte (`0`, `'2'`, or `'3'`).
    version: u8 = 0,

    /// Construct an empty UTC-only `TzInfo`.
    static fn utc(): TzInfo {
        let info = TzInfo{
            transition_count: 0,
            type_count: 1,
            version: '2',
        };
        info.types[0] = TzLocalTimeType{ ut_offset: 0, is_dst: false, abbr_idx: 0 };
        return info;
    }

    /// Parse a TZif v1/v2/v3 binary payload (RFC 8536) into a `TzInfo` table.
    static fn parseTzif(data: []const u8): TzInfo ! TzInfoError {
        if (data.len < 44) return err.Truncated;
        if (data[0] != 'T' || data[1] != 'Z' || data[2] != 'i' || data[3] != 'f') {
            return err.InvalidMagic;
        }
        const ver = data[4];
        if (ver != 0 && ver != '2' && ver != '3') {
            return err.UnsupportedVersion;
        }
        const tzh_ttisutcnt = readBeU32(data, 20);
        const tzh_ttisstdcnt = readBeU32(data, 24);
        const tzh_leapcnt = readBeU32(data, 28);
        const tzh_timecnt = readBeU32(data, 32);
        const tzh_typecnt = readBeU32(data, 36);
        const tzh_charcnt = readBeU32(data, 40);

        if (tzh_timecnt > TZINFO_MAX_TRANSITIONS || tzh_typecnt > TZINFO_MAX_TYPES || tzh_typecnt == 0) {
            return err.CapacityExceeded;
        }

        const times_off: usize = 44;
        const type_idx_off = times_off + @as(usize, tzh_timecnt) * 4;
        const ttinfo_off = type_idx_off + @as(usize, tzh_timecnt);
        const min_v1_len = ttinfo_off + @as(usize, tzh_typecnt) * 6 + @as(usize, tzh_charcnt) + @as(usize, tzh_leapcnt) * 8 + @as(usize, tzh_ttisstdcnt) + @as(usize, tzh_ttisutcnt);
        if (data.len < min_v1_len) return err.Truncated;

        let info = TzInfo{
            transition_count: @as(usize, tzh_timecnt),
            type_count: @as(usize, tzh_typecnt),
            version: ver,
        };

        let i: usize = 0;
        while (i < info.transition_count) {
            const t32: i32 = @bitCast(readBeU32(data, times_off + i * 4));
            const tidx = data[type_idx_off + i];
            if (@as(usize, tidx) >= info.type_count) return err.InvalidTypeIndex;
            info.transitions[i] = TzTransition{
                unix_leap_time: @as(i64, t32),
                local_time_type_index: tidx,
            };
            i += 1;
        }

        let j: usize = 0;
        while (j < info.type_count) {
            const base = ttinfo_off + j * 6;
            const gmtoff: i32 = @bitCast(readBeU32(data, base));
            const isdst = data[base + 4] != 0;
            const abbrind = data[base + 5];
            info.types[j] = TzLocalTimeType{
                ut_offset: gmtoff,
                is_dst: isdst,
                abbr_idx: abbrind,
            };
            j += 1;
        }

        return info;
    }

    /// Look up the active `TzLocalTimeType` for a given UTC Unix timestamp via binary search.
    fn findLocalTimeType(unix_time: i64): TzLocalTimeType {
        if (_.type_count == 0) {
            return TzLocalTimeType{ ut_offset: 0, is_dst: false, abbr_idx: 0 };
        }
        if (_.transition_count == 0 || unix_time < _.transitions[0].unix_leap_time) {
            return _.types[0];
        }
        let lo: usize = 0;
        let hi: usize = _.transition_count;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.transitions[mid].unix_leap_time <= unix_time) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        const idx = @as(usize, _.transitions[lo].local_time_type_index);
        if (idx < _.type_count) return _.types[idx];
        return _.types[0];
    }

    /// Return the UTC offset in seconds for a given UTC Unix timestamp.
    fn offsetSecsAt(unix_time: i64): i32 {
        return _.findLocalTimeType(unix_time).ut_offset;
    }
}

fn readBeU32(buf: []const u8, off: usize): u32 {
    return (@as(u32, buf[off]) << 24) |
        (@as(u32, buf[off + 1]) << 16) |
        (@as(u32, buf[off + 2]) << 8) |
        @as(u32, buf[off + 3]);
}

/// Compile-time helper indicating `DateTime` clock support is active.
@cfg(FEATURE_CHRONO_NOW)
pub fn chronoNowEnabled(): bool {
    return true;
}
