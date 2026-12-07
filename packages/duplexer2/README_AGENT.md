# duplexer2@0.1.4 (Agent Quickref)

> Like duplexer but using streams3/ChunkQueue (wraps separate writable and readable streams into one duplex stream). | License: BSD-3-Clause
> Import: `import { ... } from "duplexer2";` | Full types: `src/index.d.cp`

## Functions
- `export fn duplex2(alloc: std.mem.Allocator, options: DuplexOptions?, writable: &mut StreamEndpoint, readable: &mut StreamEndpoint): DuplexWrapper;`
