# linkme@0.3.38 (Agent Quickref)

> Safe cross-crate distributed slice registration (`DistributedSlice`) in pure CP (1:1 port of crates.io/linkme) | License: MIT OR Apache-2.0
> Import: `import { ... } from "linkme";` | Full types: `src/index.d.cp`

## Functions
- `export fn DistributedSlice(comptime T: type): type;`
- `export fn SliceIterator(comptime T: type): type;`
- `export fn StaticDistributedSlice(comptime T: type, comptime MAX_LEN: usize): type;`
- `export fn LinkedSectionView(comptime T: type): type;`
- `export fn sectionByteSpan(comptime T: type, count: usize): usize;`
- `export fn isValidSectionByteSize(comptime T: type, byte_len: usize): bool;`
- `export fn isValidSectionName(name: &[]u8): bool;`
