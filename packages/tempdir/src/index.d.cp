// Type definitions for CP

import { osTmpdir } from "os-tmpdir";
export fn getIo(): std.Io;
export fn nextSeed(): u64;
export fn fillRandSuffix(prng: &mut std.Random.DefaultPrng, out: &mut [NUM_RAND_CHARS]u8);
export fn formatLeafName(allocator: std.mem.Allocator, prefix: &[]u8, suffix: &[]u8): []u8 ! TempDirError;
export fn removeDirAll(dir_path: &[]u8): void ! TempDirError;
export fn resolveBaseDir(allocator: std.mem.Allocator, base_dir: &[]u8): []u8 ! TempDirError;
export class TempDir {
    allocator: std.mem.Allocator,
    dir_path: ([]u8)?,
    fn new(allocator: std.mem.Allocator, prefix: &[]u8): TempDir ! TempDirError;
    fn newIn(allocator: std.mem.Allocator, tmpdir: &[]u8, prefix: &[]u8): TempDir ! TempDirError;
    fn newInWithRetries(allocator: std.mem.Allocator, tmpdir: &[]u8, prefix: &[]u8, max_retries: u32): TempDir ! TempDirError;
    fn path(): &[]u8;
    fn tryPath(): (&[]u8)?;
    fn asRef(): &[]u8;
    fn intoPath(_: auto): []u8;
    fn close(_: auto): void ! TempDirError;
    fn debugString(allocator: std.mem.Allocator): []u8 ! TempDirError;
    fn join(subpath: &[]u8): []u8 ! TempDirError;
    fn exists(): bool;
    fn deinit(_: auto);
}

