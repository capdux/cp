[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# libsecp256k1-gen-genmult

> Version: `0.3.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Precomputed secp256k1 ECMultGen 2D table codegen formatter in pure CP (1:1 port of crates.io/libsecp256k1-gen-genmult)

## Install & Import

```bash
cap add libsecp256k1-gen-genmult
```

```cp
import { generateTo } from "libsecp256k1-gen-genmult";
```

## Core Exported API

- `export fn generateTo(allocator: std.mem.Allocator, rows: &[]&[]AffineStorage): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`libsecp256k1-gen-genmult@0.3.0`) (https://github.com/paritytech/libsecp256k1), License: Apache-2.0
