# globwalk@0.9.1 (Agent Quickref)

> Recursively find files in a directory using gitignore-style globs — 1:1 port of crates.io/globwalk | License: MIT
> Import: `import { ... } from "globwalk";` | Full types: `src/index.d.cp`

## Functions
- `export fn getIo(): std.Io;`
- `export fn normalizePattern(pattern: &[]u8): &[]u8;`
- `export fn stripLeadingSlash(p: &[]u8): &[]u8;`
- `export fn hasGlobMeta(s: &[]u8): bool;`
- `export fn globBuilder(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalkerBuilder;`
- `export fn glob(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalker;`
