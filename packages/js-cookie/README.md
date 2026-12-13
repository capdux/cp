[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# js-cookie

> Version: `3.0.8` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

RFC 6265 cookie parser, serializer, and jar with attributes & percent-encoding converter — 1:1 port of npm/js-cookie

## Install & Import

```bash
cap add js-cookie
```

```cp
import { hexVal } from "js-cookie";
```

## Core Exported API

- `export class CookieAttributes`
- `export class CookieConverter`
- `export class CookieEntry`
- `export class Cookies`
- `export fn hexVal(ch: u8): u8?;`
- `export fn isUnreservedUriComponent(ch: u8): bool;`
- `export fn encodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodePercentSequences(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn defaultConverterRead(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;`
- `export fn defaultConverterWrite(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;`
- `export fn encodeCookieName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn formatUtcDate(allocator: std.mem.Allocator, unix_ms: i64): ![]u8;`
- `export fn beforeSemicolon(val: &[]u8): &[]u8;`
- `export fn freeCookieEntries(allocator: std.mem.Allocator, entries: []CookieEntry);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`js-cookie@3.0.8`) (https://github.com/js-cookie/js-cookie), License: MIT
