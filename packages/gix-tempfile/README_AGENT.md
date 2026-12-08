# gix-tempfile@27.0.0 (Agent Quickref)

> Git-style registered temporary files removed on drop or termination signals — pure CP port of crates.io/gix-tempfile | License: MIT OR Apache-2.0
> Import: `import { ... } from "gix-tempfile";` | Full types: `src/index.d.cp`

## Functions
- `export fn new(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;`
- `export fn newWithPermissions(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;`
- `export fn writableAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;`
- `export fn writableAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;`
- `export fn markAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !ClosedHandle;`
- `export fn markAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !ClosedHandle;`
