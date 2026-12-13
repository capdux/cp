[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lexical

> Version: `7.0.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

High-performance number-to-string and string-to-number conversion facade with configurable NumberFormat and options (migrated from crates.io/lexical)

## Install & Import

```bash
cap add lexical
```

```cp
import { ParseResult } from "lexical";
```

## Core Exported API

- `export enum ErrorCode`
- `export class Error`
- `export class NumberFormat`
- `export class NumberFormatBuilder`
- `export class ParseFloatOptions`
- `export class ParseIntegerOptions`
- `export class WriteFloatOptions`
- `export class WriteIntegerOptions`
- `export fn ParseResult(comptime T: type): type;`
- `export fn formatIsValid(fmt: NumberFormat): bool;`
- `export fn formatError(fmt: NumberFormat): ErrorCode?;`
- `export fn parseI64(bytes: &[]u8): ParseResult(i64);`
- `export fn parseI64WithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(i64);`
- `export fn parseI64Partial(bytes: &[]u8): ParseResult(i64);`
- `export fn parseI64PartialWithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(i64);`
- `export fn parseU64(bytes: &[]u8): ParseResult(u64);`
- `export fn parseU64WithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(u64);`
- `export fn parseU64PartialWithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(u64);`
- `export fn parseIntFast(bytes: &[]u8, radix: u32): ParseResult(i64);`
- `export fn parseF64(bytes: &[]u8): ParseResult(f64);`
- `export fn parseF64Partial(bytes: &[]u8): ParseResult(f64);`
- `export fn parseF64WithOptions(bytes: &[]u8, fmt: NumberFormat, opts: ParseFloatOptions): ParseResult(f64);`
- `export fn parseF64PartialWithOptions(bytes: &[]u8, fmt: NumberFormat, opts: ParseFloatOptions): ParseResult(f64);`
- `export fn i64ToString(allocator: std.mem.Allocator, value: i64): ![]u8;`
- `export fn i64ToStringWithOptions(allocator: std.mem.Allocator, value: i64, fmt: NumberFormat, opts: WriteIntegerOptions): ![]u8;`
- `export fn u64ToString(allocator: std.mem.Allocator, value: u64): ![]u8;`
- `export fn u64ToStringWithOptions(allocator: std.mem.Allocator, value: u64, fmt: NumberFormat, opts: WriteIntegerOptions): ![]u8;`
- `export fn f64ToString(allocator: std.mem.Allocator, value: f64): ![]u8;`
- `export fn f64ToStringWithOptions(allocator: std.mem.Allocator, value: f64, opts: WriteFloatOptions): ![]u8;`
- `export fn writeI64ToSlice(value: i64, radix: u32, buf: []u8): []u8;`
- `export fn writeU64ToSlice(value: u64, radix: u32, buf: []u8): []u8;`
- `export fn writeF64FixedToSlice(value: f64, decimals: u8, buf: []u8): []u8;`
- `export fn digitValue(ch: u8, radix: u8): u8?;`
- `export fn toAsciiLower(ch: u8): u8;`
- `export fn toAsciiUpper(ch: u8): u8;`
- `export fn matchSpecialPrefix(input: &[]u8, expected_opt: (&[]u8)?, case_sensitive: bool): usize?;`
