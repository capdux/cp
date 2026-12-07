# is-installed-globally@1.0.1 (Agent Quickref)

> Check if a package directory is installed globally under npm, yarn, or nvm global paths. | License: MIT
> Import: `import { ... } from "is-installed-globally";` | Full types: `src/index.d.cp`

## Functions
- `export fn realpathOrSelf(alloc: std.mem.Allocator, dir: &[]u8): ![]u8;`
- `export fn isInsideDir(alloc: std.mem.Allocator, real_dir: &[]u8, parent: &[]u8): bool;`
- `export fn matchSemverPrefix(s: &[]u8): usize?;`
- `export fn isNvmGlobalPath(alloc: std.mem.Allocator, real_dir: &[]u8, nvm_dir: (&[]u8)?, nvm_home: (&[]u8)?): bool;`
- `export fn isInstalledGloballyForDir(alloc: std.mem.Allocator, dir: &[]u8, env: GlobalDirsEnv, nvm_dir: (&[]u8)?, nvm_home: (&[]u8)?): bool;`
