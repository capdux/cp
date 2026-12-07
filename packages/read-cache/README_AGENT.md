# read-cache@1.0.2 (Agent Quickref)

> Reads and caches the entire contents of a file until it is modified (mtime-based cache invalidation). | License: MIT
> Import: `import { ... } from "read-cache";` | Full types: `src/index.d.cp`

## Functions
- `export fn getIo(): std.Io;`
- `export fn resolvePath(path: &[]u8, buf: []u8): &[]u8;`
- `export fn convert(alloc: std.mem.Allocator, content: &[]u8, encoding: (&[]u8)?): ![]u8;`
