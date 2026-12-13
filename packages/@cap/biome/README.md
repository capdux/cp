[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/biome

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Biome native Rust JS/TS/JSX/TSX/JSON formatter C-ABI bindings & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/biome
```

```cp
import { version } from "@cap/biome";
```

## Core Exported API

- `export error BiomeError { FormatFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn formatJs(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8): ![]u8;`
- `export fn formatJson(alloc: std.mem.Allocator, code: &[]u8): ![]u8;`
- `export fn isJsLikeExt(ext: &[]u8): bool;`
- `export fn biomeFormatVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn biomeFormatPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`biome_js_formatter@1.0.0`) (https://github.com/biomejs/biome), License: MIT
