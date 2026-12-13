// Type definitions for CP

export enum RoundingMethod {
    Trunc,
    Floor,
    Ceil,
    Round
}

export enum LocaleCode {
    FaIR,
    EnUS
}

export enum DayOfWeek {
    Sunday = 0,
    Monday = 1,
    Tuesday = 2,
    Wednesday = 3,
    Thursday = 4,
    Friday = 5,
    Saturday = 6
}

export enum JalaliMonth {
    Farvardin = 0,
    Ordibehesht = 1,
    Khordad = 2,
    Tir = 3,
    Mordad = 4,
    Shahrivar = 5,
    Mehr = 6,
    Aban = 7,
    Azar = 8,
    Dey = 9,
    Bahman = 10,
    Esfand = 11
}

export error DateFnsError { InvalidDate, InvalidInterval, InvalidRange, InvalidFormat, InvalidToken, InvalidStep, ParseFailed, OutOfMemory }

export class JalaaliParts {
    jy: i32,
    jm: i32,
    jd: i32,
    valid: bool,
}

export class GregorianParts {
    gy: i32,
    gm: i32,
    gd: i32,
    valid: bool,
}

export class YearMonthPair {
    year: i32,
    month: i32,
}

export class TimeParts {
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
}

export class FullJalaliParts {
    year: i32,
    month: i32,
    day: i32,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
    weekday: i32,
    valid: bool,
}

export class FullGregorianParts {
    year: i32,
    month: i32,
    day: i32,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
    weekday: i32,
    valid: bool,
}

export class DateTime {
    epoch_ms: i64,
    valid: bool,
    tz_offset_min: i32,
}

export class Duration {
    years: i64,
    months: i64,
    weeks: i64,
    days: i64,
    hours: i64,
    minutes: i64,
    seconds: i64,
    has_years: bool,
    has_months: bool,
    has_weeks: bool,
    has_days: bool,
    has_hours: bool,
    has_minutes: bool,
    has_seconds: bool,
}

export class Interval {
    start: DateTime,
    end: DateTime,
}

export class WeekOptions {
    week_starts_on: i32?,
    first_week_contains_date: i32?,
    locale: LocaleCode?,
}

export class RoundingOptions {
    rounding_method: RoundingMethod,
}

export class StepOptions {
    step: i64,
}

export class OverlapOptions {
    inclusive: bool,
}

export class NearestOptions {
    nearest_to: i64,
    rounding_method: RoundingMethod,
}

export class DefaultOptions {
    locale: LocaleCode,
    week_starts_on: i32,
    first_week_contains_date: i32,
}

export fn divTrunc(a: i64, b: i64): i64;
export fn modTrunc(a: i64, b: i64): i64;
export fn pmod(a: i64, b: i64): i64;
export fn divFloor(a: i64, b: i64): i64;
export fn modFloor(a: i64, b: i64): i64;
export fn normalizeMonth(year: i32, month: i32): YearMonthPair;
export fn isLeapJalaaliYear(jy: i32): bool;
export fn isLeapJalaliYear(jy: i32): bool;
export fn isLeapGregorianYear(gy: i32): bool;
export fn jalaaliMonthLength(jy: i32, jm: i32): i32;
export fn jalaliMonthLength(jy: i32, jm: i32): i32;
export fn jalaliYearLength(jy: i32): i32;
export fn gregorianMonthLength(gy: i32, gm: i32): i32;
export fn isValidJalaaliDate(jy: i32, jm: i32, jd: i32): bool;
export fn isValidJalaliDate(jy: i32, jm: i32, jd: i32): bool;
export fn j2d(jy_in: i32, jm_in: i32, jd_in: i32): i64;
export fn d2j(julian_day: i64): JalaaliParts;
export fn g2d(gy_in: i32, gm_in: i32, gd_in: i32): i64;
export fn d2g(jdn: i64): GregorianParts;
export fn toJalaali(gy: i32, gm: i32, gd: i32): JalaaliParts;
export fn toJalali(gy: i32, gm: i32, gd: i32): JalaaliParts;
export fn toGregorian(jy: i32, jm: i32, jd: i32): GregorianParts;
export fn jdnToWeekday(jdn: i64): i32;
export fn jalaliDayOfYear(jm: i32, jd: i32): i32;
export fn isEpochMsInRange(epoch_ms: i64): bool;
export fn epochMsToJdn(epoch_ms: i64, tz_offset_min: i32): i64;
export fn epochMsToTimeParts(epoch_ms: i64, tz_offset_min: i32): TimeParts;
export fn jdnAndTimeToEpochMs(jdn: i64, hours: i64, minutes: i64, seconds: i64, milliseconds: i64, tz_offset_min: i32): i64;
export fn invalidDate(): DateTime;
export fn fromEpochMs(epoch_ms: i64): DateTime;
export fn fromEpochMsWithOffset(epoch_ms: i64, tz_offset_min: i32): DateTime;
export fn fromJalali(year: i32, month: i32, day: i32, hours: i32, minutes: i32, seconds: i32, milliseconds: i32): DateTime;
export fn fromJalaliYMD(year: i32, month_1based: i32, day: i32): DateTime;
export fn newJalaliDate(year: i32, month: i32, day: i32): DateTime;
export fn fromJalaliWithOffset(year: i32, month: i32, day: i32, hours: i32, minutes: i32, seconds: i32, milliseconds: i32, tz_offset_min: i32): DateTime;
export fn fromGregorian(year: i32, month: i32, day: i32, hours: i32, minutes: i32, seconds: i32, milliseconds: i32): DateTime;
export fn fromGregorianYMD(year: i32, month_1based: i32, day: i32): DateTime;
export fn now(): DateTime;
export fn decomposeJalali(dt: DateTime): FullJalaliParts;
export fn decomposeGregorian(dt: DateTime): FullGregorianParts;
export fn constructFrom(reference: DateTime, value_ms: i64): DateTime;
export fn constructNow(reference: DateTime): DateTime;
export fn toDate(dt: DateTime): DateTime;
export fn toDateFromMs(ms: i64): DateTime;
export fn isValid(dt: DateTime): bool;
export fn isDate(value: DateTime?): bool;
export fn transpose(dt: DateTime, target_tz_offset_min: i32): DateTime;
export fn getDefaultOptions(): DefaultOptions;
export fn setDefaultOptions(new_options: DefaultOptions);
export fn resetDefaultOptions();
export fn resolveWeekStartsOn(opts: WeekOptions?): i32;
export fn resolveFirstWeekContainsDate(opts: WeekOptions?): i32;
export fn resolveLocale(loc: LocaleCode?): LocaleCode;
export fn applyRounding(val: f64, method: RoundingMethod): i64;
export fn divideAndRound(numerator: i64, denominator: i64, method: RoundingMethod): i64;
export fn minI64(a: i64, b: i64): i64;
export fn maxI64(a: i64, b: i64): i64;
export fn minI32(a: i32, b: i32): i32;
export fn maxI32(a: i32, b: i32): i32;
export fn absI64(v: i64): i64;
export fn signI64(v: i64): i32;
export fn emptyDuration(): Duration;
export fn isZeroDuration(d: Duration): bool;
export fn negateDuration(d: Duration): Duration;
export fn normalizeInterval(iv: Interval): Interval;
export fn isValidInterval(iv: Interval): bool;
export fn isOrderedInterval(iv: Interval): bool;
export fn parseUnsignedAsciiInt(s: &[]u8): i64?;
export fn parseSignedAsciiInt(s: &[]u8): i64?;
export fn trimAsciiSpace(s: &[]u8): &[]u8;
export fn appendZeroPadded(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, value: i64, width: usize): !void;
export fn getYear(dt: DateTime): i32?;
export fn getMonth(dt: DateTime): i32?;
export fn getMonth1Based(dt: DateTime): i32?;
export fn getDate(dt: DateTime): i32?;
export fn getDay(dt: DateTime): i32?;
export fn getISODay(dt: DateTime): i32?;
export fn getDayOfYear(dt: DateTime): i32?;
export fn getDaysInMonth(dt: DateTime): i32?;
export fn getDaysInYear(dt: DateTime): i32?;
export fn getDecade(dt: DateTime): i32?;
export fn getQuarter(dt: DateTime): i32?;
export fn getHours(dt: DateTime): i32?;
export fn getMinutes(dt: DateTime): i32?;
export fn getSeconds(dt: DateTime): i32?;
export fn getMilliseconds(dt: DateTime): i32?;
export fn getTime(dt: DateTime): i64?;
export fn getUnixTime(dt: DateTime): i64?;
export fn getTimezoneOffset(dt: DateTime): i32?;
export fn getWeekYear(dt: DateTime, options: WeekOptions?): i32?;
export fn getWeek(dt: DateTime, options: WeekOptions?): i32?;
export fn getWeekOfMonth(dt: DateTime, options: WeekOptions?): i32?;
export fn getWeeksInMonth(dt: DateTime, options: WeekOptions?): i32?;
export fn getISOWeekYear(dt: DateTime): i32?;
export fn getISOWeek(dt: DateTime): i32?;
export fn getISOWeeksInYear(dt: DateTime): i32?;
export fn getOverlappingDaysInIntervals(left: Interval, right: Interval): i64;
export fn getJalaliParts(dt: DateTime): JalaaliParts;
export fn getGregorianParts(dt: DateTime): GregorianParts;
export fn getLocalDayIndex(dt: DateTime, options: WeekOptions?): i32?;
export fn getLocalDayOfWeek(dt: DateTime, options: WeekOptions?): i32?;
export fn getRemainingDaysInMonth(dt: DateTime): i32?;
export fn getRemainingDaysInYear(dt: DateTime): i32?;
export fn getJulianDay(dt: DateTime): i64?;
export fn getGregorianYear(dt: DateTime): i32?;
export fn getGregorianMonth(dt: DateTime): i32?;
export fn getGregorianDate(dt: DateTime): i32?;
export fn getEra(dt: DateTime): i32?;
export fn getHours12(dt: DateTime): i32?;
export fn isPM(dt: DateTime): bool?;
export fn getMillisecondsOfDay(dt: DateTime): i64?;
export fn getSecondsOfDay(dt: DateTime): i32?;
export fn getMinutesOfDay(dt: DateTime): i32?;
export fn getSeason(dt: DateTime): i32?;
export fn getWeeksInYear(dt: DateTime, options: WeekOptions?): i32?;
export class SetValues {
    year: i32?,
    month: i32?,
    date: i32?,
    hours: i32?,
    minutes: i32?,
    seconds: i32?,
    milliseconds: i32?,
}

export fn set(dt: DateTime, values: SetValues): DateTime;
export fn setYear(dt: DateTime, year: i32): DateTime;
export fn setMonth(dt: DateTime, month: i32): DateTime;
export fn setMonth1Based(dt: DateTime, month_1based: i32): DateTime;
export fn setDate(dt: DateTime, day_of_month: i32): DateTime;
export fn setDay(dt: DateTime, day: i32, options: WeekOptions?): DateTime;
export fn setISODay(dt: DateTime, iso_day: i32): DateTime;
export fn setDayOfYear(dt: DateTime, day_of_year: i32): DateTime;
export fn setHours(dt: DateTime, hours: i32): DateTime;
export fn setMinutes(dt: DateTime, minutes: i32): DateTime;
export fn setSeconds(dt: DateTime, seconds: i32): DateTime;
export fn setMilliseconds(dt: DateTime, milliseconds: i32): DateTime;
export fn setQuarter(dt: DateTime, quarter: i32): DateTime;
export fn setWeek(dt: DateTime, week: i32, options: WeekOptions?): DateTime;
export fn setWeekYear(dt: DateTime, week_year: i32, options: WeekOptions?): DateTime;
export fn setISOWeek(dt: DateTime, iso_week: i32): DateTime;
export fn setISOWeekYear(dt: DateTime, iso_week_year: i32): DateTime;
export fn setJalaliDate(dt: DateTime, year: i32, month: i32, day: i32): DateTime;
export fn setTimeOfDay(dt: DateTime, hours: i32, minutes: i32, seconds: i32, milliseconds: i32): DateTime;
export fn setTimezoneOffset(dt: DateTime, tz_offset_min: i32): DateTime;
export fn addMilliseconds(dt: DateTime, amount: i64): DateTime;
export fn addSeconds(dt: DateTime, amount: i64): DateTime;
export fn addMinutes(dt: DateTime, amount: i64): DateTime;
export fn addHours(dt: DateTime, amount: i64): DateTime;
export fn addDays(dt: DateTime, amount: i64): DateTime;
export fn addWeeks(dt: DateTime, amount: i64): DateTime;
export fn addBusinessDays(dt: DateTime, amount: i64): DateTime;
export fn addIranianBusinessDays(dt: DateTime, amount: i64): DateTime;
export fn addMonths(dt: DateTime, amount: i64): DateTime;
export fn addQuarters(dt: DateTime, amount: i64): DateTime;
export fn addYears(dt: DateTime, amount: i64): DateTime;
export fn addISOWeekYears(dt: DateTime, amount: i64): DateTime;
export fn add(dt: DateTime, duration: Duration): DateTime;
export fn subMilliseconds(dt: DateTime, amount: i64): DateTime;
export fn subSeconds(dt: DateTime, amount: i64): DateTime;
export fn subMinutes(dt: DateTime, amount: i64): DateTime;
export fn subHours(dt: DateTime, amount: i64): DateTime;
export fn subDays(dt: DateTime, amount: i64): DateTime;
export fn subBusinessDays(dt: DateTime, amount: i64): DateTime;
export fn subIranianBusinessDays(dt: DateTime, amount: i64): DateTime;
export fn subWeeks(dt: DateTime, amount: i64): DateTime;
export fn subMonths(dt: DateTime, amount: i64): DateTime;
export fn subQuarters(dt: DateTime, amount: i64): DateTime;
export fn subYears(dt: DateTime, amount: i64): DateTime;
export fn subISOWeekYears(dt: DateTime, amount: i64): DateTime;
export fn sub(dt: DateTime, duration: Duration): DateTime;
export fn daysToWeeks(days: i64): i64;
export fn weeksToDays(weeks: i64): i64;
export fn hoursToMilliseconds(hours: i64): i64;
export fn hoursToMinutes(hours: i64): i64;
export fn hoursToSeconds(hours: i64): i64;
export fn millisecondsToHours(milliseconds: i64): i64;
export fn millisecondsToMinutes(milliseconds: i64): i64;
export fn millisecondsToSeconds(milliseconds: i64): i64;
export fn minutesToHours(minutes: i64): i64;
export fn minutesToMilliseconds(minutes: i64): i64;
export fn minutesToSeconds(minutes: i64): i64;
export fn monthsToQuarters(months: i64): i64;
export fn monthsToYears(months: i64): i64;
export fn quartersToMonths(quarters: i64): i64;
export fn quartersToYears(quarters: i64): i64;
export fn secondsToHours(seconds: i64): i64;
export fn secondsToMilliseconds(seconds: i64): i64;
export fn secondsToMinutes(seconds: i64): i64;
export fn yearsToDays(years: i64): i64;
export fn yearsToMonths(years: i64): i64;
export fn yearsToQuarters(years: i64): i64;
export fn milliseconds(duration: Duration): i64;
export fn daysToMilliseconds(days: i64): i64;
export fn daysToSeconds(days: i64): i64;
export fn daysToMinutes(days: i64): i64;
export fn daysToHours(days: i64): i64;
export fn weeksToMilliseconds(weeks: i64): i64;
export fn millisecondsToDays(ms: i64): i64;
export fn millisecondsToWeeks(ms: i64): i64;
export fn startOfSecond(dt: DateTime): DateTime;
export fn startOfMinute(dt: DateTime): DateTime;
export fn startOfHour(dt: DateTime): DateTime;
export fn startOfDay(dt: DateTime): DateTime;
export fn startOfWeek(dt: DateTime, options: WeekOptions?): DateTime;
export fn startOfISOWeek(dt: DateTime): DateTime;
export fn startOfMonth(dt: DateTime): DateTime;
export fn startOfQuarter(dt: DateTime): DateTime;
export fn startOfYear(dt: DateTime): DateTime;
export fn startOfDecade(dt: DateTime): DateTime;
export fn startOfWeekYear(dt: DateTime, options: WeekOptions?): DateTime;
export fn startOfISOWeekYear(dt: DateTime): DateTime;
export fn startOfToday(): DateTime;
export fn startOfTomorrow(): DateTime;
export fn startOfYesterday(): DateTime;
export fn endOfSecond(dt: DateTime): DateTime;
export fn endOfMinute(dt: DateTime): DateTime;
export fn endOfHour(dt: DateTime): DateTime;
export fn endOfDay(dt: DateTime): DateTime;
export fn endOfWeek(dt: DateTime, options: WeekOptions?): DateTime;
export fn endOfISOWeek(dt: DateTime): DateTime;
export fn endOfMonth(dt: DateTime): DateTime;
export fn endOfQuarter(dt: DateTime): DateTime;
export fn endOfYear(dt: DateTime): DateTime;
export fn endOfDecade(dt: DateTime): DateTime;
export fn endOfWeekYear(dt: DateTime, options: WeekOptions?): DateTime;
export fn endOfISOWeekYear(dt: DateTime): DateTime;
export fn endOfToday(): DateTime;
export fn endOfTomorrow(): DateTime;
export fn endOfYesterday(): DateTime;
export fn lastDayOfWeek(dt: DateTime, options: WeekOptions?): DateTime;
export fn lastDayOfISOWeek(dt: DateTime): DateTime;
export fn lastDayOfMonth(dt: DateTime): DateTime;
export fn lastDayOfQuarter(dt: DateTime): DateTime;
export fn lastDayOfYear(dt: DateTime): DateTime;
export fn lastDayOfDecade(dt: DateTime): DateTime;
export fn lastDayOfISOWeekYear(dt: DateTime): DateTime;
export fn nextDay(dt: DateTime, target_day: i32): DateTime;
export fn nextSunday(dt: DateTime): DateTime;
export fn nextMonday(dt: DateTime): DateTime;
export fn nextTuesday(dt: DateTime): DateTime;
export fn nextWednesday(dt: DateTime): DateTime;
export fn nextThursday(dt: DateTime): DateTime;
export fn nextFriday(dt: DateTime): DateTime;
export fn nextSaturday(dt: DateTime): DateTime;
export fn previousDay(dt: DateTime, target_day: i32): DateTime;
export fn previousSunday(dt: DateTime): DateTime;
export fn previousMonday(dt: DateTime): DateTime;
export fn previousTuesday(dt: DateTime): DateTime;
export fn previousWednesday(dt: DateTime): DateTime;
export fn previousThursday(dt: DateTime): DateTime;
export fn previousFriday(dt: DateTime): DateTime;
export fn previousSaturday(dt: DateTime): DateTime;
export fn roundToNearestMinutes(dt: DateTime, options: NearestOptions?): DateTime;
export fn roundToNearestHours(dt: DateTime, options: NearestOptions?): DateTime;
export fn clamp(dt: DateTime, interval: Interval): DateTime;
export fn compareAsc(left: DateTime, right: DateTime): i32?;
export fn compareDesc(left: DateTime, right: DateTime): i32?;
export fn min(dates: &[]DateTime): DateTime;
export fn max(dates: &[]DateTime): DateTime;
export fn closestIndexTo(target: DateTime, dates: &[]DateTime): usize?;
export fn closestTo(target: DateTime, dates: &[]DateTime): DateTime?;
export fn differenceInMilliseconds(left: DateTime, right: DateTime): i64?;
export fn differenceInSeconds(left: DateTime, right: DateTime, options: RoundingOptions?): i64?;
export fn differenceInMinutes(left: DateTime, right: DateTime, options: RoundingOptions?): i64?;
export fn differenceInHours(left: DateTime, right: DateTime, options: RoundingOptions?): i64?;
export fn differenceInCalendarDays(left: DateTime, right: DateTime): i64?;
export fn differenceInDays(left: DateTime, right: DateTime): i64?;
export fn differenceInBusinessDays(left: DateTime, right: DateTime): i64?;
export fn differenceInIranianBusinessDays(left: DateTime, right: DateTime): i64?;
export fn differenceInWeeks(left: DateTime, right: DateTime, options: RoundingOptions?): i64?;
export fn differenceInCalendarWeeks(left: DateTime, right: DateTime, options: WeekOptions?): i64?;
export fn differenceInCalendarISOWeeks(left: DateTime, right: DateTime): i64?;
export fn differenceInCalendarMonths(left: DateTime, right: DateTime): i64?;
export fn differenceInMonths(left: DateTime, right: DateTime): i64?;
export fn differenceInCalendarQuarters(left: DateTime, right: DateTime): i64?;
export fn differenceInQuarters(left: DateTime, right: DateTime, options: RoundingOptions?): i64?;
export fn differenceInCalendarYears(left: DateTime, right: DateTime): i64?;
export fn differenceInYears(left: DateTime, right: DateTime): i64?;
export fn differenceInCalendarISOWeekYears(left: DateTime, right: DateTime): i64?;
export fn differenceInISOWeekYears(left: DateTime, right: DateTime): i64?;
export fn intervalToDuration(interval: Interval): Duration?;
export fn isAfter(date: DateTime, date_to_compare: DateTime): bool;
export fn isBefore(date: DateTime, date_to_compare: DateTime): bool;
export fn isEqual(left: DateTime, right: DateTime): bool;
export fn isSameSecond(left: DateTime, right: DateTime): bool;
export fn isSameMinute(left: DateTime, right: DateTime): bool;
export fn isSameHour(left: DateTime, right: DateTime): bool;
export fn isSameDay(left: DateTime, right: DateTime): bool;
export fn isSameWeek(left: DateTime, right: DateTime, options: WeekOptions?): bool;
export fn isSameISOWeek(left: DateTime, right: DateTime): bool;
export fn isSameISOWeekYear(left: DateTime, right: DateTime): bool;
export fn isSameMonth(left: DateTime, right: DateTime): bool;
export fn isSameQuarter(left: DateTime, right: DateTime): bool;
export fn isSameYear(left: DateTime, right: DateTime): bool;
export fn isSameDecade(left: DateTime, right: DateTime): bool;
export fn isLeapYear(dt: DateTime): bool;
export fn isWeekend(dt: DateTime): bool;
export fn isIranianWeekend(dt: DateTime): bool;
export fn isIranianExtendedWeekend(dt: DateTime): bool;
export fn isSunday(dt: DateTime): bool;
export fn isMonday(dt: DateTime): bool;
export fn isTuesday(dt: DateTime): bool;
export fn isWednesday(dt: DateTime): bool;
export fn isThursday(dt: DateTime): bool;
export fn isFriday(dt: DateTime): bool;
export fn isSaturday(dt: DateTime): bool;
export fn isFirstDayOfMonth(dt: DateTime): bool;
export fn isLastDayOfMonth(dt: DateTime): bool;
export fn isExists(year: i32, month: i32, day: i32): bool;
export fn isWithinInterval(dt: DateTime, interval: Interval): bool;
export fn areIntervalsOverlapping(left: Interval, right: Interval, options: OverlapOptions?): bool;
export fn isFuture(dt: DateTime): bool;
export fn isPast(dt: DateTime): bool;
export fn isToday(dt: DateTime): bool;
export fn isTomorrow(dt: DateTime): bool;
export fn isYesterday(dt: DateTime): bool;
export fn isThisSecond(dt: DateTime): bool;
export fn isThisMinute(dt: DateTime): bool;
export fn isThisHour(dt: DateTime): bool;
export fn isThisWeek(dt: DateTime, options: WeekOptions?): bool;
export fn isThisISOWeek(dt: DateTime): bool;
export fn isThisMonth(dt: DateTime): bool;
export fn isThisQuarter(dt: DateTime): bool;
export fn isThisYear(dt: DateTime): bool;
export fn isThisDecade(dt: DateTime): bool;
export class IntervalOptions {
    assert_positive: bool,
}

export fn interval(start: DateTime, end: DateTime, options: IntervalOptions?): !Interval;
export class EachWeekOptions {
    week_starts_on: i32?,
    locale: LocaleCode?,
    step: i64,
}

export fn eachDayOfInterval(allocator: std.mem.Allocator, iv: Interval, options: StepOptions?): ![]DateTime;
export fn eachWeekOfInterval(allocator: std.mem.Allocator, iv: Interval, options: EachWeekOptions?): ![]DateTime;
export fn eachMonthOfInterval(allocator: std.mem.Allocator, iv: Interval, options: StepOptions?): ![]DateTime;
export fn eachQuarterOfInterval(allocator: std.mem.Allocator, iv: Interval, options: StepOptions?): ![]DateTime;
export fn eachYearOfInterval(allocator: std.mem.Allocator, iv: Interval, options: StepOptions?): ![]DateTime;
export fn eachHourOfInterval(allocator: std.mem.Allocator, iv: Interval, options: StepOptions?): ![]DateTime;
export fn eachMinuteOfInterval(allocator: std.mem.Allocator, iv: Interval, options: StepOptions?): ![]DateTime;
export fn eachWeekendOfInterval(allocator: std.mem.Allocator, iv: Interval): ![]DateTime;
export fn eachWeekendOfMonth(allocator: std.mem.Allocator, dt: DateTime): ![]DateTime;
export fn eachWeekendOfYear(allocator: std.mem.Allocator, dt: DateTime): ![]DateTime;
export enum IntlStyle {
    None,
    Full,
    Long,
    Medium,
    Short
}

export class IntlFormatOptions {
    locale: LocaleCode?,
    date_style: IntlStyle,
    time_style: IntlStyle,
    include_weekday: bool,
    include_year: bool,
    include_month: bool,
    include_day: bool,
    include_time: bool,
    month_width: LocaleWidth,
    persian_digits: bool,
}

export fn intlFormat(allocator: std.mem.Allocator, dt: DateTime, options: IntlFormatOptions?): ![]u8;
export enum IntlDistanceUnit {
    Auto,
    Second,
    Minute,
    Hour,
    Day,
    Week,
    Month,
    Quarter,
    Year
}

export class IntlFormatDistanceOptions {
    locale: LocaleCode?,
    unit: IntlDistanceUnit,
}

export fn intlFormatDistance(allocator: std.mem.Allocator, date: DateTime, base_date: DateTime, options: IntlFormatDistanceOptions?): ![]u8;
export enum LocaleWidth {
    Narrow,
    Short,
    Abbreviated,
    Wide
}

export enum LongFormatWidth {
    Full,
    Long,
    Medium,
    Short
}

export enum DayPeriod {
    Am,
    Pm,
    Midnight,
    Noon,
    Morning,
    Afternoon,
    Evening,
    Night
}

export enum DistanceToken {
    LessThanXSeconds,
    XSeconds,
    HalfAMinute,
    LessThanXMinutes,
    XMinutes,
    AboutXHours,
    XHours,
    XDays,
    AboutXWeeks,
    XWeeks,
    AboutXMonths,
    XMonths,
    AboutXYears,
    XYears,
    OverXYears,
    AlmostXYears
}

export enum RelativeToken {
    LastWeek,
    Yesterday,
    Today,
    Tomorrow,
    NextWeek,
    Other
}

export class FormatDistanceLocaleOptions {
    add_suffix: bool,
    comparison: i32,
}

export class Locale {
    code: LocaleCode,
    code_str: string,
    week_starts_on: i32,
    first_week_contains_date: i32,
}

export fn getLocale(code: LocaleCode): Locale;
export fn localizeEra(locale: LocaleCode, era: i32, width: LocaleWidth): string;
export fn localizeQuarter(locale: LocaleCode, quarter: i32, width: LocaleWidth): string;
export fn localizeMonth(locale: LocaleCode, month_0based: i32, width: LocaleWidth): string;
export fn localizeDay(locale: LocaleCode, day: i32, width: LocaleWidth): string;
export fn localizeDayPeriod(locale: LocaleCode, period: DayPeriod, width: LocaleWidth, formatting: bool): string;
export fn localizeOrdinalNumber(allocator: std.mem.Allocator, locale: LocaleCode, number: i64): ![]u8;
export fn formatLongDate(locale: LocaleCode, width: LongFormatWidth): string;
export fn formatLongTime(locale: LocaleCode, width: LongFormatWidth): string;
export fn formatLongDateTime(locale: LocaleCode, width: LongFormatWidth): string;
export fn formatRelativePattern(locale: LocaleCode, token: RelativeToken): string;
export fn formatDistanceLocale(allocator: std.mem.Allocator, locale: LocaleCode, token: DistanceToken, count: i64, options: FormatDistanceLocaleOptions?): ![]u8;
export fn toPersianDigits(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn fromPersianDigits(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export class LocaleMatchResult {
    value: i32,
    consumed: usize,
}

export fn startsWithIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn matchMonth(locale: LocaleCode, input: &[]u8, width: LocaleWidth): LocaleMatchResult?;
export fn matchDay(locale: LocaleCode, input: &[]u8, width: LocaleWidth): LocaleMatchResult?;
export fn matchEra(locale: LocaleCode, input: &[]u8): LocaleMatchResult?;
export fn matchDayPeriodAmPm(locale: LocaleCode, input: &[]u8): LocaleMatchResult?;
export fn matchQuarter(locale: LocaleCode, input: &[]u8): LocaleMatchResult?;
export fn normalizePersianText(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn stripZwnj(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn hasPersianDigits(input: &[]u8): bool;
export fn matchOrdinalNumber(allocator: std.mem.Allocator, locale: LocaleCode, input: &[]u8): !LocaleMatchResult?;
export fn matchMonthForgiving(allocator: std.mem.Allocator, locale: LocaleCode, input: &[]u8): !LocaleMatchResult?;
export fn matchDayForgiving(allocator: std.mem.Allocator, locale: LocaleCode, input: &[]u8): !LocaleMatchResult?;
export fn persianNumberToWords(allocator: std.mem.Allocator, num: i64): ![]u8;
export fn persianOrdinalDay(day: i32): string;
export fn formatPersianVerbalDate(allocator: std.mem.Allocator, dt: DateTime, include_weekday: bool): ![]u8;
export enum RegionalJalaliLocale {
    FaAF,
    FaAFLatin,
    TgTJ,
    KuIQ
}

export fn localizeRegionalMonth(locale: RegionalJalaliLocale, month_0based: i32, width: LocaleWidth): string;
export fn localizeRegionalDay(locale: RegionalJalaliLocale, day: i32): string;
export fn matchRegionalMonth(locale: RegionalJalaliLocale, input: &[]u8): LocaleMatchResult?;
export fn formatRegionalDate(allocator: std.mem.Allocator, dt: DateTime, locale: RegionalJalaliLocale, include_weekday: bool, persian_digits: bool): ![]u8;
export class FormatOptions {
    locale: LocaleCode?,
    week_starts_on: i32?,
    first_week_contains_date: i32?,
    persian_digits: bool,
}

export enum IsoFormat {
    Extended,
    Basic
}

export enum IsoRepresentation {
    Complete,
    Date,
    Time
}

export class FormatISOOptions {
    format: IsoFormat,
    representation: IsoRepresentation,
}

export class FormatRFC3339Options {
    fraction_digits: u8,
}

export class FormatDistanceOptions {
    include_seconds: bool,
    add_suffix: bool,
    locale: LocaleCode?,
}

export enum DistanceStrictUnit {
    Auto,
    Second,
    Minute,
    Hour,
    Day,
    Month,
    Year
}

export class FormatDistanceStrictOptions {
    add_suffix: bool,
    unit: DistanceStrictUnit,
    rounding_method: RoundingMethod,
    locale: LocaleCode?,
}

export class FormatRelativeOptions {
    locale: LocaleCode?,
    week_starts_on: i32?,
}

export class FormatDurationOptions {
    locale: LocaleCode?,
    delimiter: string,
    zero: bool,
}

export fn format(allocator: std.mem.Allocator, dt: DateTime, format_str: &[]u8, options: FormatOptions?): ![]u8;
export fn lightFormat(allocator: std.mem.Allocator, dt: DateTime, format_str: &[]u8): ![]u8;
export fn formatISO(allocator: std.mem.Allocator, dt: DateTime, options: FormatISOOptions?): ![]u8;
export fn formatISO9075(allocator: std.mem.Allocator, dt: DateTime, options: FormatISOOptions?): ![]u8;
export fn formatRFC3339(allocator: std.mem.Allocator, dt: DateTime, options: FormatRFC3339Options?): ![]u8;
export fn formatRFC7231(allocator: std.mem.Allocator, dt: DateTime): ![]u8;
export fn formatISODuration(allocator: std.mem.Allocator, duration: Duration): ![]u8;
export fn formatDistance(allocator: std.mem.Allocator, date: DateTime, base_date: DateTime, options: FormatDistanceOptions?): ![]u8;
export fn formatDistanceStrict(allocator: std.mem.Allocator, date: DateTime, base_date: DateTime, options: FormatDistanceStrictOptions?): ![]u8;
export fn formatDistanceToNow(allocator: std.mem.Allocator, date: DateTime, options: FormatDistanceOptions?): ![]u8;
export fn formatDistanceToNowStrict(allocator: std.mem.Allocator, date: DateTime, options: FormatDistanceStrictOptions?): ![]u8;
export fn formatRelative(allocator: std.mem.Allocator, date: DateTime, base_date: DateTime, options: FormatRelativeOptions?): ![]u8;
export fn formatDuration(allocator: std.mem.Allocator, duration: Duration, options: FormatDurationOptions?): ![]u8;
export fn isProtectedDayOfYearToken(token: &[]u8): bool;
export fn isProtectedWeekYearToken(token: &[]u8): bool;
export fn validateProtectedToken(token: &[]u8, allow_additional_day_of_year: bool, allow_additional_week_year: bool): !void;
export fn addLeadingZeros(allocator: std.mem.Allocator, number: i64, target_length: usize): ![]u8;
export fn formatEraToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatYearToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatLocalWeekYearToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode, week_opts: WeekOptions?): ![]u8;
export fn formatISOWeekYearToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8): ![]u8;
export fn formatExtendedYearToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8): ![]u8;
export fn formatQuarterToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatMonthToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatLocalWeekToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode, week_opts: WeekOptions?): ![]u8;
export fn formatISOWeekToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatDayOfMonthToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatDayOfYearToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatDayOfWeekToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatLocalDayOfWeekToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode, week_opts: WeekOptions?): ![]u8;
export fn formatISODayOfWeekToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatAMPMToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatHour12Token(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatHour24Token(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatMinuteToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatSecondToken(allocator: std.mem.Allocator, dt: DateTime, token: &[]u8, locale: LocaleCode): ![]u8;
export fn formatLongPatternToken(allocator: std.mem.Allocator, token: &[]u8, locale: LocaleCode): ![]u8;
export enum RangeFormatStyle {
    Short,
    Medium,
    Long
}

export class DateRangeFormatOptions {
    locale: LocaleCode?,
    style: RangeFormatStyle,
    include_time: bool,
    persian_digits: bool,
    separator: string?,
}

export fn formatDateRange(allocator: std.mem.Allocator, iv: Interval, options: DateRangeFormatOptions?): ![]u8;
export enum BucketGranularity {
    Day,
    Week,
    Month,
    Quarter,
    Year
}

export class TimelineBucket {
    bucket_start: DateTime,
    count: usize,
    jalali_year: i32,
    jalali_month: i32,
    jalali_day: i32,
}

export fn bucketStartForDate(dt: DateTime, granularity: BucketGranularity): DateTime;
export fn bucketDates(allocator: std.mem.Allocator, dates: &[]DateTime, granularity: BucketGranularity): ![]TimelineBucket;
export class ParseOptions {
    locale: LocaleCode?,
    week_starts_on: i32?,
    first_week_contains_date: i32?,
}

export fn parse(allocator: std.mem.Allocator, date_str: &[]u8, format_str: &[]u8, reference_date: DateTime, options: ParseOptions?): !DateTime;
export fn isMatch(allocator: std.mem.Allocator, date_str: &[]u8, format_str: &[]u8, options: ParseOptions?): !bool;
export fn parseISO(input: &[]u8): DateTime;
export fn parseJSON(input: &[]u8): DateTime;
export fn fromUnixTime(unix_time_sec: i64): DateTime;
export fn parseJalaliString(allocator: std.mem.Allocator, input: &[]u8): !DateTime;
export enum ParserTokenKind {
    Era,
    Year,
    LocalWeekYear,
    ISOWeekYear,
    ExtendedYear,
    Quarter,
    StandAloneQuarter,
    Month,
    StandAloneMonth,
    LocalWeek,
    ISOWeek,
    DayOfMonth,
    DayOfYear,
    DayOfWeek,
    LocalDay,
    StandAloneLocalDay,
    ISODay,
    AmPm,
    AmPmMidnight,
    DayPeriod,
    Hour1To12,
    Hour0To23,
    Hour0To11,
    Hour1To24,
    Minute,
    Second,
    FractionOfSecond,
    ISOTimezoneWithZ,
    ISOTimezone,
    TimestampSeconds,
    TimestampMilliseconds
}

export class ParseFlags {
    timestamp_is_set: bool,
    era: i32?,
    year_is_two_digit: bool,
    is_pm: bool?,
    tz_offset_min: i32?,
}

export class TokenParseResult {
    value: i64,
    consumed: usize,
    is_two_digit_year: bool,
    is_pm: bool,
    valid: bool,
}

export class ParserContext {
    locale: LocaleCode,
    week_starts_on: i32,
    first_week_contains_date: i32,
    ref_year: i32,
    use_additional_week_year_tokens: bool,
    use_additional_day_of_year_tokens: bool,
}

export class SetterEntry {
    kind: ParserTokenKind,
    priority: i32,
    sub_priority: i32,
    value: i64,
    is_two_digit_year: bool,
}

export fn normalizeTwoDigitYear(two_digit_year: i32, current_year: i32): i32;
export fn isLeapYearIndex(year: i32): bool;
export fn parseNDigits(n: usize, input: &[]u8): TokenParseResult?;
export fn parseNDigitsSigned(n: usize, input: &[]u8): TokenParseResult?;
export fn parseBoundedDigits(min_d: usize, max_d: usize, input: &[]u8): TokenParseResult?;
export fn parseAnyDigitsSigned(input: &[]u8): TokenParseResult?;
export fn parseOrdinalNumber(input: &[]u8, locale: LocaleCode): TokenParseResult?;
export fn parseTimezonePattern(input: &[]u8, allow_z: bool, require_colon: bool): TokenParseResult?;
export fn parseEraToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseYearToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseLocalWeekYearToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseISOWeekYearToken(input: &[]u8, token: &[]u8): TokenParseResult?;
export fn parseExtendedYearToken(input: &[]u8, token: &[]u8): TokenParseResult?;
export fn parseQuarterToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseStandAloneQuarterToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseMonthToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseStandAloneMonthToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseLocalWeekToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseISOWeekToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseDateToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseDayOfYearToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseDayToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseLocalDayToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseStandAloneLocalDayToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseISODayToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseAMPMToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseAMPMMidnightToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseDayPeriodToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseHour1To12Token(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseHour0To23Token(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseHour0To11Token(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseHour1To24Token(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseMinuteToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseSecondToken(input: &[]u8, token: &[]u8, ctx: ParserContext): TokenParseResult?;
export fn parseFractionOfSecondToken(input: &[]u8, token: &[]u8): TokenParseResult?;
export fn parseISOTimezoneWithZToken(input: &[]u8, token: &[]u8): TokenParseResult?;
export fn parseISOTimezoneToken(input: &[]u8, token: &[]u8): TokenParseResult?;
export fn parseTimestampSecondsToken(input: &[]u8): TokenParseResult?;
export fn parseTimestampMillisecondsToken(input: &[]u8): TokenParseResult?;
export fn validateJalaliDayOfMonth(year: i32, month_0based: i32, day: i32): bool;
export fn validateJalaliDayOfYear(year: i32, day_of_year: i32): bool;
export fn applySetterEntry(dt: DateTime, entry: SetterEntry, flags: &mut ParseFlags, ctx: ParserContext): DateTime;
export enum JalaliSeason {
    Bahar = 0,
    Tabestan = 1,
    Paeez = 2,
    Zemestan = 3
}

export fn nowruzDate(jy: i32): DateTime;
export fn nowruzGregorian(jy: i32): GregorianParts;
export fn isNowruz(dt: DateTime): bool;
export fn isNowruzPeriod(dt: DateTime): bool;
export fn daysUntilNowruz(dt: DateTime): i64?;
export fn seasonOfDate(dt: DateTime): JalaliSeason?;
export fn seasonName(season: JalaliSeason, locale: LocaleCode): string;
export fn seasonBounds(jy: i32, season: JalaliSeason): Interval;
export fn seasonLength(jy: i32, season: JalaliSeason): i32;
export fn getFiscalYear(dt: DateTime): i32?;
export fn getNimsal(dt: DateTime): i32?;
export fn nimsalBounds(jy: i32, nimsal: i32): Interval;
export class JalaliLeapInfo {
    year: i32,
    is_leap: bool,
    days_in_year: i32,
    esfand_days: i32,
    cycle_position: i32,
    prev_leap_year: i32,
    next_leap_year: i32,
}

export fn analyzeJalaliLeapYear(jy: i32): JalaliLeapInfo;
export fn countLeapYearsInRange(start_jy: i32, end_jy: i32): i32;
export class JalaliAge {
    years: i32,
    months: i32,
    days: i32,
    total_days: i64,
    next_birthday: DateTime,
    days_until_next_birthday: i64,
    is_birthday_today: bool,
}

export fn calculateJalaliAge(birth_date: DateTime, reference_date: DateTime): JalaliAge?;
export class JalaliCalendarCell {
    date: DateTime,
    jy: i32,
    jm: i32,
    jd: i32,
    gy: i32,
    gm: i32,
    gd: i32,
    weekday: i32,
    in_current_month: bool,
    is_friday: bool,
    is_weekend: bool,
    is_today: bool,
}

export class JalaliMonthGrid {
    year: i32,
    month: i32,
    days_in_month: i32,
    week_starts_on: i32,
    cells: [42]JalaliCalendarCell,
}

export fn buildJalaliMonthGrid(jy: i32, jm_1based: i32, week_starts_on: i32, today: DateTime?): JalaliMonthGrid;
export class JalaliMonthSummary {
    year: i32,
    month: i32,
    days: i32,
    first_weekday: i32,
    start_gregorian: GregorianParts,
    end_gregorian: GregorianParts,
}

export class JalaliYearSummary {
    year: i32,
    is_leap: bool,
    total_days: i32,
    months: [12]JalaliMonthSummary,
}

export fn buildJalaliYearSummary(jy: i32): JalaliYearSummary;
export fn renderJalaliMonthCalendar(allocator: std.mem.Allocator, jy: i32, jm_1based: i32, locale: LocaleCode): ![]u8;
export fn gregorianToJalaliBatch(allocator: std.mem.Allocator, gregorian_dates: &[]GregorianParts): ![]JalaaliParts;
export fn jalaliToGregorianBatch(allocator: std.mem.Allocator, jalali_dates: &[]JalaaliParts): ![]GregorianParts;
export enum RecurrenceFrequency {
    Daily,
    Weekly,
    Monthly,
    Quarterly,
    Yearly
}

export class RecurrenceRule {
    frequency: RecurrenceFrequency,
    interval: i64,
    count: usize?,
    until: DateTime?,
    by_weekday_mask: u8,
    by_month_day: i32?,
    by_month: i32?,
    skip_weekends: bool,
    skip_iranian_weekends: bool,
    max_iterations: usize,
}

export fn matchesRuleFilters(rule: RecurrenceRule, dt: DateTime): bool;
export fn generateOccurrences(allocator: std.mem.Allocator, rule: RecurrenceRule, start: DateTime): ![]DateTime;
export fn nextOccurrence(rule: RecurrenceRule, start: DateTime, after: DateTime): DateTime?;
export fn intersectIntervals(a: Interval, b: Interval): Interval?;
export fn intervalGap(a: Interval, b: Interval): Interval?;
export fn mergeOverlappingIntervals(allocator: std.mem.Allocator, intervals: &[]Interval): ![]Interval;
export fn subtractInterval(allocator: std.mem.Allocator, base: Interval, cut: Interval): ![]Interval;
export fn splitIntervalByJalaliMonths(allocator: std.mem.Allocator, iv: Interval): ![]Interval;
export fn totalDurationMsOfIntervals(allocator: std.mem.Allocator, intervals: &[]Interval): !i64;
export fn sortDatesAsc(allocator: std.mem.Allocator, dates: &[]DateTime): ![]DateTime;
export fn sortDatesDesc(allocator: std.mem.Allocator, dates: &[]DateTime): ![]DateTime;
export fn deduplicateDates(allocator: std.mem.Allocator, dates: &[]DateTime): ![]DateTime;
export fn filterDatesInInterval(allocator: std.mem.Allocator, dates: &[]DateTime, iv: Interval): ![]DateTime;
export enum NamedTimeZone {
    UTC,
    AsiaTehran,
    AsiaKabul,
    AsiaDushanbe,
    AsiaDubai,
    AsiaBaghdad,
    AsiaIstanbul,
    EuropeLondon,
    EuropeBerlin,
    AmericaNewYork,
    AmericaLosAngeles,
    AsiaTokyo
}

export class TimeZoneInfo {
    id: NamedTimeZone,
    iana_name: string,
    standard_offset_min: i32,
    standard_abbr: string,
    dst_offset_min: i32,
    dst_abbr: string,
    has_historical_dst: bool,
}

export fn getTimeZoneInfo(tz: NamedTimeZone): TimeZoneInfo;
export fn parseTimeZoneName(name: &[]u8): NamedTimeZone?;
export fn isIranDstActive(dt: DateTime): bool;
export fn getIranOffsetMinutes(dt: DateTime): i32;
export fn getTimeZoneOffsetMinutes(dt: DateTime, tz: NamedTimeZone): i32;
export fn toZonedTime(dt: DateTime, tz: NamedTimeZone): DateTime;
export fn fromJalaliInTimeZone(year: i32, month_0based: i32, day: i32, hours: i32, minutes: i32, seconds: i32, milliseconds: i32, tz: NamedTimeZone): DateTime;
export fn formatInTimeZone(allocator: std.mem.Allocator, dt: DateTime, tz: NamedTimeZone, format_str: &[]u8, options: FormatOptions?): ![]u8;
export fn fpAdd(duration: Duration, dt: DateTime): DateTime;
export fn fpAddMilliseconds(amount: i64, dt: DateTime): DateTime;
export fn fpAddSeconds(amount: i64, dt: DateTime): DateTime;
export fn fpAddMinutes(amount: i64, dt: DateTime): DateTime;
export fn fpAddHours(amount: i64, dt: DateTime): DateTime;
export fn fpAddDays(amount: i64, dt: DateTime): DateTime;
export fn fpAddBusinessDays(amount: i64, dt: DateTime): DateTime;
export fn fpAddWeeks(amount: i64, dt: DateTime): DateTime;
export fn fpAddMonths(amount: i64, dt: DateTime): DateTime;
export fn fpAddQuarters(amount: i64, dt: DateTime): DateTime;
export fn fpAddYears(amount: i64, dt: DateTime): DateTime;
export fn fpAddISOWeekYears(amount: i64, dt: DateTime): DateTime;
export fn fpSub(duration: Duration, dt: DateTime): DateTime;
export fn fpSubMilliseconds(amount: i64, dt: DateTime): DateTime;
export fn fpSubSeconds(amount: i64, dt: DateTime): DateTime;
export fn fpSubMinutes(amount: i64, dt: DateTime): DateTime;
export fn fpSubHours(amount: i64, dt: DateTime): DateTime;
export fn fpSubDays(amount: i64, dt: DateTime): DateTime;
export fn fpSubBusinessDays(amount: i64, dt: DateTime): DateTime;
export fn fpSubWeeks(amount: i64, dt: DateTime): DateTime;
export fn fpSubMonths(amount: i64, dt: DateTime): DateTime;
export fn fpSubQuarters(amount: i64, dt: DateTime): DateTime;
export fn fpSubYears(amount: i64, dt: DateTime): DateTime;
export fn fpSubISOWeekYears(amount: i64, dt: DateTime): DateTime;
export fn fpSet(values: SetValues, dt: DateTime): DateTime;
export fn fpSetYear(year: i32, dt: DateTime): DateTime;
export fn fpSetMonth(month: i32, dt: DateTime): DateTime;
export fn fpSetDate(day: i32, dt: DateTime): DateTime;
export fn fpSetDay(day: i32, options: WeekOptions?, dt: DateTime): DateTime;
export fn fpSetISODay(iso_day: i32, dt: DateTime): DateTime;
export fn fpSetDayOfYear(doy: i32, dt: DateTime): DateTime;
export fn fpSetHours(hours: i32, dt: DateTime): DateTime;
export fn fpSetMinutes(minutes: i32, dt: DateTime): DateTime;
export fn fpSetSeconds(seconds: i32, dt: DateTime): DateTime;
export fn fpSetMilliseconds(ms: i32, dt: DateTime): DateTime;
export fn fpSetQuarter(quarter: i32, dt: DateTime): DateTime;
export fn fpSetWeek(week: i32, options: WeekOptions?, dt: DateTime): DateTime;
export fn fpSetWeekYear(wy: i32, options: WeekOptions?, dt: DateTime): DateTime;
export fn fpSetISOWeek(iw: i32, dt: DateTime): DateTime;
export fn fpSetISOWeekYear(iy: i32, dt: DateTime): DateTime;
export fn fpStartOfWeek(options: WeekOptions?, dt: DateTime): DateTime;
export fn fpEndOfWeek(options: WeekOptions?, dt: DateTime): DateTime;
export fn fpLastDayOfWeek(options: WeekOptions?, dt: DateTime): DateTime;
export fn fpNextDay(target_day: i32, dt: DateTime): DateTime;
export fn fpPreviousDay(target_day: i32, dt: DateTime): DateTime;
export fn fpRoundToNearestMinutes(options: NearestOptions?, dt: DateTime): DateTime;
export fn fpRoundToNearestHours(options: NearestOptions?, dt: DateTime): DateTime;
export fn fpClamp(iv: Interval, dt: DateTime): DateTime;
export fn fpDifferenceInMilliseconds(earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInSeconds(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInMinutes(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInHours(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInDays(earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInBusinessDays(earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInWeeks(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInMonths(earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInQuarters(options: RoundingOptions?, earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInYears(earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInCalendarDays(earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInCalendarMonths(earlier: DateTime, later: DateTime): i64?;
export fn fpDifferenceInCalendarYears(earlier: DateTime, later: DateTime): i64?;
export fn fpIsAfter(date_to_compare: DateTime, date: DateTime): bool;
export fn fpIsBefore(date_to_compare: DateTime, date: DateTime): bool;
export fn fpIsEqual(right: DateTime, left: DateTime): bool;
export fn fpIsSameDay(right: DateTime, left: DateTime): bool;
export fn fpIsSameMonth(right: DateTime, left: DateTime): bool;
export fn fpIsSameYear(right: DateTime, left: DateTime): bool;
export fn fpIsWithinInterval(iv: Interval, dt: DateTime): bool;
export enum DateOpKind {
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
    Clamp
}

export class DateOp {
    kind: DateOpKind,
    amount: i64,
    clamp_interval: Interval,
    week_options: WeekOptions?,
}

export fn applyDateOp(dt: DateTime, op: DateOp): DateTime;
export fn pipeDate(initial: DateTime, ops: &[]DateOp): DateTime;
export fn mapDates(allocator: std.mem.Allocator, dates: &[]DateTime, ops: &[]DateOp): ![]DateTime;
export enum DatePredicateKind {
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
    IsInJalaliYear
}

export class DatePredicate {
    kind: DatePredicateKind,
    target_date: DateTime,
    target_interval: Interval,
    target_value: i32,
}

export fn evalDatePredicate(dt: DateTime, pred: DatePredicate): bool;
export fn filterDates(allocator: std.mem.Allocator, dates: &[]DateTime, pred: DatePredicate): ![]DateTime;
export enum ObservanceCategory {
    NationalHoliday,
    CulturalFestival,
    SeasonalMilestone,
    Custom
}

export class SolarHijriObservance {
    month: i32,
    day: i32,
    title_fa: string,
    title_en: string,
    is_public_holiday: bool,
    category: ObservanceCategory,
}

export fn findObservance(dt: DateTime): SolarHijriObservance?;
export fn isSolarHijriPublicHoliday(dt: DateTime): bool;
export fn isIranianNonWorkingDay(dt: DateTime): bool;
export fn chaharshanbeSuriDate(jy: i32): DateTime;
export fn yaldaNightDate(jy: i32): DateTime;
export fn getObservancesInMonth(allocator: std.mem.Allocator, jm_1based: i32): ![]SolarHijriObservance;
export fn observanceTitle(obs: SolarHijriObservance, locale: LocaleCode): string;
export fn addWorkingDaysExcludingHolidays(dt: DateTime, amount: i64, include_thursday_off: bool, extra_holidays: &[]DateTime): DateTime;
export fn countWorkingDaysInInterval(iv: Interval, include_thursday_off: bool, extra_holidays: &[]DateTime): i64?;
export class DayWorkWindow {
    enabled: bool,
    open_minute: i32,
    close_minute: i32,
}

export class BusinessSchedule {
    days: [7]DayWorkWindow,
    exclude_solar_hijri_holidays: bool,
}

export fn iranianPrivateSchedule(): BusinessSchedule;
export fn iranianGovernmentSchedule(): BusinessSchedule;
export fn internationalStandardSchedule(): BusinessSchedule;
export fn workWindowForDate(schedule: BusinessSchedule, dt: DateTime): DayWorkWindow;
export fn isDuringBusinessHours(schedule: BusinessSchedule, dt: DateTime): bool;
export fn nextBusinessInstant(schedule: BusinessSchedule, dt: DateTime): DateTime;
export fn addBusinessMinutes(schedule: BusinessSchedule, dt: DateTime, minutes: i64): DateTime;
export fn addBusinessHours(schedule: BusinessSchedule, dt: DateTime, hours: i64): DateTime;
export fn differenceInBusinessMinutes(schedule: BusinessSchedule, end_dt: DateTime, start_dt: DateTime): i64?;
export fn weeklyBusinessMinutes(schedule: BusinessSchedule): i32;
export class JalaliCronExpr {
    minutes: u64,
    hours: u32,
    days: u32,
    months: u16,
    weekdays: u8,
    valid: bool,
}

export fn parseJalaliCron(expr: &[]u8): !JalaliCronExpr;
export fn matchesJalaliCron(cron: JalaliCronExpr, dt: DateTime): bool;
export fn nextJalaliCronRun(cron: JalaliCronExpr, after: DateTime): DateTime?;
export fn nextJalaliCronRuns(allocator: std.mem.Allocator, cron: JalaliCronExpr, after: DateTime, count: usize): ![]DateTime;
export fn durationFromMilliseconds(ms: i64): Duration;
export fn durationFromSeconds(total_seconds: i64): Duration;
export fn durationFromMinutes(total_minutes: i64): Duration;
export fn durationFromHours(total_hours: i64): Duration;
export fn durationFromDays(days: i64): Duration;
export fn durationFromYMD(years: i64, months: i64, days: i64): Duration;
export fn durationBetween(start: DateTime, end: DateTime): Duration?;
export fn addDurations(a: Duration, b: Duration): Duration;
export fn subDurations(a: Duration, b: Duration): Duration;
export fn scaleDuration(d: Duration, factor: i64): Duration;
export fn normalizeDuration(d: Duration): Duration;
export fn compareDurations(a: Duration, b: Duration): i32;
export fn durationToSeconds(d: Duration): i64;
export fn durationToMinutes(d: Duration): i64;
export fn durationToHours(d: Duration): i64;
export fn durationToDays(d: Duration): i64;
export fn parseISODuration(input: &[]u8): Duration?;
export fn formatCompactDuration(allocator: std.mem.Allocator, d: Duration, locale: LocaleCode, persian_digits: bool): ![]u8;
export fn toJulianDate(dt: DateTime): f64?;
export fn fromJulianDate(jd: f64): DateTime;
export fn toModifiedJulianDate(dt: DateTime): f64?;
export fn fromModifiedJulianDate(mjd: f64): DateTime;
export fn toRataDie(dt: DateTime): i64?;
export fn fromRataDie(rd: i64): DateTime;
export fn toExcelSerial1900(dt: DateTime): f64?;
export fn fromExcelSerial1900(serial: f64): DateTime;
export fn toExcelSerial1904(dt: DateTime): f64?;
export fn fromExcelSerial1904(serial: f64): DateTime;
export fn toNtpSeconds(dt: DateTime): i64?;
export fn fromNtpSeconds(ntp_sec: i64): DateTime;
export class GpsTime {
    week: i64,
    seconds_of_week: i64,
    milliseconds: i64,
}

export fn toGpsTime(dt: DateTime): GpsTime?;
export fn fromGpsTime(gps: GpsTime): DateTime;
export fn toJulianCenturiesJ2000(dt: DateTime): f64?;
export fn toUnixMicroseconds(dt: DateTime): i64?;
export fn fromUnixMicroseconds(us: i64): DateTime;
export fn toUnixNanoseconds(dt: DateTime): i128?;
export fn fromUnixNanoseconds(ns: i128): DateTime;
export class NowruzAnchor {
    jy: i32,
    gy: i32,
    gm: i32,
    gd: i32,
    is_leap: bool,
    jdn: i64,
    weekday: i32,
}

export fn lookupNowruzAnchor(jy: i32): NowruzAnchor;
export fn verifyJalaliYearRoundTrip(jy: i32): bool;
export fn jalaliYearEpochBounds(jy: i32): Interval;
export class HijriParts {
    hy: i32,
    hm: i32,
    hd: i32,
    valid: bool,
}

export class TriCalendarDate {
    jalali: JalaaliParts,
    gregorian: GregorianParts,
    hijri: HijriParts,
    jdn: i64,
}

export fn isLeapHijriYear(hy: i32): bool;
export fn hijriMonthLength(hy: i32, hm: i32): i32;
export fn hijriYearLength(hy: i32): i32;
export fn isValidHijriDate(hy: i32, hm: i32, hd: i32): bool;
export fn h2d(hy: i32, hm: i32, hd: i32): i64;
export fn d2h(jdn: i64): HijriParts;
export fn jalaliToHijri(jy: i32, jm: i32, jd: i32): HijriParts;
export fn hijriToJalali(hy: i32, hm: i32, hd: i32): JalaaliParts;
export fn gregorianToHijri(gy: i32, gm: i32, gd: i32): HijriParts;
export fn hijriToGregorian(hy: i32, hm: i32, hd: i32): GregorianParts;
export fn toHijri(dt: DateTime): HijriParts;
export fn fromHijri(hy: i32, hm: i32, hd: i32): DateTime;
export fn toTriCalendarDate(dt: DateTime): TriCalendarDate?;
export fn hijriMonthName(hm_1based: i32, locale: LocaleCode): string;
export fn formatHijriDate(allocator: std.mem.Allocator, dt: DateTime, locale: LocaleCode, persian_digits: bool): ![]u8;
export fn toJalaliCompactInt(dt: DateTime): i64?;
export fn fromJalaliCompactInt(code: i64): DateTime;
export fn toJalaliCompactDateTimeInt(dt: DateTime): i64?;
export fn fromJalaliCompactDateTimeInt(code: i64): DateTime;
export fn toJalaliYearMonthInt(dt: DateTime): i32?;
export fn formatRFC2822(allocator: std.mem.Allocator, dt: DateTime): ![]u8;
export fn parseRFC2822(input: &[]u8): DateTime;
export fn parseRFC7231(input: &[]u8): DateTime;
export fn formatJalaliSqlDate(allocator: std.mem.Allocator, dt: DateTime): ![]u8;
export fn formatJalaliSlashDate(allocator: std.mem.Allocator, dt: DateTime): ![]u8;
export fn formatJalaliSlashDateTime(allocator: std.mem.Allocator, dt: DateTime): ![]u8;
export enum ValidationErrorCode {
    None,
    InvalidDate,
    YearOutOfRange,
    MonthOutOfRange,
    DayOutOfRange,
    DayExceedsMonthLength,
    NonLeapEsfand30,
    HourOutOfRange,
    MinuteOutOfRange,
    SecondOutOfRange,
    MillisecondOutOfRange,
    ReversedInterval,
    BeforeMinBound,
    AfterMaxBound
}

export class ValidationResult {
    ok: bool,
    code: ValidationErrorCode,
    message_en: string,
    message_fa: string,
}

export fn validateJalaliDate(jy: i32, jm_1based: i32, jd: i32): ValidationResult;
export fn validateJalaliDateTime(jy: i32, jm_1based: i32, jd: i32, hours: i32, minutes: i32, seconds: i32, milliseconds: i32): ValidationResult;
export fn validateDateRange(iv: Interval): ValidationResult;
export fn validateDateBounds(dt: DateTime, min_bound: DateTime?, max_bound: DateTime?): ValidationResult;
export fn clampJalaliComponents(jy: i32, jm_1based: i32, jd: i32): JalaaliParts;
export fn parseFlexibleJalaliDate(allocator: std.mem.Allocator, input: &[]u8): !DateTime;
export fn isLeapBirashkYear(jy: i32): bool;
export fn birashkCyclePosition(jy: i32): i32;
export class LeapComparisonSummary {
    start_year: i32,
    end_year: i32,
    total_years: i32,
    arithmetic_leaps: i32,
    birashk_leaps: i32,
    disagreements: i32,
}

export fn compareLeapAlgorithms(start_jy: i32, end_jy: i32): LeapComparisonSummary;
export fn estimateVernalEquinoxUTC(gy: i32): DateTime;
export fn estimateTahvilSalUTC(jy: i32): DateTime;
export enum SolarBorj {
    Hamal = 0,
    Sawr = 1,
    Jawza = 2,
    Saratan = 3,
    Asad = 4,
    Sonbola = 5,
    Mizan = 6,
    Aqrab = 7,
    Qaws = 8,
    Jadi = 9,
    Dalw = 10,
    Hut = 11
}

export fn borjOfDate(dt: DateTime): SolarBorj?;
export fn borjName(borj: SolarBorj, locale: LocaleCode): string;
export fn jalaliYearProgress(dt: DateTime): f64?;
