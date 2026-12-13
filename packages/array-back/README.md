[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# array-back

> Version: `6.2.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Normalize scalar, optional, or slice input into an owned array in pure CP (port of 75lb/array-back)

## Install & Import

```bash
cap add array-back
```

```cp
import { ArrayInput } from "array-back";
```

## Core Exported API

- `export fn ArrayInput(comptime T: type): type;`
- `export fn empty(comptime T: type, alloc: std.mem.Allocator): ![]T;`
- `export fn fromScalar(comptime T: type, alloc: std.mem.Allocator, value: T): ![]T;`
- `export fn fromOptional(comptime T: type, alloc: std.mem.Allocator, input: T?): ![]T;`
- `export fn fromSlice(comptime T: type, alloc: std.mem.Allocator, items: &[]T): ![]T;`
- `export fn fromOptionalSlice(comptime T: type, alloc: std.mem.Allocator, input: (&[]T)?): ![]T;`
- `export fn arrayify(comptime T: type, alloc: std.mem.Allocator, input: ArrayInput(T)): ![]T;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`array-back@6.2.3`) (https://github.com/75lb/array-back), License: MIT
