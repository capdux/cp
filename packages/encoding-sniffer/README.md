[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# encoding-sniffer

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Implementation of the HTML encoding sniffer algorithm (WHATWG), with stream support.

## Install & Import

```bash
cap add encoding-sniffer
```

```cp
import { isSpaceCharacter } from "encoding-sniffer";
```

## Core Exported API

- `export class SnifferOptions`
- `export class Sniffer`
- `export class TextDecoder`
- `export class DecodeStream`
- `export fn isSpaceCharacter(c: u8): bool;`
- `export fn isEndOfUnquotedAttributeValue(c: u8): bool;`
- `export fn isAsciiAlpha(c: u8): bool;`
- `export fn isQuote(c: u8): bool;`
- `export fn toLowerAsciiByte(c: u8): u8;`
- `export fn labelToName(raw_label: &[]u8): (&[]u8)?;`
- `export fn getEncoding(alloc: std.mem.Allocator, buffer: &[]u8, options: SnifferOptions): &[]u8;`
- `export fn appendCodepointUtf8(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn decodeBuffer(alloc: std.mem.Allocator, buffer: &[]u8, options: SnifferOptions): ![]u8;`
