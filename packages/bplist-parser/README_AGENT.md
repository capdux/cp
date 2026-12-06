# bplist-parser@0.7.0 (Agent Quickref)

> Apple Binary Property List (bplist00) binary decoder — 1:1 port of npm/bplist-parser | License: MIT
> Import: `import { ... } from "bplist-parser";` | Full types: `src/index.d.cp`

## Functions
- `export fn setMaxObjectSize(value: usize);`
- `export fn setMaxObjectCount(value: usize);`
- `export fn setMaxExpandedObjectCount(value: usize);`
- `export fn readUInt(bytes: &[]u8): u64;`
- `export fn readBigUInt(bytes: &[]u8): u128;`
- `export fn readInteger(bytes: &[]u8): i128;`
- `export fn readUInt64BE(buffer: &[]u8, start: usize): u64;`
- `export fn readFloat32BE(bytes: &[]u8): f64;`
- `export fn readFloat64BE(bytes: &[]u8): f64;`
- `export fn swapBytes(buf: []u8);`
- `export fn utf16BeToUtf8(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn parseTrailer(buffer: &[]u8, config: ParserConfig): !Trailer;`
- `export fn plistValueToKeyString(allocator: std.mem.Allocator, key_obj: &mut PlistValue): ![]u8;`
- `export fn parseBufferWithConfig(allocator: std.mem.Allocator, buffer: &[]u8, config: ParserConfig): !PlistValue;`
- `export fn parseBuffer(allocator: std.mem.Allocator, buffer: &[]u8): !PlistValue;`
- `export fn parseBufferList(allocator: std.mem.Allocator, buffer: &[]u8): ![]PlistValue;`
- `export fn parseFileSync(allocator: std.mem.Allocator, file_path: &[]u8): !PlistValue;`
