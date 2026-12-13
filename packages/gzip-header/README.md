[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gzip-header

> Version: `1.1.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Decode and encode gzip headers with a CRC-32 reader wrapper — 1:1 port of crates.io/gzip-header

## Install & Import

```bash
cap add gzip-header
```

```cp
import { defaultHostOs } from "gzip-header";
```

## Core Exported API

- `export error GzError { InvalidHeader, CorruptChecksum, UnexpectedEof, InteriorNulByte }`
- `export enum FileSystemType`
- `export enum ExtraFlags`
- `export class GzBuilder`
- `export class GzHeader`
- `export fn defaultHostOs(): FileSystemType;`
- `export fn optSliceEql(a: (&[]u8)?, b: (&[]u8)?): bool;`
- `export fn readLeU16(r: auto): !u16;`
- `export fn readGzHeader(alloc: std.mem.Allocator, r: auto): !GzHeader;`
- `export fn readGzHeaderFromSlice(alloc: std.mem.Allocator, data: &[]u8): !GzHeader;`
