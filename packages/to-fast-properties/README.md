[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# to-fast-properties

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Force fast-mode property layout normalization on objects and maps

## Install & Import

```bash
cap add to-fast-properties
```

```cp
import { toFastProperties } from "to-fast-properties";
```

## Core Exported API

- `export class FastObjectState`
- `export fn toFastProperties(comptime T: type, value: T): T;`
- `export fn toFastMap(comptime V: type, map: &mut std.StringArrayHashMap(V), allocator: std.mem.Allocator): !void;`
