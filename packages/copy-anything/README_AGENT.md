# copy-anything@4.1.5 (Agent Quickref)

> Deep clone utility for structured values with circular reference handling, prop filtering, and nonenumerable options | License: MIT
> Import: `import { ... } from "copy-anything";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CopyKind`

## Functions
- `export fn isPlainObject(val: &CopyValue): bool;`
- `export fn containsKey(keys: &[]&[]u8, key: &[]u8): bool;`
- `export fn cloneRef(alloc: std.mem.Allocator, val: &mut CopyValue, clones: &mut std.AutoHashMapUnmanaged(usize, *CopyValue), sources: &mut std.ArrayListUnmanaged(*CopyValue), dests: &mut std.ArrayListUnmanaged(*CopyValue)): &mut CopyValue ! CopyError;`
- `export fn copy(alloc: std.mem.Allocator, target: &mut CopyValue, options: CopyOptions): &mut CopyValue ! CopyError;`
- `export fn freeCopyValue(alloc: std.mem.Allocator, root: &mut CopyValue);`
