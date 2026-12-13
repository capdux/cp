[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# forwarded-parse

> Version: `2.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parse the HTTP Forwarded header field (RFC 7239)

## Install & Import

```bash
cap add forwarded-parse
```

```cp
import { isDelimiter } from "forwarded-parse";
```

## Core Exported API

- `export class ParseError`
- `export class ForwardedParam`
- `export class ForwardedElement`
- `export class ForwardedList`
- `export fn isDelimiter(code: u8): bool;`
- `export fn isTokenChar(code: u8): bool;`
- `export fn isPrint(code: u8): bool;`
- `export fn isExtended(code: u8): bool;`
- `export fn decode(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn unexpectedCharacterMessage(allocator: std.mem.Allocator, header: &[]u8, position: usize): ![]u8;`
- `export fn toLowerAscii(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn parseDetailed(allocator: std.mem.Allocator, header: &[]u8): !ParseResult;`
- `export fn parse(allocator: std.mem.Allocator, header: &[]u8): ForwardedList ! ParseErr;`
