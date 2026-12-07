# fs-monkey@1.1.0 (Agent Quickref)

> Monkey-patches for filesystem and module resolution. | License: Unlicense
> Import: `import { ... } from "fs-monkey";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum EntryKind`

## Functions
- `export fn isSeparator(str: &[]u8, idx: usize, is_win: bool): bool;`
- `export fn removeTrailingSeparator(str: &[]u8, is_win: bool): &[]u8;`
- `export fn normalizePath(alloc: std.mem.Allocator, input: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;`
- `export fn unixify(alloc: std.mem.Allocator, filepath: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;`
- `export fn correctPath(alloc: std.mem.Allocator, filepath: &[]u8, is_win: bool): ![]u8;`
- `export fn stripBom(content: &[]u8): &[]u8;`
- `export fn patchFs(alloc: std.mem.Allocator, vol: &mut VirtualVolume, target: &mut FsTarget): !FsPatchGuard;`
- `export fn patchRequire(alloc: std.mem.Allocator, vol: &mut VirtualVolume, unixify_paths: bool): ModuleResolver;`
