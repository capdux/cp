[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stable-hash

> Version: `0.0.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Deterministic stable hash for arbitrary JS/JSON values (SWR/Vercel) — 1:1 port of npm/stable-hash

## Install & Import

```bash
cap add stable-hash
```

```cp
import { isUndefined } from "stable-hash";
```

## Core Exported API

- `export class ObjectEntry`
- `export class ArrayValue`
- `export class ObjectValue`
- `export class CacheEntry`
- `export class StableHasher`
- `export fn isUndefined(val: Value): bool;`
- `export fn sortIndicesByKey(entries: &[]ObjectEntry, indices: []usize);`
- `export fn jsonStringify(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn stableHash(allocator: std.mem.Allocator, val: Value): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`stable-hash@0.0.6`) (https://github.com/shuding/stable-hash), License: MIT
