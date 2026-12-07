# randombytes@2.1.0 (Agent Quickref)

> CSPRNG random byte generator with max-bytes validation and chunked generation | License: MIT
> Import: `import { ... } from "randombytes";` | Full types: `src/index.d.cp`

## Functions
- `export fn randomBytesInto(buf: []u8): !void;`
- `export fn randomBytes(allocator: std.mem.Allocator, size: u64): ![]u8;`
- `export fn freeBytes(allocator: std.mem.Allocator, bytes: []u8);`
