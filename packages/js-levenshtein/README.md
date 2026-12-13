[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# js-levenshtein

> Version: `1.1.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast Levenshtein distance calculation (4-column unrolled Myers/Wagner-Fischer)

## Install & Import

```bash
cap add js-levenshtein
```

```cp
import { minStep } from "js-levenshtein";
```

## Core Exported API

- `export fn minStep(d0: usize, d1: usize, d2: usize, bx: usize, ay: usize): usize;`
- `export fn levenshtein(alloc: std.mem.Allocator, a_in: &[]u8, b_in: &[]u8): !usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`js-levenshtein@1.1.6`) (https://github.com/gustf/js-levenshtein), License: MIT
