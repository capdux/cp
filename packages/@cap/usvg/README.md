[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/usvg

> Version: `1.0.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

usvg native Rust SVG parser & simplifier C-ABI bindings for CP

## Install & Import

```bash
cap add @cap/usvg
```

```cp
import { version } from "@cap/usvg";
```

## Core Exported API

- `export error UsvgError { ParseFailed, OutOfMemory }`
- `export class SvgSize`
- `export fn version(): &[]u8;`
- `export fn simplify(alloc: std.mem.Allocator, svg: &[]u8): ![]u8;`
- `export fn getSize(svg: &[]u8): !SvgSize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`usvg@0.51.0`) (https://github.com/linebender/resvg), License: Apache-2.0 OR MIT
