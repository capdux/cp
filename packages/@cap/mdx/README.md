[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/mdx

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

mdxjs-rs native Rust C-ABI bindings (MDX to JSX/JS compiler) & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/mdx
```

```cp
import { version } from "@cap/mdx";
```

## Core Exported API

- `export error MdxError { CompileFailed, OutOfMemory }`
- `export class MdxOutput`
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !MdxOutput;`
- `export fn mdxVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn mdxPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`mdxjs@1.0.0`) (https://github.com/wooorm/mdxjs-rs), License: MIT
