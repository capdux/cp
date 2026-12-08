# color-eyre@0.6.5 (Agent Quickref)

> Error report handler for panics and eyre errors with colorful backtraces, source snippets, and custom sections — pure CP port of crates.io/color-eyre | License: MIT OR Apache-2.0
> Import: `import { ... } from "color-eyre";` | Full types: `src/index.d.cp`

## Functions
- `export fn eyre(alloc: std.mem.Allocator, message: &[]u8): !Report;`
- `export fn defaultHooks(alloc: std.mem.Allocator): !HooksPair;`
