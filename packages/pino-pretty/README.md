[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pino-pretty

> Version: `13.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Prettifier for Pino NDJSON logs with ANSI colorization, timestamp formatting, custom levels, key filtering, single-line mode, and error stack formatting

## Install & Import

```bash
cap add pino-pretty
```

```cp
import { prettyFactory } from "pino-pretty";
```

## Core Exported API

- `export class PrettyFactory`
- `export fn prettyFactory(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;`
- `export fn prettyFactoryDeinit(factory: &mut PrettyFactory, allocator: std.mem.Allocator);`
- `export fn extractNumericLevel(logObj: &std.json.ObjectMap, ctx: &PrettyContext, allocator: std.mem.Allocator): !i64?;`
- `export fn isScalarJson(val: std.json.Value): bool;`
- `export fn prettyLine(allocator: std.mem.Allocator, factory: &PrettyFactory, inputLine: string): !string?;`
- `export fn prettyStream(allocator: std.mem.Allocator, factory: &PrettyFactory, ndjsonInput: string): !string;`
- `export fn build(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`pino-pretty@13.2.0`) (https://github.com/pinojs/pino-pretty), License: MIT
