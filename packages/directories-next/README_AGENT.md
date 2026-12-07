# directories-next@2.0.0 (Agent Quickref)

> Platform-specific standard directory paths (BaseDirs, UserDirs, ProjectDirs) for Linux/XDG, macOS, Windows, and WASM — 1:1 port of crates.io/directories-next | License: MIT OR Apache-2.0
> Import: `import { ... } from "directories-next";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Platform`

## Functions
- `export fn isAbsolutePosixPath(p: (&[]u8)?): (&[]u8)?;`
- `export fn isAbsoluteWindowsPath(p: (&[]u8)?): (&[]u8)?;`
- `export fn getEnvVar(key: [*:0]&u8!): (&[]u8)?;`
- `export fn joinWithSep(allocator: std.mem.Allocator, base: &[]u8, child: &[]u8, sep: u8): ![]u8;`
- `export fn popPosixParent(path: &[]u8): &[]u8;`
- `export fn freeOpt(allocator: std.mem.Allocator, p: ([]u8)?);`
