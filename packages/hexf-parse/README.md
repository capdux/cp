[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hexf-parse

> Version: `0.2.1` | License: `CC0-1.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parses hexadecimal float literals (f32 and f64)

## Install & Import

```bash
cap add hexf-parse
```

```cp
import { errorText } from "hexf-parse";
```

## Core Exported API

- `export error ParseHexfError { Empty, Invalid, Inexact }`
- `export enum ParseHexfErrorKind`
- `export class ParseHexfErrorInfo`
- `export class ParsedHexf`
- `export fn errorText(err: ParseHexfError): &[]u8;`
- `export fn hexDigit(c: u8): u8?;`
- `export fn checkedAddIsize(a: isize, b: isize): isize?;`
- `export fn checkedSubIsize(a: isize, b: isize): isize?;`
- `export fn checkedMulIsize(a: isize, b: isize): isize?;`
- `export fn parse(input: &[]u8, allow_underscore: bool): ParsedHexf ! ParseHexfError;`
- `export fn convertHexf(comptime F: type, comptime min_exp: isize, comptime max_exp: isize, comptime mantissa_digits: isize, negative: bool, raw_mantissa: u64, raw_exponent: isize): F ! ParseHexfError;`
- `export fn convertHexf32(negative: bool, mantissa: u64, exponent: isize): f32 ! ParseHexfError;`
- `export fn convertHexf64(negative: bool, mantissa: u64, exponent: isize): f64 ! ParseHexfError;`
- `export fn parseHexf32(s: &[]u8, allow_underscore: bool): f32 ! ParseHexfError;`
- `export fn parseHexf64(s: &[]u8, allow_underscore: bool): f64 ! ParseHexfError;`
- `export fn parse_hexf32(s: &[]u8, allow_underscore: bool): f32 ! ParseHexfError;`
- `export fn parse_hexf64(s: &[]u8, allow_underscore: bool): f64 ! ParseHexfError;`
