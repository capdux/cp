import { rfindByte } from "cap:ascii";
import { exists, statSize } from "cap:fs";
import {
    FormDataError,
    Blob,
    BlobPart,
    BlobOptions,
    File,
    FileOptions,
} from "./blob.cp";
const std = @import("std");

pub struct FileFromPathOptions {
    pub filename: string? = null,
    pub mime_type: string = "",
    pub last_modified: i64? = null,
}

fn pathBasename(path: string): string {
    if (slash := rfindByte(path, '/')) {
        return path[(slash + 1)..path.len];
    }
    if (bslash := rfindByte(path, '\\')) {
        return path[(bslash + 1)..path.len];
    }
    return path;
}

/// Lazy file-backed File descriptor mirroring `FileFromPath` in `formdata-node`.
pub struct FileFromPath {
    pub path: []u8,
    pub start: usize,
    pub size: usize,
    pub name: []u8,
    pub last_modified: i64,
    pub expected_file_size: i32,
    pub mime_type: string,

    pub static fn init(alloc: std.mem.Allocator, path: string, size: usize, last_modified: i64, expected_file_size: i32, mime_type: string): !FileFromPath {
        return FileFromPath{
            path: try unsafe { alloc.dupe(u8, path) },
            start: 0,
            size: size,
            name: try unsafe { alloc.dupe(u8, pathBasename(path)) },
            last_modified: last_modified,
            expected_file_size: expected_file_size,
            mime_type: mime_type,
        };
    }

    pub fn slice(alloc: std.mem.Allocator, start: usize, end: usize): !FileFromPath {
        const clamped_start = @min(start, _.size);
        const clamped_end = @min(end, _.size);
        const new_size = if (clamped_end > clamped_start) clamped_end - clamped_start else 0;
        return FileFromPath{
            path: try unsafe { alloc.dupe(u8, _.path) },
            start: _.start + clamped_start,
            size: new_size,
            name: try unsafe { alloc.dupe(u8, _.name) },
            last_modified: _.last_modified,
            expected_file_size: _.expected_file_size,
            mime_type: _.mime_type,
        };
    }

    pub fn toFile(alloc: std.mem.Allocator, filename_override: string?): !File {
        const part = try BlobPart.fromFileBacking(alloc, _.path, _.start, _.size, _.last_modified, _.expected_file_size);
        const one: [1]BlobPart = [part];
        let b = try Blob.fromParts(alloc, &one, BlobOptions{ mime_type: _.mime_type });
        // Free the temporary part's path copy since Blob.fromParts cloned it
        let tmp_part = part;
        tmp_part.deinit(alloc);
        const fname = if (filename_override != null && filename_override.?.len > 0) filename_override.? else _.name;
        return File{
            blob: b,
            name: try unsafe { alloc.dupe(u8, fname) },
            last_modified: _.last_modified,
        };
    }

    pub fn toStringTag(): string { return "File"; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) { unsafe { alloc.free(_.path); } }
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } }
    }
}

/// Synchronously creates a lazy file-backed `File` from a filesystem path.
pub fn fileFromPathSync(alloc: std.mem.Allocator, path: string, opts: FileFromPathOptions): !File {
    if (!exists(path)) {
        return FormDataError.FileNotFound;
    }
    const sz = statSize(path);
    if (sz < 0) {
        return FormDataError.FileNotFound;
    }
    const last_mod = opts.last_modified orelse @as(i64, sz);
    let ffp = try FileFromPath.init(alloc, path, @intCast(sz), last_mod, sz, opts.mime_type);
    defer ffp.deinit(alloc);
    return ffp.toFile(alloc, opts.filename);
}

/// Alias for `fileFromPathSync` matching the `formdata-node/file-from-path` API.
pub fn fileFromPath(alloc: std.mem.Allocator, path: string, opts: FileFromPathOptions): !File {
    return fileFromPathSync(alloc, path, opts);
}
