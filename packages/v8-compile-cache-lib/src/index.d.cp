// Type definitions for CP

import { exists, isDirectory, readFileSync, writeFileSync, remove, mkdir } from "cap:fs";
import { sha1 } from "cap:crypto";
export class BlobRange {
    invalidationKey: &[]u8,
    start: usize,
    end: usize,
}

export class DumpResult {
    blob: []u8,
    mapJson: []u8,
}

export class FileSystemBlobStore {
    allocator: std.mem.Allocator,
    blobFilename: []u8,
    mapFilename: []u8,
    lockFilename: []u8,
    directory: []u8,
    storedBlob: []u8,
    storedMap: std.StringHashMap(BlobRange),
    memoryBlobs: std.StringHashMap([]u8),
    invalidationKeys: std.StringHashMap([]u8),
    dirty: bool,
    fn init(allocator: std.mem.Allocator, directory: &[]u8, prefix: (&[]u8)?): !FileSystemBlobStore;
    fn deinit(_: auto);
    fn has(key: &[]u8, invalidationKey: &[]u8): bool;
    fn get(key: &[]u8, invalidationKey: &[]u8): (&[]u8)?;
    fn set(_: auto, key: &[]u8, invalidationKey: &[]u8, buffer: &[]u8): !void;
    fn delete(_: auto, key: &[]u8);
    fn isDirty(): bool;
    fn save(_: auto): !bool;
    fn load(_: auto);
    fn parseMapJson(_: auto, raw: &[]u8): !void;
    fn getDump(_: auto): !DumpResult;
}

export fn appendJsonEntry(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), key: &[]u8, inv: &[]u8, start: usize, end: usize): !void;
export fn appendJsonStr(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export class CompileResult {
    wrapper: []u8,
    invalidationKey: &[]u8,
    cacheHit: bool,
    cachedData: &[]u8,
}

export class NativeCompileCache {
    cacheStore: (&mut FileSystemBlobStore)?,
    enabled: bool,
    fn init(): NativeCompileCache;
    fn setCacheStore(_: auto, store: &mut FileSystemBlobStore);
    fn install(_: auto);
    fn uninstall(_: auto);
    fn moduleCompile(_: auto, allocator: std.mem.Allocator, filename: &[]u8, rawContent: &[]u8): !CompileResult;
}

export fn stripShebang(content: &[]u8): &[]u8;
export fn mkdirpSync(p: &[]u8): !void;
export fn slashEscape(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn supportsCachedData(): bool;
export fn getCacheDir(allocator: std.mem.Allocator): ![]u8;
export fn getMainName(allocator: std.mem.Allocator): ![]u8;
export class InstallOptions {
    cacheDir: (&[]u8)?,
    prefix: (&[]u8)?,
}

export class InstallHandle {
    store: FileSystemBlobStore,
    cache: NativeCompileCache,
    uninstalled: bool,
    fn uninstall(_: auto);
    fn deinit(_: auto);
}

export fn install(allocator: std.mem.Allocator, opts: InstallOptions): !InstallHandle?;
