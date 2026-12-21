// Source: crates.io/rust-embed-utils@8.14.0 (https://pyrossh.dev/repos/rust-embed, MIT) | Upstream LOC: 234 -> CP LOC: 272 (116.2%)
// Utilities for embedded file metadata, SHA-256 hashing, MIME type lookup,
// filesystem scanning, and include/exclude glob path matching.

const std = @import("std");
import { sha256Raw } from "cap:crypto";
import { Glob } from "cap:glob";
import { byPath } from "cap:mime";
import { hexCharLower } from "cap:ascii";

fn guessMime(path: []const u8): []const u8 {
    const raw = byPath(path) ?? "application/octet-stream";
    const semi = std.mem.indexOfScalar(u8, raw, ';') orelse raw.len;
    return raw[0..semi];
}

pub const EmbedUtilsError = error{
    IoFailed,
    OutOfMemory,
    InvalidPath,
};

/// A file entry discovered during directory traversal.
pub struct FileEntry {
    pub rel_path: []u8,
    pub full_canonical_path: []u8,
    allocator: std.mem.Allocator,

    pub fn deinit() {
        unsafe { _.allocator.free(_.rel_path); }
        unsafe { _.allocator.free(_.full_canonical_path); }
    }
}

/// Compression algorithm for `EmbeddedCompressedFile`.
pub enum CompressionMethod {
    deflate,
    zstd,
}

/// Metadata about an embedded file: SHA-256 digest, timestamps, and MIME type.
pub struct Metadata {
    hash: [32]u8,
    last_modified: u64?,
    created: u64?,
    mimetype: []const u8,

    pub static fn init(
        hash: [32]u8,
        last_modified: u64?,
        created: u64?,
        mimetype: []const u8,
    ): Metadata {
        return Metadata{
            .hash = hash,
            .last_modified = last_modified,
            .created = created,
            .mimetype = mimetype,
        };
    }

    /// Returns the 32-byte SHA-256 hash of the embedded file.
    pub fn sha256Hash(): [32]u8 {
        return _.hash;
    }

    /// Formats the 32-byte SHA-256 hash as a 64-byte lowercase hexadecimal string.
    pub fn sha256Hex(): [64]u8 {
        let out: [64]u8 = undefined;
        for (i of 0..32) {
            const b = _.hash[i];
            out[i * 2] = hexCharLower(b >> 4);
            out[i * 2 + 1] = hexCharLower(b & 0x0f);
        }
        return out;
    }

    /// Last modified time in seconds since the UNIX epoch, if available.
    pub fn lastModified(): u64? {
        return _.last_modified;
    }

    /// Creation time in seconds since the UNIX epoch, if available.
    pub fn createdTime(): u64? {
        return _.created;
    }

    /// The MIME type of the file (defaults to `"application/octet-stream"`).
    pub fn mimeType(): []const u8 {
        return _.mimetype;
    }
}

/// A file embedded into the binary (borrowed static bytes or heap-owned bytes).
pub struct EmbeddedFile {
    pub data: []const u8,
    pub metadata: Metadata,
    owned_data: bool,
    allocator: std.mem.Allocator?,

    pub static fn fromStatic(data: []const u8, metadata: Metadata): EmbeddedFile {
        return EmbeddedFile{
            .data = data,
            .metadata = metadata,
            .owned_data = false,
            .allocator = null,
        };
    }

    /// Builds an `EmbeddedFile` from an in-memory byte slice, computing its SHA-256 and MIME type.
    pub static fn fromBytes(
        data: []const u8,
        path_hint: []const u8,
        last_modified: u64?,
        created: u64?,
    ): EmbeddedFile {
        let hash: [32]u8 = undefined;
        sha256Raw(&hash, data);
        const mime = guessMime(path_hint);
        return EmbeddedFile{
            .data = data,
            .metadata = Metadata.init(hash, last_modified, created, mime),
            .owned_data = false,
            .allocator = null,
        };
    }

    pub fn deinit(*_) {
        if (_.owned_data) {
            if (alloc := _.allocator) {
                unsafe { alloc.free(_.data); }
            }
            _.owned_data = false;
        }
    }
}

/// A compressed file embedded into the binary.
pub struct EmbeddedCompressedFile {
    pub data: []const u8,
    pub algo: CompressionMethod,
    pub metadata: Metadata,

    /// Returns the HTTP `Content-Encoding` header value for this file's compression algorithm.
    pub fn contentEncoding(): []const u8 {
        return switch (_.algo) {
            .deflate => "deflate",
            .zstd => "zstd",
        };
    }
}

/// Glob-based include/exclude path filter matching `rust_embed_utils::PathMatcher`.
pub struct PathMatcher {
    includes: []const []const u8,
    excludes: []const []const u8,

    pub static fn init(includes: []const []const u8, excludes: []const []const u8): PathMatcher {
        return PathMatcher{
            .includes = includes,
            .excludes = excludes,
        };
    }

    /// Returns true if `path` does not match any exclude pattern and either
    /// `includes` is empty or `path` matches at least one include pattern.
    pub fn isPathIncluded(path: []const u8): bool {
        for (pat of _.excludes) {
            if (Glob.match(pat, path)) {
                return false;
            }
        }
        if (_.includes.len == 0) {
            return true;
        }
        for (pat of _.includes) {
            if (Glob.match(pat, path)) {
                return true;
            }
        }
        return false;
    }
}

/// Normalizes Windows backslashes `\` to POSIX forward slashes `/`.
pub fn normalizeRelPath(alloc: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, raw_path.len) };
    for (i of 0..raw_path.len) {
        out[i] = if (raw_path[i] == '\\') '/' else raw_path[i];
    }
    return out;
}

/// Parses an optional `SOURCE_DATE_EPOCH` numeric string into seconds since UNIX epoch.
pub fn parseSourceDateEpoch(raw: ([]const u8)?): u64? {
    const s = raw ?? return null;
    return std.fmt.parseInt(u64, s, 10) catch null;
}

/// Reads a file from the filesystem and constructs an `EmbeddedFile` with SHA-256 hash,
/// timestamps (overridable via `source_date_epoch`), and guessed MIME type.
pub fn readFileFromFs(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    source_date_epoch: u64?,
): !EmbeddedFile {
    const io = std.Io.Threaded.global_single_threaded.io();
    const file = std.Io.Dir.cwd().openFile(io, file_path, .{}) catch return EmbedUtilsError.IoFailed;
    defer file.close(io);
    const stat = file.stat(io) catch return EmbedUtilsError.IoFailed;
    const data = std.Io.Dir.cwd().readFileAlloc(io, file_path, alloc, .limited(64 * 1024 * 1024)) catch return EmbedUtilsError.IoFailed;
    let hash: [32]u8 = undefined;
    sha256Raw(&hash, data);
    const mtime_ns: i96 = stat.mtime.nanoseconds;
    const mtime_secs: u64? = if (mtime_ns >= 0) @intCast(@divTrunc(mtime_ns, std.time.ns_per_s)) else null;
    const ctime_secs: u64? = mtime_secs;
    const mime = guessMime(file_path);
    return EmbeddedFile{
        .data = data,
        .metadata = Metadata.init(
            hash,
            source_date_epoch ?? mtime_secs,
            source_date_epoch ?? ctime_secs,
            mime,
        ),
        .owned_data = true,
        .allocator = alloc,
    };
}

fn compareFileEntry(_: void, a: FileEntry, b: FileEntry): bool {
    return std.mem.order(u8, a.rel_path, b.rel_path) == .lt;
}

/// Walks `folder_path` recursively, sorting entries by relative path and filtering via `matcher`.
pub fn getFiles(alloc: std.mem.Allocator, folder_path: []const u8, matcher: PathMatcher): ![]FileEntry {
    const io = std.Io.Threaded.global_single_threaded.io();
    let dir = std.Io.Dir.cwd().openDir(io, folder_path, .{ .iterate = true }) catch return EmbedUtilsError.IoFailed;
    defer dir.close(io);
    let walker = dir.walk(alloc) catch return EmbedUtilsError.IoFailed;
    defer walker.deinit();
    let list: std.ArrayList(FileEntry) = .empty;
    errdefer {
        for (i of 0..list.items.len) {
            list.items[i].deinit();
        }
        list.deinit(alloc);
    }
    while (entry := walker.next(io) catch return EmbedUtilsError.IoFailed) {
        if (entry.kind != .file) continue;
        const norm_rel = try normalizeRelPath(alloc, entry.path);
        if (!matcher.isPathIncluded(norm_rel)) {
            unsafe { alloc.free(norm_rel); }
            continue;
        }
        const join_parts: [2][]const u8 = [folder_path, entry.path];
        const full_path = std.fs.path.join(alloc, &join_parts) catch {
            unsafe { alloc.free(norm_rel); }
            return EmbedUtilsError.OutOfMemory;
        };
        list.append(alloc, FileEntry{
            .rel_path = norm_rel,
            .full_canonical_path = full_path,
            .allocator = alloc,
        }) catch {
            unsafe { alloc.free(norm_rel); }
            unsafe { alloc.free(full_path); }
            return EmbedUtilsError.OutOfMemory;
        };
    }
    std.mem.sort(FileEntry, list.items, {}, compareFileEntry);
    return list.toOwnedSlice(alloc) catch return EmbedUtilsError.OutOfMemory;
}

/// Frees a slice of `FileEntry` returned by `getFiles`.
pub fn freeFileEntries(alloc: std.mem.Allocator, entries: []FileEntry) {
    for (i of 0..entries.len) {
        entries[i].deinit();
    }
    unsafe { alloc.free(entries); }
}
