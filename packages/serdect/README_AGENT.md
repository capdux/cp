# serdect@0.4.3 (Agent Quickref)

> Constant-time hex/binary serialization helpers for arrays and slices (reusing base16ct) — 1:1 port of crates.io/serdect | License: Apache-2.0 OR MIT
> Import: `import { ... } from "serdect";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Ordering`

## Functions
- `export fn zeroizeBytes(buf: []u8);`
- `export fn cmpByteSlices(a: &[]u8, b: &[]u8): Ordering;`
- `export fn hashByteSlice(bytes: &[]u8): u64;`
- `export fn encodeHexBuf(comptime UPPERCASE: bool, value: &[]u8, out: []u8): !&[]u8;`
- `export fn serializeHex(comptime UPPERCASE: bool, value: &[]u8, serializer: auto): !void;`
- `export fn commonSerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn commonSerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn visitStrIntoBuf(comptime LengthPolicy: type, hex_str: &[]u8, buffer: []u8): !&[]u8;`
- `export fn visitBytesIntoBuf(comptime LengthPolicy: type, raw: &[]u8, buffer: []u8): !&[]u8;`
- `export fn visitStrIntoAlloc(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;`
- `export fn arraySerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn arraySerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn arrayDeserializeHexOrBin(buffer: []u8, deserializer: auto): !&[]u8;`
- `export fn ArrayHexOrBin(comptime N: usize, comptime UPPERCASE: bool): type;`
- `export fn ArrayHexLowerOrBin(comptime N: usize): type;`
- `export fn ArrayHexUpperOrBin(comptime N: usize): type;`
- `export fn sliceSerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn sliceSerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn sliceDeserializeHexOrBin(buffer: []u8, deserializer: auto): !&[]u8;`
- `export fn sliceDeserializeHexOrBinVec(alloc: std.mem.Allocator, deserializer: auto): ![]u8;`
- `export fn SliceHexOrBin(comptime UPPERCASE: bool): type;`
