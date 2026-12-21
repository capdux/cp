// FileProcessor, worker hashing/extraction, FileSystemChangeAggregator, and getPluginChanges
// for metro-file-map@0.88.1 (ports of FileProcessor.js, worker.js, FileSystemChangeAggregator.js, getPluginChanges.js).

const std = @import("std");
import { sha1 } from "cap:crypto";
import {
    FileMetaData,
    FileEntry,
    ChangeEventType,
    RawFileChange,
    isExcludedFromWorker,
} from "./constants.cp";
import { basenamePosix, sortStrings } from "./pathUtils.cp";

pub struct FileProcessorOptions {
    pub compute_sha1: bool = false,
    pub compute_dependencies: bool = true,
    pub enable_haste_packages: bool = true,
    pub max_workers: usize = 4,
}

pub struct ProcessedFileResult {
    pub sha1: ([]u8)? = null;
    pub haste_id: ([]u8)? = null;
    pub dependencies: ([]u8)? = null;
    pub bytes_read: usize = 0;
}

/// Extract `@providesModule <Name>` docblock tag or `package.json` `"name"` field.
pub fn extractHasteIdFromContent(
    allocator: std.mem.Allocator,
    file_path: []const u8,
    content: []const u8,
): ([]u8)?! {
    const base = basenamePosix(file_path);
    if (std.mem.eql(u8, base, "package.json")) {
        // Scan for `"name"` : `"..."`
        if (idx := std.mem.indexOf(u8, content, "\"name\"")) {
            let i = idx + 6;
            while (i < content.len && (content[i] == ' ' || content[i] == '\t' || content[i] == ':' || content[i] == '\n' || content[i] == '\r')) : (i += 1) {}
            if (i < content.len && content[i] == '"') {
                const start = i + 1;
                let end = start;
                while (end < content.len && content[end] != '"') : (end += 1) {}
                if (end > start && end < content.len) {
                    return try unsafe { allocator.dupe(u8, content[start..end]) };
                }
            }
        }
        return null;
    }

    if (isExcludedFromWorker(file_path)) return null;

    // Look for `@providesModule` in leading docblock (first 4096 bytes)
    const scan_len = @min(content.len, @as(usize, 4096));
    const head = content[0..scan_len];
    if (idx := std.mem.indexOf(u8, head, "@providesModule")) {
        let i = idx + 15;
        while (i < head.len && (head[i] == ' ' || head[i] == '\t')) : (i += 1) {}
        const start = i;
        while (i < head.len && head[i] != ' ' && head[i] != '\t' && head[i] != '\n' && head[i] != '\r' && head[i] != '*') : (i += 1) {}
        if (i > start) {
            return try unsafe { allocator.dupe(u8, head[start..i]) };
        }
    }
    return null;
}

/// Compute SHA-1 hex digest of raw bytes using `cap:crypto`.
pub fn computeContentSha1(allocator: std.mem.Allocator, content: []const u8): ([]u8)! {
    const digest = sha1(content);
    return unsafe { allocator.dupe(u8, digest) };
}

/// Extract `require("...")` and `import ... from "..."` module specifiers into a NUL-delimited string.
pub fn extractDependenciesPacked(allocator: std.mem.Allocator, content: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let seen = std.StringHashMap(bool).init(allocator);
    defer seen.deinit();

    let i: usize = 0;
    while (i < content.len) {
        const c = content[i];
        if (c == '/' && i + 1 < content.len && content[i + 1] == '/') {
            while (i < content.len && content[i] != '\n') : (i += 1) {}
            continue;
        }
        if (c == '/' && i + 1 < content.len && content[i + 1] == '*') {
            i += 2;
            while (i + 1 < content.len && !(content[i] == '*' && content[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < content.len) i += 2;
            continue;
        }

        let matched_kw_len: usize = 0;
        if (std.mem.startsWith(u8, content[i..], "require(")) {
            matched_kw_len = 8;
        } else if (std.mem.startsWith(u8, content[i..], "require.resolve(")) {
            matched_kw_len = 16;
        } else if (std.mem.startsWith(u8, content[i..], "import(")) {
            matched_kw_len = 7;
        } else if (std.mem.startsWith(u8, content[i..], " from ")) {
            matched_kw_len = 6;
        }

        if (matched_kw_len > 0) {
            let j = i + matched_kw_len;
            while (j < content.len && (content[j] == ' ' || content[j] == '\t' || content[j] == '\n' || content[j] == '\r')) : (j += 1) {}
            if (j < content.len && (content[j] == '"' || content[j] == '\'')) {
                const q = content[j];
                const start = j + 1;
                let end = start;
                while (end < content.len && content[end] != q && content[end] != '\n') : (end += 1) {}
                if (end < content.len && content[end] == q && end > start) {
                    const dep = content[start..end];
                    if (!seen.contains(dep)) {
                        try seen.put(dep, true);
                        if (out.items.len > 0) try out.append(allocator, 0);
                        try out.appendSlice(allocator, dep);
                    }
                    i = end + 1;
                    continue;
                }
            }
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

pub struct FileProcessor {
    pub options: FileProcessorOptions = FileProcessorOptions{},
    pub files_processed: usize = 0;

    pub static fn init(options: FileProcessorOptions): FileProcessor {
        return FileProcessor{ options: options };
    }

    /// Process a single file from in-memory bytes (for unit testing or pre-read buffers).
    pub fn processContent(
        *_,
        allocator: std.mem.Allocator,
        file_path: []const u8,
        content: []const u8,
    ): ProcessedFileResult! {
        _.files_processed += 1;
        let res = ProcessedFileResult{ bytes_read: content.len };
        if (_.options.compute_sha1) {
            res.sha1 = try computeContentSha1(allocator, content);
        }
        if (_.options.enable_haste_packages) {
            res.haste_id = try extractHasteIdFromContent(allocator, file_path, content);
        }
        if (_.options.compute_dependencies && !isExcludedFromWorker(file_path)) {
            const packed_deps = try extractDependenciesPacked(allocator, content);
            if (packed_deps.len > 0) {
                res.dependencies = packed_deps;
            } else {
                unsafe { allocator.free(packed_deps); }
            }
        }
        return res;
    }

    /// Process a file from disk by absolute path.
    pub fn processFileOnDisk(
        *_,
        allocator: std.mem.Allocator,
        abs_path: []const u8,
    ): ProcessedFileResult! {
        const io = std.Io.Threaded.global_single_threaded.io();
        const content = try std.Io.Dir.readFileAlloc(.cwd(), io, abs_path, allocator, @enumFromInt(16 * 1024 * 1024));
        defer { unsafe { allocator.free(content); } }
        return _.processContent(allocator, abs_path, content);
    }
}

/// Coalesces sequences of raw filesystem events (add/change/delete) per path
/// into a minimal normalized change set (exact port of `FileSystemChangeAggregator.js`).
pub struct FileSystemChangeAggregator {
    pub allocator: std.mem.Allocator = undefined;
    pub changes: std.StringHashMap(RawFileChange) = undefined;

    pub static fn init(allocator: std.mem.Allocator): FileSystemChangeAggregator {
        return FileSystemChangeAggregator{
            allocator: allocator,
            changes: std.StringHashMap(RawFileChange).init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.changes.deinit();
    }

    pub fn addEvent(*_, change: RawFileChange)! {
        if (prev_ptr := _.changes.getPtr(change.relative_path)) {
            const prev_evt = prev_ptr.event;
            switch (prev_evt) {
                ChangeEventType.Add => {
                    switch (change.event) {
                        ChangeEventType.Delete => {
                            * = _.changes.remove(change.relative_path);
                        },
                        ChangeEventType.Change, ChangeEventType.Add => {
                            prev_ptr.mtime = change.mtime;
                            prev_ptr.size = change.size;
                            prev_ptr.is_symlink = change.is_symlink;
                            prev_ptr.symlink_target = change.symlink_target;
                        },
                    }
                },
                ChangeEventType.Change => {
                    prev_ptr.* = change;
                },
                ChangeEventType.Delete => {
                    switch (change.event) {
                        ChangeEventType.Add, ChangeEventType.Change => {
                            prev_ptr.* = RawFileChange{
                                event: ChangeEventType.Change,
                                relative_path: change.relative_path,
                                mtime: change.mtime,
                                size: change.size,
                                is_symlink: change.is_symlink,
                                symlink_target: change.symlink_target,
                            };
                        },
                        ChangeEventType.Delete => {},
                    }
                },
            }
        } else {
            try _.changes.put(change.relative_path, change);
        }
    }

    pub fn flush(*_, allocator: std.mem.Allocator): ([]RawFileChange)! {
        let out = std.ArrayList(RawFileChange).empty;
        errdefer out.deinit(allocator);
        let it = _.changes.valueIterator();
        while (v := it.next()) {
            try out.append(allocator, v.*);
        }
        _.changes.clearRetainingCapacity();
        return out.toOwnedSlice(allocator);
    }

    pub fn count(): usize {
        return _.changes.count();
    }
}

pub struct PluginChangeSummary {
    pub added_count: usize = 0;
    pub modified_count: usize = 0;
    pub removed_count: usize = 0;
}

/// Summarize plugin-visible changes from added/modified/removed path slices (port of `getPluginChanges.js`).
pub fn getPluginChanges(
    added: []const FileEntry,
    modified: []const FileEntry,
    removed: []const []const u8,
): PluginChangeSummary {
    return PluginChangeSummary{
        added_count: added.len,
        modified_count: modified.len,
        removed_count: removed.len,
    };
}
