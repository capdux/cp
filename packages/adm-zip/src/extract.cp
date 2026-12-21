const std = @import("std");
import { OwnedBytes } from "cap:col";

import { exists, isDir } from "cap:fs";
import { startsWith, endsWith } from "cap:ascii";
import {
    AdmZipError,
    STORED, DEFLATED,
    sanitizePath,
    makeDirRecursive,
    writeFileTo,
    collectLocalFiles,
    readLocalFile,
    normalizeEntryName,
} from "./util.cp";
import { ZipEntry } from "./zip_entry.cp";
import { ZipFile } from "./zip_file.cp";

// ============================================================================
// Extraction & Directory Ingestion Engine (with Zip-Slip & quota protection)
// ============================================================================

pub type EntryFilterFn = fn ([]const u8) bool;

pub struct ExtractOptions {
    pub overwrite: bool = false,
    pub maintain_entry_path: bool = true,
    pub keep_original_permission: bool = false,
    pub password: ([]const u8)? = null,
    pub max_entry_size: u64 = 0,
    pub max_total_size: u64 = 0,
    pub max_entries: usize = 0,
    pub filter: EntryFilterFn? = null,
}

pub struct ExtractStats {
    pub files_extracted: usize = 0,
    pub dirs_created: usize = 0,
    pub skipped: usize = 0,
    pub total_bytes: u64 = 0,
}

pub struct ExtractedFile {
    pub entry_name: []u8,
    pub data: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.entry_name); }
        unsafe { allocator.free(_.data); }
    }
}

pub fn checkPathSafety(allocator: std.mem.Allocator, target_dir: []const u8, entry_name: []const u8): bool {
    if (std.mem.indexOf(u8, entry_name, "..") != null) {
        // Verify whether canonical path stays inside target_dir
        let depth: isize = 0;
        let i: usize = 0;
        while (i < entry_name.len) {
            while (i < entry_name.len && (entry_name[i] == '/' || entry_name[i] == '\\')) i += 1;
            let end = i;
            while (end < entry_name.len && entry_name[end] != '/' && entry_name[end] != '\\') end += 1;
            const seg = entry_name[i..end];
            if (std.mem.eql(u8, seg, "..")) {
                depth -= 1;
                if (depth < 0) return false;
            } else if (seg.len > 0 && !std.mem.eql(u8, seg, ".")) {
                depth += 1;
            }
            i = end;
        }
    }
    const resolved = sanitizePath(allocator, target_dir, entry_name) catch return false;
    unsafe { allocator.free(resolved); }
    return true;
}

pub fn extractEntryToPath(
    allocator: std.mem.Allocator,
    entry: *ZipEntry,
    target_dir: []const u8,
    options: ExtractOptions,
): !bool {
    if (options.max_entry_size > 0 && entry.header.size > options.max_entry_size) {
        return AdmZipError.PathTraversal;
    }
    const rel_name = if (options.maintain_entry_path) entry.entry_name else entry.getName();
    if (rel_name.len == 0) return false;
    if (!checkPathSafety(allocator, target_dir, rel_name)) {
        return AdmZipError.PathTraversal;
    }
    const dest = try sanitizePath(allocator, target_dir, rel_name);
    defer { unsafe { allocator.free(dest); } }

    if (entry.is_directory) {
        try makeDirRecursive(allocator, dest);
        return true;
    }

    const content = try entry.getData(allocator, options.password);
    defer { unsafe { allocator.free(content); } }
    if (options.max_entry_size > 0 && content.len > options.max_entry_size) {
        return AdmZipError.PathTraversal;
    }
    return try writeFileTo(allocator, dest, content, options.overwrite);
}

pub fn extractAllToPath(
    allocator: std.mem.Allocator,
    zf: *ZipFile,
    target_dir: []const u8,
    options: ExtractOptions,
): !ExtractStats {
    try makeDirRecursive(allocator, target_dir);
    let stats = ExtractStats{};
    let processed: usize = 0;

    for (i of 0..zf.entries.items.len) {
        const entry = &zf.entries.items[i];
        if (flt := options.filter) {
            if (!flt(entry.entry_name)) {
                stats.skipped += 1;
                continue;
            }
        }
        processed += 1;
        if (options.max_entries > 0 && processed > options.max_entries) {
            return AdmZipError.PathTraversal;
        }
        const rel_name = if (options.maintain_entry_path) entry.entry_name else entry.getName();
        if (rel_name.len == 0) {
            stats.skipped += 1;
            continue;
        }
        if (!checkPathSafety(allocator, target_dir, rel_name)) {
            return AdmZipError.PathTraversal;
        }
        const dest = try sanitizePath(allocator, target_dir, rel_name);
        defer { unsafe { allocator.free(dest); } }

        if (entry.is_directory) {
            try makeDirRecursive(allocator, dest);
            stats.dirs_created += 1;
            continue;
        }

        const content = try entry.getData(allocator, options.password);
        defer { unsafe { allocator.free(content); } }

        if (options.max_entry_size > 0 && content.len > options.max_entry_size) {
            return AdmZipError.PathTraversal;
        }
        if (options.max_total_size > 0 && stats.total_bytes + content.len > options.max_total_size) {
            return AdmZipError.PathTraversal;
        }

        const written = try writeFileTo(allocator, dest, content, options.overwrite);
        if (written) {
            stats.files_extracted += 1;
            stats.total_bytes += content.len;
        } else {
            stats.skipped += 1;
        }
    }
    return stats;
}

pub fn extractToMemory(
    allocator: std.mem.Allocator,
    zf: *ZipFile,
    options: ExtractOptions,
): ![]ExtractedFile {
    let out: std.ArrayList(ExtractedFile) = .empty;
    errdefer {
        for (i of 0..out.items.len) out.items[i].deinit(allocator);
        out.deinit(allocator);
    }
    let total_bytes: u64 = 0;
    for (i of 0..zf.entries.items.len) {
        const entry = &zf.entries.items[i];
        if (entry.is_directory) continue;
        if (flt := options.filter) {
            if (!flt(entry.entry_name)) continue;
        }
        if (options.max_entries > 0 && out.items.len >= options.max_entries) {
            return AdmZipError.PathTraversal;
        }
        const data = try entry.getData(allocator, options.password);
        errdefer { unsafe { allocator.free(data); } }
        if (options.max_entry_size > 0 && data.len > options.max_entry_size) {
            return AdmZipError.PathTraversal;
        }
        total_bytes += data.len;
        if (options.max_total_size > 0 && total_bytes > options.max_total_size) {
            return AdmZipError.PathTraversal;
        }
        const name_dup = try unsafe { allocator.dupe(u8, entry.entry_name) };
        try out.append(allocator, ExtractedFile{ entry_name: name_dup, data: data });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn freeExtractedFiles(allocator: std.mem.Allocator, files: []ExtractedFile) {
    for (i of 0..files.len) {
        files[i].deinit(allocator);
    }
    unsafe { allocator.free(files); }
}

pub fn verifyArchivePaths(allocator: std.mem.Allocator, zf: *const ZipFile, target_dir: []const u8): bool {
    for (e of zf.entries.items) {
        if (!checkPathSafety(allocator, target_dir, e.entry_name)) return false;
    }
    return true;
}

pub struct FolderIngestOptions {
    pub zip_path: []const u8 = "",
    pub filter: EntryFilterFn? = null,
    pub compress: bool = true,
}

pub fn ingestLocalFolder(
    allocator: std.mem.Allocator,
    zf: *ZipFile,
    local_dir: []const u8,
    options: FolderIngestOptions,
): !usize {
    if (!exists(local_dir) || !isDir(local_dir)) return AdmZipError.FileNotFound;
    let files: std.ArrayList([]u8) = .empty;
    defer {
        for (f of files.items) unsafe { allocator.free(f); }
        files.deinit(allocator);
    }
    try collectLocalFiles(allocator, local_dir, &files);

    let base_prefix = local_dir;
    while (base_prefix.len > 1 && endsWith(base_prefix, "/")) {
        base_prefix = base_prefix[0 .. base_prefix.len - 1];
    }

    let added: usize = 0;
    for (full_path of files.items) {
        let rel = full_path;
        if (startsWith(full_path, base_prefix)) {
            rel = full_path[base_prefix.len..];
            if (rel.len > 0 && rel[0] == '/') rel = rel[1..];
        }
        if (flt := options.filter) {
            if (!flt(rel)) continue;
        }

        let entry_path = OwnedBytes.init(allocator);
        if (options.zip_path.len > 0) {
            const norm_zp = try normalizeEntryName(allocator, options.zip_path, true);
            defer { unsafe { allocator.free(norm_zp); } }
            try entry_path.appendSlice(norm_zp);
        }
        try entry_path.appendSlice(rel);

        const content = try readLocalFile(allocator, full_path);
        defer { unsafe { allocator.free(content); } }

        let entry = try ZipEntry.createNew(allocator, entry_path.items, false);
        errdefer entry.deinit(allocator);
        entry.header.method = if (options.compress) DEFLATED else STORED;
        try entry.setData(allocator, content);
        try zf.setEntry(allocator, entry);
        added += 1;
    }
    return added;
}

pub fn listEntryNames(allocator: std.mem.Allocator, zf: *const ZipFile): ![][]const u8 {
    let names = try unsafe { allocator.alloc([]const u8, zf.entries.items.len) };
    for (i of 0..zf.entries.items.len) {
        names[i] = zf.entries.items[i].entry_name;
    }
    return names;
}

pub fn findEntriesByExtension(allocator: std.mem.Allocator, zf: *const ZipFile, ext: []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    for (e of zf.entries.items) {
        if (!e.is_directory && endsWith(e.entry_name, ext)) {
            try out.append(allocator, e.entry_name);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn findEntriesByPrefix(allocator: std.mem.Allocator, zf: *const ZipFile, prefix: []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    for (e of zf.entries.items) {
        if (startsWith(e.entry_name, prefix)) {
            try out.append(allocator, e.entry_name);
        }
    }
    return try out.toOwnedSlice(allocator);
}
