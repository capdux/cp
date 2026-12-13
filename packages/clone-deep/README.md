[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# clone-deep

> Version: `4.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Recursively (deep) clone JSON and structured values

## Install & Import

```bash
cap add clone-deep
```

```cp
import { cloneDeep } from "clone-deep";
```

## Core Exported API

- `export fn cloneDeep(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;`
- `export fn cloneDeepWith(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn cloneObjectDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn cloneArrayDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn freeDeepClone(alloc: std.mem.Allocator, val: JsonValue);`
