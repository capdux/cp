# ignore-walk@9.0.1 (Agent Quickref)

> Walk a directory tree respecting hierarchical .gitignore/.npmignore/.ignore rules (port of npm/ignore-walk) | License: ISC
> Import: `import { ... } from "ignore-walk";` | Full types: `src/index.d.cp`
> Deps: `minimatch`

## Functions
- `export fn joinPath(alloc: std.mem.Allocator, base: &[]u8, name: &[]u8): ![]u8;`
- `export fn sliceRelative(root: &[]u8, abs_path: &[]u8): &[]u8;`
- `export fn readDirEntries(alloc: std.mem.Allocator, dir_path: &[]u8, follow: bool): !std.ArrayListUnmanaged(DirEntry);`
- `export fn lessThanString(_ctx: void, a: []u8, b: []u8): bool;`
- `export fn walkSync(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;`
- `export fn walk(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;`
- `export fn freeResults(alloc: std.mem.Allocator, results: [][]u8);`
