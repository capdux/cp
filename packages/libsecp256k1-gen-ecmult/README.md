[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# libsecp256k1-gen-ecmult

> Version: `0.3.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Precomputed secp256k1 ECMult table codegen formatter in pure CP (1:1 port of crates.io/libsecp256k1-gen-ecmult)

## Install & Import

```bash
cap add libsecp256k1-gen-ecmult
```

```cp
import { generateTo } from "libsecp256k1-gen-ecmult";
```

## Core Exported API

- `export class FieldStorage`
- `export class AffineStorage`
- `export fn generateTo(allocator: std.mem.Allocator, entries: &[]AffineStorage): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`libsecp256k1-gen-ecmult@0.3.0`) (https://github.com/paritytech/libsecp256k1), License: Apache-2.0
