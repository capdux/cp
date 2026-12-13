[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hash-base

> Version: `3.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Abstract base class for hash-streams with block buffering and 128-bit bit-length tracking

## Install & Import

```bash
cap add hash-base
```

```cp
import { toBuffer } from "hash-base";
```

## Core Exported API

- `export enum Encoding`
- `export error HashBaseError { DigestAlreadyCalled, UpdateNotImplemented, DigestNotImplemented, InvalidEncoding, InvalidHexLength, InvalidHexCharacter, InvalidBase64, OutOfMemory }`
- `export class HashBase`
- `export fn toBuffer(alloc: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! HashBaseError;`
- `export fn encodeDigest(alloc: std.mem.Allocator, raw: &[]u8, encoding: Encoding): []u8 ! HashBaseError;`
- `export fn decodeHexNibble(c: u8): u8?;`
