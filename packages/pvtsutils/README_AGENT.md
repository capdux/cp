# pvtsutils@1.3.6 (Agent Quickref)

> Typed-array, BufferSource, hex, base64, base64url, UTF-8 and UTF-16 converter utilities. (npm pvtsutils 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "pvtsutils";` | Full types: `src/index.d.cp`

## Functions
- `export fn assign(alloc: std.mem.Allocator, target: &mut std.ArrayList(PropEntry), sources: &[]&[]PropEntry): !void;`
- `export fn combine(alloc: std.mem.Allocator, buffers: &[]&[]u8): ![]u8;`
- `export fn isEqual(bytes1: &[]u8, bytes2: &[]u8): bool;`
