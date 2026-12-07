# safemem@0.3.3 (Agent Quickref)

> Safe wrappers for memory-accessing functions, like std::ptr::copy(). | License: MIT OR Apache-2.0
> Import: `import { ... } from "safemem";` | Full types: `src/index.d.cp`

## Functions
- `export fn idxCheck(slice_len: usize, idx: usize);`
- `export fn lenCheck(slice_len: usize, start: usize, count: usize);`
- `export fn copyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize);`
- `export fn tryCopyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize): !void;`
- `export fn writeBytes(slice: []u8, byte: u8);`
- `export fn prepend(alloc: std.mem.Allocator, elems: &[]T, vec: &mut std.ArrayList(T)): !void;`
