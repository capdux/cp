[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# flagset

> Version: `0.4.7` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Type-safe, zero-dependency bit-flag sets (FlagSet, FlagSet8/16/32/64, FlagSchema, FlagSetIter, InvalidBits) — 1:1 port of crates.io/flagset

## Install & Import

```bash
cap add flagset
```

```cp
import { popcountU64 } from "flagset";
```

## Core Exported API

- `export class InvalidBits`
- `export trait Flags`
- `export class FlagDef`
- `export class FlagSchema`
- `export class FlagSetIter`
- `export class BitIter`
- `export class FlagSetResult`
- `export class FlagSet8Result`
- `export class FlagSet16Result`
- `export class FlagSet32Result`
- `export class FlagSet64Result`
- `export class FlagSet`
- `export class FlagSet8`
- `export class FlagSet16`
- `export class FlagSet32`
- `export class FlagSet64`
- `export fn popcountU64(v: u64): u32;`
- `export fn popcountU32(v: u32): u32;`
- `export fn popcountU16(v: u16): u32;`
- `export fn popcountU8(v: u8): u32;`
- `export fn lowestBitU64(v: u64): u64;`
- `export fn appendStr(out: &mut []u8, s: string);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`flagset@0.4.7`) (https://github.com/enarx/flagset), License: Apache-2.0
