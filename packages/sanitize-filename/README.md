[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sanitize-filename

> Version: `1.6.5` | License: `WTFPL OR ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Sanitize a string to be safe for use as a filename by removing directory paths and invalid characters

## Install & Import

```bash
cap add sanitize-filename
```

```cp
import { isIllegalChar } from "sanitize-filename";
```

## Core Exported API

- `export class Options`
- `export fn isIllegalChar(ch: u8): bool;`
- `export fn isOnlyDots(s: &[]u8): bool;`
- `export fn isWindowsReserved(s: &[]u8): bool;`
- `export fn replaceTrailingDotsAndSpaces(allocator: std.mem.Allocator, str: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn sanitizeOnce(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn sanitize(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
