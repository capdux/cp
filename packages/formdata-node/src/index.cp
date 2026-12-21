// Source: npm/formdata-node@6.0.3 (https://github.com/octet-stream/form-data, MIT) | Upstream LOC: 970 -> CP LOC: 859 (88.6%)

import { strEq } from "cap:ascii";
import {
    MAX_CHUNK_SIZE,
    FormDataError,
    isValidMimeType,
    normalizeMimeType,
    LineEndings,
    BlobOptions,
    FileOptions,
    BlobPartKind,
    BlobPart,
    Blob,
    File,
    isBlobTag,
    isFileTag,
} from "./blob.cp";
import {
    FileFromPathOptions,
    FileFromPath,
    fileFromPathSync,
    fileFromPath,
} from "./file_from_path.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub {
    MAX_CHUNK_SIZE,
    FormDataError,
    isValidMimeType,
    normalizeMimeType,
    LineEndings,
    BlobOptions,
    FileOptions,
    BlobPartKind,
    BlobPart,
    Blob,
    File,
    isBlobTag,
    isFileTag,
    FileFromPathOptions,
    FileFromPath,
    fileFromPathSync,
    fileFromPath,
};

pub enum FormDataValueKind {
    Text,
    FileVal,
}

pub struct FormDataValue {
    pub kind: FormDataValueKind,
    pub text: []u8,
    pub file: File,

    pub static fn fromText(alloc: std.mem.Allocator, s: string): !FormDataValue {
        return FormDataValue{
            kind: FormDataValueKind.Text,
            text: try unsafe { alloc.dupe(u8, s) },
            file: File{ blob: try Blob.empty(alloc), name: "", last_modified: 0 },
        };
    }

    pub static fn fromFile(alloc: std.mem.Allocator, f: File): !FormDataValue {
        return FormDataValue{
            kind: FormDataValueKind.FileVal,
            text: "",
            file: try f.clone(alloc),
        };
    }

    pub fn isString(): bool { return _.kind == FormDataValueKind.Text; }
    pub fn isFile(): bool { return _.kind == FormDataValueKind.FileVal; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == FormDataValueKind.Text) {
            if (_.text.len > 0) { unsafe { alloc.free(_.text); } }
            _.file.deinit(alloc);
        } else {
            _.file.deinit(alloc);
        }
    }
}

pub struct FormDataEntryView {
    pub name: string,
    pub value: *const FormDataValue,
}

struct FieldBucket {
    name: []u8,
    values: std.ArrayListUnmanaged(FormDataValue),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } }
        for (i of 0.._.values.items.len) {
            _.values.items[i].deinit(alloc);
        }
        _.values.deinit(alloc);
    }
}

/// Spec-compliant `FormData` container supporting string, `Blob`, and `File` entries,
/// insertion-ordered iteration, and RFC 7578 `multipart/form-data` serialization.
pub struct FormData {
    buckets: std.ArrayListUnmanaged(FieldBucket),

    pub static fn init(): FormData {
        return FormData{ buckets: .empty };
    }

    pub fn toStringTag(): string { return "FormData"; }

    fn findBucketIndex(name: string): usize? {
        for (i of 0.._.buckets.items.len) {
            if (strEq(_.buckets.items[i].name, name)) {
                return @intCast(i);
            }
        }
        return null;
    }

    fn setEntry(*_, alloc: std.mem.Allocator, name: string, val: FormDataValue, append_mode: bool): !void {
        if (idx := _.findBucketIndex(name)) {
            if (!append_mode) {
                for (i of 0.._.buckets.items[idx].values.items.len) {
                    _.buckets.items[idx].values.items[i].deinit(alloc);
                }
                _.buckets.items[idx].values.clearRetainingCapacity();
            }
            try _.buckets.items[idx].values.append(alloc, val);
            return;
        }
        let bucket_vals = ManagedVec<FormDataValue>.init(alloc);
        try bucket_vals.push(val);
        try _.buckets.append(alloc, FieldBucket{
            name: try unsafe { alloc.dupe(u8, name) },
            values: bucket_vals,
        });
    }

    /// Appends a string value to `name`.
    pub fn append(*_, alloc: std.mem.Allocator, name: string, value: string): !void {
        const v = try FormDataValue.fromText(alloc, value);
        try _.setEntry(alloc, name, v, true);
    }

    /// Appends a `Blob` value to `name`, wrapping it as a `File` (default filename `"blob"`).
    pub fn appendBlob(*_, alloc: std.mem.Allocator, name: string, blob: Blob, filename_opt: string?): !void {
        const fname = filename_opt orelse "blob";
        let f = try File.fromBlob(alloc, blob, fname, FileOptions{ mime_type: blob.contentType() });
        defer f.deinit(alloc);
        const v = try FormDataValue.fromFile(alloc, f);
        try _.setEntry(alloc, name, v, true);
    }

    /// Appends a `File` value to `name`, optionally overriding its filename.
    pub fn appendFile(*_, alloc: std.mem.Allocator, name: string, file: File, filename_opt: string?): !void {
        if (filename_opt != null) {
            let f = try File.fromBlob(alloc, file.blob, filename_opt.?, FileOptions{
                mime_type: file.contentType(),
                last_modified: file.last_modified,
            });
            defer f.deinit(alloc);
            const v = try FormDataValue.fromFile(alloc, f);
            try _.setEntry(alloc, name, v, true);
            return;
        }
        const v = try FormDataValue.fromFile(alloc, file);
        try _.setEntry(alloc, name, v, true);
    }

    /// Replaces all existing values for `name` with a single string value.
    pub fn set(*_, alloc: std.mem.Allocator, name: string, value: string): !void {
        const v = try FormDataValue.fromText(alloc, value);
        try _.setEntry(alloc, name, v, false);
    }

    /// Replaces all existing values for `name` with a single `Blob` (wrapped as `File`).
    pub fn setBlob(*_, alloc: std.mem.Allocator, name: string, blob: Blob, filename_opt: string?): !void {
        const fname = filename_opt orelse "blob";
        let f = try File.fromBlob(alloc, blob, fname, FileOptions{ mime_type: blob.contentType() });
        defer f.deinit(alloc);
        const v = try FormDataValue.fromFile(alloc, f);
        try _.setEntry(alloc, name, v, false);
    }

    /// Replaces all existing values for `name` with a single `File`.
    pub fn setFile(*_, alloc: std.mem.Allocator, name: string, file: File, filename_opt: string?): !void {
        if (filename_opt != null) {
            let f = try File.fromBlob(alloc, file.blob, filename_opt.?, FileOptions{
                mime_type: file.contentType(),
                last_modified: file.last_modified,
            });
            defer f.deinit(alloc);
            const v = try FormDataValue.fromFile(alloc, f);
            try _.setEntry(alloc, name, v, false);
            return;
        }
        const v = try FormDataValue.fromFile(alloc, file);
        try _.setEntry(alloc, name, v, false);
    }

    /// Returns the first value associated with `name`, or `null` if absent.
    pub fn get(*_, name: string): (*const FormDataValue)? {
        const idx = _.findBucketIndex(name) orelse return null;
        if (_.buckets.items[idx].values.items.len == 0) { return null; }
        return &_.buckets.items[idx].values.items[0];
    }

    /// Returns all values associated with `name`.
    pub fn getAll(name: string): []const FormDataValue {
        const idx = _.findBucketIndex(name) orelse return &.{};
        return _.buckets.items[idx].values.items;
    }

    /// Returns true if `name` exists in this FormData.
    pub fn has(name: string): bool {
        return _.findBucketIndex(name) != null;
    }

    /// Deletes a key and all of its associated values.
    pub fn delete(*_, alloc: std.mem.Allocator, name: string) {
        const idx = _.findBucketIndex(name) orelse return;
        let removed = _.buckets.orderedRemove(idx);
        removed.deinit(alloc);
    }

    /// Returns all unique field names in insertion order.
    pub fn keys(alloc: std.mem.Allocator): ![]string {
        let out = try unsafe { alloc.alloc(string, _.buckets.items.len) };
        for (i of 0.._.buckets.items.len) {
            out[i] = _.buckets.items[i].name;
        }
        return out;
    }

    /// Returns all `(name, value)` pairs in insertion order.
    pub fn entries(*_, alloc: std.mem.Allocator): ![]FormDataEntryView {
        let list: std.ArrayListUnmanaged(FormDataEntryView) = .empty;
        for (bi of 0.._.buckets.items.len) {
            const bname = _.buckets.items[bi].name;
            for (vi of 0.._.buckets.items[bi].values.items.len) {
                try list.append(alloc, FormDataEntryView{
                    name: bname,
                    value: &_.buckets.items[bi].values.items[vi],
                });
            }
        }
        return list.toOwnedSlice(alloc);
    }

    /// Returns all value pointers in insertion order (mirrors `FormData#values()`).
    pub fn values(*_, alloc: std.mem.Allocator): ![]*const FormDataValue {
        let list: std.ArrayListUnmanaged(*const FormDataValue) = .empty;
        for (bi of 0.._.buckets.items.len) {
            for (vi of 0.._.buckets.items[bi].values.items.len) {
                try list.append(alloc, &_.buckets.items[bi].values.items[vi]);
            }
        }
        return list.toOwnedSlice(alloc);
    }

    /// Invokes `callback(value, name)` for every entry in insertion order (mirrors `FormData#forEach()`).
    pub fn forEach(*_, callback: *const fn (*const FormDataValue, string) void) {
        for (bi of 0.._.buckets.items.len) {
            const bname = _.buckets.items[bi].name;
            for (vi of 0.._.buckets.items[bi].values.items.len) {
                callback(&_.buckets.items[bi].values.items[vi], bname);
            }
        }
    }

    /// Returns the number of distinct field names.
    pub fn fieldCount(): usize {
        return _.buckets.items.len;
    }

    /// Clears all entries from this FormData instance.
    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.buckets.items.len) {
            _.buckets.items[i].deinit(alloc);
        }
        _.buckets.clearRetainingCapacity();
    }

    /// Returns total number of `(name, value)` entries across all keys.
    pub fn entryCount(): usize {
        let n: usize = 0;
        for (bi of 0.._.buckets.items.len) {
            n += _.buckets.items[bi].values.items.len;
        }
        return n;
    }

    /// Encodes all entries as RFC 7578 `multipart/form-data` using `boundary`.
    pub fn encodeMultipart(alloc: std.mem.Allocator, boundary: string): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        for (bi of 0.._.buckets.items.len) {
            const bname = _.buckets.items[bi].name;
            for (vi of 0.._.buckets.items[bi].values.items.len) {
                const val = _.buckets.items[bi].values.items[vi];
                try out.appendSlice(alloc, "--");
                try out.appendSlice(alloc, boundary);
                try out.appendSlice(alloc, "\r\nContent-Disposition: form-data; name=\"");
                try appendEscapedHeaderValue(alloc, &out, bname);
                try out.append(alloc, '"');
                if (val.kind == FormDataValueKind.FileVal) {
                    try out.appendSlice(alloc, "; filename=\"");
                    try appendEscapedHeaderValue(alloc, &out, val.file.name);
                    try out.append(alloc, '"');
                    const ctype = if (val.file.contentType().len > 0) val.file.contentType() else "application/octet-stream";
                    try out.appendSlice(alloc, "\r\nContent-Type: ");
                    try out.appendSlice(alloc, ctype);
                    try out.appendSlice(alloc, "\r\n\r\n");
                    const payload = try val.file.arrayBuffer(alloc);
                    defer { unsafe { alloc.free(payload); } }
                    try out.appendSlice(alloc, payload);
                    try out.appendSlice(alloc, "\r\n");
                } else {
                    try out.appendSlice(alloc, "\r\n\r\n");
                    try out.appendSlice(alloc, val.text);
                    try out.appendSlice(alloc, "\r\n");
                }
            }
        }
        try out.appendSlice(alloc, "--");
        try out.appendSlice(alloc, boundary);
        try out.appendSlice(alloc, "--\r\n");
        return out.toOwnedSlice(alloc);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.buckets.items.len) {
            _.buckets.items[i].deinit(alloc);
        }
        _.buckets.deinit(alloc);
    }
}

fn appendEscapedHeaderValue(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    for (i of 0..s.len) {
        const c = s[i];
        if (c == '\r') { try out.*.appendSlice(alloc, "%0D"); }
        else if (c == '\n') { try out.*.appendSlice(alloc, "%0A"); }
        else if (c == '"') { try out.*.appendSlice(alloc, "%22"); }
        else { try out.*.append(alloc, c); }
    }
}

pub fn contentTypeHeader(alloc: std.mem.Allocator, boundary: string): ![]u8 {
    const prefix = "multipart/form-data; boundary=";
    let out = try unsafe { alloc.alloc(u8, prefix.len + boundary.len) };
    @memcpy(out[0..prefix.len], prefix);
    @memcpy(out[prefix.len..out.len], boundary);
    return out;
}

/// Extracts the `boundary` parameter value from a `Content-Type: multipart/form-data; boundary=...` header.
pub fn parseBoundary(content_type: string): string? {
    const marker = "boundary=";
    const pos = std.mem.indexOf(u8, content_type, marker) orelse return null;
    let rest = content_type[(pos + marker.len)..content_type.len];
    if (rest.len == 0) { return null; }
    if (rest[0] == '"') {
        rest = rest[1..rest.len];
        const end_q = std.mem.indexOfScalar(u8, rest, '"') orelse rest.len;
        return rest[0..end_q];
    }
    let end: usize = 0;
    while (end < rest.len && rest[end] != ';' && rest[end] != ' ' && rest[end] != '\r' && rest[end] != '\n') {
        end += 1;
    }
    if (end == 0) { return null; }
    return rest[0..end];
}

/// Computes the exact byte length of the `multipart/form-data` body for `boundary`
/// without allocating the full payload buffer.
pub fn computeMultipartLength(fd: FormData, boundary: string): usize {
    let total: usize = 0;
    for (bi of 0..fd.buckets.items.len) {
        const bname = fd.buckets.items[bi].name;
        for (vi of 0..fd.buckets.items[bi].values.items.len) {
            const val = fd.buckets.items[bi].values.items[vi];
            total += 2 + boundary.len + 40 + escapedHeaderLen(bname) + 1;
            if (val.kind == FormDataValueKind.FileVal) {
                const ctype = if (val.file.contentType().len > 0) val.file.contentType() else "application/octet-stream";
                total += 12 + escapedHeaderLen(val.file.name) + 1;
                total += 16 + ctype.len + 4;
                total += val.file.size() + 2;
            } else {
                total += 4 + val.text.len + 2;
            }
        }
    }
    total += 2 + boundary.len + 4;
    return total;
}

fn escapedHeaderLen(s: string): usize {
    let n: usize = 0;
    for (i of 0..s.len) {
        const c = s[i];
        if (c == '\r' || c == '\n' || c == '"') { n += 3; } else { n += 1; }
    }
    return n;
}
