// High-level capability directory extensions: recursive tree copy, glob/extension search,
// disk usage accounting, atomic writes, line I/O, and temp dir/file helpers.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    AtomicFileWriter,
    CapIoError,
    CapTempDir,
    CapTempFile,
    CopyOptions,
    CopyStats,
    DirSnapshot,
    FileType,
    OpenOptions,
    WalkEntry,
    collectTree,
    copyWithOptions,
    fnv1a64,
    freeWalkEntries,
    globMatch,
    hasExtensionIgnoreCase,
} from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";

/// Summary statistics returned by `dirDiskUsage`.
pub struct DiskUsageReport {
    total_bytes: u64 = 0;
    file_count: u64 = 0;
    dir_count: u64 = 0;
    symlink_count: u64 = 0;
    max_file_bytes: u64 = 0;
    max_depth: usize = 0;

    pub fn totalEntries(): u64 {
        return _.file_count + _.dir_count + _.symlink_count;
    }
}

/// Summary returned by `copyDirTree`.
pub struct TreeCopyReport {
    dirs_created: u64 = 0;
    files_copied: u64 = 0;
    bytes_copied: u64 = 0;
    symlinks_skipped: u64 = 0;
}

/// Compute disk usage statistics recursively beneath `dir/rel_root`.
pub fn dirDiskUsage(allocator: std.mem.Allocator, dir: Dir, rel_root: []const u8): DiskUsageReport! {
    let entries = try collectTree(allocator, dir.innerHandle(), rel_root, 0);
    defer freeWalkEntries(allocator, &entries);

    let report: DiskUsageReport = .{};
    let i: usize = 0;
    while (i < entries.items.len) {
        const ent = entries.items[i];
        if (ent.depth > report.max_depth) {
            report.max_depth = ent.depth;
        }
        if (ent.file_type.isDir()) {
            report.dir_count += 1;
        } else if (ent.file_type.isSymlink()) {
            report.symlink_count += 1;
        } else if (ent.file_type.isFile()) {
            report.file_count += 1;
            const meta = try dir.symlinkMetadata(ent.relPath());
            report.total_bytes += meta.size();
            if (meta.size() > report.max_file_bytes) {
                report.max_file_bytes = meta.size();
            }
        }
        i += 1;
    }
    return report;
}

/// Recursively copy all files and subdirectories from `src_dir/src_root` into `dst_dir/dst_root`.
pub fn copyDirTree(
    allocator: std.mem.Allocator,
    src_dir: Dir,
    src_root: []const u8,
    dst_dir: Dir,
    dst_root: []const u8,
    opts: CopyOptions,
): TreeCopyReport! {
    if (!std.mem.eql(u8, dst_root, ".")) {
        try dst_dir.createDirAll(dst_root);
    }

    let entries = try collectTree(allocator, src_dir.innerHandle(), src_root, 0);
    defer freeWalkEntries(allocator, &entries);

    let report: TreeCopyReport = .{};

    // Pass 1: create all directories first.
    let i: usize = 0;
    while (i < entries.items.len) {
        const ent = entries.items[i];
        if (ent.file_type.isDir()) {
            const sub_rel = stripLeadingPrefix(ent.relPath(), src_root);
            const target = try joinRel(allocator, dst_root, sub_rel);
            defer { unsafe { allocator.free(target); } }
            try dst_dir.createDirAll(target);
            report.dirs_created += 1;
        }
        i += 1;
    }

    // Pass 2: copy all regular files (skipping symlinks for safety).
    let j: usize = 0;
    while (j < entries.items.len) {
        const ent = entries.items[j];
        if (ent.file_type.isSymlink()) {
            report.symlinks_skipped += 1;
        } else if (ent.file_type.isFile()) {
            const sub_rel = stripLeadingPrefix(ent.relPath(), src_root);
            const target = try joinRel(allocator, dst_root, sub_rel);
            defer { unsafe { allocator.free(target); } }
            const st = try copyWithOptions(allocator, src_dir.innerHandle(), ent.relPath(), dst_dir.innerHandle(), target, opts);
            report.files_copied += 1;
            report.bytes_copied += st.bytes_copied;
        }
        j += 1;
    }

    return report;
}

fn stripLeadingPrefix(full: []const u8, prefix: []const u8): []const u8 {
    if (std.mem.eql(u8, prefix, ".") || prefix.len == 0) {
        return full;
    }
    if (std.mem.startsWith(u8, full, prefix)) {
        const rest = full[prefix.len..];
        if (rest.len > 0 && rest[0] == '/') {
            return rest[1..];
        }
        return rest;
    }
    return full;
}

fn joinRel(allocator: std.mem.Allocator, base: []const u8, sub: []const u8): ([]u8)! {
    if (std.mem.eql(u8, base, ".") || base.len == 0) {
        return unsafe { allocator.dupe(u8, sub) };
    }
    if (std.mem.eql(u8, sub, ".") || sub.len == 0) {
        return unsafe { allocator.dupe(u8, base) };
    }
    return std.fmt.allocPrint(allocator, "{s}/{s}", .{ base, sub });
}

/// Find all relative paths beneath `dir/rel_root` whose filename matches `glob_pattern`.
pub fn findFilesByGlob(
    allocator: std.mem.Allocator,
    dir: Dir,
    rel_root: []const u8,
    glob_pattern: []const u8,
): std.ArrayListUnmanaged([]u8)! {
    let entries = try collectTree(allocator, dir.innerHandle(), rel_root, 0);
    defer freeWalkEntries(allocator, &entries);

    let matches: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < matches.items.len) {
            unsafe { allocator.free(matches.items[k]); }
            k += 1;
        }
        matches.deinit(allocator);
    }

    let i: usize = 0;
    while (i < entries.items.len) {
        const ent = entries.items[i];
        if (ent.file_type.isFile()) {
            if (name := ent.fileName()) {
                if (globMatch(glob_pattern, name)) {
                    try matches.append(allocator, try unsafe { allocator.dupe(u8, ent.relPath()) });
                }
            }
        }
        i += 1;
    }
    return matches;
}

/// Find all regular files beneath `dir/rel_root` matching a case-insensitive extension (without `.`).
pub fn findFilesByExt(
    allocator: std.mem.Allocator,
    dir: Dir,
    rel_root: []const u8,
    ext: []const u8,
): std.ArrayListUnmanaged([]u8)! {
    let entries = try collectTree(allocator, dir.innerHandle(), rel_root, 0);
    defer freeWalkEntries(allocator, &entries);

    let matches: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < matches.items.len) {
            unsafe { allocator.free(matches.items[k]); }
            k += 1;
        }
        matches.deinit(allocator);
    }

    let i: usize = 0;
    while (i < entries.items.len) {
        const ent = entries.items[i];
        if (ent.file_type.isFile() && hasExtensionIgnoreCase(ent.relPath(), ext)) {
            try matches.append(allocator, try unsafe { allocator.dupe(u8, ent.relPath()) });
        }
        i += 1;
    }
    return matches;
}

/// Free a list of allocated path strings returned by `findFilesByGlob` or `findFilesByExt`.
pub fn freeStringList(allocator: std.mem.Allocator, list: *std.ArrayListUnmanaged([]u8)) {
    let i: usize = 0;
    while (i < list.items.len) {
        unsafe { allocator.free(list.items[i]); }
        i += 1;
    }
    list.deinit(allocator);
}

/// Atomically write `contents` to `target_path` inside `dir` via a sibling temp file + rename.
pub fn atomicWriteFile(
    allocator: std.mem.Allocator,
    dir: Dir,
    target_path: []const u8,
    contents: []const u8,
): void! {
    let writer = try AtomicFileWriter.begin(allocator, dir.innerHandle(), target_path, "capstd");
    defer writer.deinit();
    try writer.writeAll(contents);
    try writer.commit();
}

/// Read all lines of a UTF-8 file beneath `dir` into an owned list of line slices.
pub fn readLinesAlloc(
    allocator: std.mem.Allocator,
    dir: Dir,
    rel_path: []const u8,
): std.ArrayListUnmanaged([]u8)! {
    const raw = try dir.readToString(rel_path);
    defer { unsafe { allocator.free(raw); } }

    let lines: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer freeStringList(allocator, &lines);

    let start: usize = 0;
    let i: usize = 0;
    while (i <= raw.len) {
        if (i == raw.len || raw[i] == '\n') {
            let end = i;
            if (end > start && raw[end - 1] == '\r') {
                end -= 1;
            }
            if (i < raw.len || end > start) {
                try lines.append(allocator, try unsafe { allocator.dupe(u8, raw[start..end]) });
            }
            start = i + 1;
        }
        i += 1;
    }
    return lines;
}

/// Write a slice of lines separated by `\n` to a file beneath `dir`.
pub fn writeLines(
    allocator: std.mem.Allocator,
    dir: Dir,
    rel_path: []const u8,
    lines: []const []const u8,
): void! {
    let buf = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < lines.len) {
        try buf.appendSlice(lines[i]);
        try buf.appendByte('\n');
        i += 1;
    }
    try dir.write(rel_path, buf.items);
}

/// Create a capability-confined temporary subdirectory inside `dir`.
pub fn createTempSubdir(allocator: std.mem.Allocator, dir: Dir, prefix: []const u8): CapTempDir! {
    return CapTempDir.createIn(allocator, dir.innerHandle(), prefix);
}

/// Create a capability-confined temporary file inside `dir`.
pub fn createTempFile(allocator: std.mem.Allocator, dir: Dir, prefix: []const u8, suffix: []const u8): CapTempFile! {
    return CapTempFile.createIn(allocator, dir.innerHandle(), prefix, suffix);
}

/// Compute FNV-1a 64-bit digest of a file beneath `dir`.
pub fn fileDigest64(allocator: std.mem.Allocator, dir: Dir, rel_path: []const u8): u64! {
    const data = try dir.read(rel_path);
    defer { unsafe { allocator.free(data); } }
    return fnv1a64(data);
}

/// Ensure a directory exists beneath `dir`, creating it (and parents) if absent.
pub fn ensureDir(dir: Dir, rel_path: []const u8): void! {
    if (dir.isDir(rel_path)) {
        return;
    }
    try dir.createDirAll(rel_path);
}

/// Remove all immediate children inside `dir/rel_path` without removing the directory itself.
pub fn clearDirContents(allocator: std.mem.Allocator, dir: Dir, rel_path: []const u8): usize! {
    let rd = try dir.readDir(rel_path);
    defer rd.deinit();

    let removed: usize = 0;
    while (ent := rd.next()) {
        const child_rel = try joinRel(allocator, rel_path, ent.fileName());
        defer { unsafe { allocator.free(child_rel); } }
        if (ent.fileType().isDir()) {
            try dir.removeDirAll(child_rel);
        } else {
            try dir.removeFile(child_rel);
        }
        removed += 1;
    }
    return removed;
}

/// Capture an integrity snapshot of `dir/rel_root`.
pub fn snapshotDir(allocator: std.mem.Allocator, dir: Dir, rel_root: []const u8, hash_files: bool): DirSnapshot! {
    return DirSnapshot.capture(allocator, dir.innerHandle(), rel_root, hash_files);
}
