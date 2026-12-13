[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/tailwind

> Version: `4.3.5` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tailwind CSS v4 (native Rust compiler + tailwindcss-oxide scanner + lightningcss optimizer) C-ABI bindings & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/tailwind
```

```cp
import { version } from "@cap/tailwind";
```

## Core Exported API

- `export error TailwindError { CompileFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, css: &[]u8, candidates: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn scanAndCompile(alloc: std.mem.Allocator, css: &[]u8, scan_dir: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn tailwindVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn tailwindPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`tailwind@4.3.5`) (https://github.com/tailwindlabs/tailwindcss), License: MIT
