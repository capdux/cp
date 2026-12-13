[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jsprim

> Version: `2.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Utilities for primitive types (deepCopy, deepEqual, isEmpty, hasKey, pluck, flattenObject, parseInteger, rfc1123, iso8601, hrtime)

## Install & Import

```bash
cap add jsprim
```

```cp
import { freeValue } from "jsprim";
```

## Core Exported API

- `export class Entry`
- `export enum ValueKind`
- `export class Value`
- `export class FlatRow`
- `export class ParseIntegerOptions`
- `export class DateTime`
- `export class Hrtime`
- `export fn freeValue(allocator: std.mem.Allocator, val: Value);`
- `export fn deepCopy(allocator: std.mem.Allocator, val: Value): !Value;`
- `export fn findEntry(entries: &[]Entry, key: &[]u8): Entry?;`
- `export fn deepEqual(a: Value, b: Value): bool;`
- `export fn isEmpty(val: Value): bool;`
- `export fn hasKey(val: Value, key: &[]u8): bool;`
- `export fn forEachKey(val: Value, ctx: &mut anyopaque, callback: &(&mut anyopaque, &[]u8, Value) => void);`
- `export fn pluck(val: Value, key: &[]u8): Value?;`
- `export fn doFlattenCollect(allocator: std.mem.Allocator, data: Value, depth: usize, prefix: &mut std.ArrayListUnmanaged(Value), rows: &mut std.ArrayListUnmanaged(FlatRow)): !void;`
- `export fn flattenObject(allocator: std.mem.Allocator, data: Value, depth: usize): ![]FlatRow;`
- `export fn freeFlattenedRows(allocator: std.mem.Allocator, rows: []FlatRow);`
- `export fn doFlattenIter(allocator: std.mem.Allocator, data: Value, depth: usize, prefix: &mut std.ArrayListUnmanaged(Value), ctx: &mut anyopaque, callback: &(&mut anyopaque, &[]Value) => void): !void;`
- `export fn flattenIter(allocator: std.mem.Allocator, data: Value, depth: usize, ctx: &mut anyopaque, callback: &(&mut anyopaque, &[]Value) => void): !void;`
- `export fn extraProperties(allocator: std.mem.Allocator, obj: Value, allowed: &[]&[]u8): ![]&[]u8;`
- `export fn mergeObjects(allocator: std.mem.Allocator, provided: Value?, overrides: Value?, defaults: Value?): !Value;`
- `export fn startsWith(str: &[]u8, prefix: &[]u8): bool;`
- `export fn endsWith(str: &[]u8, suffix: &[]u8): bool;`
- `export fn translateDigit(d: u8): i16;`
- `export fn isAsciiSpace(c: u8): bool;`
- `export fn prefixToBase(c: u8): i16;`
- `export fn parseInteger(str: &[]u8, opts: ParseIntegerOptions): i64 ! JsprimError;`
- `export fn epochMillisToDateTime(epoch_ms: i64): DateTime;`
- `export fn dateTimeToEpochMillis(dt: DateTime): i64;`
- `export fn iso8601(allocator: std.mem.Allocator, epoch_ms: i64): ![]u8;`
- `export fn rfc1123(allocator: std.mem.Allocator, epoch_ms: i64): ![]u8;`
- `export fn parseUintSlice(s: &[]u8): i64?;`
- `export fn parseMonthName(mon: &[]u8): u8?;`
- `export fn parseDateTime(str: &[]u8): i64 ! JsprimError;`
- `export fn randElt(comptime T: type, items: &[]T): T ! JsprimError;`
- `export fn assertHrtime(a: Hrtime): void ! JsprimError;`
- `export fn hrtimeDiff(a: Hrtime, b: Hrtime): Hrtime ! JsprimError;`
- `export fn hrtimeNanosec(a: Hrtime): i64 ! JsprimError;`
- `export fn hrtimeMicrosec(a: Hrtime): i64 ! JsprimError;`
- `export fn hrtimeMillisec(a: Hrtime): i64 ! JsprimError;`
- `export fn hrtimeAccum(a: &mut Hrtime, b: Hrtime): Hrtime ! JsprimError;`
- `export fn hrtimeAdd(a: Hrtime, b: Hrtime): Hrtime ! JsprimError;`
