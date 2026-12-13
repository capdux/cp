[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fecha

> Version: `4.2.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lightweight date formatting and parsing (npm fecha 1:1 port in pure CP)

## Install & Import

```bash
cap add fecha
```

```cp
import { defaultDoFn } from "fecha";
```

## Core Exported API

- `export enum FechaError`
- `export class I18nSettings`
- `export class I18nSettingsOptional`
- `export class DateInfo`
- `export class MaskEntry`
- `export class CivilDate`
- `export class Date`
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
- `export fn findNameIndex(val: &[]u8, names: &[]&[]u8): i32?;`
- `export fn parseTimezoneToken(input: &[]u8, start: usize, next_lit: (&[]u8)?): struct { end: usize, offset: i32 }?;`
- `export fn parseTokenAt(tok: &[]u8, input: &[]u8, pos: usize, next_lit: (&[]u8)?, i18n: I18nSettings, info: &mut DateInfo, currentCentury: i32): usize?;`
- `export fn parse(allocator: std.mem.Allocator, dateStr: &[]u8, fmt: &[]u8, i18n: I18nSettingsOptional): !Date?;`
