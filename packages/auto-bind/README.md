[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# auto-bind

> Version: `5.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Automatically bind methods to their class instance with include/exclude filtering

## Install & Import

```bash
cap add auto-bind
```

```cp
import { matchesAny } from "auto-bind";
```

## Core Exported API

- `export class Pattern`
- `export class Options`
- `export class PropertyDesc`
- `export fn matchesAny(patterns: &[]Pattern, key: &[]u8): bool;`
- `export fn shouldBind(key: &[]u8, opts: Options): bool;`
- `export fn autoBind(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;`
- `export fn autoBindReact(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;`
