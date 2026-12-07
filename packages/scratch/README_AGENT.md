# scratch@1.0.9 (Agent Quickref)

> Compile-time / build-time temporary scratch directory shareable by multiple packages — 1:1 port of crates.io/scratch | License: MIT OR Apache-2.0
> Import: `import { ... } from "scratch";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ScratchError`

## Functions
- `export fn getEnvSlice(key: [:0:const]u8): (&[]u8)?;`
- `export fn resolveBaseDir(): string;`
- `export fn createDirBestEffort(dir_path: string);`
- `export fn ensureDirTree(dir_path: string);`
- `export fn dirExists(dir_path: string): bool;`
- `export fn pathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8;`
- `export fn path(alloc: std.mem.Allocator, suffix: string): ![]u8;`
- `export fn lockFilePathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8;`
- `export fn lockFilePath(alloc: std.mem.Allocator, suffix: string): ![]u8;`
