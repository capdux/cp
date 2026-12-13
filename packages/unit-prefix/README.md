[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unit-prefix

> Version: `0.5.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Format numbers with SI decimal and IEC binary unit prefixes (NumberPrefix::decimal, NumberPrefix::binary, Prefix, FromStr) — 1:1 port of crates.io/unit-prefix

## Install & Import

```bash
cap add unit-prefix
```

```cp
import { prefixUpper } from "unit-prefix";
```

## Core Exported API

- `export enum Prefix`
- `export trait Amounts`
- `export class AmountF64`
- `export class AmountF32`
- `export enum NumberPrefixKind`
- `export class NumberPrefix`
- `export class NumberPrefixF32`
- `export class NumberPrefixParseError`
- `export class NumberPrefixParseResult`
- `export fn prefixUpper(p: Prefix): string;`
- `export fn prefixCaps(p: Prefix): string;`
- `export fn prefixLower(p: Prefix): string;`
- `export fn prefixSymbol(p: Prefix): string;`
- `export fn prefixIsBinary(p: Prefix): bool;`
- `export fn prefixIsDecimal(p: Prefix): bool;`
- `export fn prefixMultiplier(p: Prefix): f64;`
- `export fn isSignNegativeF64(x: f64): bool;`
- `export fn isSignNegativeF32(x: f32): bool;`
- `export fn formatNumberF64(raw_amount: f64, kilo: f64, prefixes: [8]Prefix): NumberPrefix;`
- `export fn formatNumberF32(raw_amount: f32, kilo: f32, prefixes: [8]Prefix): NumberPrefixF32;`
- `export fn isAsciiSpace(b: u8): bool;`
- `export fn isPrefixStartChar(b: u8): bool;`
- `export fn isUnitChar(b: u8): bool;`
- `export fn trimAscii(s: &[]u8): &[]u8;`
- `export fn trimUnits(s: &[]u8): &[]u8;`
- `export fn sliceEq(a: &[]u8, b: string): bool;`
- `export fn parseFloatF64(raw: &[]u8): f64?;`
- `export fn parseNumberPrefix(s: string): NumberPrefixParseResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`unit-prefix@0.5.2`) (https://codeberg.org/commons-rs/unit-prefix), License: MIT
