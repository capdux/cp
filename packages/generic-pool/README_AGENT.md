# generic-pool@3.9.0 (Agent Quickref)

> Generic resource pool with min/max capacity, acquire/release/destroy, priority queue, FIFO/LIFO, validation, and idle eviction — pure CP port of npm/generic-pool | License: MIT
> Import: `import { ... } from "generic-pool";` | Full types: `src/index.d.cp`

## Functions
- `export fn createPool(comptime T: type, allocator: std.mem.Allocator, factory: Factory<T>, options: PoolOptions): Pool<T> ! PoolError;`
