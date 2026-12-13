[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# psl-types

> Version: `2.0.11` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Common types for the public suffix implementation crates (List, Suffix, Domain, Type, Info) — 1:1 port of crates.io/psl-types

## Install & Import

```bash
cap add psl-types
```

```cp
import { typeOptEq } from "psl-types";
```

## Core Exported API

- `export enum Ordering`
- `export enum Type`
- `export class ReverseLabelIter`
- `export class Info`
- `export class Suffix`
- `export class Domain`
- `export trait List`
- `export fn typeOptEq(a: Type?, b: Type?): bool;`
- `export fn stripDot(bytes: &[]u8): &[]u8;`
- `export fn endsWithDot(bytes: &[]u8): bool;`
- `export fn bytesEq(a: &[]u8, b: &[]u8): bool;`
- `export fn bytesCmp(a: &[]u8, b: &[]u8): Ordering;`
- `export fn fnv1aHash(bytes: &[]u8): u64;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`psl-types@2.0.11`) (https://github.com/addr-rs/psl-types), License: MIT/Apache-2.0
