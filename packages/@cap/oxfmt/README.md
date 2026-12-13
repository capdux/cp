[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/oxfmt

> Version: `0.81.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Official Oxc Formatter (oxfmt / oxc_formatter) native Rust C-ABI bindings & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/oxfmt
```

```cp
import { version } from "@cap/oxfmt";
```

## Core Exported API

- `export error OxfmtError { FormatFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn format(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn check(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !bool;`
- `export fn oxfmtVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxfmtPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`oxc_formatter@0.81.0`) (https://github.com/oxc-project/oxc), License: MIT
