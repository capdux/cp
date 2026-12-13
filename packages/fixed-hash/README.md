[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fixed-hash

> Version: `0.8.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fixed-size hash byte arrays H32/H64/H128/H160/H256/H512 with hex, bitwise, cmp, byteorder, zero, and random — 1:1 port of crates.io/fixed-hash

## Install & Import

```bash
cap add fixed-hash
```

```cp
import { fixedHashSize } from "fixed-hash";
```

## Core Exported API

- `export fn fixedHashSize(comptime n_bytes: usize): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`fixed-hash@0.8.0`) (https://github.com/paritytech/parity-common), License: MIT OR Apache-2.0
