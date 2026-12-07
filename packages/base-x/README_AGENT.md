# base-x@0.3.0 (Agent Quickref)

> Encode/decode any base | License: MIT
> Import: `import { ... } from "base-x";` | Full types: `src/index.d.cp`

## Functions
- `export fn isAscii(bytes: &[]u8): bool;`
- `export fn validateUniqueBytes(alphabet: &[]u8): !void;`
- `export fn validateUniqueChars(alphabet: &[]u21): !void;`
- `export fn utf8ToCodepoints(allocator: std.mem.Allocator, s: &[]u8): ![]u21;`
- `export fn codepointsRevToUtf8(allocator: std.mem.Allocator, cps: &[]u21): ![]u8;`
- `export fn powU32(base: u32, exp: u32): u32;`
- `export fn encodeRawBytes(allocator: std.mem.Allocator, alpha: &[]u8, input: &[]u8): ![]u8;`
- `export fn encodeRawChars(allocator: std.mem.Allocator, alpha: &[]u21, input: &[]u8): ![]u21;`
- `export fn encodeBytes(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
- `export fn decodeBytes(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
- `export fn encode(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
- `export fn decode(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
