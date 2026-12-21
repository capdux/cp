// Smart localized Jalali date-range formatter and timeline bucketing utilities.
// Collapses redundant year/month/day components when formatting Jalali intervals in `fa-IR` & `en-US`.

const std = @import("std");
import {
    DateTime,
    Interval,
    LocaleCode,
    FullJalaliParts,
    DateFnsError,
    isValid,
    decomposeJalali,
    resolveLocale,
    appendZeroPadded,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getQuarter,
    getWeek,
} from "./getters.cp";
import {
    startOfDay,
    startOfWeek,
    startOfMonth,
    startOfQuarter,
    startOfYear,
} from "./boundaries.cp";
import {
    LocaleWidth,
    localizeMonth,
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Smart Date Range Formatting
// ============================================================================

/// Style preset for `formatDateRange`.
pub enum RangeFormatStyle {
    Short,  // e.g. 1403/01/01 - 1403/01/15
    Medium, // e.g. 1 تا 15 فرو 1403 / Far 1 – 15, 1403
    Long,   // e.g. 1 تا 15 فروردین 1403 / Farvardin 1 – 15, 1403
}

/// Options for `formatDateRange`.
pub struct DateRangeFormatOptions {
    pub locale: LocaleCode? = null,
    pub style: RangeFormatStyle = RangeFormatStyle.Long,
    pub include_time: bool = false,
    pub persian_digits: bool = false,
    pub separator: string? = null,
}

/// Formats a Jalali date `Interval` smartly by collapsing shared year/month/day components:
/// - Same day: `"15 فروردین 1403"` / `"Farvardin 15, 1403"`
/// - Same month & year: `"1 تا 15 فروردین 1403"` / `"Farvardin 1 – 15, 1403"`
/// - Same year, different months: `"15 فروردین تا 5 اردیبهشت 1403"` / `"Farvardin 15 – Ordibehesht 5, 1403"`
/// - Different years: `"28 اسفند 1402 تا 5 فروردین 1403"` / `"Esfand 28, 1402 – Farvardin 5, 1403"`
pub fn formatDateRange(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: DateRangeFormatOptions?,
): ([]u8)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const opts = options ?? DateRangeFormatOptions{};
    const loc = resolveLocale(opts.locale);

    const a_dt = if (iv.start.epoch_ms <= iv.end.epoch_ms) iv.start else iv.end;
    const b_dt = if (iv.start.epoch_ms <= iv.end.epoch_ms) iv.end else iv.start;
    const a = decomposeJalali(a_dt);
    const b = decomposeJalali(b_dt);

    const default_sep: string = if (loc == LocaleCode.FaIR) " تا " else " – ";
    const sep: string = opts.separator ?? default_sep;

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    if (opts.style == RangeFormatStyle.Short) {
        try appendZeroPadded(&out, allocator, a.year, 4);
        try out.append(allocator, '/');
        try appendZeroPadded(&out, allocator, a.month + 1, 2);
        try out.append(allocator, '/');
        try appendZeroPadded(&out, allocator, a.day, 2);
        if (opts.include_time) {
            try out.append(allocator, ' ');
            try appendZeroPadded(&out, allocator, a.hours, 2);
            try out.append(allocator, ':');
            try appendZeroPadded(&out, allocator, a.minutes, 2);
        }
        if (a.year != b.year || a.month != b.month || a.day != b.day || opts.include_time) {
            try out.appendSlice(allocator, sep);
            try appendZeroPadded(&out, allocator, b.year, 4);
            try out.append(allocator, '/');
            try appendZeroPadded(&out, allocator, b.month + 1, 2);
            try out.append(allocator, '/');
            try appendZeroPadded(&out, allocator, b.day, 2);
            if (opts.include_time) {
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, b.hours, 2);
                try out.append(allocator, ':');
                try appendZeroPadded(&out, allocator, b.minutes, 2);
            }
        }
    } else {
        const m_width = if (opts.style == RangeFormatStyle.Medium) LocaleWidth.Abbreviated else LocaleWidth.Wide;
        const ma = localizeMonth(loc, a.month, m_width);
        const mb = localizeMonth(loc, b.month, m_width);

        const same_year = (a.year == b.year);
        const same_month = same_year && (a.month == b.month);
        const same_day = same_month && (a.day == b.day);

        if (loc == LocaleCode.FaIR) {
            if (same_day) {
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, ma);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.year, 4);
            } else if (same_month) {
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.appendSlice(allocator, sep);
                try appendZeroPadded(&out, allocator, b.day, 1);
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, ma);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.year, 4);
            } else if (same_year) {
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, ma);
                try out.appendSlice(allocator, sep);
                try appendZeroPadded(&out, allocator, b.day, 1);
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, mb);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.year, 4);
            } else {
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, ma);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.year, 4);
                try out.appendSlice(allocator, sep);
                try appendZeroPadded(&out, allocator, b.day, 1);
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, mb);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, b.year, 4);
            }
        } else {
            if (same_day) {
                try out.appendSlice(allocator, ma);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.appendSlice(allocator, ", ");
                try appendZeroPadded(&out, allocator, a.year, 4);
            } else if (same_month) {
                try out.appendSlice(allocator, ma);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.appendSlice(allocator, sep);
                try appendZeroPadded(&out, allocator, b.day, 1);
                try out.appendSlice(allocator, ", ");
                try appendZeroPadded(&out, allocator, a.year, 4);
            } else if (same_year) {
                try out.appendSlice(allocator, ma);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.appendSlice(allocator, sep);
                try out.appendSlice(allocator, mb);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, b.day, 1);
                try out.appendSlice(allocator, ", ");
                try appendZeroPadded(&out, allocator, a.year, 4);
            } else {
                try out.appendSlice(allocator, ma);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, a.day, 1);
                try out.appendSlice(allocator, ", ");
                try appendZeroPadded(&out, allocator, a.year, 4);
                try out.appendSlice(allocator, sep);
                try out.appendSlice(allocator, mb);
                try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, b.day, 1);
                try out.appendSlice(allocator, ", ");
                try appendZeroPadded(&out, allocator, b.year, 4);
            }
        }
    }

    const raw = try out.toOwnedSlice(allocator);
    if (opts.persian_digits) {
        defer { unsafe { allocator.free(raw); } }
        return try toPersianDigits(allocator, raw);
    }
    return raw;
}

// ============================================================================
// Timeline Bucketing (Group Dates by Jalali Day / Month / Quarter / Year)
// ============================================================================

/// Granularity for Jalali timeline bucketing.
pub enum BucketGranularity {
    Day,
    Week,
    Month,
    Quarter,
    Year,
}

/// A single timeline bucket aggregating matching dates under a canonical bucket start timestamp.
pub struct TimelineBucket {
    pub bucket_start: DateTime = DateTime{},
    pub count: usize = 0,
    pub jalali_year: i32 = 0,
    pub jalali_month: i32 = 1, // 1..12
    pub jalali_day: i32 = 1,
}

/// Computes the canonical bucket start `DateTime` for `dt` at the requested `granularity`.
pub fn bucketStartForDate(dt: DateTime, granularity: BucketGranularity): DateTime {
    return switch (granularity) {
        BucketGranularity.Day => startOfDay(dt),
        BucketGranularity.Week => startOfWeek(dt, null),
        BucketGranularity.Month => startOfMonth(dt),
        BucketGranularity.Quarter => startOfQuarter(dt),
        BucketGranularity.Year => startOfYear(dt),
    };
}

/// Aggregates a slice of `DateTime` values into sorted `TimelineBucket` counts at `granularity`.
pub fn bucketDates(
    allocator: std.mem.Allocator,
    dates: []const DateTime,
    granularity: BucketGranularity,
): ([]TimelineBucket)! {
    let buckets = std.ArrayList(TimelineBucket).empty;
    errdefer buckets.deinit(allocator);

    let i: usize = 0;
    while (i < dates.len) : (i += 1) {
        if (!isValid(dates[i])) continue;
        const bstart = bucketStartForDate(dates[i], granularity);
        let found = false;
        let k: usize = 0;
        while (k < buckets.items.len) : (k += 1) {
            if (buckets.items[k].bucket_start.epoch_ms == bstart.epoch_ms) {
                buckets.items[k].count += 1;
                found = true;
                break;
            }
        }
        if (!found) {
            const p = decomposeJalali(bstart);
            try buckets.append(allocator, TimelineBucket{
                .bucket_start = bstart,
                .count = 1,
                .jalali_year = p.year,
                .jalali_month = p.month + 1,
                .jalali_day = p.day,
            });
        }
    }

    // Sort buckets ascending by bucket_start.epoch_ms
    let j: usize = 1;
    while (j < buckets.items.len) : (j += 1) {
        const key = buckets.items[j];
        let m = j;
        while (m > 0 && buckets.items[m - 1].bucket_start.epoch_ms > key.bucket_start.epoch_ms) : (m -= 1) {
            buckets.items[m] = buckets.items[m - 1];
        }
        buckets.items[m] = key;
    }

    return try buckets.toOwnedSlice(allocator);
}
