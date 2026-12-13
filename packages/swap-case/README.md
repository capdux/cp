[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# swap-case

> Version: `3.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform a string by swapping every character from upper to lower case, or lower to upper case.

## Install & Import

```bash
cap add swap-case
```

```cp
import { swapCaseCodepoint } from "swap-case";
```

## Core Exported API

- `export fn swapCaseCodepoint(cp: u32): u32;`
- `export fn swapCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`swap-case@3.0.3`) (https://github.com/blakeembrey/change-case), License: MIT
