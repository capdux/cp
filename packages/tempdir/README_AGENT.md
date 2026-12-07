# tempdir@0.3.7 (Agent Quickref)

> A library for managing a temporary directory and deleting all contents when it is dropped — 1:1 port of crates.io/tempdir | License: MIT/Apache-2.0
> Import: `import { ... } from "tempdir";` | Full types: `src/index.d.cp`

## Functions
- `export fn getIo(): std.Io;`
- `export fn nextSeed(): u64;`
- `export fn fillRandSuffix(prng: &mut std.Random.DefaultPrng, out: &mut [NUM_RAND_CHARS]u8);`
- `export fn formatLeafName(allocator: std.mem.Allocator, prefix: &[]u8, suffix: &[]u8): []u8 ! TempDirError;`
- `export fn removeDirAll(dir_path: &[]u8): void ! TempDirError;`
- `export fn resolveBaseDir(allocator: std.mem.Allocator, base_dir: &[]u8): []u8 ! TempDirError;`
