[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# color-eyre

> Version: `0.6.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Error report handler for panics and eyre errors with colorful backtraces, source snippets, and custom sections — pure CP port of crates.io/color-eyre

## Install & Import

```bash
cap add color-eyre
```

```cp
import { eyre } from "color-eyre";
```

## Core Exported API

- `export fn eyre(alloc: std.mem.Allocator, message: &[]u8): !Report;`
- `export fn defaultHooks(alloc: std.mem.Allocator): !HooksPair;`
