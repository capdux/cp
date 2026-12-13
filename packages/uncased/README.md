[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# uncased

> Version: `0.9.10` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Case-preserving, ASCII case-insensitive string types (UncasedStr, Uncased, AsUncased) — 1:1 port of crates.io/uncased

## Install & Import

```bash
cap add uncased
```

```cp
import { toAsciiLowercaseByte } from "uncased";
```

## Core Exported API

- `export enum Ordering`
- `export trait Hasher`
- `export class Fnv1aHasher`
- `export trait AsUncased`
- `export class UncasedStr`
- `export enum UncasedStorage`
- `export class Uncased`
- `export fn toAsciiLowercaseByte(b: u8): u8;`
- `export fn toAsciiUppercaseByte(b: u8): u8;`
- `export fn eqBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;`
- `export fn cmpBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): Ordering;`
- `export fn hashBytesIgnoreAsciiCase(bytes: &[]u8): u64;`
- `export fn eq(s1: string, s2: string): bool;`
- `export fn serializeUncasedStr(s: UncasedStr): string;`
- `export fn deserializeUncasedStr(s: string): UncasedStr;`
- `export fn serializeUncased(s: Uncased): string;`
- `export fn deserializeUncased(s: string): Uncased;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`uncased@0.9.10`) (https://github.com/SergioBenitez/uncased), License: MIT OR Apache-2.0
