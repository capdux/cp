# find-root@1.1.0 (Agent Quickref)

> Find the closest package directory by walking up parent directories | License: MIT
> Import: `import { ... } from "find-root";` | Full types: `src/index.d.cp`

## Functions
- `export fn defaultCheck(dir: &[]u8): bool;`
- `export fn findRoot(alloc: std.mem.Allocator, start: &[]u8): []u8 ! FindRootError;`
- `export fn findRootWithCheck(alloc: std.mem.Allocator, start: &[]u8, check: CheckFn): []u8 ! FindRootError;`
