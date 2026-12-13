[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/oxipng

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

oxipng native Rust C-ABI bindings (lossless PNG optimizer) & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/oxipng
```

```cp
import { version } from "@cap/oxipng";
```

## Core Exported API

- `export error OxipngError { OptimizeFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn optimize(alloc: std.mem.Allocator, png_bytes: &[]u8, level: u8): ![]u8;`
- `export fn oxipngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxipngPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`oxipng@1.0.0`) (https://github.com/oxipng/oxipng), License: MIT
