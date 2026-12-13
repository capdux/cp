[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/rustybuzz

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

rustybuzz native Rust HarfBuzz-compatible OpenType text shaping engine C-ABI bindings for CP

## Install & Import

```bash
cap add @cap/rustybuzz
```

```cp
import { version } from "@cap/rustybuzz";
```

## Core Exported API

- `export error RustybuzzError { ShapeFailed, OutOfMemory }`
- `export class ShapeMetrics`
- `export fn version(): &[]u8;`
- `export fn shapeTsv(alloc: std.mem.Allocator, font_data: &[]u8, face_index: u32, text: &[]u8): ![]u8;`
- `export fn measure(font_data: &[]u8, face_index: u32, text: &[]u8): !ShapeMetrics;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`rustybuzz@0.20.1`) (https://github.com/harfbuzz/rustybuzz), License: MIT
