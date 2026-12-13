[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# generic-pool

> Version: `3.9.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generic resource pool with min/max capacity, acquire/release/destroy, priority queue, FIFO/LIFO, validation, and idle eviction — pure CP port of npm/generic-pool

## Install & Import

```bash
cap add generic-pool
```

```cp
import { createPool } from "generic-pool";
```

## Core Exported API

- `export fn createPool(comptime T: type, allocator: std.mem.Allocator, factory: Factory<T>, options: PoolOptions): Pool<T> ! PoolError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`generic-pool@3.9.0`) (https://github.com/coopernurse/node-pool), License: MIT
