[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# aliasable

> Version: `0.1.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Basic aliasable (non-Unique) pointer, Box, Vec, and String types — 1:1 port of crates.io/aliasable

## Install & Import

```bash
cap add aliasable
```

```cp
import { Pin } from "aliasable";
```

## Core Exported API

- `export class UniqueString`
- `export class AliasableString`
- `export fn Pin(comptime P: type): type;`
- `export fn AliasableMut(comptime T: type): type;`
- `export fn UniqueBox(comptime T: type): type;`
- `export fn AliasableBox(comptime T: type): type;`
- `export fn UniqueVec(comptime T: type): type;`
- `export fn AliasableVec(comptime T: type): type;`
- `export fn isStableDeref(comptime T: type): bool;`
- `export fn isAliasableDeref(comptime T: type): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`aliasable@0.1.3`) (https://github.com/avitex/rust-aliasable), License: MIT
