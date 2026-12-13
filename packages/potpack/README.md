[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# potpack

> Version: `2.1.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A tiny JavaScript library for packing 2D rectangles into a near-square container (useful for generating CSS sprites and WebGL textures)

## Install & Import

```bash
cap add potpack
```

```cp
import { compareBoxHeightDesc } from "potpack";
```

## Core Exported API

- `export class PotpackBox`
- `export class PotpackStats`
- `export class Space`
- `export fn compareBoxHeightDesc(_: void, a: PotpackBox, b: PotpackBox): bool;`
- `export fn potpack(allocator: std.mem.Allocator, boxes: []PotpackBox): !PotpackStats;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`potpack@2.1.0`) (https://github.com/mapbox/potpack), License: ISC
