# create-require@1.1.1 (Agent Quickref)

> Normalized Node.js createRequire filename resolution and module lookup path builder (migrated from npm/create-require@1.1.1) | License: MIT
> Import: `import { ... } from "create-require";` | Full types: `src/index.d.cp`

## Functions
- `export fn isDir(target_path: &[]u8): bool;`
- `export fn joinAlloc(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn nodeModulePaths(allocator: std.mem.Allocator, from_dir: &[]u8): !std.ArrayList([]u8);`
- `export fn createRequire(allocator: std.mem.Allocator, filename: (&[]u8)?): !RequireContext;`
