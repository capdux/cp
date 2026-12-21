const std = @import("std");
import { isSafeExtractPath, normalizeSafeEntryPath } from "./parse_helpers.cp";
import { EntryType, OpenOptions, openBuffer, UnzipperError } from "./directory.cp";

pub struct ExtractOptions {
    pub password: ([]const u8)? = null,
    pub verify_crc: bool = true,
    pub crx: bool = false,
    pub overwrite: bool = true,
    pub filter_prefix: ([]const u8)? = null,
}

pub struct ExtractedFile {
    pub path: []u8,
    pub entry_type: EntryType,
    pub content: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.content); }
    }
}

pub struct ExtractResult {
    pub files: std.ArrayList(ExtractedFile) = .empty,
    pub skipped_unsafe: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.files.items.len) : (i += 1) {
            _.files.items[i].deinit(allocator);
        }
        _.files.deinit(allocator);
    }
}

pub fn normalizeEntrySlashes(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, raw_path.len) };
    let i: usize = 0;
    while (i < raw_path.len) : (i += 1) {
        out[i] = if (raw_path[i] == '\\') '/' else raw_path[i];
    }
    return out;
}

pub fn extractToMemory(allocator: std.mem.Allocator, archive: []const u8, options: ExtractOptions): !ExtractResult {
    let dir = try openBuffer(allocator, archive, OpenOptions{ crx: options.crx, verify_crc: options.verify_crc });
    defer dir.deinit(allocator);

    let res = ExtractResult{};
    errdefer res.deinit(allocator);

    let i: usize = 0;
    while (i < dir.files.items.len) : (i += 1) {
        const entry = dir.files.items[i];
        const norm = try normalizeEntrySlashes(allocator, entry.path);
        defer { unsafe { allocator.free(norm); } }

        if (!isSafeExtractPath(norm)) {
            res.skipped_unsafe += 1;
            continue;
        }

        if (prefix := options.filter_prefix) {
            if (prefix.len > 0 && !std.mem.startsWith(u8, norm, prefix)) {
                continue;
            }
        }

        const clean_slice = normalizeSafeEntryPath(norm) ?? norm;
        const owned_path = try unsafe { allocator.dupe(u8, clean_slice) };
        errdefer { unsafe { allocator.free(owned_path); } }

        if (entry.entry_type == EntryType.Directory) {
            try res.files.append(allocator, ExtractedFile{
                path: owned_path,
                entry_type: EntryType.Directory,
                content: try unsafe { allocator.alloc(u8, 0) },
            });
            continue;
        }

        const content = try entry.buffer(allocator, archive, options.password, options.verify_crc);
        errdefer { unsafe { allocator.free(content); } }
        try res.files.append(allocator, ExtractedFile{
            path: owned_path,
            entry_type: entry.entry_type,
            content: content,
        });
    }
    return res;
}

pub fn extractToDir(allocator: std.mem.Allocator, archive: []const u8, dest_dir: []const u8, options: ExtractOptions): !usize {
    let mem_res = try extractToMemory(allocator, archive, options);
    defer mem_res.deinit(allocator);

    try std.fs.cwd().makePath(dest_dir);
    let written: usize = 0;
    let i: usize = 0;
    while (i < mem_res.files.items.len) : (i += 1) {
        const f = mem_res.files.items[i];
        const parts: [2][]const u8 = [ dest_dir, f.path ];
        const full_path = try std.fs.path.join(allocator, &parts);
        defer { unsafe { allocator.free(full_path); } }

        if (f.entry_type == EntryType.Directory) {
            try std.fs.cwd().makePath(full_path);
            continue;
        }
        if (parent := std.fs.path.dirname(full_path)) {
            try std.fs.cwd().makePath(parent);
        }
        let file = try std.fs.cwd().createFile(full_path, .{ truncate: options.overwrite });
        defer file.close();
        try file.writeAll(f.content);
        written += 1;
    }
    return written;
}
