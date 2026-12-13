[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# uuid-simd

> Version: `0.8.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

SIMD-accelerated UUID parsing and formatting (simple, hyphenated, braced GUID, URN) — 1:1 port of crates.io/uuid-simd

## Install & Import

```bash
cap add uuid-simd
```

```cp
import { stripUrnPrefixOk } from "uuid-simd";
```

## Core Exported API

- `export fn stripUrnPrefixOk(src: &[]u8): bool;`
- `export fn parse(src: &[]u8): ParseResult;`
- `export fn parseSimple(src: &[]u8): ParseResult;`
- `export fn parse_simple(src: &[]u8): ParseResult;`
- `export fn parseHyphenated(src: &[]u8): ParseResult;`
- `export fn parse_hyphenated(src: &[]u8): ParseResult;`
- `export fn formatSimple(src: [16]u8, case: AsciiCase): [32]u8;`
- `export fn format_simple(src: [16]u8, case: AsciiCase): [32]u8;`
- `export fn formatHyphenated(src: [16]u8, case: AsciiCase): [36]u8;`
- `export fn format_hyphenated(src: [16]u8, case: AsciiCase): [36]u8;`
- `export fn bytesMatchStr(buf: &[]u8, expected: string): bool;`
