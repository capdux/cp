# globrex@0.1.2 (Agent Quickref)

> Glob to regular expression with support for extended globs, globstar and path segments | License: MIT
> Import: `import { ... } from "globrex";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum AddOnly`

## Functions
- `export fn defaultOptions(): GlobrexOptions;`
- `export fn hasFlag(flags: &[]u8, flag: u8): bool;`
- `export fn globrex(allocator: std.mem.Allocator, glob: &[]u8, opts: GlobrexOptions): !GlobrexResult;`
