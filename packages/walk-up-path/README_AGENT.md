# walk-up-path@4.0.0 (Agent Quickref)

> Walk up a path to the root directory (npm walk-up-path 1:1 port in pure CP) | License: ISC
> Import: `import { ... } from "walk-up-path";` | Full types: `src/index.d.cp`

## Functions
- `export fn isPathSeparator(ch: u8): bool;`
- `export fn isAsciiAlpha(ch: u8): bool;`
- `export fn hasWindowsDrive(p: &[]u8): bool;`
- `export fn isAbsolutePath(p: &[]u8): bool;`
- `export fn dirnamePath(p: &[]u8): &[]u8;`
- `export fn resolvePathWithBase(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): ![]u8;`
- `export fn resolvePath(allocator: std.mem.Allocator, input_path: &[]u8): ![]u8;`
- `export fn walkUp(allocator: std.mem.Allocator, input_path: &[]u8): !WalkUpIterator;`
- `export fn walkUpFrom(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): !WalkUpIterator;`
- `export fn walkUpAll(allocator: std.mem.Allocator, input_path: &[]u8): ![][]u8;`
- `export fn freeWalkUpPaths(allocator: std.mem.Allocator, paths: [][]u8);`
