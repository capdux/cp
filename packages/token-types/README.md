[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# token-types

> Version: `6.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Typed binary token readers and writers (INT8..64, UINT8..64, Float16/32/64/80 LE/BE, StringType, AnsiStringType, Uint8ArrayType, IgnoreType) (npm token-types 1:1 port in pure CP)

## Install & Import

```bash
cap add token-types
```

```cp
import { decodeFloat80 } from "token-types";
```

## Core Exported API

- `export class IgnoreType`
- `export class Uint8ArrayType`
- `export enum StringEncoding`
- `export class StringType`
- `export class AnsiStringType`
- `export fn decodeFloat80(sign_exp: u16, significand: u64): f64;`
- `export fn encodeFloat80(value: f64): struct { sign_exp: u16, significand: u64 };`
- `export fn parseEncoding(label: &[]u8): StringEncoding;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`token-types@6.2.0`) (https://github.com/Borewit/token-types), License: MIT
