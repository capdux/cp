# duplexer@0.1.2 (Agent Quickref)

> Creates a duplex stream from separate writable and readable streams. | License: MIT
> Import: `import { ... } from "duplexer";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DuplexEventKind`

## Functions
- `export fn duplex(alloc: std.mem.Allocator, writer: &mut StreamEndpoint, reader: &mut StreamEndpoint): DuplexStream;`
