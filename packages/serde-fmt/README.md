[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# serde-fmt

> Version: `1.1.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lightweight Debug/Display formatter for structured and serializable values — 1:1 port of crates.io/serde_fmt

## Install & Import

```bash
cap add serde-fmt
```

```cp
import { ToDebug } from "serde-fmt";
```

## Core Exported API

- `export enum FmtError`
- `export class Error`
- `export class FormatOptions`
- `export class FmtBuffer`
- `export class Formatter`
- `export class DebugSeq`
- `export class DebugTuple`
- `export class DebugTupleStruct`
- `export class DebugTupleVariant`
- `export class DebugStruct`
- `export class DebugStructVariant`
- `export class DebugMap`
- `export fn ToDebug(comptime T: type): type;`
- `export fn toDebug(v: auto): ToDebug(@TypeOf(v));`
- `export fn toWriter(v: auto, out: &mut FmtBuffer): !void;`
- `export fn toString(allocator: std.mem.Allocator, v: auto): ![]u8;`
- `export fn toStringPretty(allocator: std.mem.Allocator, v: auto): ![]u8;`
- `export fn shortTypeName(full: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`serde_fmt@1.1.0`) (https://github.com/KodrAus/serde_fmt.git), License: Apache-2.0 OR MIT
