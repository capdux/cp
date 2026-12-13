[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jsep

> Version: `1.6.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tiny JavaScript expression parser (pure CP 1:1 port of npm jsep).

## Install & Import

```bash
cap add jsep
```

```cp
import { parseWithConfig } from "jsep";
```

## Core Exported API

- `export class BiopInfo`
- `export class Jsep`
- `export fn parseWithConfig(alloc: std.mem.Allocator, expr: &[]u8, config: &cfg.JsepConfig): ast.ParseResult ! ast.JsepError;`
- `export fn parse(alloc: std.mem.Allocator, expr: &[]u8): ast.ParseResult ! ast.JsepError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`jsep@1.6.0`) (https://github.com/EricSmekens/jsep), License: MIT
