[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# futf

> Version: `0.1.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Handling fragments of UTF-8: classify and decode complete, surrogate, prefix, and suffix UTF-8 codepoints at arbitrary byte offsets in pure CP (ported 1:1 from Rust futf 0.1.5)

## Install & Import

```bash
cap add futf
```

```cp
import { allCont } from "futf";
```

## Core Exported API

- `export enum MeaningKind`
- `export class Meaning`
- `export class Codepoint`
- `export enum ByteKind`
- `export class ByteClass`
- `export fn allCont(buf: &[]u8): bool;`
- `export fn isValidUnicodeScalar(n: u32): bool;`
- `export fn decode(buf: &[]u8): Meaning?;`
- `export fn classify(buf: &[]u8, idx: usize): Codepoint?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`futf@0.1.5`) (https://github.com/servo/futf), License: MIT OR Apache-2.0
