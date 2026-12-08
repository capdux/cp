// Business-hours and SLA deadline calculator tailored for Iranian (Sat-Wed / Sat-Thu) and
// international (Mon-Fri) work schedules in the Jalali calendar.

const std = @import("std");
import {
    DateTime,
    Interval,
    DateFnsError,
    millisecondsInMinute,
    millisecondsInHour,
    millisecondsInDay,
    isValid,
    invalidDate,
    toDate,
    fromEpochMsWithOffset,
    epochMsToJdn,
    epochMsToTimeParts,
    jdnAndTimeToEpochMs,
    minI64,
    maxI64,
    absI64,
} from "./core.cp";
import {
    getDay,
} from "./getters.cp";
import {
    addDays,
    addMinutes,
} from "./arithmetic.cp";
import {
    startOfDay,
} from "./boundaries.cp";
import {
    isSameDay,
} from "./predicates.cp";
import {
    isSolarHijriPublicHoliday,
} from "./holidays.cp";

// ============================================================================
// Business Schedule Types & Standard Presets
// ============================================================================

/// Working window for a single day of the week (minutes since midnight, e.g. 09:00 = 540, 17:00 = 1020).
pub struct DayWorkWindow {
    pub enabled: bool = false,
    pub open_minute: i32 = 540,   // 09:00
    pub close_minute: i32 = 1020, // 17:00
}

/// Complete 7-day weekly business schedule (indexed `0` = Sunday .. `6` = Saturday).
pub struct BusinessSchedule {
    pub days: [7]DayWorkWindow = undefined,
    pub exclude_solar_hijri_holidays: bool = true,
}

/// Standard Iranian private-sector schedule:
/// - Saturday..Wednesday: 08:30 - 17:00 (510..1020)
/// - Thursday: 08:30 - 13:00 (510..780)
/// - Friday: closed
pub fn iranianPrivateSchedule(): BusinessSchedule {
    let s = BusinessSchedule{
        .days = undefined,
        .exclude_solar_hijri_holidays = true,
    };
    s.days[0] = DayWorkWindow{ .enabled = true, .open_minute = 510, .close_minute = 1020 }; // Sun
    s.days[1] = DayWorkWindow{ .enabled = true, .open_minute = 510, .close_minute = 1020 }; // Mon
    s.days[2] = DayWorkWindow{ .enabled = true, .open_minute = 510, .close_minute = 1020 }; // Tue
    s.days[3] = DayWorkWindow{ .enabled = true, .open_minute = 510, .close_minute = 1020 }; // Wed
    s.days[4] = DayWorkWindow{ .enabled = true, .open_minute = 510, .close_minute = 780 };  // Thu (half day)
    s.days[5] = DayWorkWindow{ .enabled = false, .open_minute = 0, .close_minute = 0 };    // Fri (closed)
    s.days[6] = DayWorkWindow{ .enabled = true, .open_minute = 510, .close_minute = 1020 }; // Sat
    return s;
}

/// Standard Iranian government / banking schedule:
/// - Saturday..Wednesday: 07:30 - 14:30 (450..870)
/// - Thursday & Friday: closed
pub fn iranianGovernmentSchedule(): BusinessSchedule {
    let s = BusinessSchedule{
        .days = undefined,
        .exclude_solar_hijri_holidays = true,
    };
    s.days[0] = DayWorkWindow{ .enabled = true, .open_minute = 450, .close_minute = 870 }; // Sun
    s.days[1] = DayWorkWindow{ .enabled = true, .open_minute = 450, .close_minute = 870 }; // Mon
    s.days[2] = DayWorkWindow{ .enabled = true, .open_minute = 450, .close_minute = 870 }; // Tue
    s.days[3] = DayWorkWindow{ .enabled = true, .open_minute = 450, .close_minute = 870 }; // Wed
    s.days[4] = DayWorkWindow{ .enabled = false, .open_minute = 0, .close_minute = 0 };    // Thu
    s.days[5] = DayWorkWindow{ .enabled = false, .open_minute = 0, .close_minute = 0 };    // Fri
    s.days[6] = DayWorkWindow{ .enabled = true, .open_minute = 450, .close_minute = 870 }; // Sat
    return s;
}

/// Standard international Mon-Fri 09:00 - 17:00 schedule.
pub fn internationalStandardSchedule(): BusinessSchedule {
    let s = BusinessSchedule{
        .days = undefined,
        .exclude_solar_hijri_holidays = false,
    };
    s.days[0] = DayWorkWindow{ .enabled = false, .open_minute = 0, .close_minute = 0 };    // Sun
    s.days[1] = DayWorkWindow{ .enabled = true, .open_minute = 540, .close_minute = 1020 }; // Mon
    s.days[2] = DayWorkWindow{ .enabled = true, .open_minute = 540, .close_minute = 1020 }; // Tue
    s.days[3] = DayWorkWindow{ .enabled = true, .open_minute = 540, .close_minute = 1020 }; // Wed
    s.days[4] = DayWorkWindow{ .enabled = true, .open_minute = 540, .close_minute = 1020 }; // Thu
    s.days[5] = DayWorkWindow{ .enabled = true, .open_minute = 540, .close_minute = 1020 }; // Fri
    s.days[6] = DayWorkWindow{ .enabled = false, .open_minute = 0, .close_minute = 0 };    // Sat
    return s;
}

// ============================================================================
// Business-Hours Queries & SLA Arithmetic
// ============================================================================

/// Returns the `DayWorkWindow` active on `dt`'s calendar date (disabled if holiday).
pub fn workWindowForDate(schedule: BusinessSchedule, dt: DateTime): DayWorkWindow {
    if (!isValid(dt)) return DayWorkWindow{};
    if (schedule.exclude_solar_hijri_holidays && isSolarHijriPublicHoliday(dt)) {
        return DayWorkWindow{};
    }
    const wd = getDay(dt) ?? return DayWorkWindow{};
    return schedule.days[@as(usize, @intCast(wd))];
}

/// Returns `true` if `dt` falls strictly within open business hours `[open_minute, close_minute)`.
pub fn isDuringBusinessHours(schedule: BusinessSchedule, dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const win = workWindowForDate(schedule, dt);
    if (!win.enabled || win.close_minute <= win.open_minute) return false;
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const cur_min = t.hours * 60 + t.minutes;
    return cur_min >= win.open_minute && cur_min < win.close_minute;
}

/// Constructs a `DateTime` on the same calendar date as `dt` at `minute_of_day`.
fn dateAtMinuteOfDay(dt: DateTime, minute_of_day: i32): DateTime {
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, 0, @as(i64, minute_of_day), 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Advances `dt` to the next instant that is inside business hours (returns `dt` unchanged if already open).
pub fn nextBusinessInstant(schedule: BusinessSchedule, dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (isDuringBusinessHours(schedule, dt)) return toDate(dt);

    let cursor = toDate(dt);
    let guard: usize = 0;
    while (guard < 400) : (guard += 1) {
        const win = workWindowForDate(schedule, cursor);
        if (win.enabled && win.close_minute > win.open_minute) {
            const t = epochMsToTimeParts(cursor.epoch_ms, cursor.tz_offset_min);
            const cur_min = t.hours * 60 + t.minutes;
            if (cur_min < win.open_minute) {
                return dateAtMinuteOfDay(cursor, win.open_minute);
            }
            if (cur_min < win.close_minute) {
                return cursor;
            }
        }
        cursor = startOfDay(addDays(cursor, 1));
    }
    return invalidDate();
}

/// Adds `minutes` of active business time to `dt` according to `schedule` (SLA deadline calculation).
pub fn addBusinessMinutes(schedule: BusinessSchedule, dt: DateTime, minutes: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (minutes <= 0) return toDate(dt);

    let remaining = minutes;
    let cursor = nextBusinessInstant(schedule, dt);
    if (!isValid(cursor)) return invalidDate();

    let guard: usize = 0;
    while (remaining > 0 && guard < 10_000) : (guard += 1) {
        const win = workWindowForDate(schedule, cursor);
        if (!win.enabled || win.close_minute <= win.open_minute) {
            cursor = nextBusinessInstant(schedule, startOfDay(addDays(cursor, 1)));
            continue;
        }

        const close_dt = dateAtMinuteOfDay(cursor, win.close_minute);
        const avail_ms = close_dt.epoch_ms - cursor.epoch_ms;
        const avail_min = @divTrunc(avail_ms, millisecondsInMinute);

        if (remaining <= avail_min) {
            return addMinutes(cursor, remaining);
        }

        remaining -= avail_min;
        cursor = nextBusinessInstant(schedule, startOfDay(addDays(cursor, 1)));
        if (!isValid(cursor)) return invalidDate();
    }

    return cursor;
}

/// Adds `hours` of active business time (`hours * 60` business minutes) to `dt`.
pub fn addBusinessHours(schedule: BusinessSchedule, dt: DateTime, hours: i64): DateTime {
    return addBusinessMinutes(schedule, dt, hours * 60);
}

/// Computes the total number of elapsed business minutes between `start` and `end` under `schedule`.
pub fn differenceInBusinessMinutes(
    schedule: BusinessSchedule,
    end_dt: DateTime,
    start_dt: DateTime,
): i64? {
    if (!isValid(start_dt) || !isValid(end_dt)) return null;
    if (start_dt.epoch_ms == end_dt.epoch_ms) return 0;

    const sign: i64 = if (end_dt.epoch_ms < start_dt.epoch_ms) -1 else 1;
    const lo = if (sign > 0) start_dt else end_dt;
    const hi = if (sign > 0) end_dt else start_dt;

    let total_min: i64 = 0;
    let day_cursor = startOfDay(lo);
    const hi_day = startOfDay(hi);

    let guard: usize = 0;
    while (day_cursor.epoch_ms <= hi_day.epoch_ms && guard < 50_000) : (guard += 1) {
        const win = workWindowForDate(schedule, day_cursor);
        if (win.enabled && win.close_minute > win.open_minute) {
            const win_start = dateAtMinuteOfDay(day_cursor, win.open_minute).epoch_ms;
            const win_end = dateAtMinuteOfDay(day_cursor, win.close_minute).epoch_ms;
            const seg_lo = maxI64(win_start, lo.epoch_ms);
            const seg_hi = minI64(win_end, hi.epoch_ms);
            if (seg_hi > seg_lo) {
                total_min += @divTrunc(seg_hi - seg_lo, millisecondsInMinute);
            }
        }
        day_cursor = addDays(day_cursor, 1);
    }

    return sign * total_min;
}

/// Returns total scheduled working minutes in a full 7-day week (ignoring holidays).
pub fn weeklyBusinessMinutes(schedule: BusinessSchedule): i32 {
    let total: i32 = 0;
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        const w = schedule.days[i];
        if (w.enabled && w.close_minute > w.open_minute) {
            total += w.close_minute - w.open_minute;
        }
    }
    return total;
}
