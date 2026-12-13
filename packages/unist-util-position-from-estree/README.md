[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unist-util-position-from-estree

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

unist utility to get a unist position from an estree node

## Install & Import

```bash
cap add unist-util-position-from-estree
```

```cp
import { numberOrUndefined } from "unist-util-position-from-estree";
```

## Core Exported API

- `export class UnistPoint`
- `export class UnistPosition`
- `export class RangeLike`
- `export class PointLike`
- `export class LocLike`
- `export class NodeLike`
- `export fn numberOrUndefined(value: i64?): usize?;`
- `export fn truthyOrFallback(primary: i64?, fallback: i64?): i64?;`
- `export fn pointOrUndefined(estree_point: PointLike?, estree_offset: i64?): UnistPoint?;`
- `export fn positionFromEstree(node: NodeLike?): UnistPosition?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`unist-util-position-from-estree@2.0.0`) (https://github.com/syntax-tree/unist-util-position-from-estree), License: MIT
