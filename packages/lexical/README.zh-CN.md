[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lexical

> 版本：`7.0.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

High-performance number-to-string and string-to-number conversion facade with configurable NumberFormat and options (migrated from crates.io/lexical)

## 安装与导入

```bash
cap add lexical
```

```cp
import { ParseResult } from "lexical";
```

## 核心导出 API

- `export enum ErrorCode`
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
