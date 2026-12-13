[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pretty-error

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

See node.js / stack-trace errors with less clutter, ANSI colors, skip/alias/filter rules

## Install & Import

```bash
cap add pretty-error
```

```cp
import { stripModuleExportsFilter } from "pretty-error";
```

## Core Exported API

- `export class AliasRule`
- `export class PrettyErrorConfig`
- `export class PrettyError`
- `export fn stripModuleExportsFilter(alloc: std.mem.Allocator, item: &mut TraceItem, idx: usize);`
- `export fn replaceFirst(alloc: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, replacement: &[]u8): []u8 ! AnyErr;`
