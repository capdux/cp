[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unicode-vo

> Version: `0.1.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode UAX #50 Vertical_Orientation property lookup table and char_orientation for CP

## Install & Import

```bash
cap add unicode-vo
```

```cp
import { char_orientation } from "unicode-vo";
```

## Core Exported API

- `export enum Orientation`
- `export fn char_orientation(c: u32): Orientation;`
- `export fn charOrientation(c: u32): Orientation;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`unicode-vo@0.1.0`) (https://github.com/RazrFalcon/unicode-vo), License: MIT/Apache-2.0
