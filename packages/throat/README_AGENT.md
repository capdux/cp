# throat@6.0.2 (Agent Quickref)

> Concurrency limiter and bounded-slot FIFO semaphore scheduler | License: MIT
> Import: `import { ... } from "throat";` | Full types: `src/index.d.cp`

## Functions
- `export fn throat(alloc: std.mem.Allocator, size: usize): !Throat;`
- `export fn throatBound(alloc: std.mem.Allocator, size: usize, task: &((&mut anyopaque)?) => void): !BoundThroat;`
