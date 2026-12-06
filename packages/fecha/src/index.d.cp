// Type definitions for CP

export enum FechaError {
    InvalidDate,
    InvalidFormat,
    DuplicateField,
    MissingRequiredField,
    OutOfMemory
}

export class I18nSettings {
    amPm: [2]&[]u8,
    dayNames: Days,
    dayNamesShort: Days,
    monthNames: Months,
    monthNamesShort: Months,
    doFn: DoFnType,
}

export class I18nSettingsOptional {
    amPm: [2]&[]u8?,
    dayNames: Days?,
    dayNamesShort: Days?,
    monthNames: Months?,
    monthNamesShort: Months?,
    doFn: DoFnType?,
}

export class DateInfo {
    year: i32,
    month: i32,
    day: i32,
    hour: i32,
    minute: i32,
    second: i32,
    millisecond: i32,
    isPm: i32?,
    timezoneOffset: i32?,
}

export class MaskEntry {
    name: &[]u8,
    pattern: &[]u8,
}

export fn defaultDoFn(allocator: std.mem.Allocator, dayOfMonth: u8): ![]u8;
export fn assignI18n(base: I18nSettings, over: I18nSettingsOptional): I18nSettings;
export fn setGlobalDateI18n(i18n: I18nSettingsOptional): I18nSettings;
export fn getGlobalDateI18n(): I18nSettings;
export fn resetGlobalDateI18n(): I18nSettings;
export fn setGlobalDateMasks(masks: &[]MaskEntry);
export fn resetGlobalDateMasks();
export fn resolveMask(mask: &[]u8): &[]u8;
export fn shorten(allocator: std.mem.Allocator, arr: &[]&[]u8, sLen: usize): ![][]u8;
export fn pad(allocator: std.mem.Allocator, val: i64, width: usize): ![]u8;
export fn regexEscape(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn daysFromCivil(year_in: i64, month1: i64, day1: i64): i64;
export class CivilDate {
    year: i32,
    month: u8,
    day: u8,
    weekday: u8,
}

export fn civilFromDays(z_in: i64): CivilDate;
export class Date {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millisecond: u16,
    weekday: u8,
    timezoneOffset: i32,
    timestampMs: i64,
    valid: bool,
    fn init(y: i32, m: i32, d: i32, hr: i32, min: i32, sec: i32, ms: i32, tzOffsetMinutes: i32): Date;
    fn fromTimestampMs(utc_ms: i64, tzOffsetMinutes: i32): Date;
    fn utc(y: i32, m: i32, d: i32, hr: i32, min: i32, sec: i32, ms: i32): Date;
    fn invalid(): Date;
    fn getTime(): i64;
    fn getFullYear(): i32;
    fn getMonth(): u8;
    fn getDate(): u8;
    fn getDay(): u8;
    fn getHours(): u8;
    fn getMinutes(): u8;
    fn getSeconds(): u8;
    fn getMilliseconds(): u16;
    fn getTimezoneOffset(): i32;
    fn isValid(): bool;
}

export fn matchTokenAt(s: &[]u8, pos: usize): usize;
export fn toUpperAsciiAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn formatToken(allocator: std.mem.Allocator, tok: &[]u8, dateObj: Date, i18n: I18nSettings): ![]u8;
export fn format(allocator: std.mem.Allocator, dateObj: Date, mask: &[]u8, i18n: I18nSettingsOptional): ![]u8;
export fn formatTimestamp(allocator: std.mem.Allocator, timestampMs: i64, mask: &[]u8, i18n: I18nSettingsOptional): ![]u8;
export fn fieldIdForToken(tok: &[]u8): FieldId;
export fn isAsciiDigit(c: u8): bool;
export fn isWhitespace(c: u8): bool;
export fn asciiEqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn parseUintSlice(s: &[]u8): i32?;
export fn parseWordUntil(input: &[]u8, start: usize, next_lit: (&[]u8)?): usize;
export fn findNameIndex(val: &[]u8, names: &[]&[]u8): i32?;
export fn parseTimezoneToken(input: &[]u8, start: usize, next_lit: (&[]u8)?): struct { end: usize, offset: i32 }?;
export fn parseTokenAt(tok: &[]u8, input: &[]u8, pos: usize, next_lit: (&[]u8)?, i18n: I18nSettings, info: &mut DateInfo, currentCentury: i32): usize?;
export fn parse(allocator: std.mem.Allocator, dateStr: &[]u8, fmt: &[]u8, i18n: I18nSettingsOptional): !Date?;
