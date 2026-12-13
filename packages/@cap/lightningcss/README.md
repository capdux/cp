[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/lightningcss

> Version: `1.0.0` | License: `MPL-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

LightningCSS native Rust C-ABI bindings (CSS parser, transformer, bundler, minifier) & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/lightningcss
```

```cp
import { version } from "@cap/lightningcss";
```

## Core Exported API

- `export error LightningCssError { TransformFailed, BundleFailed, OutOfMemory }`
- `export class CssOutput`
- `export fn version(): &[]u8;`
- `export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !CssOutput;`
- `export fn bundle(alloc: std.mem.Allocator, entry_path: &[]u8, opts_json: &[]u8): !CssOutput;`
- `export fn lightningCssVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn lightningCssPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`lightningcss@1.0.0`) (https://github.com/parcel-bundler/lightningcss), License: MPL-2.0
