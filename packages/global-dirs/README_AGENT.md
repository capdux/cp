# global-dirs@4.0.0 (Agent Quickref)

> Get the directory of globally installed packages and binaries for npm and yarn | License: MIT
> Import: `import { ... } from "global-dirs";` | Full types: `src/index.d.cp`

## Functions
- `export fn getEnv(key: [*:0]&u8!): (&[]u8)?;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn pathExists(p: &[]u8): bool;`
- `export fn readRc(alloc: std.mem.Allocator, file_path: &[]u8): ([]u8)?;`
- `export fn getGlobalNpmrc(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)?;`
- `export fn getDefaultNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8;`
- `export fn getNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8;`
- `export fn getYarnWindowsDirectory(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)?;`
- `export fn getYarnPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv, npm_prefix: &[]u8): ![]u8;`
- `export fn resolveGlobalDirs(alloc: std.mem.Allocator, env: GlobalDirsEnv): !GlobalDirs;`
