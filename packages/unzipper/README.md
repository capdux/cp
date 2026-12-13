[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unzipper

> Version: `0.12.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Streaming & random-access ZIP archive parser, ZipCrypto decryptor, and extractor (CP port of ZJONSSON/node-unzipper)

## Install & Import

```bash
cap add unzipper
```

```cp
import { parse } from "unzipper";
```

## Core Exported API

- `export class ParseOptions`
- `export class ParsedEntry`
- `export class ParseResult`
- `export class ZipEntrySpec`
- `export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParseResult;`
- `export fn parseOne(allocator: std.mem.Allocator, data: &[]u8, target_path: &[]u8, options: ParseOptions): ![]u8;`
- `export fn appendU16LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u16): !void;`
- `export fn appendU32LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u32): !void;`
- `export fn buildZipBuffer(allocator: std.mem.Allocator, specs: &[]ZipEntrySpec): ![]u8;`
