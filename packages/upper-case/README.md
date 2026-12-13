[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# upper-case

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform into upper case string

## Install & Import

```bash
cap add upper-case
```

```cp
import { startsWithAt } from "upper-case";
```

## Core Exported API

- `export fn startsWithAt(s: string, pos: usize, prefix: string): bool;`
- `export fn upperCodepoint(cp: u32): u32;`
- `export fn upperCase(allocator: std.mem.Allocator, str: string): ![]u8;`
- `export fn localeUpperCase(allocator: std.mem.Allocator, str: string, locale: string): ![]u8;`
