[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# arr-union

> Version: `3.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Combines a list of arrays, returning a single array with unique values, using strict equality for comparisons.

## Install & Import

```bash
cap add arr-union
```

```cp
import { contains } from "arr-union";
```

## Core Exported API

- `export fn contains(comptime T: type, items: &[]T, needle: T): bool;`
- `export fn containsString(items: &[]&[]u8, needle: &[]u8): bool;`
- `export fn arrUnionInto(comptime T: type, alloc: std.mem.Allocator, init: &mut std.ArrayListUnmanaged(T), arrays: &[]&[]T): !void;`
- `export fn arrUnion(comptime T: type, alloc: std.mem.Allocator, arrays: &[]&[]T): ![]T;`
- `export fn arrUnionStrings(alloc: std.mem.Allocator, arrays: &[]&[]&[]u8): ![]&[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`arr-union@3.1.0`) (https://github.com/jonschlinkert/arr-union), License: MIT
