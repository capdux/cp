[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# repeat-string

> Version: `1.6.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Repeat the given string n times. Fastest implementation for repeating a string.

## Install & Import

```bash
cap add repeat-string
```

```cp
import { repeat } from "repeat-string";
```

## Core Exported API

- `export class RepeatCache`
- `export fn repeat(alloc: std.mem.Allocator, str: &[]u8, num_in: usize): ![]u8;`
