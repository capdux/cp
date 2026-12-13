[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/swc

> Version: `1.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

SWC (Speedy Web Compiler) native Rust C-ABI bindings & cap:task plugins for CP

## Install & Import

```bash
cap add @cap/swc
```

```cp
import { version } from "@cap/swc";
```

## Core Exported API

- `export error SwcError { TransformFailed, MinifyFailed, OutOfMemory }`
- `export class SwcOutput`
- `export fn version(): &[]u8;`
- `export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !SwcOutput;`
- `export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SwcOutput;`
- `export fn swcTransformVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn swcMinifyVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn swcTransformPlugin(): TaskPlugin;`
- `export fn swcMinifyPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`swc@1.0.0`) (https://github.com/swc-project/swc), License: Apache-2.0
