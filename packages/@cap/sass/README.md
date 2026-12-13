[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/sass

> Version: `0.13.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Sass/SCSS native Rust compiler (undercoat / Dart Sass 1.93.2 + SourceMap v3) C-ABI bindings & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/sass
```

```cp
import { version } from "@cap/sass";
```

## Core Exported API

- `export error SassError { CompileFailed, OutOfMemory }`
- `export class SassOutput`
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SassOutput;`
- `export fn compileFile(alloc: std.mem.Allocator, path: &[]u8, opts_json: &[]u8): !SassOutput;`
- `export fn sassVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn sassPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`undercoat@0.13.0`) (https://github.com/gaojunran/undercoat), License: MIT
