// packages/gix-date/src/parse_relative.cp
// 1:1 port of gix-date@0.19.0 `parse/relative.rs`.

const std = @import("std");
import {
    CivilDate,
    CivilTime,
    DateError,
    ZonedDateTime,
    eqIgnoreAsciiCase,
    parseFixedDigitsI32,
    parseSignedI64,
    parseUnsignedI64,
} from "./civil.cp";
import {
    monthName,
    parseMeridian,
    weekdayPrefixIndex,
} from "./parse_git.cp";

/// Result of relative date parsing.
pub struct RelativeParseResult {
    pub matched: bool,
    pub value: ZonedDateTime?,
    pub err: DateError?,

    pub static fn unmatched(): RelativeParseResult {
        return RelativeParseResult { matched: false, value: null, err: null };
    }

    pub static fn ok(zdt: ZonedDateTime): RelativeParseResult {
        return RelativeParseResult { matched: true, value: zdt, err: null };
    }

    pub static fn fail(e: DateError): RelativeParseResult {
        return RelativeParseResult { matched: true, value: null, err: e };
    }
}

/// Allow ISO's end-of-day `24:00`, while rejecting other overflowing clocks.
pub struct Clock {
    pub hour: i8,
    pub minute: i8,
    pub second: i8,
    pub nanosecond: i32,

    pub static fn fromCivilTime(t: CivilTime): Clock {
        return Clock {
            hour: t.hour,
            minute: t.minute,
            second: t.second,
            nanosecond: t.nanosecond,
        };
    }

    pub static fn parseClock(input: []const u8): Clock? {
        let iter = std.mem.splitScalar(u8, input, ':');
        const h_str = iter.next() ?? return null;
        const m_str = iter.next() ?? return null;
        const s_opt = iter.next();
        if (iter.next() != null) return null;

        const h = parseFixedDigitsI32(h_str) ?? return null;
        const m = parseFixedDigitsI32(m_str) ?? return null;
        const s = if (s_str := s_opt) (parseFixedDigitsI32(s_str) ?? return null) else 0;

        if (h < 0 || h > 24 || m < 0 || m >= 60 || s < 0 || s >= 60) return null;
        if (h == 24 && (m != 0 || s != 0)) return null;
        return Clock {
            hour: @as(i8, @intCast(h)),
            minute: @as(i8, @intCast(m)),
            second: @as(i8, @intCast(s)),
            nanosecond: 0,
        };
    }

    pub fn durationSeconds(): i64 {
        return @as(i64, @intCast(_.hour)) * 3600 +
            @as(i64, @intCast(_.minute)) * 60 +
            @as(i64, @intCast(_.second));
    }

    pub fn eqlCivilTime(t: CivilTime): bool {
        return _.hour == t.hour &&
            _.minute == t.minute &&
            _.second == t.second &&
            _.nanosecond == t.nanosecond;
    }
}

/// How a relative unit is subtracted.
pub enum RelativeUnit {
    /// One unit is this many seconds, to be taken off the timestamp.
    Seconds(i64),
    /// One unit is this many months, to be taken off the year and month fields.
    Months(i64),
    /// The nth previous occurrence of this weekday, numbered from Sunday as zero.
    Weekday(i8),
}

struct ParsedUnit {
    period: []const u8,
    unit: RelativeUnit,
}

enum Operation {
    Number(i64),
    CountWord(i64),
    Month(i8),
    Unit { period: []const u8, unit: RelativeUnit },
    Time { clock: Clock, suffix: ([]const u8)? },
    NamedTime(i8),
    Meridian { is_pm: bool },
    Yesterday,
    Now,
    Today,
    Never,
}

struct RelativeFields {
    year: i16?,
    month: i8?,
    // Negative values are Git's unspecified day (-1) and pending previous day (-2).
    day: i8,
    clock: Clock,
    zoned: ZonedDateTime,

    pub static fn fromZoned(zdt: ZonedDateTime): RelativeFields {
        return RelativeFields {
            year: zdt.year(),
            month: zdt.month(),
            day: zdt.day(),
            clock: Clock.fromCivilTime(zdt.time()),
            zoned: zdt,
        };
    }

    /// Git flushes a pending number into the first calendar field it can fill.
    pub fn flushPending(*_, pending: *(i64?)): DateError? {
        const number = pending.* ?? return null;
        pending.* = null;

        if (_.day < 0 && number >= 1 && number < 32) {
            _.day = @as(i8, @intCast(number));
        } else if (_.month == null && number >= 1 && number < 13) {
            _.month = @as(i8, @intCast(number));
        } else if (_.year == null) {
            if (number >= 100 && number <= 9999) {
                _.year = @as(i16, @intCast(number));
            } else if (number >= 70 && number <= 99) {
                _.year = @as(i16, @intCast(number + 1900));
            } else if (number >= 1 && number <= 69) {
                _.year = @as(i16, @intCast(number + 2000));
            } else if (number == 0 && _.day > 0 && _.month != null) {
                _.year = 2000;
            } else {
                return DateError.validation("Number is not a supported calendar year");
            }
        } else {
            return DateError.validation("Unused number after complete calendar fields");
        }
        return null;
    }

    /// Validate explicit dates and resolve local clocks using the target timezone offset.
    pub fn normalize(day_in: i8): ZonedDateTime? {
        const month = _.month ?? _.zoned.month();
        const year: i16 = _.year ?? (_.zoned.year() - (if (month > _.zoned.month()) @as(i16, 1) else @as(i16, 0)));

        if (year == _.zoned.year() &&
            month == _.zoned.month() &&
            day_in == _.zoned.day() &&
            _.clock.eqlCivilTime(_.zoned.time()))
        {
            return _.zoned;
        }

        const first_of_month = CivilDate.new(year, month, 1) ?? return null;
        const clamped_day: i8 = if (_.day < 0)
            (if (day_in > first_of_month.daysInThisMonth()) first_of_month.daysInThisMonth() else day_in)
        else
            day_in;

        const base_date = CivilDate.new(year, month, clamped_day) ?? return null;
        const dt = base_date.at(0, 0, 0, 0).checkedAddSeconds(_.clock.durationSeconds()) ?? return null;
        return dt.toZonedDateTime(_.zoned.offsetSeconds());
    }

    /// Git defers a named clock's previous-day hint until normalization. A nonzero
    /// duration overrides that hint, so `noon 1 day ago` only goes back one day.
    pub fn update(seconds: i64): ZonedDateTime? {
        const day = if (_.day < 0) _.zoned.day() else _.day;
        let normalized = _.normalize(day) ?? return null;
        if (seconds == 0 && _.day < -1) {
            const prev_dt = normalized.datetime().checkedSubSeconds(24 * 3600) ?? return null;
            normalized = prev_dt.toZonedDateTime(normalized.offsetSeconds()) ?? return null;
        }
        const ts = std.math.sub(i64, normalized.timestampSeconds(), seconds) catch return null;
        return ZonedDateTime.fromTimestampAndOffset(ts, normalized.offsetSeconds());
    }
}

/// Parses relative dates and incomplete textual dates (e.g. `"2 minutes ago"`,
/// `"last Tuesday"`, `"noon yesterday"`, `"never"`, `"today"`, `"July 5th"`).
pub fn parseRelative(input: []const u8, now: ZonedDateTime?): RelativeParseResult {
    // Reject future "from now" expressions.
    if (containsFromNow(input)) {
        return RelativeParseResult.unmatched();
    }

    // Fast path for standalone named dates: never, now, yesterday.
    const named = parseNamed(input, now);
    if (named.matched) {
        return named;
    }

    // Reject rejected raw timestamps like `123456 +06000` so they aren't misread as calendar fields.
    if (looksLikeRejectedRaw(input)) {
        return RelativeParseResult.unmatched();
    }

    // Reject standalone numeric dates (3 separator-delimited digit groups).
    if (containsThreePartNumericDate(input)) {
        return RelativeParseResult.unmatched();
    }

    let ops: [64]Operation = undefined;
    const op_count = parseOperations(input, &ops) ?? return RelativeParseResult.unmatched();
    return applyOperations(now, ops[0..op_count]);
}

/// Fast path for standalone epoch and fixed-duration names (`never`, `now`, `yesterday`).
pub fn parseNamed(input: []const u8, now: ZonedDateTime?): RelativeParseResult {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    if (eqIgnoreAsciiCase(trimmed, "never")) {
        const off: i32 = if (n := now) n.offsetSeconds() else 0;
        return RelativeParseResult.ok(ZonedDateTime.unixEpochWithOffset(off));
    }
    if (eqIgnoreAsciiCase(trimmed, "now")) {
        return subtractDuration(now, 0);
    }
    if (eqIgnoreAsciiCase(trimmed, "yesterday")) {
        return subtractDuration(now, 24 * 3600);
    }
    return RelativeParseResult.unmatched();
}

/// A count spelled with one of `zero`..`ten` or `last`.
pub fn countWord(input: []const u8): i64? {
    const names: [11][]const u8 = [
        "zero", "one", "two", "three", "four", "five",
        "six", "seven", "eight", "nine", "ten",
    ];
    let idx: usize = 0;
    while (idx < names.len) {
        if (eqIgnoreAsciiCase(input, names[idx])) {
            return @as(i64, @intCast(idx));
        }
        idx += 1;
    }
    if (eqIgnoreAsciiCase(input, "last")) return 1;
    return null;
}

/// Classify a period word into a `RelativeUnit` (weekdays or duration units).
fn parseUnit(period_raw: []const u8): ParsedUnit? {
    if (wd := weekdayPrefixIndex(period_raw)) {
        return ParsedUnit {
            period: period_raw,
            unit: RelativeUnit.Weekday(@as(i8, @intCast(wd))),
        };
    }
    let period = period_raw;
    if (period.len > 1 && (period[period.len - 1] == 's' || period[period.len - 1] == 'S')) {
        period = period[0 .. period.len - 1];
    }
    if (eqIgnoreAsciiCase(period, "second")) {
        return ParsedUnit { period: period, unit: RelativeUnit.Seconds(1) };
    }
    if (eqIgnoreAsciiCase(period, "minute")) {
        return ParsedUnit { period: period, unit: RelativeUnit.Seconds(60) };
    }
    if (eqIgnoreAsciiCase(period, "hour")) {
        return ParsedUnit { period: period, unit: RelativeUnit.Seconds(3600) };
    }
    if (eqIgnoreAsciiCase(period, "day")) {
        return ParsedUnit { period: period, unit: RelativeUnit.Seconds(24 * 3600) };
    }
    if (eqIgnoreAsciiCase(period, "week")) {
        return ParsedUnit { period: period, unit: RelativeUnit.Seconds(7 * 24 * 3600) };
    }
    if (eqIgnoreAsciiCase(period, "month")) {
        return ParsedUnit { period: period, unit: RelativeUnit.Months(1) };
    }
    if (eqIgnoreAsciiCase(period, "year")) {
        return ParsedUnit { period: period, unit: RelativeUnit.Months(12) };
    }
    return null;
}

/// Tokenizes relative date expressions, preserving clock punctuation (`HH:MM:SS.frac`)
/// while separating adjacent counts and words (`2days3hours`).
fn tokenizeRelative(input: []const u8, out: [][]const u8): usize {
    let count: usize = 0;
    let rest = input;
    while (rest.len > 0 && count < out.len) {
        let start: usize = 0;
        while (start < rest.len && !std.ascii.isAlphanumeric(rest[start])) {
            start += 1;
        }
        if (start >= rest.len) break;
        rest = rest[start..rest.len];

        let end: usize = 0;
        if (std.ascii.isDigit(rest[0])) {
            while (end < rest.len && std.ascii.isDigit(rest[end])) {
                end += 1;
            }
            const digits_end = end;
            while (end < rest.len && rest[end] == ':') {
                end += 1;
                while (end < rest.len && std.ascii.isDigit(rest[end])) {
                    end += 1;
                }
            }
            if (end > digits_end && end + 1 < rest.len && rest[end] == '.' && std.ascii.isDigit(rest[end + 1])) {
                end += 1;
                while (end < rest.len && std.ascii.isDigit(rest[end])) {
                    end += 1;
                }
            }
        } else {
            while (end < rest.len && std.ascii.isAlphabetic(rest[end])) {
                end += 1;
            }
        }

        out[count] = rest[0..end];
        count += 1;
        rest = rest[end..rest.len];
    }
    return count;
}

/// Parse relative units and clock adjustments in input order.
fn parseOperations(input: []const u8, out_ops: []Operation): usize? {
    let toks: [64][]const u8 = undefined;
    const tok_count = tokenizeRelative(input, &toks);

    let op_count: usize = 0;
    let touched = false;
    let i: usize = 0;
    while (i < tok_count) {
        const word = toks[i];
        const next_opt: ([]const u8)? = if (i + 1 < tok_count) toks[i + 1] else null;
        i += 1;

        if (op_count >= out_ops.len) return null;

        if (std.mem.indexOfScalar(u8, word, ':') != null) {
            let clk_str = word;
            let suffix: ([]const u8)? = null;
            if (dot := std.mem.indexOfScalar(u8, word, '.')) {
                clk_str = word[0..dot];
                suffix = word[dot + 1 .. word.len];
            }
            const clock = Clock.parseClock(clk_str) ?? return null;
            if (nxt := next_opt) {
                if (parseMeridian(nxt) != null && (clock.hour < 1 || clock.hour > 12)) {
                    return null;
                }
            }
            let keep_suffix: ([]const u8)? = null;
            if (suf := suffix) {
                if (nxt := next_opt) {
                    if (parseUnit(nxt) != null) {
                        keep_suffix = suf;
                    }
                }
            }
            out_ops[op_count] = Operation.Time { clock: clock, suffix: keep_suffix };
            op_count += 1;
            touched = true;
        } else if (std.ascii.isDigit(word[0])) {
            const num = parseUnsignedI64(word) ?? return null;
            out_ops[op_count] = Operation.Number(num);
            op_count += 1;
            touched = true;
        } else if (mo := monthName(word)) {
            out_ops[op_count] = Operation.Month(mo);
            op_count += 1;
            touched = true;
        } else if (eqIgnoreAsciiCase(word, "noon")) {
            out_ops[op_count] = Operation.NamedTime(12);
            op_count += 1;
            touched = true;
        } else if (eqIgnoreAsciiCase(word, "midnight")) {
            out_ops[op_count] = Operation.NamedTime(0);
            op_count += 1;
            touched = true;
        } else if (eqIgnoreAsciiCase(word, "tea")) {
            out_ops[op_count] = Operation.NamedTime(17);
            op_count += 1;
            touched = true;
        } else if (eqIgnoreAsciiCase(word, "yesterday")) {
            out_ops[op_count] = Operation.Yesterday;
            op_count += 1;
            touched = true;
        } else if (eqIgnoreAsciiCase(word, "now")) {
            out_ops[op_count] = Operation.Now;
            op_count += 1;
            touched = true;
        } else if (eqIgnoreAsciiCase(word, "today")) {
            out_ops[op_count] = Operation.Today;
            op_count += 1;
            touched = true;
        } else if (eqIgnoreAsciiCase(word, "never")) {
            out_ops[op_count] = Operation.Never;
            op_count += 1;
            touched = true;
        } else if (is_pm := parseMeridian(word)) {
            out_ops[op_count] = Operation.Meridian { is_pm: is_pm };
            op_count += 1;
            touched = true;
        } else if (cnt := countWord(word)) {
            out_ops[op_count] = Operation.CountWord(cnt);
            op_count += 1;
            touched = true;
        } else if (pu := parseUnit(word)) {
            out_ops[op_count] = Operation.Unit { period: pu.period, unit: pu.unit };
            op_count += 1;
        }
    }

    if (!touched) return null;
    return op_count;
}

/// Apply parsed relative operations to `now` in input order, like Git's `approxidate()`.
fn applyOperations(now_opt: ZonedDateTime?, operations: []const Operation): RelativeParseResult {
    const now = now_opt ?? return RelativeParseResult.fail(DateError.validation("Missing current time"));
    let fields = RelativeFields.fromZoned(now);
    fields.year = null;
    fields.month = null;
    fields.day = -1;

    let pending: i64? = null;
    let explicit_clock = false;

    for (op of operations) {
        switch (op) {
            .Number(count) => {
                if (e := fields.flushPending(&pending)) return RelativeParseResult.fail(e);
                pending = count;
            },
            .Month(mo) => {
                fields.month = mo;
                fields.day = -1;
            },
            .CountWord(count) => {
                if (pending == null) {
                    pending = count;
                }
            },
            .Time(t) => {
                if (e := fields.flushPending(&pending)) return RelativeParseResult.fail(e);
                fields.clock = t.clock;
                if (fields.day == -2) fields.day = -1;
                explicit_clock = true;
                if (suf := t.suffix) {
                    const parsed_suf = parseUnsignedI64(suf) ?? return RelativeParseResult.fail(
                        DateError.validation("Relative clock count is out of range"),
                    );
                    pending = parsed_suf;
                } else {
                    pending = null;
                }
            },
            .NamedTime(hour) => {
                explicit_clock = true;
                if (e := fields.flushPending(&pending)) return RelativeParseResult.fail(e);
                if (fields.day < 0 && fields.clock.hour < hour) {
                    fields.day = -2;
                }
                fields.clock = Clock { hour: hour, minute: 0, second: 0, nanosecond: 0 };
            },
            .Meridian(m) => {
                if (hour := pending) {
                    pending = null;
                    if (hour < 1 || hour > 12) {
                        return RelativeParseResult.fail(DateError.validation("AM/PM hours must lie in 1..=12"));
                    }
                    if (fields.day == -2) fields.day = -1;
                    fields.clock = Clock {
                        hour: @as(i8, @intCast(@mod(hour, 12))),
                        minute: 0,
                        second: 0,
                        nanosecond: 0,
                    };
                }
                explicit_clock = true;
                fields.clock.hour = @as(i8, @intCast(@mod(@as(i32, @intCast(fields.clock.hour)), 12) + (if (m.is_pm) @as(i32, 12) else @as(i32, 0))));
            },
            .Yesterday => {
                pending = null;
                const updated = fields.update(24 * 3600) ?? return RelativeParseResult.fail(
                    DateError.validation("Relative date is out of range"),
                );
                fields = RelativeFields.fromZoned(updated);
            },
            .Now => {
                pending = null;
                const updated = fields.update(0) ?? return RelativeParseResult.fail(
                    DateError.validation("Relative date is out of range"),
                );
                fields = RelativeFields.fromZoned(updated);
            },
            .Today => {
                pending = null;
                if (fields.day == -2) fields.day = -1;
                if (!explicit_clock) {
                    fields.clock = Clock { hour: 0, minute: 0, second: 0, nanosecond: 0 };
                }
                const updated = fields.update(0) ?? return RelativeParseResult.fail(
                    DateError.validation("Relative date is out of range"),
                );
                fields = RelativeFields.fromZoned(updated);
            },
            .Never => {
                pending = null;
                explicit_clock = false;
                fields = RelativeFields.fromZoned(ZonedDateTime.unixEpochWithOffset(fields.zoned.offsetSeconds()));
            },
            .Unit(u) => {
                const count = pending ?? 0;
                pending = null;
                if (count == 0) continue;
                if (fields.day == -2) fields.day = -1;

                switch (u.unit) {
                    .Seconds(factor) => {
                        const secs = std.math.mul(i64, count, factor) catch return RelativeParseResult.fail(
                            DateError.validation("Relative span overflow"),
                        );
                        const updated = fields.update(secs) ?? return RelativeParseResult.fail(
                            DateError.validation("Relative date is out of range"),
                        );
                        fields = RelativeFields.fromZoned(updated);
                    },
                    .Weekday(target_wd) => {
                        const base = fields.update(0) ?? return RelativeParseResult.fail(
                            DateError.validation("Relative date is out of range"),
                        );
                        fields = RelativeFields.fromZoned(base);
                        const cur_wd: i64 = @as(i64, @intCast(fields.zoned.weekdaySundayZero()));
                        const tgt_wd: i64 = @as(i64, @intCast(target_wd));
                        const days = @mod(cur_wd - tgt_wd - 1, 7) + 1;
                        const weeks = std.math.sub(i64, count, 1) catch return RelativeParseResult.fail(
                            DateError.validation("Weekday count underflow"),
                        );
                        const w_days = std.math.mul(i64, weeks, 7) catch return RelativeParseResult.fail(
                            DateError.validation("Weekday span overflow"),
                        );
                        const total_days = std.math.add(i64, w_days, days) catch return RelativeParseResult.fail(
                            DateError.validation("Weekday span overflow"),
                        );
                        const total_secs = std.math.mul(i64, total_days, 86400) catch return RelativeParseResult.fail(
                            DateError.validation("Weekday span overflow"),
                        );
                        const dt = fields.zoned.datetime().checkedSubSeconds(total_secs) ?? return RelativeParseResult.fail(
                            DateError.validation("Weekday date out of range"),
                        );
                        const zoned = dt.toZonedDateTime(fields.zoned.offsetSeconds()) ?? return RelativeParseResult.fail(
                            DateError.validation("Weekday timezone conversion failed"),
                        );
                        fields = RelativeFields.fromZoned(zoned);
                    },
                    .Months(factor) => {
                        const months = std.math.mul(i64, count, factor) catch return RelativeParseResult.fail(
                            DateError.validation("Month span overflow"),
                        );
                        const base = fields.update(0) ?? return RelativeParseResult.fail(
                            DateError.validation("Relative date is out of range"),
                        );
                        fields = RelativeFields.fromZoned(base);
                        const dt = fields.zoned.datetime().checkedSubMonths(months) ?? return RelativeParseResult.fail(
                            DateError.validation("Month subtraction out of range"),
                        );
                        const zoned = dt.toZonedDateTime(fields.zoned.offsetSeconds()) ?? return RelativeParseResult.fail(
                            DateError.validation("Month timezone conversion failed"),
                        );
                        fields = RelativeFields.fromZoned(zoned);
                    },
                }
            },
        }
    }

    if (e := fields.flushPending(&pending)) return RelativeParseResult.fail(e);
    const final_zdt = fields.update(0) ?? return RelativeParseResult.fail(
        DateError.validation("Relative date is out of range"),
    );
    return RelativeParseResult.ok(final_zdt);
}

fn subtractDuration(now_opt: ZonedDateTime?, duration_seconds: i64): RelativeParseResult {
    const now = now_opt ?? return RelativeParseResult.fail(DateError.validation("Missing current time"));
    const ts = std.math.sub(i64, now.timestampSeconds(), duration_seconds) catch return RelativeParseResult.fail(
        DateError.validation("Failed to subtract duration"),
    );
    const zdt = ZonedDateTime.fromTimestampAndOffset(ts, now.offsetSeconds()) ?? return RelativeParseResult.fail(
        DateError.validation("Resulting timestamp is out of range"),
    );
    return RelativeParseResult.ok(zdt);
}

fn containsFromNow(input: []const u8): bool {
    let prev_was_from = false;
    let i: usize = 0;
    while (i < input.len) {
        while (i < input.len && !std.ascii.isAlphanumeric(input[i])) {
            i += 1;
        }
        const start = i;
        while (i < input.len && std.ascii.isAlphanumeric(input[i])) {
            i += 1;
        }
        if (i > start) {
            const word = input[start..i];
            if (prev_was_from && eqIgnoreAsciiCase(word, "now")) {
                return true;
            }
            prev_was_from = eqIgnoreAsciiCase(word, "from");
        }
    }
    return false;
}

fn looksLikeRejectedRaw(input: []const u8): bool {
    let iter = std.mem.tokenizeAny(u8, input, " \t\r\n");
    const first = iter.next() ?? return false;
    const second = iter.next() ?? return false;
    if (iter.next() != null) return false;

    const first_clean = std.mem.trimStart(u8, first, "@");
    if (parseSignedI64(first_clean) == null) return false;
    if (second.len < 2) return false;
    if (second[0] != '+' && second[0] != '-') return false;
    return std.ascii.isDigit(second[1]);
}

fn containsThreePartNumericDate(input: []const u8): bool {
    let iter = std.mem.tokenizeAny(u8, input, " \t\r\n");
    while (word := iter.next()) {
        let end: usize = 0;
        while (end < word.len && (std.ascii.isDigit(word[end]) || word[end] == '.' || word[end] == '/' || word[end] == '-')) {
            end += 1;
        }
        if (end == 0) continue;
        const prefix = word[0..end];
        let parts = std.mem.splitAny(u8, prefix, "./-");
        let valid_parts: usize = 0;
        while (valid_parts < 3) {
            const part = parts.next() ?? break;
            if (part.len == 0) break;
            let all_digits = true;
            for (b of part) {
                if (!std.ascii.isDigit(b)) {
                    all_digits = false;
                    break;
                }
            }
            if (!all_digits) break;
            valid_parts += 1;
        }
        if (valid_parts == 3) return true;
    }
    return false;
}
