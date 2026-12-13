[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# as-slice

> Version: `0.2.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generic AsSlice and AsMutSlice slice view adapters for arrays, slices, and pointers in CP (1:1 port of crates.io/as-slice)

## Install & Import

```bash
cap add as-slice
```

```cp
import { Element } from "as-slice";
```

## Core Exported API

- `export fn Element(comptime T: type): type;`
- `export fn isSliceable(comptime T: type): bool;`
- `export fn isMutSliceable(comptime T: type): bool;`
- `export fn asSlice(value: auto): &[]Element(@TypeOf(value));`
- `export fn asMutSlice(value: auto): []Element(@TypeOf(value));`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`as-slice@0.2.1`) (https://github.com/japaric/as-slice), License: MIT OR Apache-2.0
