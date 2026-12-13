[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# text-hex

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generate a hex color from the given text — 1:1 port of npm/text-hex

## Install & Import

```bash
cap add text-hex
```

```cp
import { toInt32 } from "text-hex";
```

## Core Exported API

- `export fn toInt32(x: f64): i32;`
- `export fn hashText(str: &[]u8): f64;`
- `export fn colorValue(str: &[]u8): u32;`
- `export fn hexBuf(str: &[]u8): [7]u8;`
- `export fn hex(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn textHex(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
