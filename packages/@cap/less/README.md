[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/less

> Version: `0.13.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Less 4.x native Rust compiler (undercoat) C-ABI bindings & cap:task plugin for CP (zero Node.js)

## Install & Import

```bash
cap add @cap/less
```

```cp
import { version } from "@cap/less";
```

## Core Exported API

- `export error LessError { CompileFailed, OutOfMemory }`
- `export class LessOutput`
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LessOutput;`
- `export fn lessVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn lessPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`undercoat@0.13.0`) (https://github.com/gaojunran/undercoat), License: MIT
