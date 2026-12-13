[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# file-uri-to-path

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert a file: URI to a file path (npm file-uri-to-path 1:1 port in pure CP)

## Install & Import

```bash
cap add file-uri-to-path
```

```cp
import { hexVal } from "file-uri-to-path";
```

## Core Exported API

- `export fn hexVal(ch: u8): u8?;`
- `export fn isUriReserved(b: u8): bool;`
- `export fn decodeUri(allocator: std.mem.Allocator, input: &[]u8): []u8 ! FileUriError;`
- `export fn findLastOnFirstLine(s: &[]u8, needle: u8): usize?;`
- `export fn hasWindowsDriveColon(s: &[]u8): bool;`
- `export fn fileUriToPathWithSep(allocator: std.mem.Allocator, uri: &[]u8, sep: u8): []u8 ! FileUriError;`
- `export fn fileUriToPath(allocator: std.mem.Allocator, uri: &[]u8): []u8 ! FileUriError;`
