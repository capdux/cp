# common-ancestor-path@2.0.0 (Agent Quickref)

> Find the common ancestor of 2 or more paths on Windows or Unix (pure CP 1:1 port of npm common-ancestor-path). | License: BlueOak-1.0.0
> Import: `import { ... } from "common-ancestor-path";` | Full types: `src/index.d.cp`

## Functions
- `export fn commonAncestorPairWithStyle(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, style: PathStyle): !([]u8)?;`
- `export fn commonAncestorPathWithStyle(alloc: std.mem.Allocator, paths: &[]&[]u8, style: PathStyle): !([]u8)?;`
- `export fn commonAncestorPath(alloc: std.mem.Allocator, paths: &[]&[]u8): !([]u8)?;`
