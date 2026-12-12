// High-level UTF-8 capability directory extensions matching fs_dir_ext for Utf8Dir.
const std = @import("std");
import {
    AtomicFileWriter,
    CapIoError,
    CapTempDir,
    CapTempFile,
    CopyOptions,
    DirSnapshot,
    validateUtf8Path,
} from "cap-primitives";
import { Utf8Dir } from "./fs_utf8.cp";
import {
    DiskUsageReport,
    TreeCopyReport,
    atomicWriteFile,
    clearDirContents,
    copyDirTree,
    dirDiskUsage,
    ensureDir,
    fileDigest64,
    findFilesByExt,
    findFilesByGlob,
    readLinesAlloc,
    snapshotDir,
    writeLines,
} from "./fs_dir_ext.cp";

/// Compute disk usage recursively beneath a `Utf8Dir`.
pub fn utf8DirDiskUsage(allocator: std.mem.Allocator, dir: Utf8Dir, rel_root: []const u8): DiskUsageReport! {
    try validateUtf8Path(rel_root);
    return dirDiskUsage(allocator, dir.inner, rel_root);
}

/// Recursively copy a directory tree between two `Utf8Dir` handles.
pub fn utf8CopyDirTree(
    allocator: std.mem.Allocator,
    src_dir: Utf8Dir,
    src_root: []const u8,
    dst_dir: Utf8Dir,
    dst_root: []const u8,
    opts: CopyOptions,
): TreeCopyReport! {
    try validateUtf8Path(src_root);
    try validateUtf8Path(dst_root);
    return copyDirTree(allocator, src_dir.inner, src_root, dst_dir.inner, dst_root, opts);
}

/// Find files matching a UTF-8 glob pattern beneath `dir/rel_root`.
pub fn utf8FindFilesByGlob(
    allocator: std.mem.Allocator,
    dir: Utf8Dir,
    rel_root: []const u8,
    pattern: []const u8,
): std.ArrayListUnmanaged([]u8)! {
    try validateUtf8Path(rel_root);
    try validateUtf8Path(pattern);
    return findFilesByGlob(allocator, dir.inner, rel_root, pattern);
}

/// Find files matching a UTF-8 extension beneath `dir/rel_root`.
pub fn utf8FindFilesByExt(
    allocator: std.mem.Allocator,
    dir: Utf8Dir,
    rel_root: []const u8,
    ext: []const u8,
): std.ArrayListUnmanaged([]u8)! {
    try validateUtf8Path(rel_root);
    try validateUtf8Path(ext);
    return findFilesByExt(allocator, dir.inner, rel_root, ext);
}

/// Atomically write UTF-8 contents to `target_path` inside `dir`.
pub fn utf8AtomicWrite(
    allocator: std.mem.Allocator,
    dir: Utf8Dir,
    target_path: []const u8,
    contents: []const u8,
): void! {
    try validateUtf8Path(target_path);
    if (!std.unicode.utf8ValidateSlice(contents)) {
        return CapIoError.InvalidData;
    }
    return atomicWriteFile(allocator, dir.inner, target_path, contents);
}

/// Read all UTF-8 lines from `rel_path` inside `dir`.
pub fn utf8ReadLines(
    allocator: std.mem.Allocator,
    dir: Utf8Dir,
    rel_path: []const u8,
): std.ArrayListUnmanaged([]u8)! {
    try validateUtf8Path(rel_path);
    return readLinesAlloc(allocator, dir.inner, rel_path);
}

/// Write UTF-8 lines separated by `\n` to `rel_path` inside `dir`.
pub fn utf8WriteLines(
    allocator: std.mem.Allocator,
    dir: Utf8Dir,
    rel_path: []const u8,
    lines: []const []const u8,
): void! {
    try validateUtf8Path(rel_path);
    let i: usize = 0;
    while (i < lines.len) {
        if (!std.unicode.utf8ValidateSlice(lines[i])) {
            return CapIoError.InvalidData;
        }
        i += 1;
    }
    return writeLines(allocator, dir.inner, rel_path, lines);
}

/// Compute FNV-1a 64-bit digest of a UTF-8 path file inside `dir`.
pub fn utf8FileDigest64(allocator: std.mem.Allocator, dir: Utf8Dir, rel_path: []const u8): u64! {
    try validateUtf8Path(rel_path);
    return fileDigest64(allocator, dir.inner, rel_path);
}

/// Ensure a UTF-8 subdirectory exists inside `dir`.
pub fn utf8EnsureDir(dir: Utf8Dir, rel_path: []const u8): void! {
    try validateUtf8Path(rel_path);
    return ensureDir(dir.inner, rel_path);
}

/// Remove all entries inside `dir/rel_path` while preserving the directory itself.
pub fn utf8ClearDirContents(allocator: std.mem.Allocator, dir: Utf8Dir, rel_path: []const u8): usize! {
    try validateUtf8Path(rel_path);
    return clearDirContents(allocator, dir.inner, rel_path);
}

/// Capture an integrity snapshot of `dir/rel_root`.
pub fn utf8SnapshotDir(allocator: std.mem.Allocator, dir: Utf8Dir, rel_root: []const u8, hash_files: bool): DirSnapshot! {
    try validateUtf8Path(rel_root);
    return snapshotDir(allocator, dir.inner, rel_root, hash_files);
}

/// Create a temporary subdirectory inside a `Utf8Dir`.
pub fn utf8CreateTempDir(allocator: std.mem.Allocator, dir: Utf8Dir, prefix: []const u8): CapTempDir! {
    try validateUtf8Path(prefix);
    return CapTempDir.createIn(allocator, dir.inner.innerHandle(), prefix);
}

/// Create a temporary file inside a `Utf8Dir`.
pub fn utf8CreateTempFile(
    allocator: std.mem.Allocator,
    dir: Utf8Dir,
    prefix: []const u8,
    suffix: []const u8,
): CapTempFile! {
    try validateUtf8Path(prefix);
    if (suffix.len > 0) {
        try validateUtf8Path(suffix);
    }
    return CapTempFile.createIn(allocator, dir.inner.innerHandle(), prefix, suffix);
}
