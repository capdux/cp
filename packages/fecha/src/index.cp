// Source: npm/fecha@4.2.3 (https://github.com/taylorhakes/fecha, MIT) | Upstream LOC: 524 -> CP LOC: 489 (93.3%)
const std = @import("std");

pub error FechaError { InvalidDate, InvalidFormat, DuplicateField, MissingRequiredField, OutOfMemory }
pub type Days = [7][]const u8;
pub type Months = [12][]const u8;
pub type DoFnType = fn(allocator: std.mem.Allocator, dayOfMonth: u8) -> ![]u8;

pub struct I18nSettings {
    pub amPm: [2][]const u8 = ["am", "pm"],
    pub dayNames: Days = defaultDayNames,
    pub dayNamesShort: Days = defaultDayNamesShort,
    pub monthNames: Months = defaultMonthNames,
    pub monthNamesShort: Months = defaultMonthNamesShort,
    pub doFn: DoFnType = defaultDoFn,
}
pub struct I18nSettingsOptional {
    pub amPm: ([2][]const u8)? = null,
    pub dayNames: Days? = null,
    pub dayNamesShort: Days? = null,
    pub monthNames: Months? = null,
    pub monthNamesShort: Months? = null,
    pub doFn: DoFnType? = null,
}
pub struct DateInfo {
    pub year: i32 = 1970, pub month: i32 = 0, pub day: i32 = 1,
    pub hour: i32 = 0, pub minute: i32 = 0, pub second: i32 = 0, pub millisecond: i32 = 0,
    pub isPm: i32? = null, pub timezoneOffset: i32? = null,
}
pub struct MaskEntry { pub name: []const u8, pub pattern: []const u8 }

pub const defaultDayNames: Days = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
pub const defaultDayNamesShort: Days = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
pub const defaultMonthNames: Months = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
pub const defaultMonthNamesShort: Months = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];

pub fn defaultDoFn(allocator: std.mem.Allocator, dayOfMonth: u8) -> ![]u8 {
    const suffixes: [4][]const u8 = ["th", "st", "nd", "rd"];
    const d: i32 = @as(i32, dayOfMonth);
    const mod10 = @mod(d, 10);
    let idx: usize = 0;
    if (mod10 <= 3) {
        const not_teens: i32 = if (d - mod10 != 10) 1 else 0;
        idx = @as(usize, @intCast(@mod(not_teens * d, 10)));
        if (idx >= 4) idx = 0;
    }
    return std.fmt.allocPrint(allocator, "{d}{s}", .{ dayOfMonth, suffixes[idx] });
}

pub const defaultI18n: I18nSettings = I18nSettings{};
let globalI18n: I18nSettings = defaultI18n;

pub fn assignI18n(base: I18nSettings, over: I18nSettingsOptional) -> I18nSettings {
    return I18nSettings{
        .amPm = over.amPm ?? base.amPm, .dayNames = over.dayNames ?? base.dayNames,
        .dayNamesShort = over.dayNamesShort ?? base.dayNamesShort, .monthNames = over.monthNames ?? base.monthNames,
        .monthNamesShort = over.monthNamesShort ?? base.monthNamesShort, .doFn = over.doFn ?? base.doFn,
    };
}
pub fn setGlobalDateI18n(i18n: I18nSettingsOptional) -> I18nSettings { globalI18n = assignI18n(globalI18n, i18n); return globalI18n; }
pub fn getGlobalDateI18n() -> I18nSettings { return globalI18n; }
pub fn resetGlobalDateI18n() -> I18nSettings { globalI18n = defaultI18n; return globalI18n; }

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

pub fn setGlobalDateMasks(masks: []const MaskEntry) {
    for (entry of masks) {
        let found = false;
        for (j of 0..customMaskCount) {
            if (std.mem.eql(u8, customMasks[j].name, entry.name)) { customMasks[j].pattern = entry.pattern; found = true; break; }
        }
        if (!found && customMaskCount < MAX_CUSTOM_MASKS) { customMasks[customMaskCount] = entry; customMaskCount += 1; }
    }
}
pub fn resetGlobalDateMasks() { customMaskCount = 0; }
pub fn resolveMask(mask: []const u8) -> []const u8 {
    const key = if (mask.len == 0) "default" else mask;
    for (i of 0..customMaskCount) { if (std.mem.eql(u8, customMasks[i].name, key)) return customMasks[i].pattern; }
    for (m of defaultMasks) { if (std.mem.eql(u8, m.name, key)) return m.pattern; }
    return key;
}

pub fn pad(allocator: std.mem.Allocator, val: i64, width: usize) -> ![]u8 {
    const raw = try std.fmt.allocPrint(allocator, "{d}", .{val});
    if (raw.len >= width) return raw;
    defer allocator.free(raw);
    let out = try allocator.alloc(u8, width);
    @memset(out[0 .. width - raw.len], '0');
    @memcpy(out[width - raw.len ..], raw);
    return out;
}

pub fn regexEscape(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of str) {
        if (std.mem.indexOfScalar(u8, "|\\{()[^$+*?.-", c) != null) try out.append(allocator, '\\');
        try out.append(allocator, c);
    }
    return try out.toOwnedSlice(allocator);
}

fn daysFromCivil(year_in: i64, month1: i64, day1: i64) -> i64 {
    const y = if (month1 <= 2) year_in - 1 else year_in;
    const era = @divFloor(y, 400);
    const yoe = y - era * 400;
    const m_adj = if (month1 > 2) month1 - 3 else month1 + 9;
    const doy = @divFloor(153 * m_adj + 2, 5) + day1 - 1;
    return era * 146097 + yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy - 719468;
}

struct CivilDate { year: i32, month: u8, day: u8, weekday: u8 }
fn civilFromDays(z_in: i64) -> CivilDate {
    const z = z_in + 719468;
    const era = @divFloor(z, 146097);
    const doe = z - era * 146097;
    const yoe = @divFloor(doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096), 365);
    const doy = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100));
    const mp = @divFloor(5 * doy + 2, 153);
    const d = doy - @divFloor(153 * mp + 2, 5) + 1;
    const m1 = if (mp < 10) mp + 3 else mp - 9;
    const y = yoe + era * 400 + (if (m1 <= 2) @as(i64, 1) else @as(i64, 0));
    return CivilDate{ .year = @intCast(y), .month = @intCast(m1 - 1), .day = @intCast(d), .weekday = @intCast(@mod(z_in + 4, 7)) };
}

pub struct Date {
    pub year: i32 = 1970, pub month: u8 = 0, pub day: u8 = 1,
    pub hour: u8 = 0, pub minute: u8 = 0, pub second: u8 = 0, pub millisecond: u16 = 0,
    pub weekday: u8 = 4, pub timezoneOffset: i32 = 0, pub timestampMs: i64 = 0, pub valid: bool = true,

    pub static fn init(y: i32, m: i32, d: i32, hr: i32, min: i32, sec: i32, ms: i32, tz: i32) -> Date {
        const base_days = daysFromCivil(@as(i64, y) + @divFloor(@as(i64, m), 12), @mod(@as(i64, m), 12) + 1, 1) + (@as(i64, d) - 1);
        const local_ms = base_days * 86400000 + @as(i64, hr) * 3600000 + @as(i64, min) * 60000 + @as(i64, sec) * 1000 + @as(i64, ms);
        return Date.fromTimestampMs(local_ms + @as(i64, tz) * 60000, tz);
    }
    pub static fn fromTimestampMs(utc_ms: i64, tz: i32) -> Date {
        const local_ms = utc_ms - @as(i64, tz) * 60000;
        const days = @divFloor(local_ms, 86400000);
        const rem_day = local_ms - days * 86400000;
        const hr = @divFloor(rem_day, 3600000);
        const rem_hr = rem_day - hr * 3600000;
        const min = @divFloor(rem_hr, 60000);
        const rem_min = rem_hr - min * 60000;
        const sec = @divFloor(rem_min, 1000);
        const civil = civilFromDays(days);
        return Date{
            .year = civil.year, .month = civil.month, .day = civil.day,
            .hour = @intCast(hr), .minute = @intCast(min), .second = @intCast(sec),
            .millisecond = @intCast(rem_min - sec * 1000), .weekday = civil.weekday,
            .timezoneOffset = tz, .timestampMs = utc_ms, .valid = true,
        };
    }
    pub static fn utc(y: i32, m: i32, d: i32, hr: i32, min: i32, sec: i32, ms: i32) -> Date { return Date.init(y, m, d, hr, min, sec, ms, 0); }
    pub static fn invalid() -> Date { return Date{ .valid = false }; }
    pub fn getTime() -> i64 { return _.timestampMs; }
    pub fn getFullYear() -> i32 { return _.year; }
    pub fn getMonth() -> u8 { return _.month; }
    pub fn getDate() -> u8 { return _.day; }
    pub fn getDay() -> u8 { return _.weekday; }
    pub fn getHours() -> u8 { return _.hour; }
    pub fn getMinutes() -> u8 { return _.minute; }
    pub fn getSeconds() -> u8 { return _.second; }
    pub fn getMilliseconds() -> u16 { return _.millisecond; }
    pub fn getTimezoneOffset() -> i32 { return _.timezoneOffset; }
    pub fn isValid() -> bool { return _.valid; }
}

fn matchTokenAt(s: []const u8, pos: usize) -> usize {
    if (pos >= s.len) return 0;
    const c = s[pos];
    if (c == '"' || c == '\'') {
        let j = pos + 1;
        while (j < s.len && s[j] != c) j += 1;
        return if (j < s.len) (j - pos) + 1 else 0;
    }
    if (c == 'd' || c == 'M') {
        let k: usize = 1;
        while (k < 4 && pos + k < s.len && s[pos + k] == c) k += 1;
        return k;
    }
    if (c == 'Y') {
        if (pos + 4 <= s.len && std.mem.eql(u8, s[pos .. pos + 4], "YYYY")) return 4;
        if (pos + 2 <= s.len && s[pos + 1] == 'Y') return 2;
        return 0;
    }
    if (c == 'S') {
        let k: usize = 1;
        while (k < 3 && pos + k < s.len && s[pos + k] == 'S') k += 1;
        return k;
    }
    if (c == 'D') return if (pos + 1 < s.len && (s[pos + 1] == 'o' || s[pos + 1] == 'D')) 2 else 1;
    if (c == 'Z' || c == 'H' || c == 'h' || c == 'm' || c == 's') return if (pos + 1 < s.len && s[pos + 1] == c) 2 else 1;
    if (c == 'a' || c == 'A') return 1;
    return 0;
}

fn formatToken(a: std.mem.Allocator, tok: []const u8, d: Date, i18n: I18nSettings) -> ![]u8 {
    if (std.mem.eql(u8, tok, "D")) return std.fmt.allocPrint(a, "{d}", .{d.day});
    if (std.mem.eql(u8, tok, "DD")) return pad(a, @as(i64, d.day), 2);
    if (std.mem.eql(u8, tok, "Do")) return i18n.doFn(a, d.day);
    if (std.mem.eql(u8, tok, "d")) return std.fmt.allocPrint(a, "{d}", .{d.weekday});
    if (std.mem.eql(u8, tok, "dd")) return pad(a, @as(i64, d.weekday), 2);
    if (std.mem.eql(u8, tok, "ddd")) return a.dupe(u8, i18n.dayNamesShort[@as(usize, d.weekday)]);
    if (std.mem.eql(u8, tok, "dddd")) return a.dupe(u8, i18n.dayNames[@as(usize, d.weekday)]);
    if (std.mem.eql(u8, tok, "M")) return std.fmt.allocPrint(a, "{d}", .{@as(u16, d.month) + 1});
    if (std.mem.eql(u8, tok, "MM")) return pad(a, @as(i64, d.month) + 1, 2);
    if (std.mem.eql(u8, tok, "MMM")) return a.dupe(u8, i18n.monthNamesShort[@as(usize, d.month)]);
    if (std.mem.eql(u8, tok, "MMMM")) return a.dupe(u8, i18n.monthNames[@as(usize, d.month)]);
    if (std.mem.eql(u8, tok, "YY")) {
        const full = try pad(a, @as(i64, d.year), 4); defer a.free(full);
        return a.dupe(u8, full[full.len - 2 ..]);
    }
    if (std.mem.eql(u8, tok, "YYYY")) return pad(a, @as(i64, d.year), 4);
    if (std.mem.eql(u8, tok, "h") || std.mem.eql(u8, tok, "hh")) {
        const h12: u8 = if (d.hour % 12 == 0) 12 else d.hour % 12;
        return if (tok.len == 2) pad(a, @as(i64, h12), 2) else std.fmt.allocPrint(a, "{d}", .{h12});
    }
    if (std.mem.eql(u8, tok, "H")) return std.fmt.allocPrint(a, "{d}", .{d.hour});
    if (std.mem.eql(u8, tok, "HH")) return pad(a, @as(i64, d.hour), 2);
    if (std.mem.eql(u8, tok, "m")) return std.fmt.allocPrint(a, "{d}", .{d.minute});
    if (std.mem.eql(u8, tok, "mm")) return pad(a, @as(i64, d.minute), 2);
    if (std.mem.eql(u8, tok, "s")) return std.fmt.allocPrint(a, "{d}", .{d.second});
    if (std.mem.eql(u8, tok, "ss")) return pad(a, @as(i64, d.second), 2);
    if (std.mem.eql(u8, tok, "S")) return std.fmt.allocPrint(a, "{d}", .{(d.millisecond + 50) / 100});
    if (std.mem.eql(u8, tok, "SS")) return pad(a, @as(i64, (d.millisecond + 5) / 10), 2);
    if (std.mem.eql(u8, tok, "SSS")) return pad(a, @as(i64, d.millisecond), 3);
    if (std.mem.eql(u8, tok, "a")) return a.dupe(u8, if (d.hour < 12) i18n.amPm[0] else i18n.amPm[1]);
    if (std.mem.eql(u8, tok, "A")) {
        const lbl = if (d.hour < 12) i18n.amPm[0] else i18n.amPm[1];
        let up = try a.alloc(u8, lbl.len);
        for (i of 0..lbl.len) up[i] = std.ascii.toUpper(lbl[i]);
        return up;
    }
    if (std.mem.eql(u8, tok, "ZZ") || std.mem.eql(u8, tok, "Z")) {
        const sign: []const u8 = if (d.timezoneOffset > 0) "-" else "+";
        const abs_off: u64 = @intCast(if (d.timezoneOffset < 0) -@as(i64, d.timezoneOffset) else @as(i64, d.timezoneOffset));
        if (tok.len == 2) return std.fmt.allocPrint(a, "{s}{d:0>2}{d:0>2}", .{ sign, abs_off / 60, abs_off % 60 });
        return std.fmt.allocPrint(a, "{s}{d:0>2}:{d:0>2}", .{ sign, abs_off / 60, abs_off % 60 });
    }
    if (tok.len >= 2 && (tok[0] == '"' || tok[0] == '\'')) return a.dupe(u8, tok[1 .. tok.len - 1]);
    return a.dupe(u8, tok);
}

pub fn format(allocator: std.mem.Allocator, dateObj: Date, mask: []const u8, i18n: I18nSettingsOptional) -> ![]u8 {
    if (!dateObj.isValid()) return FechaError.InvalidDate;
    const resolved = resolveMask(mask);
    const combined = assignI18n(globalI18n, i18n);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < resolved.len) {
        if (resolved[i] == '[') {
            let end = i + 1;
            while (end < resolved.len && resolved[end] != ']') end += 1;
            if (end < resolved.len) { try out.appendSlice(allocator, resolved[i + 1 .. end]); i = end + 1; continue; }
        }
        const tok_len = matchTokenAt(resolved, i);
        if (tok_len > 0) {
            const formatted = try formatToken(allocator, resolved[i .. i + tok_len], dateObj, combined);
            defer allocator.free(formatted);
            try out.appendSlice(allocator, formatted);
            i += tok_len;
        } else { try out.append(allocator, resolved[i]); i += 1; }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn formatTimestamp(a: std.mem.Allocator, timestampMs: i64, mask: []const u8, i18n: I18nSettingsOptional) -> ![]u8 {
    return format(a, Date.fromTimestampMs(timestampMs, 0), mask, i18n);
}

const FieldId = enum(u8) { none = 0, year = 1, month = 2, day = 3, hour = 4, minute = 5, second = 6, millisecond = 7, is_pm = 8, tz_offset = 9 };
const ParseSegment = struct { kind: enum { literal, token }, text: []const u8 };

fn fieldIdForToken(tok: []const u8) -> FieldId {
    if (std.mem.eql(u8, tok, "YYYY") || std.mem.eql(u8, tok, "YY")) return .year;
    if (std.mem.eql(u8, tok, "M") || std.mem.eql(u8, tok, "MM") || std.mem.eql(u8, tok, "MMM") || std.mem.eql(u8, tok, "MMMM")) return .month;
    if (std.mem.eql(u8, tok, "D") || std.mem.eql(u8, tok, "DD") || std.mem.eql(u8, tok, "Do")) return .day;
    if (std.mem.eql(u8, tok, "h") || std.mem.eql(u8, tok, "hh") || std.mem.eql(u8, tok, "H") || std.mem.eql(u8, tok, "HH")) return .hour;
    if (std.mem.eql(u8, tok, "m") || std.mem.eql(u8, tok, "mm")) return .minute;
    if (std.mem.eql(u8, tok, "s") || std.mem.eql(u8, tok, "ss")) return .second;
    if (std.mem.eql(u8, tok, "S") || std.mem.eql(u8, tok, "SS") || std.mem.eql(u8, tok, "SSS")) return .millisecond;
    if (std.mem.eql(u8, tok, "a") || std.mem.eql(u8, tok, "A")) return .is_pm;
    if (std.mem.eql(u8, tok, "Z") || std.mem.eql(u8, tok, "ZZ")) return .tz_offset;
    return .none;
}

fn parseUintSlice(s: []const u8) -> i32? {
    if (s.len == 0) return null;
    let acc: i32 = 0;
    for (c of s) { if (!std.ascii.isDigit(c)) return null; acc = acc * 10 + @as(i32, c - '0'); }
    return acc;
}

fn parseWordUntil(input: []const u8, start: usize, next_lit: ([]const u8)?) -> usize {
    let end = start;
    while (end < input.len && !std.ascii.isWhitespace(input[end])) {
        if (nl := next_lit) {
            if (nl.len > 0 && end > start && end + nl.len <= input.len && std.ascii.eqlIgnoreCase(input[end .. end + nl.len], nl)) break;
        }
        end += 1;
    }
    return end;
}

fn findNameIndex(val: []const u8, names: []const []const u8) -> i32? {
    for (i of 0..names.len) { if (std.ascii.eqlIgnoreCase(val, names[i])) return @intCast(i); }
    return null;
}

fn parseTimezoneToken(input: []const u8, start: usize, next_lit: ([]const u8)?) -> struct { end: usize, offset: i32 }? {
    const end = parseWordUntil(input, start, next_lit);
    if (end == start) return null;
    const slice = input[start..end];
    for (i of 0..slice.len) {
        if (slice[i] == '+' || slice[i] == '-') {
            const sign: i32 = if (slice[i] == '+') 1 else -1;
            const rem = slice[i + 1 ..];
            if (rem.len >= 4 && std.ascii.isDigit(rem[0]) && std.ascii.isDigit(rem[1])) {
                const hh = @as(i32, rem[0] - '0') * 10 + @as(i32, rem[1] - '0');
                const mp: usize = if (rem.len >= 5 && rem[2] == ':') 3 else 2;
                if (mp + 2 <= rem.len && std.ascii.isDigit(rem[mp]) && std.ascii.isDigit(rem[mp + 1])) {
                    return .{ .end = end, .offset = sign * (hh * 60 + @as(i32, rem[mp] - '0') * 10 + @as(i32, rem[mp + 1] - '0')) };
                }
            }
        }
    }
    return .{ .end = end, .offset = 0 };
}

fn parseTokenAt(tok: []const u8, input: []const u8, pos: usize, next_lit: ([]const u8)?, i18n: I18nSettings, info: *DateInfo, century: i32) -> usize? {
    if (std.mem.eql(u8, tok, "YYYY")) {
        if (pos + 4 > input.len) return null;
        info.year = parseUintSlice(input[pos .. pos + 4]) ?? return null;
        return pos + 4;
    }
    if (std.mem.eql(u8, tok, "YY")) {
        if (pos + 2 > input.len) return null;
        const val = parseUintSlice(input[pos .. pos + 2]) ?? return null;
        info.year = (if (val > 68) century - 1 else century) * 100 + val;
        return pos + 2;
    }
    if (std.mem.eql(u8, tok, "MM") || std.mem.eql(u8, tok, "DD") || std.mem.eql(u8, tok, "HH") || std.mem.eql(u8, tok, "hh") || std.mem.eql(u8, tok, "mm") || std.mem.eql(u8, tok, "ss") || std.mem.eql(u8, tok, "SS")) {
        if (pos + 2 > input.len) return null;
        const val = parseUintSlice(input[pos .. pos + 2]) ?? return null;
        if (tok[0] == 'M') info.month = val - 1
        else if (tok[0] == 'D') info.day = val
        else if (tok[0] == 'H' || tok[0] == 'h') info.hour = val
        else if (tok[0] == 'm') info.minute = val
        else if (tok[0] == 's') info.second = val
        else info.millisecond = val * 10;
        return pos + 2;
    }
    if (std.mem.eql(u8, tok, "M") || std.mem.eql(u8, tok, "D") || std.mem.eql(u8, tok, "H") || std.mem.eql(u8, tok, "h") || std.mem.eql(u8, tok, "m") || std.mem.eql(u8, tok, "s") || std.mem.eql(u8, tok, "d") || std.mem.eql(u8, tok, "dd")) {
        if (pos >= input.len || !std.ascii.isDigit(input[pos])) return null;
        const len: usize = if (pos + 1 < input.len && std.ascii.isDigit(input[pos + 1])) 2 else 1;
        const val = parseUintSlice(input[pos .. pos + len]) ?? return null;
        if (tok[0] == 'M') info.month = val - 1
        else if (tok[0] == 'D') info.day = val
        else if (tok[0] == 'H' || tok[0] == 'h') info.hour = val
        else if (tok[0] == 'm') info.minute = val
        else if (tok[0] == 's') info.second = val;
        return pos + len;
    }
    if (std.mem.eql(u8, tok, "Do")) {
        if (pos >= input.len || !std.ascii.isDigit(input[pos])) return null;
        const dlen: usize = if (pos + 1 < input.len && std.ascii.isDigit(input[pos + 1])) 2 else 1;
        const val = parseUintSlice(input[pos .. pos + dlen]) ?? return null;
        const wend = parseWordUntil(input, pos + dlen, next_lit);
        if (wend == pos + dlen) return null;
        info.day = val;
        return wend;
    }
    if (std.mem.eql(u8, tok, "S")) {
        if (pos >= input.len || !std.ascii.isDigit(input[pos])) return null;
        info.millisecond = @as(i32, input[pos] - '0') * 100;
        return pos + 1;
    }
    if (std.mem.eql(u8, tok, "SSS")) {
        if (pos + 3 > input.len) return null;
        info.millisecond = parseUintSlice(input[pos .. pos + 3]) ?? return null;
        return pos + 3;
    }
    if (std.mem.eql(u8, tok, "MMM") || std.mem.eql(u8, tok, "MMMM")) {
        const end = parseWordUntil(input, pos, next_lit);
        if (end == pos) return null;
        info.month = findNameIndex(input[pos..end], if (tok.len == 3) &i18n.monthNamesShort else &i18n.monthNames) ?? return null;
        return end;
    }
    if (std.mem.eql(u8, tok, "ddd") || std.mem.eql(u8, tok, "dddd")) {
        const end = parseWordUntil(input, pos, next_lit);
        return if (end == pos) null else end;
    }
    if (std.mem.eql(u8, tok, "a") || std.mem.eql(u8, tok, "A")) {
        const end = parseWordUntil(input, pos, next_lit);
        if (end == pos) return null;
        if (std.ascii.eqlIgnoreCase(input[pos..end], i18n.amPm[0])) { info.isPm = 0; return end; }
        if (std.ascii.eqlIgnoreCase(input[pos..end], i18n.amPm[1])) { info.isPm = 1; return end; }
        return null;
    }
    if (std.mem.eql(u8, tok, "Z") || std.mem.eql(u8, tok, "ZZ")) {
        const tz = parseTimezoneToken(input, pos, next_lit) ?? return null;
        info.timezoneOffset = tz.offset;
        return tz.end;
    }
    return null;
}

pub fn parse(allocator: std.mem.Allocator, dateStr: []const u8, fmt: []const u8, i18n: I18nSettingsOptional) -> !Date? {
    if (fmt.len == 0) return FechaError.InvalidFormat;
    if (dateStr.len > 1000) return null;
    const resolved = resolveMask(fmt);
    const combined = assignI18n(globalI18n, i18n);
    let segments: std.ArrayListUnmanaged(ParseSegment) = .empty;
    defer segments.deinit(allocator);
    let specified: [10]bool = [false; 10];
    let required: [10]bool = [false; 10];

    let i: usize = 0;
    while (i < resolved.len) {
        if (resolved[i] == '[') {
            let end = i + 1;
            while (end < resolved.len && resolved[end] != ']') end += 1;
            if (end < resolved.len) {
                if (end > i + 1) try segments.append(allocator, ParseSegment{ .kind = .literal, .text = resolved[i + 1 .. end] });
                i = end + 1; continue;
            }
        }
        const tok_len = matchTokenAt(resolved, i);
        if (tok_len > 0) {
            const tok = resolved[i .. i + tok_len];
            const fid = fieldIdForToken(tok);
            if (fid != .none) {
                const fidx: usize = @intFromEnum(fid);
                if (specified[fidx]) return FechaError.DuplicateField;
                specified[fidx] = true;
            }
            if (std.mem.eql(u8, tok, "h") || std.mem.eql(u8, tok, "hh")) required[@intFromEnum(FieldId.is_pm)] = true;
            try segments.append(allocator, ParseSegment{ .kind = .token, .text = tok });
            i += tok_len;
        } else {
            const start = i; i += 1;
            while (i < resolved.len && resolved[i] != '[' && matchTokenAt(resolved, i) == 0) i += 1;
            try segments.append(allocator, ParseSegment{ .kind = .literal, .text = resolved[start..i] });
        }
    }
    for (r of 0..10) { if (required[r] && !specified[r]) return FechaError.MissingRequiredField; }

    let info = DateInfo{ .year = 2000 };
    let pos: usize = 0;
    for (sidx of 0..segments.items.len) {
        const seg = segments.items[sidx];
        if (seg.kind == .literal) {
            if (pos + seg.text.len > dateStr.len || !std.ascii.eqlIgnoreCase(dateStr[pos .. pos + seg.text.len], seg.text)) return null;
            pos += seg.text.len;
        } else {
            const next_lit: ([]const u8)? = if (sidx + 1 < segments.items.len && segments.items[sidx + 1].kind == .literal) segments.items[sidx + 1].text else null;
            pos = parseTokenAt(seg.text, dateStr, pos, next_lit, combined, &info, 20) ?? return null;
        }
    }
    if (pm := info.isPm) {
        if (pm == 1 && info.hour != 12) info.hour += 12 else if (pm == 0 && info.hour == 12) info.hour = 0;
    }
    if (tz := info.timezoneOffset) {
        if (info.month > 11 || info.month < 0 || info.day > 31 || info.day < 1 || info.hour > 23 || info.hour < 0 || info.minute > 59 || info.minute < 0 || info.second > 59 || info.second < 0) return null;
        return Date.utc(info.year, info.month, info.day, info.hour, info.minute - tz, info.second, info.millisecond);
    }
    const dateTZ = Date.init(info.year, info.month, info.day, info.hour, info.minute, info.second, info.millisecond, 0);
    if (specified[@intFromEnum(FieldId.month)] && info.month != @as(i32, dateTZ.month)) return null;
    if (specified[@intFromEnum(FieldId.day)] && info.day != @as(i32, dateTZ.day)) return null;
    if (specified[@intFromEnum(FieldId.hour)] && info.hour != @as(i32, dateTZ.hour)) return null;
    if (specified[@intFromEnum(FieldId.minute)] && info.minute != @as(i32, dateTZ.minute)) return null;
    if (specified[@intFromEnum(FieldId.second)] && info.second != @as(i32, dateTZ.second)) return null;
    return dateTZ;
}
