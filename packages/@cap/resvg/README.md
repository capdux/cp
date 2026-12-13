[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/resvg

> Version: `1.0.0` | License: `MPL-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

resvg native Rust C-ABI bindings (SVG-to-PNG renderer) & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/resvg
```

```cp
import { version } from "@cap/resvg";
```

## Core Exported API

- `export error ResvgError { RenderFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn renderPng(alloc: std.mem.Allocator, svg: &[]u8, width: u32, height: u32): ![]u8;`
- `export fn svgToPngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn svgToPngPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`resvg@1.0.0`) (https://github.com/linebender/resvg), License: MPL-2.0
