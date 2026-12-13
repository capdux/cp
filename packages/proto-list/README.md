[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# proto-list

> Version: `1.2.4` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A list of objects bound by prototype-chain lookup semantics

## Install & Import

```bash
cap add proto-list
```

```cp
import { emptyLayer } from "proto-list";
```

## Core Exported API

- `export class ProtoList`
- `export fn emptyLayer(): Layer;`
- `export fn collectKeys(allocator: std.mem.Allocator, layer: Layer, seen: &mut std.StringHashMapUnmanaged(void), out: &mut std.ArrayList([]const u8)): !void;`
