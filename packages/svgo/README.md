[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# svgo

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

SVG Optimizer in pure CP (XAST parser/stringifier, SVG path & transform optimizers, CSS style engine, 50+ builtin optimization plugins)

## Install & Import

```bash
cap add svgo
```

```cp
import { isBuiltinPlugin } from "svgo";
```

## Core Exported API

- `export class OptimizeConfig`
- `export class OptimizeResult`
- `export fn isBuiltinPlugin(name: &[]u8): bool;`
- `export fn getBuiltinPlugin(name: &[]u8): BuiltinPluginInfo?;`
- `export fn optimize(alloc: std.mem.Allocator, input: &[]u8, config: OptimizeConfig): !OptimizeResult;`
- `export fn optimizeWithLoadedConfig(alloc: std.mem.Allocator, input: &[]u8, loaded: &LoadedConfig): !OptimizeResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`svgo@4.1.0`) (https://github.com/svg/svgo), License: MIT
