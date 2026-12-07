// Type definitions for CP

import { sha256Raw } from "cap:crypto";
import { Glob } from "cap:glob";
import { byPath } from "cap:mime";
import { hexCharLower } from "cap:ascii";
export class FileEntry {
    rel_path: []u8,
    full_canonical_path: []u8,
    allocator: std.mem.Allocator,
    fn deinit();
}

export enum CompressionMethod {
    deflate,
    zstd
}

export class Metadata {
    hash: [32]u8,
    last_modified: u64?,
    created: u64?,
    mimetype: &[]u8,
    fn init(hash: [32]u8, last_modified: u64?, created: u64?, mimetype: &[]u8): Metadata;
    fn sha256Hash(): [32]u8;
    fn sha256Hex(): [64]u8;
    fn lastModified(): u64?;
    fn createdTime(): u64?;
    fn mimeType(): &[]u8;
}

export class EmbeddedFile {
    data: &[]u8,
    metadata: Metadata,
    owned_data: bool,
    allocator: std.mem.Allocator?,
    fn fromStatic(data: &[]u8, metadata: Metadata): EmbeddedFile;
    fn fromBytes(data: &[]u8, path_hint: &[]u8, last_modified: u64?, created: u64?): EmbeddedFile;
    fn deinit(_: auto);
}

export class EmbeddedCompressedFile {
    data: &[]u8,
    algo: CompressionMethod,
    metadata: Metadata,
    fn contentEncoding(): &[]u8;
}

export class PathMatcher {
    includes: &[]&[]u8,
    excludes: &[]&[]u8,
    fn init(includes: &[]&[]u8, excludes: &[]&[]u8): PathMatcher;
    fn isPathIncluded(path: &[]u8): bool;
}

export fn normalizeRelPath(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;
export fn parseSourceDateEpoch(raw: (&[]u8)?): u64?;
export fn readFileFromFs(alloc: std.mem.Allocator, file_path: &[]u8, source_date_epoch: u64?): !EmbeddedFile;
export fn compareFileEntry(_: void, a: FileEntry, b: FileEntry): bool;
export fn getFiles(alloc: std.mem.Allocator, folder_path: &[]u8, matcher: PathMatcher): ![]FileEntry;
export fn freeFileEntries(alloc: std.mem.Allocator, entries: []FileEntry);
