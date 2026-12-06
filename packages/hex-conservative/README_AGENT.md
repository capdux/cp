# hex-conservative@1.3.0 (Agent Quickref)

> A hex encoding and decoding crate with a conservative MSRV and dependency policy. | License: CC0-1.0
> Import: `import { ... } from "hex-conservative";` | Full types: `src/index.d.cp`

## Functions
- `export fn decodeToVec(alloc: std.mem.Allocator, hex: &[]u8): !DecodeVecResult;`
- `export fn decodeToSlice(hex: &[]u8, dest: []u8): DecodeFixedSliceResult;`
- `export fn decodeToArray4(hex: &[]u8): DecodeArrayResult<[4]u8>;`
- `export fn decodeToArray16(hex: &[]u8): DecodeArrayResult<[16]u8>;`
- `export fn decodeToArray20(hex: &[]u8): DecodeArrayResult<[20]u8>;`
- `export fn decodeToArray32(hex: &[]u8): DecodeArrayResult<[32]u8>;`
- `export fn decodeToArray64(hex: &[]u8): DecodeArrayResult<[64]u8>;`
