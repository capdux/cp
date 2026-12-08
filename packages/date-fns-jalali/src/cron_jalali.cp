// Jalali-aware 5-field Cron expression parser, matcher, and next-run scheduler.
// Evaluates month (1=Farvardin..12=Esfand) and day-of-month (1..31) natively in the Jalali calendar!
// Supports `*`, `*/step`, `a-b`, `a-b/step`, comma lists `a,b,c`, and presets
// (`@yearly`, `@annually`, `@monthly`, `@weekly`, `@daily`, `@midnight`, `@hourly`, `@nowruz`).

const std = @import("std");
import { isDigit, isSpace } from "cap:ascii";
import {
    DateTime,
    DateFnsError,
    isValid,
    invalidDate,
    toDate,
    decomposeJalali,
    fromJalaliWithOffset,
    jalaaliMonthLength,
    trimAsciiSpace,
} from "./core.cp";
import {
    addMinutes,
    addDays,
} from "./arithmetic.cp";
import {
    startOfMinute,
} from "./boundaries.cp";

// ============================================================================
// JalaliCronExpr Representation (bitmask-based O(1) matcher)
// ============================================================================

/// Parsed 5-field Jalali cron expression using compact bitsets for O(1) matching.
pub struct JalaliCronExpr {
    pub minutes: u64 = 0,     // bits 0..59
    pub hours: u32 = 0,       // bits 0..23
    pub days: u32 = 0,        // bits 1..31 (Jalali day of month)
    pub months: u16 = 0,      // bits 1..12 (1 = Farvardin .. 12 = Esfand)
    pub weekdays: u8 = 0,     // bits 0..6  (0 = Sunday .. 6 = Saturday)
    pub valid: bool = false,
}

/// Parses an unsigned integer in `[min_val, max_val]` from `s`.
fn parseCronInt(s: []const u8, min_val: u8, max_val: u8): u8? {
    if (s.len == 0) return null;
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isDigit(s[i])) return null;
        acc = acc * 10 + @as(u32, s[i] - '0');
        if (acc > 255) return null;
    }
    const v = @as(u8, @intCast(acc));
    if (v < min_val || v > max_val) return null;
    return v;
}

/// Parses a single cron field (`*`, `*/n`, `a`, `a-b`, `a-b/n`, comma-separated) into a `u64` bitmask.
fn parseCronField(field: []const u8, min_val: u8, max_val: u8, allow_sunday_7: bool): u64? {
    if (field.len == 0) return null;
    let mask: u64 = 0;

    let start: usize = 0;
    while (start <= field.len) {
        let end = start;
        while (end < field.len && field[end] != ',') : (end += 1) {}
        const part = field[start..end];
        if (part.len == 0) return null;

        // Split optional "/step"
        let slash_idx: usize? = null;
        let k: usize = 0;
        while (k < part.len) : (k += 1) {
            if (part[k] == '/') {
                slash_idx = k;
                break;
            }
        }

        const range_part = if (si := slash_idx) part[0..si] else part;
        const step: u8 = if (si := slash_idx)
            (parseCronInt(part[si + 1 ..], 1, max_val) ?? return null)
        else
            1;

        let lo: u8 = min_val;
        let hi: u8 = max_val;

        if (std.mem.eql(u8, range_part, "*")) {
            lo = min_val;
            hi = max_val;
        } else {
            let dash_idx: usize? = null;
            let d: usize = 0;
            while (d < range_part.len) : (d += 1) {
                if (range_part[d] == '-') {
                    dash_idx = d;
                    break;
                }
            }
            if (di := dash_idx) {
                const eff_max: u8 = if (allow_sunday_7) 7 else max_val;
                lo = parseCronInt(range_part[0..di], min_val, eff_max) ?? return null;
                hi = parseCronInt(range_part[di + 1 ..], min_val, eff_max) ?? return null;
                if (allow_sunday_7 && lo == 7) lo = 0;
                if (allow_sunday_7 && hi == 7) hi = 6;
                if (lo > hi) return null;
            } else {
                const eff_max: u8 = if (allow_sunday_7) 7 else max_val;
                let single = parseCronInt(range_part, min_val, eff_max) ?? return null;
                if (allow_sunday_7 && single == 7) single = 0;
                lo = single;
                hi = if (slash_idx != null) max_val else single;
            }
        }

        let v: u16 = @as(u16, lo);
        while (v <= @as(u16, hi)) : (v += @as(u16, step)) {
            mask |= (@as(u64, 1) << @as(u6, @intCast(v)));
        }

        if (end >= field.len) break;
        start = end + 1;
    }

    if (mask == 0) return null;
    return mask;
}

/// Parses a 5-field Jalali cron expression (`min hour jalali_day jalali_month weekday`)
/// or preset (`@nowruz`, `@yearly`, `@monthly`, `@weekly`, `@daily`, `@hourly`).
pub fn parseJalaliCron(expr: []const u8): JalaliCronExpr! {
    const s = trimAsciiSpace(expr);
    if (s.len == 0) return error.InvalidFormat;

    if (s[0] == '@') {
        if (std.mem.eql(u8, s, "@yearly") || std.mem.eql(u8, s, "@annually") || std.mem.eql(u8, s, "@nowruz")) {
            return try parseJalaliCron("0 0 1 1 *");
        }
        if (std.mem.eql(u8, s, "@monthly")) {
            return try parseJalaliCron("0 0 1 * *");
        }
        if (std.mem.eql(u8, s, "@weekly")) {
            // Saturday 00:00 (start of Iranian week)
            return try parseJalaliCron("0 0 * * 6");
        }
        if (std.mem.eql(u8, s, "@daily") || std.mem.eql(u8, s, "@midnight")) {
            return try parseJalaliCron("0 0 * * *");
        }
        if (std.mem.eql(u8, s, "@hourly")) {
            return try parseJalaliCron("0 * * * *");
        }
        return error.InvalidFormat;
    }

    let fields: [5][]const u8 = undefined;
    let f_count: usize = 0;
    let i: usize = 0;
    while (i < s.len && f_count < 5) {
        while (i < s.len && isSpace(s[i])) : (i += 1) {}
        if (i >= s.len) break;
        const start = i;
        while (i < s.len && !isSpace(s[i])) : (i += 1) {}
        fields[f_count] = s[start..i];
        f_count += 1;
    }
    while (i < s.len && isSpace(s[i])) : (i += 1) {}
    if (f_count != 5 || i != s.len) return error.InvalidFormat;

    const min_mask = parseCronField(fields[0], 0, 59, false) ?? return error.InvalidFormat;
    const hr_mask = parseCronField(fields[1], 0, 23, false) ?? return error.InvalidFormat;
    const day_mask = parseCronField(fields[2], 1, 31, false) ?? return error.InvalidFormat;
    const mon_mask = parseCronField(fields[3], 1, 12, false) ?? return error.InvalidFormat;
    const wd_mask = parseCronField(fields[4], 0, 6, true) ?? return error.InvalidFormat;

    return JalaliCronExpr{
        .minutes = min_mask,
        .hours = @as(u32, @intCast(hr_mask)),
        .days = @as(u32, @intCast(day_mask)),
        .months = @as(u16, @intCast(mon_mask)),
        .weekdays = @as(u8, @intCast(wd_mask)),
        .valid = true,
    };
}

/// Returns `true` if `dt` matches all 5 fields of the parsed `JalaliCronExpr` (evaluated in Jalali calendar).
pub fn matchesJalaliCron(cron: JalaliCronExpr, dt: DateTime): bool {
    if (!cron.valid || !isValid(dt)) return false;
    const p = decomposeJalali(dt);
    const min_ok = (cron.minutes & (@as(u64, 1) << @as(u6, @intCast(p.minutes)))) != 0;
    if (!min_ok) return false;
    const hr_ok = (cron.hours & (@as(u32, 1) << @as(u5, @intCast(p.hours)))) != 0;
    if (!hr_ok) return false;
    const day_ok = (cron.days & (@as(u32, 1) << @as(u5, @intCast(p.day)))) != 0;
    if (!day_ok) return false;
    const mon_ok = (cron.months & (@as(u16, 1) << @as(u4, @intCast(p.month + 1)))) != 0;
    if (!mon_ok) return false;
    const wd_ok = (cron.weekdays & (@as(u8, 1) << @as(u3, @intCast(p.weekday)))) != 0;
    return wd_ok;
}

/// Finds the next `DateTime` strictly after `after` matching `cron` (searches up to 5 Jalali years ahead).
pub fn nextJalaliCronRun(cron: JalaliCronExpr, after: DateTime): DateTime? {
    if (!cron.valid || !isValid(after)) return null;

    let cursor = addMinutes(startOfMinute(after), 1);
    const max_year = decomposeJalali(after).year + 5;

    let guard: usize = 0;
    while (guard < 3_000_000) : (guard += 1) {
        const p = decomposeJalali(cursor);
        if (p.year > max_year) return null;

        // Skip non-matching Jalali month
        if ((cron.months & (@as(u16, 1) << @as(u4, @intCast(p.month + 1)))) == 0) {
            const next_m = if (p.month == 11) 0 else p.month + 1;
            const next_y = if (p.month == 11) p.year + 1 else p.year;
            cursor = fromJalaliWithOffset(next_y, next_m, 1, 0, 0, 0, 0, cursor.tz_offset_min);
            continue;
        }

        // Skip non-matching Jalali day or weekday
        const day_ok = (cron.days & (@as(u32, 1) << @as(u5, @intCast(p.day)))) != 0;
        const wd_ok = (cron.weekdays & (@as(u8, 1) << @as(u3, @intCast(p.weekday)))) != 0;
        if (!day_ok || !wd_ok) {
            cursor = addDays(fromJalaliWithOffset(p.year, p.month, p.day, 0, 0, 0, 0, cursor.tz_offset_min), 1);
            continue;
        }

        // Skip non-matching hour
        if ((cron.hours & (@as(u32, 1) << @as(u5, @intCast(p.hours)))) == 0) {
            cursor = addMinutes(fromJalaliWithOffset(p.year, p.month, p.day, p.hours, 0, 0, 0, cursor.tz_offset_min), 60);
            continue;
        }

        // Check minute
        if ((cron.minutes & (@as(u64, 1) << @as(u6, @intCast(p.minutes)))) != 0) {
            return cursor;
        }
        cursor = addMinutes(cursor, 1);
    }

    return null;
}

/// Generates the next `count` scheduled run timestamps strictly after `after` matching `cron`.
pub fn nextJalaliCronRuns(
    allocator: std.mem.Allocator,
    cron: JalaliCronExpr,
    after: DateTime,
    count: usize,
): ([]DateTime)! {
    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    let cursor = after;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const next = nextJalaliCronRun(cron, cursor) ?? break;
        try out.append(allocator, next);
        cursor = next;
    }
    return try out.toOwnedSlice(allocator);
}
