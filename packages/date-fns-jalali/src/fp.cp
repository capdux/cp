// Functional (data-last / pipeline) Jalali date APIs mirroring `date-fns-jalali/fp/*`.
// Provides data-last wrappers (options/amount first, `DateTime` last) and composable `DateOp` /
// `DatePipeline` / `DatePredicate` combinators for declarative date transformation pipelines.

const std = @import("std");
import {
    DateTime,
    Duration,
    Interval,
    WeekOptions,
    RoundingOptions,
    OverlapOptions,
    NearestOptions,
    LocaleCode,
    isValid,
    invalidDate,
    toDate,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
    getISODay,
    getDayOfYear,
    getDaysInMonth,
    getDaysInYear,
    getDecade,
    getQuarter,
    getHours,
    getMinutes,
    getSeconds,
    getMilliseconds,
    getTime,
    getUnixTime,
    getWeek,
    getWeekOfMonth,
    getWeeksInMonth,
    getWeekYear,
    getISOWeek,
    getISOWeeksInYear,
    getISOWeekYear,
    getOverlappingDaysInIntervals,
} from "./getters.cp";
import {
    SetValues,
    set,
    setYear,
    setMonth,
    setDate,
    setDay,
    setISODay,
    setDayOfYear,
    setHours,
    setMinutes,
    setSeconds,
    setMilliseconds,
    setQuarter,
    setWeek,
    setWeekYear,
    setISOWeek,
    setISOWeekYear,
} from "./setters.cp";
import {
    add,
    addMilliseconds,
    addSeconds,
    addMinutes,
    addHours,
    addDays,
    addBusinessDays,
    addWeeks,
    addMonths,
    addQuarters,
    addYears,
    addISOWeekYears,
    sub,
    subMilliseconds,
    subSeconds,
    subMinutes,
    subHours,
    subDays,
    subBusinessDays,
    subWeeks,
    subMonths,
    subQuarters,
    subYears,
    subISOWeekYears,
} from "./arithmetic.cp";
import {
    startOfSecond,
    startOfMinute,
    startOfHour,
    startOfDay,
    startOfWeek,
    startOfISOWeek,
    startOfMonth,
    startOfQuarter,
    startOfYear,
    startOfDecade,
    startOfWeekYear,
    startOfISOWeekYear,
    endOfSecond,
    endOfMinute,
    endOfHour,
    endOfDay,
    endOfWeek,
    endOfISOWeek,
    endOfMonth,
    endOfQuarter,
    endOfYear,
    endOfDecade,
    endOfWeekYear,
    endOfISOWeekYear,
    lastDayOfWeek,
    lastDayOfISOWeek,
    lastDayOfMonth,
    lastDayOfQuarter,
    lastDayOfYear,
    lastDayOfDecade,
    lastDayOfISOWeekYear,
    nextDay,
    previousDay,
    roundToNearestMinutes,
    roundToNearestHours,
    clamp,
    closestTo,
    closestIndexTo,
    compareAsc,
    compareDesc,
} from "./boundaries.cp";
import {
    differenceInMilliseconds,
    differenceInSeconds,
    differenceInMinutes,
    differenceInHours,
    differenceInDays,
    differenceInBusinessDays,
    differenceInWeeks,
    differenceInMonths,
    differenceInQuarters,
    differenceInYears,
    differenceInISOWeekYears,
    differenceInCalendarDays,
    differenceInCalendarWeeks,
    differenceInCalendarISOWeeks,
    differenceInCalendarISOWeekYears,
    differenceInCalendarMonths,
    differenceInCalendarQuarters,
    differenceInCalendarYears,
} from "./differences.cp";
import {
    isAfter,
    isBefore,
    isEqual,
    isSameSecond,
    isSameMinute,
    isSameHour,
    isSameDay,
    isSameWeek,
    isSameISOWeek,
    isSameISOWeekYear,
    isSameMonth,
    isSameQuarter,
    isSameYear,
    isLeapYear,
    isWeekend,
    isFirstDayOfMonth,
    isLastDayOfMonth,
    isWithinInterval,
    areIntervalsOverlapping,
} from "./predicates.cp";

// ============================================================================
// Data-Last FP Arithmetic Wrappers (`date-fns-jalali/fp/add*`, `sub*`)
// ============================================================================

/// Data-last wrapper for `add(dt, duration)`.
pub fn fpAdd(duration: Duration, dt: DateTime): DateTime {
    return add(dt, duration);
}

/// Data-last wrapper for `addMilliseconds(dt, amount)`.
pub fn fpAddMilliseconds(amount: i64, dt: DateTime): DateTime {
    return addMilliseconds(dt, amount);
}

/// Data-last wrapper for `addSeconds(dt, amount)`.
pub fn fpAddSeconds(amount: i64, dt: DateTime): DateTime {
    return addSeconds(dt, amount);
}

/// Data-last wrapper for `addMinutes(dt, amount)`.
pub fn fpAddMinutes(amount: i64, dt: DateTime): DateTime {
    return addMinutes(dt, amount);
}

/// Data-last wrapper for `addHours(dt, amount)`.
pub fn fpAddHours(amount: i64, dt: DateTime): DateTime {
    return addHours(dt, amount);
}

/// Data-last wrapper for `addDays(dt, amount)`.
pub fn fpAddDays(amount: i64, dt: DateTime): DateTime {
    return addDays(dt, amount);
}

/// Data-last wrapper for `addBusinessDays(dt, amount)`.
pub fn fpAddBusinessDays(amount: i64, dt: DateTime): DateTime {
    return addBusinessDays(dt, amount);
}

/// Data-last wrapper for `addWeeks(dt, amount)`.
pub fn fpAddWeeks(amount: i64, dt: DateTime): DateTime {
    return addWeeks(dt, amount);
}

/// Data-last wrapper for `addMonths(dt, amount)`.
pub fn fpAddMonths(amount: i64, dt: DateTime): DateTime {
    return addMonths(dt, amount);
}

/// Data-last wrapper for `addQuarters(dt, amount)`.
pub fn fpAddQuarters(amount: i64, dt: DateTime): DateTime {
    return addQuarters(dt, amount);
}

/// Data-last wrapper for `addYears(dt, amount)`.
pub fn fpAddYears(amount: i64, dt: DateTime): DateTime {
    return addYears(dt, amount);
}

/// Data-last wrapper for `addISOWeekYears(dt, amount)`.
pub fn fpAddISOWeekYears(amount: i64, dt: DateTime): DateTime {
    return addISOWeekYears(dt, amount);
}

/// Data-last wrapper for `sub(dt, duration)`.
pub fn fpSub(duration: Duration, dt: DateTime): DateTime {
    return sub(dt, duration);
}

/// Data-last wrapper for `subMilliseconds(dt, amount)`.
pub fn fpSubMilliseconds(amount: i64, dt: DateTime): DateTime {
    return subMilliseconds(dt, amount);
}

/// Data-last wrapper for `subSeconds(dt, amount)`.
pub fn fpSubSeconds(amount: i64, dt: DateTime): DateTime {
    return subSeconds(dt, amount);
}

/// Data-last wrapper for `subMinutes(dt, amount)`.
pub fn fpSubMinutes(amount: i64, dt: DateTime): DateTime {
    return subMinutes(dt, amount);
}

/// Data-last wrapper for `subHours(dt, amount)`.
pub fn fpSubHours(amount: i64, dt: DateTime): DateTime {
    return subHours(dt, amount);
}

/// Data-last wrapper for `subDays(dt, amount)`.
pub fn fpSubDays(amount: i64, dt: DateTime): DateTime {
    return subDays(dt, amount);
}

/// Data-last wrapper for `subBusinessDays(dt, amount)`.
pub fn fpSubBusinessDays(amount: i64, dt: DateTime): DateTime {
    return subBusinessDays(dt, amount);
}

/// Data-last wrapper for `subWeeks(dt, amount)`.
pub fn fpSubWeeks(amount: i64, dt: DateTime): DateTime {
    return subWeeks(dt, amount);
}

/// Data-last wrapper for `subMonths(dt, amount)`.
pub fn fpSubMonths(amount: i64, dt: DateTime): DateTime {
    return subMonths(dt, amount);
}

/// Data-last wrapper for `subQuarters(dt, amount)`.
pub fn fpSubQuarters(amount: i64, dt: DateTime): DateTime {
    return subQuarters(dt, amount);
}

/// Data-last wrapper for `subYears(dt, amount)`.
pub fn fpSubYears(amount: i64, dt: DateTime): DateTime {
    return subYears(dt, amount);
}

/// Data-last wrapper for `subISOWeekYears(dt, amount)`.
pub fn fpSubISOWeekYears(amount: i64, dt: DateTime): DateTime {
    return subISOWeekYears(dt, amount);
}

// ============================================================================
// Data-Last FP Setter Wrappers (`date-fns-jalali/fp/set*`)
// ============================================================================

/// Data-last wrapper for `set(dt, values)`.
pub fn fpSet(values: SetValues, dt: DateTime): DateTime {
    return set(dt, values);
}

/// Data-last wrapper for `setYear(dt, year)`.
pub fn fpSetYear(year: i32, dt: DateTime): DateTime {
    return setYear(dt, year);
}

/// Data-last wrapper for `setMonth(dt, month)`.
pub fn fpSetMonth(month: i32, dt: DateTime): DateTime {
    return setMonth(dt, month);
}

/// Data-last wrapper for `setDate(dt, day)`.
pub fn fpSetDate(day: i32, dt: DateTime): DateTime {
    return setDate(dt, day);
}

/// Data-last wrapper for `setDay(dt, day, options)`.
pub fn fpSetDay(day: i32, options: WeekOptions?, dt: DateTime): DateTime {
    return setDay(dt, day, options);
}

/// Data-last wrapper for `setISODay(dt, iso_day)`.
pub fn fpSetISODay(iso_day: i32, dt: DateTime): DateTime {
    return setISODay(dt, iso_day);
}

/// Data-last wrapper for `setDayOfYear(dt, doy)`.
pub fn fpSetDayOfYear(doy: i32, dt: DateTime): DateTime {
    return setDayOfYear(dt, doy);
}

/// Data-last wrapper for `setHours(dt, hours)`.
pub fn fpSetHours(hours: i32, dt: DateTime): DateTime {
    return setHours(dt, hours);
}

/// Data-last wrapper for `setMinutes(dt, minutes)`.
pub fn fpSetMinutes(minutes: i32, dt: DateTime): DateTime {
    return setMinutes(dt, minutes);
}

/// Data-last wrapper for `setSeconds(dt, seconds)`.
pub fn fpSetSeconds(seconds: i32, dt: DateTime): DateTime {
    return setSeconds(dt, seconds);
}

/// Data-last wrapper for `setMilliseconds(dt, ms)`.
pub fn fpSetMilliseconds(ms: i32, dt: DateTime): DateTime {
    return setMilliseconds(dt, ms);
}

/// Data-last wrapper for `setQuarter(dt, quarter)`.
pub fn fpSetQuarter(quarter: i32, dt: DateTime): DateTime {
    return setQuarter(dt, quarter);
}

/// Data-last wrapper for `setWeek(dt, week, options)`.
pub fn fpSetWeek(week: i32, options: WeekOptions?, dt: DateTime): DateTime {
    return setWeek(dt, week, options);
}

/// Data-last wrapper for `setWeekYear(dt, wy, options)`.
pub fn fpSetWeekYear(wy: i32, options: WeekOptions?, dt: DateTime): DateTime {
    return setWeekYear(dt, wy, options);
}

/// Data-last wrapper for `setISOWeek(dt, iw)`.
pub fn fpSetISOWeek(iw: i32, dt: DateTime): DateTime {
    return setISOWeek(dt, iw);
}

/// Data-last wrapper for `setISOWeekYear(dt, iy)`.
pub fn fpSetISOWeekYear(iy: i32, dt: DateTime): DateTime {
    return setISOWeekYear(dt, iy);
}

// ============================================================================
// Data-Last FP Boundary, Difference & Predicate Wrappers
// ============================================================================

/// Data-last wrapper for `startOfWeek(dt, options)`.
pub fn fpStartOfWeek(options: WeekOptions?, dt: DateTime): DateTime {
    return startOfWeek(dt, options);
}

/// Data-last wrapper for `endOfWeek(dt, options)`.
pub fn fpEndOfWeek(options: WeekOptions?, dt: DateTime): DateTime {
    return endOfWeek(dt, options);
}

/// Data-last wrapper for `lastDayOfWeek(dt, options)`.
pub fn fpLastDayOfWeek(options: WeekOptions?, dt: DateTime): DateTime {
    return lastDayOfWeek(dt, options);
}

/// Data-last wrapper for `nextDay(dt, target_day)`.
pub fn fpNextDay(target_day: i32, dt: DateTime): DateTime {
    return nextDay(dt, target_day);
}

/// Data-last wrapper for `previousDay(dt, target_day)`.
pub fn fpPreviousDay(target_day: i32, dt: DateTime): DateTime {
    return previousDay(dt, target_day);
}

/// Data-last wrapper for `roundToNearestMinutes(dt, options)`.
pub fn fpRoundToNearestMinutes(options: NearestOptions?, dt: DateTime): DateTime {
    return roundToNearestMinutes(dt, options);
}

/// Data-last wrapper for `roundToNearestHours(dt, options)`.
pub fn fpRoundToNearestHours(options: NearestOptions?, dt: DateTime): DateTime {
    return roundToNearestHours(dt, options);
}

/// Data-last wrapper for `clamp(dt, iv)`.
pub fn fpClamp(iv: Interval, dt: DateTime): DateTime {
    return clamp(dt, iv);
}

/// Data-last wrapper for `differenceInMilliseconds(left, right)` (reversed arg order matching `date-fns/fp`).
pub fn fpDifferenceInMilliseconds(earlier: DateTime, later: DateTime): i64? {
    return differenceInMilliseconds(later, earlier);
}

/// Data-last wrapper for `differenceInSeconds`.
pub fn fpDifferenceInSeconds(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64? {
    return differenceInSeconds(later, earlier, options);
}

/// Data-last wrapper for `differenceInMinutes`.
pub fn fpDifferenceInMinutes(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64? {
    return differenceInMinutes(later, earlier, options);
}

/// Data-last wrapper for `differenceInHours`.
pub fn fpDifferenceInHours(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64? {
    return differenceInHours(later, earlier, options);
}

/// Data-last wrapper for `differenceInDays`.
pub fn fpDifferenceInDays(earlier: DateTime, later: DateTime): i64? {
    return differenceInDays(later, earlier);
}

/// Data-last wrapper for `differenceInBusinessDays`.
pub fn fpDifferenceInBusinessDays(earlier: DateTime, later: DateTime): i64? {
    return differenceInBusinessDays(later, earlier);
}

/// Data-last wrapper for `differenceInWeeks`.
pub fn fpDifferenceInWeeks(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64? {
    return differenceInWeeks(later, earlier, options);
}

/// Data-last wrapper for `differenceInMonths`.
pub fn fpDifferenceInMonths(earlier: DateTime, later: DateTime): i64? {
    return differenceInMonths(later, earlier);
}

/// Data-last wrapper for `differenceInQuarters`.
pub fn fpDifferenceInQuarters(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64? {
    return differenceInQuarters(later, earlier, options);
}

/// Data-last wrapper for `differenceInYears`.
pub fn fpDifferenceInYears(earlier: DateTime, later: DateTime): i64? {
    return differenceInYears(later, earlier);
}

/// Data-last wrapper for `differenceInCalendarDays`.
pub fn fpDifferenceInCalendarDays(earlier: DateTime, later: DateTime): i64? {
    return differenceInCalendarDays(later, earlier);
}

/// Data-last wrapper for `differenceInCalendarMonths`.
pub fn fpDifferenceInCalendarMonths(earlier: DateTime, later: DateTime): i64? {
    return differenceInCalendarMonths(later, earlier);
}

/// Data-last wrapper for `differenceInCalendarYears`.
pub fn fpDifferenceInCalendarYears(earlier: DateTime, later: DateTime): i64? {
    return differenceInCalendarYears(later, earlier);
}

/// Data-last wrapper for `isAfter(date, date_to_compare)`.
pub fn fpIsAfter(date_to_compare: DateTime, date: DateTime): bool {
    return isAfter(date, date_to_compare);
}

/// Data-last wrapper for `isBefore(date, date_to_compare)`.
pub fn fpIsBefore(date_to_compare: DateTime, date: DateTime): bool {
    return isBefore(date, date_to_compare);
}

/// Data-last wrapper for `isEqual(left, right)`.
pub fn fpIsEqual(right: DateTime, left: DateTime): bool {
    return isEqual(left, right);
}

/// Data-last wrapper for `isSameDay(left, right)`.
pub fn fpIsSameDay(right: DateTime, left: DateTime): bool {
    return isSameDay(left, right);
}

/// Data-last wrapper for `isSameMonth(left, right)`.
pub fn fpIsSameMonth(right: DateTime, left: DateTime): bool {
    return isSameMonth(left, right);
}

/// Data-last wrapper for `isSameYear(left, right)`.
pub fn fpIsSameYear(right: DateTime, left: DateTime): bool {
    return isSameYear(left, right);
}

/// Data-last wrapper for `isWithinInterval(dt, iv)`.
pub fn fpIsWithinInterval(iv: Interval, dt: DateTime): bool {
    return isWithinInterval(dt, iv);
}

// ============================================================================
// Composable DateOp Pipeline Engine (`pipeDate` / `mapDates` / `filterDates`)
// ============================================================================

/// Tagged operation kind for composable, allocation-free Jalali date pipelines.
pub enum DateOpKind {
    AddMilliseconds,
    AddSeconds,
    AddMinutes,
    AddHours,
    AddDays,
    AddBusinessDays,
    AddWeeks,
    AddMonths,
    AddQuarters,
    AddYears,
    SetYear,
    SetMonth,
    SetDate,
    SetHours,
    SetMinutes,
    SetSeconds,
    StartOfDay,
    EndOfDay,
    StartOfWeek,
    EndOfWeek,
    StartOfMonth,
    EndOfMonth,
    StartOfQuarter,
    EndOfQuarter,
    StartOfYear,
    EndOfYear,
    NextDay,
    PreviousDay,
    Clamp,
}

/// A single composable transformation step in a Jalali date pipeline.
pub struct DateOp {
    pub kind: DateOpKind = DateOpKind.AddDays,
    pub amount: i64 = 0,
    pub clamp_interval: Interval = Interval{},
    pub week_options: WeekOptions? = null,
}

/// Applies a single `DateOp` to `dt`.
pub fn applyDateOp(dt: DateTime, op: DateOp): DateTime {
    if (!isValid(dt)) return invalidDate();
    return switch (op.kind) {
        DateOpKind.AddMilliseconds => addMilliseconds(dt, op.amount),
        DateOpKind.AddSeconds => addSeconds(dt, op.amount),
        DateOpKind.AddMinutes => addMinutes(dt, op.amount),
        DateOpKind.AddHours => addHours(dt, op.amount),
        DateOpKind.AddDays => addDays(dt, op.amount),
        DateOpKind.AddBusinessDays => addBusinessDays(dt, op.amount),
        DateOpKind.AddWeeks => addWeeks(dt, op.amount),
        DateOpKind.AddMonths => addMonths(dt, op.amount),
        DateOpKind.AddQuarters => addQuarters(dt, op.amount),
        DateOpKind.AddYears => addYears(dt, op.amount),
        DateOpKind.SetYear => setYear(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.SetMonth => setMonth(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.SetDate => setDate(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.SetHours => setHours(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.SetMinutes => setMinutes(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.SetSeconds => setSeconds(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.StartOfDay => startOfDay(dt),
        DateOpKind.EndOfDay => endOfDay(dt),
        DateOpKind.StartOfWeek => startOfWeek(dt, op.week_options),
        DateOpKind.EndOfWeek => endOfWeek(dt, op.week_options),
        DateOpKind.StartOfMonth => startOfMonth(dt),
        DateOpKind.EndOfMonth => endOfMonth(dt),
        DateOpKind.StartOfQuarter => startOfQuarter(dt),
        DateOpKind.EndOfQuarter => endOfQuarter(dt),
        DateOpKind.StartOfYear => startOfYear(dt),
        DateOpKind.EndOfYear => endOfYear(dt),
        DateOpKind.NextDay => nextDay(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.PreviousDay => previousDay(dt, @as(i32, @intCast(op.amount))),
        DateOpKind.Clamp => clamp(dt, op.clamp_interval),
    };
}

/// Applies a slice of `DateOp` steps sequentially to `initial` (left-to-right pipe).
pub fn pipeDate(initial: DateTime, ops: []const DateOp): DateTime {
    let cur = toDate(initial);
    let i: usize = 0;
    while (i < ops.len) : (i += 1) {
        cur = applyDateOp(cur, ops[i]);
        if (!isValid(cur)) return invalidDate();
    }
    return cur;
}

/// Maps a slice of `DateTime` values through a `DateOp` pipeline, returning a newly allocated slice.
pub fn mapDates(
    allocator: std.mem.Allocator,
    dates: []const DateTime,
    ops: []const DateOp,
): ([]DateTime)! {
    let out = try unsafe { allocator.alloc(DateTime, dates.len) };
    let i: usize = 0;
    while (i < dates.len) : (i += 1) {
        out[i] = pipeDate(dates[i], ops);
    }
    return out;
}

/// Predicate kind for filtering date slices.
pub enum DatePredicateKind {
    IsValid,
    IsWeekend,
    IsWeekday,
    IsLeapYear,
    IsFirstDayOfMonth,
    IsLastDayOfMonth,
    IsAfter,
    IsBefore,
    IsWithinInterval,
    IsInJalaliMonth,
    IsInJalaliYear,
}

/// Declarative predicate for `filterDates`.
pub struct DatePredicate {
    pub kind: DatePredicateKind = DatePredicateKind.IsValid,
    pub target_date: DateTime = DateTime{},
    pub target_interval: Interval = Interval{},
    pub target_value: i32 = 0,
}

/// Evaluates a `DatePredicate` against `dt`.
pub fn evalDatePredicate(dt: DateTime, pred: DatePredicate): bool {
    return switch (pred.kind) {
        DatePredicateKind.IsValid => isValid(dt),
        DatePredicateKind.IsWeekend => isWeekend(dt),
        DatePredicateKind.IsWeekday => isValid(dt) && !isWeekend(dt),
        DatePredicateKind.IsLeapYear => isLeapYear(dt),
        DatePredicateKind.IsFirstDayOfMonth => isFirstDayOfMonth(dt),
        DatePredicateKind.IsLastDayOfMonth => isLastDayOfMonth(dt),
        DatePredicateKind.IsAfter => isAfter(dt, pred.target_date),
        DatePredicateKind.IsBefore => isBefore(dt, pred.target_date),
        DatePredicateKind.IsWithinInterval => isWithinInterval(dt, pred.target_interval),
        DatePredicateKind.IsInJalaliMonth => (getMonth(dt) ?? -1) == pred.target_value,
        DatePredicateKind.IsInJalaliYear => (getYear(dt) ?? -999999) == pred.target_value,
    };
}

/// Filters `dates` using `pred`, returning a newly allocated slice of matching `DateTime` values.
pub fn filterDates(
    allocator: std.mem.Allocator,
    dates: []const DateTime,
    pred: DatePredicate,
): ([]DateTime)! {
    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < dates.len) : (i += 1) {
        if (evalDatePredicate(dates[i], pred)) {
            try out.append(allocator, dates[i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}
