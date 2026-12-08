// Comprehensive test suite for packages/date-fns-jalali (npm/date-fns-jalali@4.4.0-2)
// Tests Jalali <-> Gregorian exact conversions, leap years (1399/1403), Esfand 29/30 days,
// getters/setters, add/sub across Jalali month boundaries (31/30/29-day months),
// startOf/endOf/lastDayOf/next*/previous*, differenceIn*, predicates, eachDayOfInterval,
// format/parse with fa-IR & en-US locales, Hijri bridge, Iran DST, Cron, and FP pipelines.

const std = @import("std");
import {
    VERSION,
    DateTime,
    Duration,
    Interval,
    WeekOptions,
    RoundingMethod,
    RoundingOptions,
    LocaleCode,
    FormatOptions,
    ParseOptions,
    SetValues,
    NamedTimeZone,
    JalaliSeason,
    DateOp,
    DateOpKind,
    RangeFormatStyle,
    DateRangeFormatOptions,
    daysInWeek,
    millisecondsInDay,
    toJalaali,
    toGregorian,
    j2d,
    d2j,
    g2d,
    d2g,
    isValidJalaaliDate,
    isLeapJalaaliYear,
    jalaaliMonthLength,
    fromJalali,
    fromJalaliYMD,
    fromGregorianYMD,
    isValid,
    invalidDate,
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
    getWeek,
    getISOWeek,
    getWeekOfMonth,
    getWeeksInMonth,
    getOverlappingDaysInIntervals,
    set,
    setYear,
    setMonth,
    setDate,
    setDayOfYear,
    setQuarter,
    add,
    addDays,
    addWeeks,
    addMonths,
    addQuarters,
    addYears,
    addBusinessDays,
    sub,
    subDays,
    subMonths,
    subYears,
    daysToWeeks,
    weeksToDays,
    hoursToMinutes,
    minutesToSeconds,
    yearsToMonths,
    startOfDay,
    endOfDay,
    startOfMonth,
    endOfMonth,
    startOfQuarter,
    endOfQuarter,
    startOfYear,
    endOfYear,
    startOfWeek,
    endOfWeek,
    lastDayOfMonth,
    lastDayOfYear,
    nextSaturday,
    previousFriday,
    clamp,
    compareAsc,
    compareDesc,
    min,
    max,
    closestIndexTo,
    differenceInDays,
    differenceInCalendarDays,
    differenceInMonths,
    differenceInCalendarMonths,
    differenceInYears,
    differenceInQuarters,
    intervalToDuration,
    isAfter,
    isBefore,
    isEqual,
    isSameDay,
    isSameMonth,
    isSameYear,
    isLeapYear,
    isWeekend,
    isWednesday,
    isFirstDayOfMonth,
    isLastDayOfMonth,
    isWithinInterval,
    areIntervalsOverlapping,
    isExists,
    eachDayOfInterval,
    eachMonthOfInterval,
    format,
    lightFormat,
    formatISO,
    formatISO9075,
    formatRFC3339,
    formatRFC7231,
    formatISODuration,
    formatDistance,
    formatDistanceStrict,
    formatRelative,
    formatDuration,
    parse,
    parseISO,
    parseJalaliString,
    fromUnixTime,
    isMatch,
    toPersianDigits,
    fromPersianDigits,
    nowruzDate,
    seasonOfDate,
    calculateJalaliAge,
    buildJalaliMonthGrid,
    verifyJalaliYearRoundTrip,
    isIranDstActive,
    getIranOffsetMinutes,
    toZonedTime,
    pipeDate,
    fpAddMonths,
    jalaliToHijri,
    hijriToJalali,
    formatDateRange,
    toJalaliCompactInt,
    fromJalaliCompactInt,
    validateJalaliDate,
    parseJalaliCron,
    matchesJalaliCron,
    nextJalaliCronRun,
    parseISODuration,
} from "../../packages/date-fns-jalali/src/index.cp";

fn expectTrue(cond: bool, msg: string): void! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{ msg });
        return error.TestExpectedEqual;
    }
}

fn testJalaliGregorianCore(): void! {
    try expectTrue(std.mem.eql(u8, VERSION, "4.4.0-2"), "VERSION should be 4.4.0-2");
    try expectTrue(daysInWeek == 7, "daysInWeek == 7");
    try expectTrue(millisecondsInDay == 86_400_000, "millisecondsInDay == 86400000");

    // 1403/01/01 (Nowruz 1403) == 2024-03-20 (Wednesday)
    const g1403 = toGregorian(1403, 1, 1);
    try expectTrue(g1403.gy == 2024 && g1403.gm == 3 && g1403.gd == 20, "1403/01/01 -> 2024-03-20");

    const j2024 = toJalaali(2024, 3, 20);
    try expectTrue(j2024.jy == 1403 && j2024.jm == 1 && j2024.jd == 1, "2024-03-20 -> 1403/01/01");

    // Leap years: 1399 and 1403 are leap; 1400, 1401, 1402, 1404 are non-leap
    try expectTrue(isLeapJalaaliYear(1399), "1399 is leap");
    try expectTrue(isLeapJalaaliYear(1403), "1403 is leap");
    try expectTrue(!isLeapJalaaliYear(1400), "1400 is not leap");
    try expectTrue(!isLeapJalaaliYear(1402), "1402 is not leap");
    try expectTrue(!isLeapJalaaliYear(1404), "1404 is not leap");

    // Esfand length: 30 in leap years, 29 otherwise
    try expectTrue(jalaaliMonthLength(1403, 12) == 30, "Esfand 1403 has 30 days");
    try expectTrue(jalaaliMonthLength(1402, 12) == 29, "Esfand 1402 has 29 days");
    try expectTrue(jalaaliMonthLength(1403, 1) == 31, "Farvardin has 31 days");
    try expectTrue(jalaaliMonthLength(1403, 6) == 31, "Shahrivar has 31 days");
    try expectTrue(jalaaliMonthLength(1403, 7) == 30, "Mehr has 30 days");

    // Validity checks
    try expectTrue(isValidJalaaliDate(1403, 12, 30), "1403/12/30 valid");
    try expectTrue(!isValidJalaaliDate(1402, 12, 30), "1402/12/30 invalid");
    try expectTrue(isExists(1403, 11, 30), "isExists(1403, 11, 30) true");
    try expectTrue(!isExists(1402, 11, 30), "isExists(1402, 11, 30) false");

    // Full year round-trip verification for both leap (1403) and non-leap (1402) years
    try expectTrue(verifyJalaliYearRoundTrip(1402), "round-trip all 365 days of 1402");
    try expectTrue(verifyJalaliYearRoundTrip(1403), "round-trip all 366 days of 1403");
}

fn testGettersAndSetters(): void! {
    const dt = fromJalali(1403, 0, 1, 14, 30, 45, 500); // 1403/01/01 14:30:45.500 (Wed)
    try expectTrue(isValid(dt), "dt valid");
    try expectTrue((getYear(dt) ?? 0) == 1403, "getYear == 1403");
    try expectTrue((getMonth(dt) ?? -1) == 0, "getMonth == 0 (Farvardin)");
    try expectTrue((getDate(dt) ?? 0) == 1, "getDate == 1");
    try expectTrue((getDay(dt) ?? -1) == 3, "getDay == 3 (Wednesday)");
    try expectTrue((getISODay(dt) ?? 0) == 3, "getISODay == 3");
    try expectTrue((getDayOfYear(dt) ?? 0) == 1, "getDayOfYear == 1");
    try expectTrue((getDaysInMonth(dt) ?? 0) == 31, "getDaysInMonth == 31");
    try expectTrue((getDaysInYear(dt) ?? 0) == 366, "getDaysInYear == 366");
    try expectTrue((getDecade(dt) ?? 0) == 1400, "getDecade == 1400");
    try expectTrue((getQuarter(dt) ?? 0) == 1, "getQuarter == 1");
    try expectTrue((getHours(dt) ?? -1) == 14, "getHours == 14");
    try expectTrue((getMinutes(dt) ?? -1) == 30, "getMinutes == 30");
    try expectTrue((getSeconds(dt) ?? -1) == 45, "getSeconds == 45");
    try expectTrue((getMilliseconds(dt) ?? -1) == 500, "getMilliseconds == 500");

    // Setters with clamping: Farvardin 31 -> setMonth(6) (Mehr, 30 days) => Mehr 30
    const far31 = fromJalaliYMD(1403, 1, 31);
    const mehr = setMonth(far31, 6);
    try expectTrue((getMonth(mehr) ?? -1) == 6 && (getDate(mehr) ?? 0) == 30, "setMonth clamps 31 -> 30");

    const updated = set(dt, SetValues{ .year = 1402, .month = 11, .date = 29 });
    try expectTrue((getYear(updated) ?? 0) == 1402 && (getMonth(updated) ?? -1) == 11 && (getDate(updated) ?? 0) == 29, "set() compound");
    try expectTrue((getDayOfYear(updated) ?? 0) == 365, "Esfand 29 1402 is day 365");
}

fn testArithmeticAndBoundaries(): void! {
    // Month boundary clamping: Farvardin 31, 1402 + 11 months -> Esfand 29, 1402
    const f31_1402 = fromJalaliYMD(1402, 1, 31);
    const esf_1402 = addMonths(f31_1402, 11);
    try expectTrue((getYear(esf_1402) ?? 0) == 1402 && (getMonth(esf_1402) ?? -1) == 11 && (getDate(esf_1402) ?? 0) == 29, "1402/01/31 + 11m = 1402/12/29");

    // Leap year Esfand 30 + 1 year -> non-leap Esfand 29
    const esf30_1403 = fromJalaliYMD(1403, 12, 30);
    const esf29_1404 = addYears(esf30_1403, 1);
    try expectTrue((getYear(esf29_1404) ?? 0) == 1404 && (getMonth(esf29_1404) ?? -1) == 11 && (getDate(esf29_1404) ?? 0) == 29, "1403/12/30 + 1y = 1404/12/29");

    // add / sub with Duration
    const start = fromJalaliYMD(1403, 1, 1);
    const plus = add(start, Duration{ .years = 1, .months = 2, .days = 5 });
    try expectTrue((getYear(plus) ?? 0) == 1404 && (getMonth(plus) ?? -1) == 2 && (getDate(plus) ?? 0) == 6, "add(Duration)");
    const back = sub(plus, Duration{ .days = 5, .months = 2, .years = 1 });
    try expectTrue(isSameDay(back, start), "sub(Duration) returns to start");

    // Unit conversions
    try expectTrue(daysToWeeks(14) == 2, "daysToWeeks(14) == 2");
    try expectTrue(weeksToDays(3) == 21, "weeksToDays(3) == 21");
    try expectTrue(hoursToMinutes(2) == 120, "hoursToMinutes(2) == 120");
    try expectTrue(minutesToSeconds(5) == 300, "minutesToSeconds(5) == 300");
    try expectTrue(yearsToMonths(2) == 24, "yearsToMonths(2) == 24");

    // startOf / endOf / lastDayOf
    const mid = fromJalali(1403, 11, 15, 10, 20, 30, 0);
    const eom = endOfMonth(mid);
    try expectTrue((getDate(eom) ?? 0) == 30 && (getHours(eom) ?? 0) == 23, "endOfMonth Esfand 1403 -> day 30 23:59:59.999");
    const soy = startOfYear(mid);
    try expectTrue((getMonth(soy) ?? -1) == 0 && (getDate(soy) ?? 0) == 1, "startOfYear -> Farvardin 1");
    const ldy = lastDayOfYear(fromJalaliYMD(1402, 5, 10));
    try expectTrue((getMonth(ldy) ?? -1) == 11 && (getDate(ldy) ?? 0) == 29, "lastDayOfYear 1402 -> Esfand 29");

    // clamp, min, max, compareAsc
    const d1 = fromJalaliYMD(1403, 1, 1);
    const d2 = fromJalaliYMD(1403, 1, 15);
    const d3 = fromJalaliYMD(1403, 2, 1);
    const clamped = clamp(d3, Interval{ .start = d1, .end = d2 });
    try expectTrue(isEqual(clamped, d2), "clamp upper bound");
    const arr: [3]DateTime = [ d2, d3, d1 ];
    try expectTrue(isEqual(min(&arr), d1), "min");
    try expectTrue(isEqual(max(&arr), d3), "max");
    try expectTrue((compareAsc(d1, d2) ?? 0) == -1, "compareAsc");
    try expectTrue((compareDesc(d1, d2) ?? 0) == 1, "compareDesc");
}

fn testDifferencesPredicatesAndIntervals(allocator: std.mem.Allocator): void! {
    const d1 = fromJalaliYMD(1403, 1, 1);
    const d2 = fromJalaliYMD(1404, 1, 1);
    try expectTrue((differenceInDays(d2, d1) ?? 0) == 366, "1403 is leap -> 366 days to 1404/01/01");
    try expectTrue((differenceInMonths(d2, d1) ?? 0) == 12, "12 months in 1 year");
    try expectTrue((differenceInYears(d2, d1) ?? 0) == 1, "1 year");
    try expectTrue((differenceInQuarters(d2, d1, null) ?? 0) == 4, "4 quarters");

    const dur = intervalToDuration(Interval{ .start = d1, .end = fromJalaliYMD(1404, 3, 10) }) orelse return error.TestExpectedEqual;
    try expectTrue(dur.years == 1 && dur.months == 2 && dur.days == 9, "intervalToDuration");

    // Predicates
    try expectTrue(isBefore(d1, d2), "isBefore");
    try expectTrue(isAfter(d2, d1), "isAfter");
    try expectTrue(isLeapYear(d1), "isLeapYear(1403)");
    try expectTrue(!isLeapYear(d2), "!isLeapYear(1404)");
    try expectTrue(isWednesday(d1), "1403/01/01 is Wednesday");
    try expectTrue(isFirstDayOfMonth(d1), "isFirstDayOfMonth");
    try expectTrue(isLastDayOfMonth(fromJalaliYMD(1403, 12, 30)), "isLastDayOfMonth Esfand 30 1403");
    try expectTrue(isWithinInterval(fromJalaliYMD(1403, 6, 15), Interval{ .start = d1, .end = d2 }), "isWithinInterval");
    try expectTrue(areIntervalsOverlapping(
        Interval{ .start = fromJalaliYMD(1403, 1, 1), .end = fromJalaliYMD(1403, 1, 20) },
        Interval{ .start = fromJalaliYMD(1403, 1, 15), .end = fromJalaliYMD(1403, 2, 1) },
        null,
    ), "areIntervalsOverlapping");

    // eachDayOfInterval & eachMonthOfInterval
    const days = try eachDayOfInterval(allocator, Interval{
        .start = fromJalaliYMD(1403, 12, 28),
        .end = fromJalaliYMD(1404, 1, 2),
    }, null);
    defer allocator.free(days);
    // 1403/12/28, 29, 30 (leap!), 1404/01/01, 02 -> 5 days
    try expectTrue(days.len == 5, "eachDayOfInterval across leap Esfand -> 5 days");

    const months = try eachMonthOfInterval(allocator, Interval{
        .start = fromJalaliYMD(1403, 1, 1),
        .end = fromJalaliYMD(1403, 12, 1),
    }, null);
    defer allocator.free(months);
    try expectTrue(months.len == 12, "eachMonthOfInterval full year -> 12 months");
}

fn testFormatAndParse(allocator: std.mem.Allocator): void! {
    const dt = fromJalali(1403, 0, 1, 9, 5, 3, 120); // 1403/01/01 09:05:03.120

    const f_en = try format(allocator, dt, "yyyy/MM/dd HH:mm:ss MMMM EEEE", FormatOptions{ .locale = LocaleCode.EnUS });
    defer allocator.free(f_en);
    try expectTrue(std.mem.eql(u8, f_en, "1403/01/01 09:05:03 Farvardin Wednesday"), "format en-US");

    const f_fa = try format(allocator, dt, "EEEE d MMMM yyyy", FormatOptions{ .locale = LocaleCode.FaIR });
    defer allocator.free(f_fa);
    try expectTrue(std.mem.eql(u8, f_fa, "چهارشنبه 1 فروردین 1403"), "format fa-IR");

    const f_light = try lightFormat(allocator, dt, "yyyy-MM-dd 'at' HH:mm");
    defer allocator.free(f_light);
    try expectTrue(std.mem.eql(u8, f_light, "1403-01-01 at 09:05"), "lightFormat");

    const f_iso = try formatISO(allocator, dt, null);
    defer allocator.free(f_iso);
    try expectTrue(std.mem.eql(u8, f_iso, "2024-03-20T09:05:03Z"), "formatISO Gregorian wire format");

    const f_9075 = try formatISO9075(allocator, dt, null);
    defer allocator.free(f_9075);
    try expectTrue(std.mem.eql(u8, f_9075, "1403-01-01 09:05:03"), "formatISO9075 Jalali");

    const f_rfc = try formatRFC7231(allocator, dt);
    defer allocator.free(f_rfc);
    try expectTrue(std.mem.eql(u8, f_rfc, "Wed, 20 Mar 2024 09:05:03 GMT"), "formatRFC7231");

    // Parse fa-IR & en-US & Persian digits
    const parsed_fa = try parse(allocator, "1403/01/01", "yyyy/MM/dd", dt, ParseOptions{ .locale = LocaleCode.FaIR });
    try expectTrue((getYear(parsed_fa) ?? 0) == 1403 && (getMonth(parsed_fa) ?? -1) == 0 && (getDate(parsed_fa) ?? 0) == 1, "parse yyyy/MM/dd");

    const parsed_fa_name = try parse(allocator, "15 مهر 1403", "dd MMMM yyyy", dt, ParseOptions{ .locale = LocaleCode.FaIR });
    try expectTrue((getYear(parsed_fa_name) ?? 0) == 1403 && (getMonth(parsed_fa_name) ?? -1) == 6 && (getDate(parsed_fa_name) ?? 0) == 15, "parse fa-IR month name");

    const parsed_persian_digits = try parseJalaliString(allocator, "۱۴۰۳/۱۲/۳۰");
    try expectTrue(isValid(parsed_persian_digits) && (getDate(parsed_persian_digits) ?? 0) == 30, "parseJalaliString Persian digits");

    try expectTrue(try isMatch(allocator, "1403/01/01", "yyyy/MM/dd", null), "isMatch valid");
    try expectTrue(!(try isMatch(allocator, "1402/12/30", "yyyy/MM/dd", null)), "isMatch rejects non-leap Esfand 30");

    // parseISO round-trip
    const iso_back = parseISO("2024-03-20T09:05:03Z");
    try expectTrue((getYear(iso_back) ?? 0) == 1403 && (getMonth(iso_back) ?? -1) == 0 && (getDate(iso_back) ?? 0) == 1, "parseISO -> Jalali 1403/01/01");

    // formatDistance fa-IR & en-US
    const dist_en = try formatDistance(allocator, fromJalaliYMD(1403, 1, 4), fromJalaliYMD(1403, 1, 1), .{ .add_suffix = true, .locale = LocaleCode.EnUS });
    defer allocator.free(dist_en);
    try expectTrue(std.mem.eql(u8, dist_en, "in 3 days"), "formatDistance en-US");

    const dist_fa = try formatDistance(allocator, fromJalaliYMD(1403, 1, 4), fromJalaliYMD(1403, 1, 1), .{ .add_suffix = true, .locale = LocaleCode.FaIR });
    defer allocator.free(dist_fa);
    try expectTrue(std.mem.eql(u8, dist_fa, "در 3 روز"), "formatDistance fa-IR");
}

fn testExtendedModules(allocator: std.mem.Allocator): void! {
    // Iran historical DST: 1400/03/01 (active, +270) vs 1403/03/01 (abolished, +210)
    const dst_1400 = fromJalaliYMD(1400, 3, 1);
    const no_dst_1403 = fromJalaliYMD(1403, 3, 1);
    try expectTrue(isIranDstActive(dst_1400), "Iran DST active in 1400/03/01");
    try expectTrue(getIranOffsetMinutes(dst_1400) == 270, "IRDT +270 in 1400");
    try expectTrue(!isIranDstActive(no_dst_1403), "Iran DST abolished in 1403");
    try expectTrue(getIranOffsetMinutes(no_dst_1403) == 210, "IRST +210 in 1403");

    // FP pipeline
    const ops: [2]DateOp = [
        DateOp{ .kind = DateOpKind.AddMonths, .amount = 6 },
        DateOp{ .kind = DateOpKind.EndOfMonth },
    ];
    const piped = pipeDate(fromJalaliYMD(1403, 1, 10), &ops);
    try expectTrue((getMonth(piped) ?? -1) == 6 && (getDate(piped) ?? 0) == 30, "pipeDate addMonths + endOfMonth");

    // Tri-calendar Hijri bridge round-trip
    const h = jalaliToHijri(1403, 1, 1);
    const j_back = hijriToJalali(h.hy, h.hm, h.hd);
    try expectTrue(j_back.jy == 1403 && j_back.jm == 1 && j_back.jd == 1, "Jalali <-> Hijri round-trip");

    // Smart date range formatting
    const rng = try formatDateRange(allocator, Interval{
        .start = fromJalaliYMD(1403, 1, 1),
        .end = fromJalaliYMD(1403, 1, 15),
    }, DateRangeFormatOptions{ .locale = LocaleCode.EnUS, .style = RangeFormatStyle.Long });
    defer allocator.free(rng);
    try expectTrue(std.mem.eql(u8, rng, "Farvardin 1 – 15, 1403"), "formatDateRange same month");

    // Compact integer encoding
    const compact = toJalaliCompactInt(fromJalaliYMD(1403, 1, 1)) ?? 0;
    try expectTrue(compact == 14030101, "toJalaliCompactInt");
    const decoded = fromJalaliCompactInt(14030101);
    try expectTrue((getYear(decoded) ?? 0) == 1403 && (getMonth(decoded) ?? -1) == 0 && (getDate(decoded) ?? 0) == 1, "fromJalaliCompactInt");

    // Jalali Cron: @nowruz (0 0 1 1 *)
    const cron = try parseJalaliCron("@nowruz");
    try expectTrue(matchesJalaliCron(cron, fromJalaliYMD(1403, 1, 1)), "cron @nowruz matches 1403/01/01");
    const next_run = nextJalaliCronRun(cron, fromJalaliYMD(1403, 1, 1)) orelse return error.TestExpectedEqual;
    try expectTrue((getYear(next_run) ?? 0) == 1404 && (getMonth(next_run) ?? -1) == 0 && (getDate(next_run) ?? 0) == 1, "next @nowruz is 1404/01/01");

    // Validation & ISO duration parser
    const v_err = validateJalaliDate(1402, 12, 30);
    try expectTrue(!v_err.ok, "validateJalaliDate rejects 1402/12/30");
    const parsed_dur = parseISODuration("P1Y2M3DT4H5M6S") orelse return error.TestExpectedEqual;
    try expectTrue(parsed_dur.years == 1 && parsed_dur.months == 2 && parsed_dur.days == 3 && parsed_dur.hours == 4, "parseISODuration");
}

pub fn main(): void! {
    const allocator = std.heap.page_allocator;

    try testJalaliGregorianCore();
    try testGettersAndSetters();
    try testArithmeticAndBoundaries();
    try testDifferencesPredicatesAndIntervals(allocator);
    try testFormatAndParse(allocator);
    try testExtendedModules(allocator);

    std.debug.print("ALL date-fns-jalali TESTS PASSED!\n", .{});
}
