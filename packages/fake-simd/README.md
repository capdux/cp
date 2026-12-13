[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fake-simd

> Version: `0.1.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A crate that provides fake SIMD types (u32x4, u64x2) for RustCrypto (pure CP 1:1 port of crates.io/fake-simd).

## Install & Import

```bash
cap add fake-simd
```

```cp
import { example } from "fake-simd";
```

## Core Exported API

- `export class U32x4`
- `export class U64x2`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`fake-simd@0.1.2`) (https://github.com/RustCrypto/utils), License: MIT/Apache-2.0
