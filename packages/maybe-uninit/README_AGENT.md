# maybe-uninit@2.0.0 (Agent Quickref)

> Explicitly uninitialized memory wrapper MaybeUninit(T) and slice/array helpers in pure CP (1:1 port of crates.io/maybe-uninit) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "maybe-uninit";` | Full types: `src/index.d.cp`

## Functions
- `export fn MaybeUninit(comptime T: type): type;`
- `export fn CheckedMaybeUninit(comptime T: type): type;`
- `export fn writeSlice(comptime T: type, dst: []MaybeUninit(T), src: &[]T): ![]T;`
- `export fn fillSlice(comptime T: type, dst: []MaybeUninit(T), value: T): []T;`
- `export fn zeroSlice(comptime T: type, dst: []MaybeUninit(T)): []T;`
- `export fn sliceAssumeInitRef(comptime T: type, slice: &[]MaybeUninit(T)): &[]T;`
- `export fn sliceAssumeInitMut(comptime T: type, slice: []MaybeUninit(T)): []T;`
- `export fn arrayAssumeInit(comptime T: type, comptime N: usize, arr: [N]MaybeUninit(T)): [N]T;`
- `export fn initArrayWith(comptime T: type, comptime N: usize, ctx: auto, gen: &(@TypeOf(ctx), usize) => T): [N]T;`
- `export fn allocUninitSlice(comptime T: type, allocator: std.mem.Allocator, len: usize): ![]MaybeUninit(T);`
- `export fn allocZeroedSlice(comptime T: type, allocator: std.mem.Allocator, len: usize): ![]MaybeUninit(T);`
- `export fn UninitBuffer(comptime T: type, comptime CAP: usize): type;`
- `export fn cloneSliceViaUninit(comptime T: type, allocator: std.mem.Allocator, src: &[]T): ![]T;`
- `export fn boxInit(comptime T: type, allocator: std.mem.Allocator, val: T): !&mut T;`
- `export fn boxZeroed(comptime T: type, allocator: std.mem.Allocator): !&mut T;`
- `export fn readUnaligned(comptime T: type, bytes: &[]u8): !T;`
- `export fn writeUnaligned(comptime T: type, val: T, dst: []u8): !usize;`
- `export fn swapUninit(comptime T: type, a: &mut MaybeUninit(T), b: &mut MaybeUninit(T));`
- `export fn isAllZeroBytes(comptime T: type, slot: &MaybeUninit(T)): bool;`
- `export fn eqlBytes(comptime T: type, a: &MaybeUninit(T), b: &MaybeUninit(T)): bool;`
- `export fn copyFromSlice(comptime T: type, dst: []MaybeUninit(T), src: &[]T): !usize;`
- `export fn bytesAsUninit(bytes: []u8): []MaybeUninit(u8);`
- `export fn zeroBytes(bytes: []u8);`
- `export fn filledWithByte(comptime T: type, byte: u8): MaybeUninit(T);`
- *(+4 more in `src/index.d.cp`)*
