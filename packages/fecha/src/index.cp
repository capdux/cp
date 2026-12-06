// Source: npm/fecha@4.2.3 (https://github.com/taylorhakes/fecha, MIT) | Upstream LOC: 524 -> CP LOC: 1177 (224.6%)

const std = @import("std");

/// Error set returned by `format` and `parse` on invalid dates or format strings.
pub enum FechaError {
    InvalidDate,
    InvalidFormat,
    DuplicateField,
    MissingRequiredField,
    OutOfMemory,
}

/// Seven weekday names (Sunday..Saturday).
pub type Days = [7][]const u8;

/// Twelve month names (January..December).
pub type Months = [12][]const u8;

/// Ordinal day-of-month formatter callback (e.g. `1 -> "1st"`).
pub type DoFnType = fn(allocator: std.mem.Allocator, dayOfMonth: u8) -> ![]u8;

/// Internationalization settings for `fecha.format` and `fecha.parse`.
pub struct I18nSettings {
    pub amPm: [2][]const u8 = ["am", "pm"],
    pub dayNames: Days = defaultDayNames,
    pub dayNamesShort: Days = defaultDayNamesShort,
    pub monthNames: Months = defaultMonthNames,
    pub monthNamesShort: Months = defaultMonthNamesShort,
    pub doFn: DoFnType = defaultDoFn,
}

/// Partial internationalization overrides (mirrors `I18nSettingsOptional` in `fecha`).
pub struct I18nSettingsOptional {
    pub amPm: ([2][]const u8)? = null,
    pub dayNames: Days? = null,
    pub dayNamesShort: Days? = null,
    pub monthNames: Months? = null,
    pub monthNamesShort: Months? = null,
    pub doFn: DoFnType? = null,
}

/// Intermediate parsed date fields (mirrors `DateInfo` in `fecha`).
pub struct DateInfo {
    pub year: i32 = 1970,
    pub month: i32 = 0,
    pub day: i32 = 1,
    pub hour: i32 = 0,
    pub minute: i32 = 0,
    pub second: i32 = 0,
    pub millisecond: i32 = 0,
    pub isPm: i32? = null,
    pub timezoneOffset: i32? = null,
}

/// Custom named mask entry.
pub struct MaskEntry {
    pub name: []const u8,
    pub pattern: []const u8,
}

/// Default English full day names.
pub const defaultDayNames: Days = [
    "Sunday",
    "Monday",
    "Tuesday",
    "Wednesday",
    "Thursday",
    "Friday",
    "Saturday",
];

/// Default English short day names.
pub const defaultDayNamesShort: Days = [
    "Sun",
    "Mon",
    "Tue",
    "Wed",
    "Thu",
    "Fri",
    "Sat",
];

/// Default English full month names.
pub const defaultMonthNames: Months = [
    "January",
    "February",
    "March",
    "April",
    "May",
    "June",
    "July",
    "August",
    "September",
    "October",
    "November",
    "December",
];

/// Default English short month names.
pub const defaultMonthNamesShort: Months = [
    "Jan",
    "Feb",
    "Mar",
    "Apr",
    "May",
    "Jun",
    "Jul",
    "Aug",
    "Sep",
    "Oct",
    "Nov",
    "Dec",
];

/// Default English ordinal formatter (`1 -> "1st"`, `2 -> "2nd"`, `3 -> "3rd"`, `4 -> "4th"`, `11 -> "11th"`).
pub fn defaultDoFn(allocator: std.mem.Allocator, dayOfMonth: u8) -> ![]u8 {
    const suffixes: [4][]const u8 = ["th", "st", "nd", "rd"];
    const d: i32 = @as(i32, dayOfMonth);
    const mod10 = @mod(d, 10);
    let idx: usize = 0;
    if (mod10 <= 3) {
        const not_teens: i32 = if (d - mod10 != 10) 1 else 0;
        idx = @as(usize, @intCast(@mod(not_teens * d, 10)));
        if (idx >= 4) {
            idx = 0;
        }
    }
    return std.fmt.allocPrint(allocator, "{d}{s}", .{ dayOfMonth, suffixes[idx] });
}

/// Default internationalization settings (`defaultI18n`).
pub const defaultI18n: I18nSettings = I18nSettings{
    .amPm = ["am", "pm"],
    .dayNames = defaultDayNames,
    .dayNamesShort = defaultDayNamesShort,
    .monthNames = defaultMonthNames,
    .monthNamesShort = defaultMonthNamesShort,
    .doFn = defaultDoFn,
};

let globalI18n: I18nSettings = defaultI18n;

/// Merge partial `I18nSettingsOptional` onto a base `I18nSettings` (mirrors `assign({}, base, override)`).
pub fn assignI18n(base: I18nSettings, over: I18nSettingsOptional) -> I18nSettings {
    return I18nSettings{
        .amPm = over.amPm ?? base.amPm,
        .dayNames = over.dayNames ?? base.dayNames,
        .dayNamesShort = over.dayNamesShort ?? base.dayNamesShort,
        .monthNames = over.monthNames ?? base.monthNames,
        .monthNamesShort = over.monthNamesShort ?? base.monthNamesShort,
        .doFn = over.doFn ?? base.doFn,
    };
}

/// Update the global internationalization settings (`setGlobalDateI18n`).
pub fn setGlobalDateI18n(i18n: I18nSettingsOptional) -> I18nSettings {
    globalI18n = assignI18n(globalI18n, i18n);
    return globalI18n;
}

/// Retrieve the current global internationalization settings.
pub fn getGlobalDateI18n() -> I18nSettings {
    return globalI18n;
}

/// Reset global internationalization settings back to `defaultI18n`.
pub fn resetGlobalDateI18n() -> I18nSettings {
    globalI18n = defaultI18n;
    return globalI18n;
}

/// Built-in named format masks (`globalMasks`).
pub const defaultMasks: [10]MaskEntry = [
    MaskEntry{ .name = "default", .pattern = "ddd MMM DD YYYY HH:mm:ss" },
    MaskEntry{ .name = "shortDate", .pattern = "M/D/YY" },
    MaskEntry{ .name = "mediumDate", .pattern = "MMM D, YYYY" },
    MaskEntry{ .name = "longDate", .pattern = "MMMM D, YYYY" },
    MaskEntry{ .name = "fullDate", .pattern = "dddd, MMMM D, YYYY" },
    MaskEntry{ .name = "isoDate", .pattern = "YYYY-MM-DD" },
    MaskEntry{ .name = "isoDateTime", .pattern = "YYYY-MM-DDTHH:mm:ssZ" },
    MaskEntry{ .name = "shortTime", .pattern = "HH:mm" },
    MaskEntry{ .name = "mediumTime", .pattern = "HH:mm:ss" },
    MaskEntry{ .name = "longTime", .pattern = "HH:mm:ss.SSS" },
];

const MAX_CUSTOM_MASKS: usize = 32;
let customMasks: [MAX_CUSTOM_MASKS]MaskEntry = undefined;
let customMaskCount: usize = 0;

/// Register or override named global date masks (`setGlobalDateMasks`).
pub fn setGlobalDateMasks(masks: []const MaskEntry) {
    let i: usize = 0;
    while (i < masks.len) {
        const entry = masks[i];
        let found = false;
        let j: usize = 0;
        while (j < customMaskCount) {
            if (std.mem.eql(u8, customMasks[j].name, entry.name)) {
                customMasks[j].pattern = entry.pattern;
                found = true;
                break;
            }
            j += 1;
        }
        if (!found && customMaskCount < MAX_CUSTOM_MASKS) {
            customMasks[customMaskCount] = entry;
            customMaskCount += 1;
        }
        i += 1;
    }
}

/// Clear all custom masks registered via `setGlobalDateMasks`.
pub fn resetGlobalDateMasks() {
    customMaskCount = 0;
}

/// Resolve a mask name (e.g. `"isoDate"`) to its format string, or return `mask` unchanged.
pub fn resolveMask(mask: []const u8) -> []const u8 {
    const key = if (mask.len == 0) "default" else mask;
    let i: usize = 0;
    while (i < customMaskCount) {
        if (std.mem.eql(u8, customMasks[i].name, key)) {
            return customMasks[i].pattern;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < defaultMasks.len) {
        if (std.mem.eql(u8, defaultMasks[j].name, key)) {
            return defaultMasks[j].pattern;
        }
        j += 1;
    }
    return key;
}

/// Shorten each string in `arr` to at most `sLen` bytes (mirrors `shorten` in `fecha`).
pub fn shorten(allocator: std.mem.Allocator, arr: []const []const u8, sLen: usize) -> ![][]u8 {
    let out = try allocator.alloc([]u8, arr.len);
    let filled: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < filled) {
            allocator.free(out[k]);
            k += 1;
        }
        allocator.free(out);
    }
    let i: usize = 0;
    while (i < arr.len) {
        const n = if (arr[i].len < sLen) arr[i].len else sLen;
        out[i] = try allocator.dupe(u8, arr[i][0..n]);
        filled += 1;
        i += 1;
    }
    return out;
}

/// Zero-pad a non-negative integer `val` to at least `width` digits (mirrors `pad` in `fecha`).
pub fn pad(allocator: std.mem.Allocator, val: i64, width: usize) -> ![]u8 {
    const raw = try std.fmt.allocPrint(allocator, "{d}", .{val});
    if (raw.len >= width) {
        return raw;
    }
    defer allocator.free(raw);
    let out = try allocator.alloc(u8, width);
    const pad_len = width - raw.len;
    @memset(out[0..pad_len], '0');
    @memcpy(out[pad_len..], raw);
    return out;
}

/// Escape regex metacharacters `[|\\{()[^$+*?.-]` with a leading backslash (mirrors `regexEscape`).
pub fn regexEscape(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < str.len) {
        const c = str[i];
        const special = c == '|' || c == '\\' || c == '{' || c == '(' || c == ')' ||
            c == '[' || c == '^' || c == '$' || c == '+' || c == '*' ||
            c == '?' || c == '.' || c == '-';
        if (special) {
            try out.append(allocator, '\\');
        }
        try out.append(allocator, c);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

// --- Calendar math (Howard Hinnant civil-from-days / days-from-civil) ---

fn daysFromCivil(year_in: i64, month1: i64, day1: i64) -> i64 {
    const y = if (month1 <= 2) year_in - 1 else year_in;
    const era = @divFloor(y, 400);
    const yoe = y - era * 400;
    const m_adj = if (month1 > 2) month1 - 3 else month1 + 9;
    const doy = @divFloor(153 * m_adj + 2, 5) + day1 - 1;
    const doe = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

struct CivilDate {
    year: i32,
    month: u8, // 0..11
    day: u8,   // 1..31
    weekday: u8, // 0=Sunday..6=Saturday
}

fn civilFromDays(z_in: i64) -> CivilDate {
    const z = z_in + 719468;
    const era = @divFloor(z, 146097);
    const doe = z - era * 146097;
    const yoe = @divFloor(doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096), 365);
    const y0 = yoe + era * 400;
    const doy = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100));
    const mp = @divFloor(5 * doy + 2, 153);
    const d = doy - @divFloor(153 * mp + 2, 5) + 1;
    const m1 = if (mp < 10) mp + 3 else mp - 9;
    const y = if (m1 <= 2) y0 + 1 else y0;
    // 1970-01-01 was Thursday (4)
    const wd = @mod(z_in + 4, 7);
    return CivilDate{
        .year = @as(i32, @intCast(y)),
        .month = @as(u8, @intCast(m1 - 1)),
        .day = @as(u8, @intCast(d)),
        .weekday = @as(u8, @intCast(wd)),
    };
}

/// JavaScript-compatible `Date` value type with normalized calendar fields and timezone offset.
pub struct Date {
    pub year: i32 = 1970,
    pub month: u8 = 0,
    pub day: u8 = 1,
    pub hour: u8 = 0,
    pub minute: u8 = 0,
    pub second: u8 = 0,
    pub millisecond: u16 = 0,
    pub weekday: u8 = 4,
    /// Minutes west of UTC (matches JS `Date.prototype.getTimezoneOffset()`).
    pub timezoneOffset: i32 = 0,
    pub timestampMs: i64 = 0,
    pub valid: bool = true,

    /// Construct a normalized `Date` from calendar components (0-indexed month) and timezone offset.
    pub static fn init(
        y: i32,
        m: i32,
        d: i32,
        hr: i32,
        min: i32,
        sec: i32,
        ms: i32,
        tzOffsetMinutes: i32,
    ) -> Date {
        const y_adj: i64 = @as(i64, y) + @divFloor(@as(i64, m), 12);
        const m_norm: i64 = @mod(@as(i64, m), 12) + 1;
        const base_days = daysFromCivil(y_adj, m_norm, 1) + (@as(i64, d) - 1);
        const local_ms = base_days * 86400000 +
            @as(i64, hr) * 3600000 +
            @as(i64, min) * 60000 +
            @as(i64, sec) * 1000 +
            @as(i64, ms);
        const utc_ms = local_ms + @as(i64, tzOffsetMinutes) * 60000;
        return Date.fromTimestampMs(utc_ms, tzOffsetMinutes);
    }

    /// Construct a `Date` from UTC milliseconds since Unix epoch and a timezone offset in minutes.
    pub static fn fromTimestampMs(utc_ms: i64, tzOffsetMinutes: i32) -> Date {
        const local_ms = utc_ms - @as(i64, tzOffsetMinutes) * 60000;
        const days = @divFloor(local_ms, 86400000);
        const rem_day = local_ms - days * 86400000;
        const hr = @divFloor(rem_day, 3600000);
        const rem_hr = rem_day - hr * 3600000;
        const min = @divFloor(rem_hr, 60000);
        const rem_min = rem_hr - min * 60000;
        const sec = @divFloor(rem_min, 1000);
        const ms = rem_min - sec * 1000;
        const civil = civilFromDays(days);
        return Date{
            .year = civil.year,
            .month = civil.month,
            .day = civil.day,
            .hour = @as(u8, @intCast(hr)),
            .minute = @as(u8, @intCast(min)),
            .second = @as(u8, @intCast(sec)),
            .millisecond = @as(u16, @intCast(ms)),
            .weekday = civil.weekday,
            .timezoneOffset = tzOffsetMinutes,
            .timestampMs = utc_ms,
            .valid = true,
        };
    }

    /// Construct a UTC `Date` (mirrors `new Date(Date.UTC(...))`).
    pub static fn utc(y: i32, m: i32, d: i32, hr: i32, min: i32, sec: i32, ms: i32) -> Date {
        return Date.init(y, m, d, hr, min, sec, ms, 0);
    }

    /// Construct an invalid `Date` (analogous to `new Date(NaN)`).
    pub static fn invalid() -> Date {
        return Date{ .valid = false };
    }

    pub fn getTime() -> i64 {
        return _.timestampMs;
    }

    pub fn getFullYear() -> i32 {
        return _.year;
    }

    pub fn getMonth() -> u8 {
        return _.month;
    }

    pub fn getDate() -> u8 {
        return _.day;
    }

    pub fn getDay() -> u8 {
        return _.weekday;
    }

    pub fn getHours() -> u8 {
        return _.hour;
    }

    pub fn getMinutes() -> u8 {
        return _.minute;
    }

    pub fn getSeconds() -> u8 {
        return _.second;
    }

    pub fn getMilliseconds() -> u16 {
        return _.millisecond;
    }

    pub fn getTimezoneOffset() -> i32 {
        return _.timezoneOffset;
    }

    pub fn isValid() -> bool {
        return _.valid;
    }
}

// --- Token matching ---

fn matchTokenAt(s: []const u8, pos: usize) -> usize {
    if (pos >= s.len) {
        return 0;
    }
    const c = s[pos];
    // Quoted literal inside token regex: "[^"]*" or '[^']*'
    if (c == '"' || c == '\'') {
        let j = pos + 1;
        while (j < s.len && s[j] != c) {
            j += 1;
        }
        if (j < s.len && s[j] == c) {
            return (j - pos) + 1;
        }
        return 0;
    }
    // d{1,4}
    if (c == 'd') {
        let k: usize = 1;
        while (k < 4 && pos + k < s.len && s[pos + k] == 'd') {
            k += 1;
        }
        return k;
    }
    // M{1,4}
    if (c == 'M') {
        let k: usize = 1;
        while (k < 4 && pos + k < s.len && s[pos + k] == 'M') {
            k += 1;
        }
        return k;
    }
    // YY or YYYY
    if (c == 'Y') {
        if (pos + 4 <= s.len && s[pos + 1] == 'Y' && s[pos + 2] == 'Y' && s[pos + 3] == 'Y') {
            return 4;
        }
        if (pos + 2 <= s.len && s[pos + 1] == 'Y') {
            return 2;
        }
        return 0;
    }
    // S{1,3}
    if (c == 'S') {
        let k: usize = 1;
        while (k < 3 && pos + k < s.len && s[pos + k] == 'S') {
            k += 1;
        }
        return k;
    }
    // Do, DD, D
    if (c == 'D') {
        if (pos + 1 < s.len && s[pos + 1] == 'o') {
            return 2;
        }
        if (pos + 1 < s.len && s[pos + 1] == 'D') {
            return 2;
        }
        return 1;
    }
    // ZZ, Z
    if (c == 'Z') {
        if (pos + 1 < s.len && s[pos + 1] == 'Z') {
            return 2;
        }
        return 1;
    }
    // ([Hhms])\1?
    if (c == 'H' || c == 'h' || c == 'm' || c == 's') {
        if (pos + 1 < s.len && s[pos + 1] == c) {
            return 2;
        }
        return 1;
    }
    // a, A
    if (c == 'a' || c == 'A') {
        return 1;
    }
    return 0;
}

fn toUpperAsciiAlloc(allocator: std.mem.Allocator, s: []const u8) -> ![]u8 {
    let out = try allocator.alloc(u8, s.len);
    let i: usize = 0;
    while (i < s.len) {
        out[i] = std.ascii.toUpper(s[i]);
        i += 1;
    }
    return out;
}

fn formatToken(
    allocator: std.mem.Allocator,
    tok: []const u8,
    dateObj: Date,
    i18n: I18nSettings,
) -> ![]u8 {
    if (std.mem.eql(u8, tok, "D")) {
        return std.fmt.allocPrint(allocator, "{d}", .{dateObj.getDate()});
    }
    if (std.mem.eql(u8, tok, "DD")) {
        return pad(allocator, @as(i64, dateObj.getDate()), 2);
    }
    if (std.mem.eql(u8, tok, "Do")) {
        return i18n.doFn(allocator, dateObj.getDate());
    }
    if (std.mem.eql(u8, tok, "d")) {
        return std.fmt.allocPrint(allocator, "{d}", .{dateObj.getDay()});
    }
    if (std.mem.eql(u8, tok, "dd")) {
        return pad(allocator, @as(i64, dateObj.getDay()), 2);
    }
    if (std.mem.eql(u8, tok, "ddd")) {
        return allocator.dupe(u8, i18n.dayNamesShort[@as(usize, dateObj.getDay())]);
    }
    if (std.mem.eql(u8, tok, "dddd")) {
        return allocator.dupe(u8, i18n.dayNames[@as(usize, dateObj.getDay())]);
    }
    if (std.mem.eql(u8, tok, "M")) {
        return std.fmt.allocPrint(allocator, "{d}", .{@as(u16, dateObj.getMonth()) + 1});
    }
    if (std.mem.eql(u8, tok, "MM")) {
        return pad(allocator, @as(i64, dateObj.getMonth()) + 1, 2);
    }
    if (std.mem.eql(u8, tok, "MMM")) {
        return allocator.dupe(u8, i18n.monthNamesShort[@as(usize, dateObj.getMonth())]);
    }
    if (std.mem.eql(u8, tok, "MMMM")) {
        return allocator.dupe(u8, i18n.monthNames[@as(usize, dateObj.getMonth())]);
    }
    if (std.mem.eql(u8, tok, "YY")) {
        const full = try pad(allocator, @as(i64, dateObj.getFullYear()), 4);
        defer allocator.free(full);
        return allocator.dupe(u8, full[full.len - 2 ..]);
    }
    if (std.mem.eql(u8, tok, "YYYY")) {
        return pad(allocator, @as(i64, dateObj.getFullYear()), 4);
    }
    if (std.mem.eql(u8, tok, "h")) {
        const h12: u8 = if (dateObj.getHours() % 12 == 0) 12 else dateObj.getHours() % 12;
        return std.fmt.allocPrint(allocator, "{d}", .{h12});
    }
    if (std.mem.eql(u8, tok, "hh")) {
        const h12: u8 = if (dateObj.getHours() % 12 == 0) 12 else dateObj.getHours() % 12;
        return pad(allocator, @as(i64, h12), 2);
    }
    if (std.mem.eql(u8, tok, "H")) {
        return std.fmt.allocPrint(allocator, "{d}", .{dateObj.getHours()});
    }
    if (std.mem.eql(u8, tok, "HH")) {
        return pad(allocator, @as(i64, dateObj.getHours()), 2);
    }
    if (std.mem.eql(u8, tok, "m")) {
        return std.fmt.allocPrint(allocator, "{d}", .{dateObj.getMinutes()});
    }
    if (std.mem.eql(u8, tok, "mm")) {
        return pad(allocator, @as(i64, dateObj.getMinutes()), 2);
    }
    if (std.mem.eql(u8, tok, "s")) {
        return std.fmt.allocPrint(allocator, "{d}", .{dateObj.getSeconds()});
    }
    if (std.mem.eql(u8, tok, "ss")) {
        return pad(allocator, @as(i64, dateObj.getSeconds()), 2);
    }
    if (std.mem.eql(u8, tok, "S")) {
        const rounded: u16 = (dateObj.getMilliseconds() + 50) / 100;
        return std.fmt.allocPrint(allocator, "{d}", .{rounded});
    }
    if (std.mem.eql(u8, tok, "SS")) {
        const rounded: u16 = (dateObj.getMilliseconds() + 5) / 10;
        return pad(allocator, @as(i64, rounded), 2);
    }
    if (std.mem.eql(u8, tok, "SSS")) {
        return pad(allocator, @as(i64, dateObj.getMilliseconds()), 3);
    }
    if (std.mem.eql(u8, tok, "a")) {
        const label = if (dateObj.getHours() < 12) i18n.amPm[0] else i18n.amPm[1];
        return allocator.dupe(u8, label);
    }
    if (std.mem.eql(u8, tok, "A")) {
        const label = if (dateObj.getHours() < 12) i18n.amPm[0] else i18n.amPm[1];
        return toUpperAsciiAlloc(allocator, label);
    }
    if (std.mem.eql(u8, tok, "ZZ")) {
        const offset = dateObj.getTimezoneOffset();
        const sign: []const u8 = if (offset > 0) "-" else "+";
        const abs_off: i64 = if (offset < 0) -@as(i64, offset) else @as(i64, offset);
        const val = @divFloor(abs_off, 60) * 100 + @mod(abs_off, 60);
        const digits = try pad(allocator, val, 4);
        defer allocator.free(digits);
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ sign, digits });
    }
    if (std.mem.eql(u8, tok, "Z")) {
        const offset = dateObj.getTimezoneOffset();
        const sign: []const u8 = if (offset > 0) "-" else "+";
        const abs_off: i64 = if (offset < 0) -@as(i64, offset) else @as(i64, offset);
        const hrs = try pad(allocator, @divFloor(abs_off, 60), 2);
        defer allocator.free(hrs);
        const mins = try pad(allocator, @mod(abs_off, 60), 2);
        defer allocator.free(mins);
        return std.fmt.allocPrint(allocator, "{s}{s}:{s}", .{ sign, hrs, mins });
    }
    // Quoted literal token ("..." or '...')
    if (tok.len >= 2 && (tok[0] == '"' || tok[0] == '\'')) {
        return allocator.dupe(u8, tok[1 .. tok.len - 1]);
    }
    return allocator.dupe(u8, tok);
}

/// Format a `Date` according to `mask` (or a named global mask like `"isoDate"`).
///
/// Mirrors `format(dateObj, mask, i18n)` in npm `fecha@4.2.3`.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn format(
    allocator: std.mem.Allocator,
    dateObj: Date,
    mask: []const u8,
    i18n: I18nSettingsOptional,
) -> ![]u8 {
    if (!dateObj.isValid()) {
        return FechaError.InvalidDate;
    }
    const resolved = resolveMask(mask);
    const combined = assignI18n(globalI18n, i18n);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < resolved.len) {
        // Bracketed literal: [...]
        if (resolved[i] == '[') {
            let end = i + 1;
            while (end < resolved.len && resolved[end] != ']') {
                end += 1;
            }
            if (end < resolved.len && resolved[end] == ']') {
                try out.appendSlice(allocator, resolved[i + 1 .. end]);
                i = end + 1;
                continue;
            }
        }
        const tok_len = matchTokenAt(resolved, i);
        if (tok_len > 0) {
            const formatted = try formatToken(allocator, resolved[i .. i + tok_len], dateObj, combined);
            defer allocator.free(formatted);
            try out.appendSlice(allocator, formatted);
            i += tok_len;
        } else {
            try out.append(allocator, resolved[i]);
            i += 1;
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Format a Unix timestamp in milliseconds (UTC) using `mask` and optional `i18n`.
pub fn formatTimestamp(
    allocator: std.mem.Allocator,
    timestampMs: i64,
    mask: []const u8,
    i18n: I18nSettingsOptional,
) -> ![]u8 {
    return format(allocator, Date.fromTimestampMs(timestampMs, 0), mask, i18n);
}

// --- Parsing ---

const FieldId = enum(u8) {
    none = 0,
    year = 1,
    month = 2,
    day = 3,
    hour = 4,
    minute = 5,
    second = 6,
    millisecond = 7,
    is_pm = 8,
    tz_offset = 9,
};

const ParseSegmentKind = enum {
    literal,
    token,
};

const ParseSegment = struct {
    kind: ParseSegmentKind,
    text: []const u8,
};

fn fieldIdForToken(tok: []const u8) -> FieldId {
    if (std.mem.eql(u8, tok, "YYYY") || std.mem.eql(u8, tok, "YY")) return .year;
    if (std.mem.eql(u8, tok, "M") || std.mem.eql(u8, tok, "MM") ||
        std.mem.eql(u8, tok, "MMM") || std.mem.eql(u8, tok, "MMMM")) return .month;
    if (std.mem.eql(u8, tok, "D") || std.mem.eql(u8, tok, "DD") || std.mem.eql(u8, tok, "Do")) return .day;
    if (std.mem.eql(u8, tok, "h") || std.mem.eql(u8, tok, "hh") ||
        std.mem.eql(u8, tok, "H") || std.mem.eql(u8, tok, "HH")) return .hour;
    if (std.mem.eql(u8, tok, "m") || std.mem.eql(u8, tok, "mm")) return .minute;
    if (std.mem.eql(u8, tok, "s") || std.mem.eql(u8, tok, "ss")) return .second;
    if (std.mem.eql(u8, tok, "S") || std.mem.eql(u8, tok, "SS") || std.mem.eql(u8, tok, "SSS")) return .millisecond;
    if (std.mem.eql(u8, tok, "a") || std.mem.eql(u8, tok, "A")) return .is_pm;
    if (std.mem.eql(u8, tok, "Z") || std.mem.eql(u8, tok, "ZZ")) return .tz_offset;
    return .none;
}

fn isAsciiDigit(c: u8) -> bool {
    return c >= '0' && c <= '9';
}

fn isWhitespace(c: u8) -> bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn parseUintSlice(s: []const u8) -> i32? {
    if (s.len == 0) {
        return null;
    }
    let acc: i32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (!isAsciiDigit(s[i])) {
            return null;
        }
        acc = acc * 10 + @as(i32, s[i] - '0');
        i += 1;
    }
    return acc;
}

fn parseWordUntil(input: []const u8, start: usize, next_lit: ([]const u8)?) -> usize {
    let end = start;
    while (end < input.len && !isWhitespace(input[end])) {
        if (nl := next_lit) {
            if (nl.len > 0 && end > start && end + nl.len <= input.len && asciiEqlIgnoreCase(input[end .. end + nl.len], nl)) {
                break;
            }
        }
        end += 1;
    }
    return end;
}

fn findNameIndex(val: []const u8, names: []const []const u8) -> i32? {
    let i: usize = 0;
    while (i < names.len) {
        if (asciiEqlIgnoreCase(val, names[i])) {
            return @as(i32, @intCast(i));
        }
        i += 1;
    }
    return null;
}

fn parseTimezoneToken(input: []const u8, start: usize, next_lit: ([]const u8)?) -> struct { end: usize, offset: i32 }? {
    const end = parseWordUntil(input, start, next_lit);
    if (end == start) {
        return null;
    }
    const slice = input[start..end];
    // Find '+' or '-' followed by HH[:]MM, or 'Z'
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i] == '+' || slice[i] == '-') {
            const sign: i32 = if (slice[i] == '+') 1 else -1;
            const rem = slice[i + 1 ..];
            if (rem.len >= 4 && isAsciiDigit(rem[0]) && isAsciiDigit(rem[1])) {
                const hh = @as(i32, rem[0] - '0') * 10 + @as(i32, rem[1] - '0');
                let min_pos: usize = 2;
                if (rem.len >= 5 && rem[2] == ':') {
                    min_pos = 3;
                }
                if (min_pos + 2 <= rem.len && isAsciiDigit(rem[min_pos]) && isAsciiDigit(rem[min_pos + 1])) {
                    const mm = @as(i32, rem[min_pos] - '0') * 10 + @as(i32, rem[min_pos + 1] - '0');
                    const total = hh * 60 + mm;
                    return .{ .end = end, .offset = sign * total };
                }
            }
        }
        i += 1;
    }
    // Check for 'Z' or 'z'
    let k: usize = 0;
    while (k < slice.len) {
        if (slice[k] == 'Z' || slice[k] == 'z') {
            return .{ .end = end, .offset = 0 };
        }
        k += 1;
    }
    return .{ .end = end, .offset = 0 };
}

fn parseTokenAt(
    tok: []const u8,
    input: []const u8,
    pos: usize,
    next_lit: ([]const u8)?,
    i18n: I18nSettings,
    info: *DateInfo,
    currentCentury: i32,
) -> usize? {
    // Fixed 4-digit year
    if (std.mem.eql(u8, tok, "YYYY")) {
        if (pos + 4 > input.len) return null;
        const val = parseUintSlice(input[pos .. pos + 4]) ?? return null;
        info.year = val;
        return pos + 4;
    }
    // 2-digit year
    if (std.mem.eql(u8, tok, "YY")) {
        if (pos + 2 > input.len) return null;
        const val = parseUintSlice(input[pos .. pos + 2]) ?? return null;
        const cent = if (val > 68) currentCentury - 1 else currentCentury;
        info.year = cent * 100 + val;
        return pos + 2;
    }
    // 2-digit fixed fields
    if (std.mem.eql(u8, tok, "MM") || std.mem.eql(u8, tok, "DD") ||
        std.mem.eql(u8, tok, "HH") || std.mem.eql(u8, tok, "hh") ||
        std.mem.eql(u8, tok, "mm") || std.mem.eql(u8, tok, "ss") ||
        std.mem.eql(u8, tok, "SS"))
    {
        if (pos + 2 > input.len) return null;
        const val = parseUintSlice(input[pos .. pos + 2]) ?? return null;
        if (std.mem.eql(u8, tok, "MM")) {
            info.month = val - 1;
        } else if (std.mem.eql(u8, tok, "DD")) {
            info.day = val;
        } else if (std.mem.eql(u8, tok, "HH") || std.mem.eql(u8, tok, "hh")) {
            info.hour = val;
        } else if (std.mem.eql(u8, tok, "mm")) {
            info.minute = val;
        } else if (std.mem.eql(u8, tok, "ss")) {
            info.second = val;
        } else if (std.mem.eql(u8, tok, "SS")) {
            info.millisecond = val * 10;
        }
        return pos + 2;
    }
    // 1 or 2 digits optional fields
    if (std.mem.eql(u8, tok, "M") || std.mem.eql(u8, tok, "D") ||
        std.mem.eql(u8, tok, "H") || std.mem.eql(u8, tok, "h") ||
        std.mem.eql(u8, tok, "m") || std.mem.eql(u8, tok, "s") ||
        std.mem.eql(u8, tok, "d") || std.mem.eql(u8, tok, "dd"))
    {
        if (pos >= input.len || !isAsciiDigit(input[pos])) return null;
        let len: usize = 1;
        if (pos + 1 < input.len && isAsciiDigit(input[pos + 1])) {
            len = 2;
        }
        const val = parseUintSlice(input[pos .. pos + len]) ?? return null;
        if (std.mem.eql(u8, tok, "M")) {
            info.month = val - 1;
        } else if (std.mem.eql(u8, tok, "D")) {
            info.day = val;
        } else if (std.mem.eql(u8, tok, "H") || std.mem.eql(u8, tok, "h")) {
            info.hour = val;
        } else if (std.mem.eql(u8, tok, "m")) {
            info.minute = val;
        } else if (std.mem.eql(u8, tok, "s")) {
            info.second = val;
        }
        return pos + len;
    }
    // Do (ordinal day, e.g. "1st", "23rd")
    if (std.mem.eql(u8, tok, "Do")) {
        if (pos >= input.len || !isAsciiDigit(input[pos])) return null;
        let dlen: usize = 1;
        if (pos + 1 < input.len && isAsciiDigit(input[pos + 1])) {
            dlen = 2;
        }
        const val = parseUintSlice(input[pos .. pos + dlen]) ?? return null;
        const word_end = parseWordUntil(input, pos + dlen, next_lit);
        if (word_end == pos + dlen) return null;
        info.day = val;
        return word_end;
    }
    // S (1 digit * 100)
    if (std.mem.eql(u8, tok, "S")) {
        if (pos >= input.len || !isAsciiDigit(input[pos])) return null;
        info.millisecond = @as(i32, input[pos] - '0') * 100;
        return pos + 1;
    }
    // SSS (3 digits)
    if (std.mem.eql(u8, tok, "SSS")) {
        if (pos + 3 > input.len) return null;
        const val = parseUintSlice(input[pos .. pos + 3]) ?? return null;
        info.millisecond = val;
        return pos + 3;
    }
    // MMM / MMMM
    if (std.mem.eql(u8, tok, "MMM")) {
        const end = parseWordUntil(input, pos, next_lit);
        if (end == pos) return null;
        const idx = findNameIndex(input[pos..end], &i18n.monthNamesShort) ?? return null;
        info.month = idx;
        return end;
    }
    if (std.mem.eql(u8, tok, "MMMM")) {
        const end = parseWordUntil(input, pos, next_lit);
        if (end == pos) return null;
        const idx = findNameIndex(input[pos..end], &i18n.monthNames) ?? return null;
        info.month = idx;
        return end;
    }
    // ddd / dddd (ignored weekday name)
    if (std.mem.eql(u8, tok, "ddd") || std.mem.eql(u8, tok, "dddd")) {
        const end = parseWordUntil(input, pos, next_lit);
        if (end == pos) return null;
        return end;
    }
    // a / A (AM/PM)
    if (std.mem.eql(u8, tok, "a") || std.mem.eql(u8, tok, "A")) {
        const end = parseWordUntil(input, pos, next_lit);
        if (end == pos) return null;
        const slice = input[pos..end];
        if (asciiEqlIgnoreCase(slice, i18n.amPm[0])) {
            info.isPm = 0;
            return end;
        }
        if (asciiEqlIgnoreCase(slice, i18n.amPm[1])) {
            info.isPm = 1;
            return end;
        }
        return null;
    }
    // Z / ZZ (timezone offset)
    if (std.mem.eql(u8, tok, "Z") || std.mem.eql(u8, tok, "ZZ")) {
        const parsed_tz = parseTimezoneToken(input, pos, next_lit) ?? return null;
        info.timezoneOffset = parsed_tz.offset;
        return parsed_tz.end;
    }
    return null;
}

/// Parse a date string according to `fmt` (or a named global mask) into a `Date`,
/// or return `null` if `dateStr` does not match or represents an invalid calendar date.
///
/// Mirrors `parse(dateStr, format, i18n)` in npm `fecha@4.2.3`.
pub fn parse(
    allocator: std.mem.Allocator,
    dateStr: []const u8,
    fmt: []const u8,
    i18n: I18nSettingsOptional,
) -> !Date? {
    if (fmt.len == 0) {
        return FechaError.InvalidFormat;
    }
    // ReDoS guard from upstream fecha
    if (dateStr.len > 1000) {
        return null;
    }

    const resolved = resolveMask(fmt);
    const combined = assignI18n(globalI18n, i18n);

    let segments: std.ArrayListUnmanaged(ParseSegment) = .{};
    defer segments.deinit(allocator);

    let specified: [10]bool = [false; 10];
    let required: [10]bool = [false; 10];

    let i: usize = 0;
    while (i < resolved.len) {
        if (resolved[i] == '[') {
            let end = i + 1;
            while (end < resolved.len && resolved[end] != ']') {
                end += 1;
            }
            if (end < resolved.len && resolved[end] == ']') {
                if (end > i + 1) {
                    try segments.append(allocator, ParseSegment{ .kind = .literal, .text = resolved[i + 1 .. end] });
                }
                i = end + 1;
                continue;
            }
        }
        const tok_len = matchTokenAt(resolved, i);
        if (tok_len > 0) {
            const tok = resolved[i .. i + tok_len];
            const fid = fieldIdForToken(tok);
            const fidx: usize = @as(usize, @intFromEnum(fid));
            if (fid != .none) {
                if (specified[fidx]) {
                    return FechaError.DuplicateField;
                }
                specified[fidx] = true;
            }
            if (std.mem.eql(u8, tok, "h") || std.mem.eql(u8, tok, "hh")) {
                required[@as(usize, @intFromEnum(FieldId.is_pm))] = true;
            }
            try segments.append(allocator, ParseSegment{ .kind = .token, .text = tok });
            i += tok_len;
        } else {
            // Coalesce consecutive literal characters
            const lit_start = i;
            i += 1;
            while (i < resolved.len && resolved[i] != '[' && matchTokenAt(resolved, i) == 0) {
                i += 1;
            }
            try segments.append(allocator, ParseSegment{ .kind = .literal, .text = resolved[lit_start..i] });
        }
    }

    // Verify all required fields are present (e.g., h/hh requires a/A)
    let r: usize = 0;
    while (r < 10) {
        if (required[r] && !specified[r]) {
            return FechaError.MissingRequiredField;
        }
        r += 1;
    }

    // Match segments sequentially against dateStr (case-insensitive for literals, matching RegExp(..., "i"))
    let info = DateInfo{
        .year = 2000,
        .month = 0,
        .day = 1,
        .hour = 0,
        .minute = 0,
        .second = 0,
        .millisecond = 0,
        .isPm = null,
        .timezoneOffset = null,
    };

    let pos: usize = 0;
    let sidx: usize = 0;
    while (sidx < segments.items.len) {
        const seg = segments.items[sidx];
        if (seg.kind == .literal) {
            if (pos + seg.text.len > dateStr.len) {
                return null;
            }
            if (!asciiEqlIgnoreCase(dateStr[pos .. pos + seg.text.len], seg.text)) {
                return null;
            }
            pos += seg.text.len;
        } else {
            let next_lit: ([]const u8)? = null;
            if (sidx + 1 < segments.items.len && segments.items[sidx + 1].kind == .literal) {
                next_lit = segments.items[sidx + 1].text;
            }
            const next_pos = parseTokenAt(seg.text, dateStr, pos, next_lit, combined, &info, 20) ?? return null;
            pos = next_pos;
        }
        sidx += 1;
    }

    if (pm := info.isPm) {
        if (pm == 1 && info.hour != 12) {
            info.hour = info.hour + 12;
        } else if (pm == 0 && info.hour == 12) {
            info.hour = 0;
        }
    }

    if (tz := info.timezoneOffset) {
        // Basic range validation matching upstream fecha
        if (info.month > 11 || info.month < 0 ||
            info.day > 31 || info.day < 1 ||
            info.hour > 23 || info.hour < 0 ||
            info.minute > 59 || info.minute < 0 ||
            info.second > 59 || info.second < 0)
        {
            return null;
        }
        return Date.utc(
            info.year,
            info.month,
            info.day,
            info.hour,
            info.minute - tz,
            info.second,
            info.millisecond,
        );
    }

    const dateTZ = Date.init(
        info.year,
        info.month,
        info.day,
        info.hour,
        info.minute,
        info.second,
        info.millisecond,
        0,
    );

    if (specified[@as(usize, @intFromEnum(FieldId.month))] && info.month != @as(i32, dateTZ.getMonth())) {
        return null;
    }
    if (specified[@as(usize, @intFromEnum(FieldId.day))] && info.day != @as(i32, dateTZ.getDate())) {
        return null;
    }
    if (specified[@as(usize, @intFromEnum(FieldId.hour))] && info.hour != @as(i32, dateTZ.getHours())) {
        return null;
    }
    if (specified[@as(usize, @intFromEnum(FieldId.minute))] && info.minute != @as(i32, dateTZ.getMinutes())) {
        return null;
    }
    if (specified[@as(usize, @intFromEnum(FieldId.second))] && info.second != @as(i32, dateTZ.getSeconds())) {
        return null;
    }

    return dateTZ;
}
