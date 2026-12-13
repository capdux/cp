[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# classcat

> Version: `5.0.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Build a class attribute string quickly.

## Install & Import

```bash
cap add classcat
```

```cp
import { appendClass } from "classcat";
```

## Core Exported API

- `export class ClassEntry`
- `export fn appendClass(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), names: ClassValue): void ! std.mem.Allocator.Error;`
- `export fn cc(allocator: std.mem.Allocator, names: ClassValue): ![]u8;`
- `export fn classcat(allocator: std.mem.Allocator, names: ClassValue): ![]u8;`
- `export fn ccArray(allocator: std.mem.Allocator, items: &[]ClassValue): ![]u8;`
- `export fn ccObject(allocator: std.mem.Allocator, entries: &[]ClassEntry): ![]u8;`
