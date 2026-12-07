# auto-bind@5.0.1 (Agent Quickref)

> Automatically bind methods to their class instance with include/exclude filtering | License: MIT
> Import: `import { ... } from "auto-bind";` | Full types: `src/index.d.cp`

## Functions
- `export fn matchesAny(patterns: &[]Pattern, key: &[]u8): bool;`
- `export fn shouldBind(key: &[]u8, opts: Options): bool;`
- `export fn autoBind(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;`
- `export fn autoBindReact(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;`
