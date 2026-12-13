[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/minify-html

> Version: `0.18.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

minify-html native Rust C-ABI bindings (HTML + inline JS/CSS minifier) & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/minify-html
```

```cp
import { version } from "@cap/minify-html";
```

## Core Exported API

- `export error MinifyHtmlError { MinifyFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn minifyHtmlVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn minifyHtmlPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`minify-html@0.18.1`) (https://github.com/wilsonzlin/minify-html), License: MIT
