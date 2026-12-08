// Type definitions for CP

import { strEq } from "cap:ascii";
import { MAX_CHUNK_SIZE, FormDataError, isValidMimeType, normalizeMimeType, LineEndings, BlobOptions, FileOptions, BlobPartKind, BlobPart, Blob, File, isBlobTag, isFileTag } from "./blob.cp";
import { FileFromPathOptions, FileFromPath, fileFromPathSync, fileFromPath } from "./file_from_path.cp";
export enum FormDataValueKind {
    Text,
    FileVal
}

export class FormDataValue {
    kind: FormDataValueKind,
    text: []u8,
    file: File,
    fn fromText(alloc: std.mem.Allocator, s: string): !FormDataValue;
    fn fromFile(alloc: std.mem.Allocator, f: File): !FormDataValue;
    fn isString(): bool;
    fn isFile(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FormDataEntryView {
    name: string,
    value: &FormDataValue,
}

export class FieldBucket {
    name: []u8,
    values: std.ArrayListUnmanaged(FormDataValue),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FormData {
    buckets: std.ArrayListUnmanaged(FieldBucket),
    fn init(): FormData;
    fn toStringTag(): string;
    fn findBucketIndex(name: string): usize?;
    fn setEntry(_: auto, alloc: std.mem.Allocator, name: string, val: FormDataValue, append_mode: bool): !void;
    fn append(_: auto, alloc: std.mem.Allocator, name: string, value: string): !void;
    fn appendBlob(_: auto, alloc: std.mem.Allocator, name: string, blob: Blob, filename_opt: string?): !void;
    fn appendFile(_: auto, alloc: std.mem.Allocator, name: string, file: File, filename_opt: string?): !void;
    fn set(_: auto, alloc: std.mem.Allocator, name: string, value: string): !void;
    fn setBlob(_: auto, alloc: std.mem.Allocator, name: string, blob: Blob, filename_opt: string?): !void;
    fn setFile(_: auto, alloc: std.mem.Allocator, name: string, file: File, filename_opt: string?): !void;
    fn get(_: auto, name: string): (&FormDataValue)?;
    fn getAll(name: string): &[]FormDataValue;
    fn has(name: string): bool;
    fn delete(_: auto, alloc: std.mem.Allocator, name: string);
    fn keys(alloc: std.mem.Allocator): ![]string;
    fn entries(_: auto, alloc: std.mem.Allocator): ![]FormDataEntryView;
    fn values(_: auto, alloc: std.mem.Allocator): ![]&FormDataValue;
    fn forEach(_: auto, callback: &(&FormDataValue, string) => void);
    fn fieldCount(): usize;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn entryCount(): usize;
    fn encodeMultipart(alloc: std.mem.Allocator, boundary: string): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn appendEscapedHeaderValue(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: string): !void;
export fn contentTypeHeader(alloc: std.mem.Allocator, boundary: string): ![]u8;
export fn parseBoundary(content_type: string): string?;
export fn computeMultipartLength(fd: FormData, boundary: string): usize;
export fn escapedHeaderLen(s: string): usize;
