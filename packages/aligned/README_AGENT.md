# aligned@0.4.3 (Agent Quickref)

> A newtype with static alignment of at least A bytes (A1, A2, A4, A8, A16, A32, A64 and Aligned(A, T)) | License: MIT OR Apache-2.0
> Import: `import { ... } from "aligned";` | Full types: `src/index.d.cp`

## Functions
- `export fn isAlignmentMarker(comptime A: type): bool;`
- `export fn alignmentOf(comptime A: type): usize;`
- `export fn effectiveAlignment(comptime A: type, comptime T: type): usize;`
- `export fn isIndexAlignedFor(comptime A: type, comptime T: type, index: usize): bool;`
- `export fn isAddrAligned(comptime A: type, addr: usize): bool;`
- `export fn ArrayElemType(comptime T: type): type;`
- `export fn isArrayType(comptime T: type): bool;`
- `export fn AlignedSlice(comptime A: type, comptime T: type): type;`
- `export fn AlignedSliceMut(comptime A: type, comptime T: type): type;`
- `export fn Aligned(comptime A: type, comptime T: type): type;`
- `export fn aligned(comptime A: type, comptime T: type, value: T): Aligned(A, T);`
