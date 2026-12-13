[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rand-os

> Version: `0.2.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Interface to the random number generator of the operating system (OsRng)

## Install & Import

```bash
cap add rand-os
```

```cp
import { getrandom } from "rand-os";
```

## Core Exported API

- `export enum OsRngErrorKind`
- `export class OsRngError`
- `export class OsRng`
- `export fn getrandom(dest: []u8): OsRngError?;`
- `export fn nextU32ViaFill(rng: &mut OsRng): u32;`
- `export fn nextU64ViaFill(rng: &mut OsRng): u64;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`rand_os@0.2.2`) (https://github.com/rust-random/rand), License: MIT OR Apache-2.0
