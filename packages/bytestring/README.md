[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# bytestring

> Version: `1.6.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

UTF-8 encoded read-only string using Bytes as storage — 1:1 port of crates.io/bytestring

## Install & Import

```bash
cap add bytestring
```

```cp
import { isAsciiSlice } from "bytestring";
```

## Core Exported API

- `export class Utf8Error`
- `export class FromUtf8Error`
- `export class RangeBounds`
- `export class SplitPair`
- `export class ByteString`
- `export fn isAsciiSlice(slice: &[]u8): bool;`
- `export fn validateUtf8Strict(bytes: &[]u8): Utf8Error?;`
- `export fn validateUtf8(bytes: &[]u8): Utf8Error?;`
- `export fn isCharBoundary(s: &[]u8, idx: usize): bool;`
- `export fn isUtf8CharBoundary(s: &[]u8, idx: usize): bool;`
