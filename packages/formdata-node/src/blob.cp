import { toLowerByte, strEq } from "cap:ascii";
import { exists, readFileSync, statSize } from "cap:fs";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const MAX_CHUNK_SIZE: usize = 65536;

pub const FormDataError = error{
    InvalidArgument,
    NotBlob,
    NotReadableError,
    FileNotFound,
    OutOfMemory,
};

/// Validates MIME type per WHATWG File API: all bytes must be in 0x20..=0x7E.
pub fn isValidMimeType(mime: string): bool {
    for (i of 0..mime.len) {
        if (mime[i] < 0x20 || mime[i] > 0x7E) {
            return false;
        }
    }
    return true;
}

/// Normalizes MIME type to ASCII lowercase, returning empty string if invalid.
pub fn normalizeMimeType(alloc: std.mem.Allocator, mime: string): ![]u8 {
    if (!isValidMimeType(mime) || mime.len == 0) {
        return unsafe { alloc.alloc(u8, 0) };
    }
    let out = try unsafe { alloc.alloc(u8, mime.len) };
    for (i of 0..mime.len) {
        out[i] = toLowerByte(mime[i]);
    }
    return out;
}

pub enum LineEndings {
    Transparent,
    Native,
}

pub struct BlobOptions {
    pub mime_type: string = "",
    pub endings: LineEndings = LineEndings.Transparent,
}

pub struct FileOptions {
    pub mime_type: string = "",
    pub last_modified: i64 = 0,
}

pub struct FileBacking {
    pub path: []u8,
    pub start: usize,
    pub size: usize,
    pub last_modified: i64,
    pub expected_file_size: i32,
}

pub enum BlobPartKind {
    Bytes,
    FileRef,
}

pub struct BlobPart {
    pub kind: BlobPartKind,
    pub bytes: []u8,
    pub file_ref: FileBacking,

    pub static fn fromBytes(alloc: std.mem.Allocator, data: []const u8): !BlobPart {
        return BlobPart{
            kind: BlobPartKind.Bytes,
            bytes: try unsafe { alloc.dupe(u8, data) },
            file_ref: FileBacking{ path: "", start: 0, size: 0, last_modified: 0, expected_file_size: 0 },
        };
    }

    pub static fn fromFileBacking(alloc: std.mem.Allocator, path: string, start: usize, size: usize, last_modified: i64, expected_file_size: i32): !BlobPart {
        return BlobPart{
            kind: BlobPartKind.FileRef,
            bytes: "",
            file_ref: FileBacking{
                path: try unsafe { alloc.dupe(u8, path) },
                start: start,
                size: size,
                last_modified: last_modified,
                expected_file_size: expected_file_size,
            },
        };
    }

    pub fn byteLen(): usize {
        if (_.kind == BlobPartKind.Bytes) { return _.bytes.len; }
        return _.file_ref.size;
    }

    pub fn clone(alloc: std.mem.Allocator): !BlobPart {
        if (_.kind == BlobPartKind.Bytes) {
            return BlobPart.fromBytes(alloc, _.bytes);
        }
        return BlobPart.fromFileBacking(alloc, _.file_ref.path, _.file_ref.start, _.file_ref.size, _.file_ref.last_modified, _.file_ref.expected_file_size);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == BlobPartKind.Bytes) {
            if (_.bytes.len > 0) { unsafe { alloc.free(_.bytes); } }
        } else {
            if (_.file_ref.path.len > 0) { unsafe { alloc.free(_.file_ref.path); } }
        }
    }
}

pub struct BlobChunk {
    pub data: []u8,
}

pub struct Blob {
    pub parts: std.ArrayListUnmanaged(BlobPart),
    pub mime_type: []u8,
    pub total_size: usize,

    pub static fn empty(alloc: std.mem.Allocator): !Blob {
        return Blob{
            parts: .empty,
            mime_type: try unsafe { alloc.alloc(u8, 0) },
            total_size: 0,
        };
    }

    pub static fn fromSlices(alloc: std.mem.Allocator, slices: []const []const u8, opts: BlobOptions): !Blob {
        let parts = ManagedVec<BlobPart>.init(alloc);
        let total: usize = 0;
        for (i of 0..slices.len) {
            const p = try BlobPart.fromBytes(alloc, slices[i]);
            total += p.byteLen();
            try parts.push(p);
        }
        return Blob{
            parts: parts,
            mime_type: try normalizeMimeType(alloc, opts.mime_type),
            total_size: total,
        };
    }

    pub static fn fromString(alloc: std.mem.Allocator, text_val: string, opts: BlobOptions): !Blob {
        const one: [1][]const u8 = [text_val];
        return Blob.fromSlices(alloc, &one, opts);
    }

    pub static fn fromParts(alloc: std.mem.Allocator, raw_parts: []const BlobPart, opts: BlobOptions): !Blob {
        let parts = ManagedVec<BlobPart>.init(alloc);
        let total: usize = 0;
        for (i of 0..raw_parts.len) {
            const cloned = try raw_parts[i].clone(alloc);
            total += cloned.byteLen();
            try parts.push(cloned);
        }
        return Blob{
            parts: parts,
            mime_type: try normalizeMimeType(alloc, opts.mime_type),
            total_size: total,
        };
    }

    pub fn size(): usize { return _.total_size; }
    pub fn contentType(): string { return _.mime_type; }
    pub fn toStringTag(): string { return "Blob"; }

    /// Creates a new Blob containing bytes in `[start, end)` with negative offset support.
    pub fn slice(alloc: std.mem.Allocator, start_opt: i64?, end_opt: i64?, content_type: string): !Blob {
        const blob_size: i64 = @intCast(_.total_size);
        const raw_start = start_opt orelse 0;
        const raw_end = end_opt orelse blob_size;

        let rel_start: usize = if (raw_start < 0) @intCast(@max(blob_size + raw_start, 0)) else @intCast(@min(raw_start, blob_size));
        let rel_end: usize = if (raw_end < 0) @intCast(@max(blob_size + raw_end, 0)) else @intCast(@min(raw_end, blob_size));
        const span: usize = if (rel_end > rel_start) rel_end - rel_start else 0;

        let out_parts = ManagedVec<BlobPart>.init(alloc);
        let added: usize = 0;
        for (i of 0.._.parts.items.len) {
            if (added >= span) { break; }
            const part = _.parts.items[i];
            const psize = part.byteLen();
            if (rel_start > 0 && psize <= rel_start) {
                rel_start -= psize;
                rel_end -= psize;
            } else {
                const take_end = @min(psize, rel_end);
                const take_len = if (take_end > rel_start) take_end - rel_start else 0;
                if (take_len > 0) {
                    if (part.kind == BlobPartKind.Bytes) {
                        try out_parts.push(try BlobPart.fromBytes(alloc, part.bytes[rel_start..take_end]));
                    } else {
                        try out_parts.push(try BlobPart.fromFileBacking(
                            alloc,
                            part.file_ref.path,
                            part.file_ref.start + rel_start,
                            take_len,
                            part.file_ref.last_modified,
                            part.file_ref.expected_file_size,
                        ));
                    }
                    added += take_len;
                }
                rel_end = if (rel_end > psize) rel_end - psize else 0;
                rel_start = 0;
            }
        }
        return Blob{
            parts: out_parts,
            mime_type: try normalizeMimeType(alloc, content_type),
            total_size: added,
        };
    }

    /// Reads all Blob parts into a contiguous byte buffer (equivalent to `Blob#arrayBuffer()`).
    pub fn arrayBuffer(alloc: std.mem.Allocator): ![]u8 {
        let out = try unsafe { alloc.alloc(u8, _.total_size) };
        let offset: usize = 0;
        for (i of 0.._.parts.items.len) {
            const part = _.parts.items[i];
            if (part.kind == BlobPartKind.Bytes) {
                @memcpy(out[offset..(offset + part.bytes.len)], part.bytes);
                offset += part.bytes.len;
            } else {
                const fb = part.file_ref;
                if (!exists(fb.path)) {
                    unsafe { alloc.free(out); }
                    return FormDataError.NotReadableError;
                }
                const cur_size = statSize(fb.path);
                if (fb.expected_file_size >= 0 && cur_size != fb.expected_file_size) {
                    unsafe { alloc.free(out); }
                    return FormDataError.NotReadableError;
                }
                const raw = readFileSync(fb.path);
                const end_pos = @min(fb.start + fb.size, raw.len);
                const start_pos = @min(fb.start, end_pos);
                const chunk = raw[start_pos..end_pos];
                @memcpy(out[offset..(offset + chunk.len)], chunk);
                offset += chunk.len;
            }
        }
        return out;
    }

    /// Returns the UTF-8 string contents of the Blob (equivalent to `Blob#text()`).
    pub fn text(alloc: std.mem.Allocator): ![]u8 {
        return _.arrayBuffer(alloc);
    }

    /// Splits the Blob payload into chunks of at most `chunk_size` bytes (default 64KiB).
    pub fn streamChunks(alloc: std.mem.Allocator, chunk_size: usize): ![][]u8 {
        const raw = try _.arrayBuffer(alloc);
        defer { unsafe { alloc.free(raw); } }
        const step = if (chunk_size == 0) MAX_CHUNK_SIZE else chunk_size;
        let list: std.ArrayListUnmanaged([]u8) = .empty;
        let offset: usize = 0;
        while (offset < raw.len) {
            const end_pos = @min(offset + step, raw.len);
            try list.append(alloc, try unsafe { alloc.dupe(u8, raw[offset..end_pos]) });
            offset = end_pos;
        }
        return list.toOwnedSlice(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Blob {
        return Blob.fromParts(alloc, _.parts.items, BlobOptions{ mime_type: _.mime_type });
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.parts.items.len) {
            _.parts.items[i].deinit(alloc);
        }
        _.parts.deinit(alloc);
        if (_.mime_type.len > 0) { unsafe { alloc.free(_.mime_type); } }
    }
}

pub struct File {
    pub blob: Blob,
    pub name: []u8,
    pub last_modified: i64,

    pub static fn fromSlices(alloc: std.mem.Allocator, slices: []const []const u8, file_name: string, opts: FileOptions): !File {
        const b = try Blob.fromSlices(alloc, slices, BlobOptions{ mime_type: opts.mime_type });
        return File{
            blob: b,
            name: try unsafe { alloc.dupe(u8, file_name) },
            last_modified: opts.last_modified,
        };
    }

    pub static fn fromString(alloc: std.mem.Allocator, content: string, file_name: string, opts: FileOptions): !File {
        const one: [1][]const u8 = [content];
        return File.fromSlices(alloc, &one, file_name, opts);
    }

    pub static fn fromBlob(alloc: std.mem.Allocator, src: Blob, file_name: string, opts: FileOptions): !File {
        const mime = if (opts.mime_type.len > 0) opts.mime_type else src.mime_type;
        const cloned = try Blob.fromParts(alloc, src.parts.items, BlobOptions{ mime_type: mime });
        return File{
            blob: cloned,
            name: try unsafe { alloc.dupe(u8, file_name) },
            last_modified: opts.last_modified,
        };
    }

    pub fn size(): usize { return _.blob.size(); }
    pub fn contentType(): string { return _.blob.contentType(); }
    pub fn webkitRelativePath(): string { return ""; }
    pub fn toStringTag(): string { return "File"; }

    pub fn slice(alloc: std.mem.Allocator, start_opt: i64?, end_opt: i64?, content_type: string): !Blob {
        return _.blob.slice(alloc, start_opt, end_opt, content_type);
    }

    pub fn arrayBuffer(alloc: std.mem.Allocator): ![]u8 { return _.blob.arrayBuffer(alloc); }
    pub fn text(alloc: std.mem.Allocator): ![]u8 { return _.blob.text(alloc); }
    pub fn streamChunks(alloc: std.mem.Allocator, chunk_size: usize): ![][]u8 { return _.blob.streamChunks(alloc, chunk_size); }

    pub fn clone(alloc: std.mem.Allocator): !File {
        return File{
            blob: try _.blob.clone(alloc),
            name: try unsafe { alloc.dupe(u8, _.name) },
            last_modified: _.last_modified,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.blob.deinit(alloc);
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } }
    }
}

pub fn isBlobTag(tag: string): bool {
    return strEq(tag, "Blob") || strEq(tag, "File");
}

pub fn isFileTag(tag: string): bool {
    return strEq(tag, "File");
}
