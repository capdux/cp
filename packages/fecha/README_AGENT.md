# fecha@4.2.3 (Agent Quickref)

> Lightweight date formatting and parsing (npm fecha 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "fecha";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FechaError`

## Functions
- `export fn defaultDoFn(allocator: std.mem.Allocator, dayOfMonth: u8): ![]u8;`
- `export fn assignI18n(base: I18nSettings, over: I18nSettingsOptional): I18nSettings;`
- `export fn setGlobalDateI18n(i18n: I18nSettingsOptional): I18nSettings;`
- `export fn getGlobalDateI18n(): I18nSettings;`
- `export fn resetGlobalDateI18n(): I18nSettings;`
- `export fn setGlobalDateMasks(masks: &[]MaskEntry);`
- `export fn resetGlobalDateMasks();`
- `export fn resolveMask(mask: &[]u8): &[]u8;`
- `export fn shorten(allocator: std.mem.Allocator, arr: &[]&[]u8, sLen: usize): ![][]u8;`
- `export fn pad(allocator: std.mem.Allocator, val: i64, width: usize): ![]u8;`
- `export fn regexEscape(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn daysFromCivil(year_in: i64, month1: i64, day1: i64): i64;`
- `export fn civilFromDays(z_in: i64): CivilDate;`
- `export fn matchTokenAt(s: &[]u8, pos: usize): usize;`
- `export fn toUpperAsciiAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn formatToken(allocator: std.mem.Allocator, tok: &[]u8, dateObj: Date, i18n: I18nSettings): ![]u8;`
- `export fn format(allocator: std.mem.Allocator, dateObj: Date, mask: &[]u8, i18n: I18nSettingsOptional): ![]u8;`
- `export fn formatTimestamp(allocator: std.mem.Allocator, timestampMs: i64, mask: &[]u8, i18n: I18nSettingsOptional): ![]u8;`
- `export fn fieldIdForToken(tok: &[]u8): FieldId;`
- `export fn isAsciiDigit(c: u8): bool;`
- `export fn isWhitespace(c: u8): bool;`
- `export fn asciiEqlIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn parseUintSlice(s: &[]u8): i32?;`
- `export fn parseWordUntil(input: &[]u8, start: usize, next_lit: (&[]u8)?): usize;`
- *(+4 more in `src/index.d.cp`)*
