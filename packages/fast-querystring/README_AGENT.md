# fast-querystring@1.1.2 (Agent Quickref)

> A fast alternative to legacy querystring module | License: MIT
> Import: `import { ... } from "fast-querystring";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PrimitiveKind`

## Functions
- `export fn appendHexByte(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), byte: u8): !void;`
- `export fn encodeString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn fastDecode(allocator: std.mem.Allocator, input: &[]u8): !([]u8)?;`
- `export fn replacePlusWithSpace(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedQuery;`
- `export fn getAsPrimitive(allocator: std.mem.Allocator, value: PrimitiveValue): ![]u8;`
- `export fn stringify(allocator: std.mem.Allocator, entries: &[]QueryInputEntry): ![]u8;`
