// Source: crates.io/rust-embed@8.14.0 (https://pyrossh.dev/repos/rust-embed, MIT) | Upstream LOC: 138 -> CP LOC: 142 (102.9%)
// Embedded binary assets registry with SHA-256 metadata, dynamic/static lookup, and filename iterator.

const std = @import("std");

pub struct Metadata {
    pub sha256_hash: [32]u8,
    pub last_modified_ts: u64?,
    pub created_ts: u64?,
    pub mime_type: []const u8,

    pub static fn init(data: []const u8, last_modified_ts: u64?, created_ts: u64?, mime_type: []const u8): Metadata {
        let digest: [32]u8 = undefined;
        std.crypto.hash.sha2.Sha256.hash(data, &digest, .{});
        return Metadata{
            .sha256_hash = digest,
            .last_modified_ts = last_modified_ts,
            .created_ts = created_ts,
            .mime_type = mime_type,
        };
    }

    pub fn sha256Hash(): [32]u8 {
        return _.sha256_hash;
    }

    pub fn lastModified(): u64? {
        return _.last_modified_ts;
    }

    pub fn created(): u64? {
        return _.created_ts;
    }

    pub fn mimetype(): []const u8 {
        return _.mime_type;
    }
}

pub struct EmbeddedFile {
    pub data: []const u8,
    pub metadata: Metadata,

    pub static fn init(data: []const u8, mime_type: []const u8): EmbeddedFile {
        return EmbeddedFile{
            .data = data,
            .metadata = Metadata.init(data, null, null, mime_type),
        };
    }

    pub static fn withTimestamps(data: []const u8, last_modified: u64?, created: u64?, mime_type: []const u8): EmbeddedFile {
        return EmbeddedFile{
            .data = data,
            .metadata = Metadata.init(data, last_modified, created, mime_type),
        };
    }
}

pub struct AssetEntry {
    pub path: []const u8,
    pub file: EmbeddedFile,
}

pub struct Filenames {
    pub entries: []const AssetEntry,
    pub index: usize,

    pub fn next(*_): ([]const u8)? {
        if (_.index >= _.entries.len) return null;
        const p = _.entries[_.index].path;
        _.index += 1;
        return p;
    }

    pub fn remaining(): usize {
        if (_.index >= _.entries.len) return 0;
        return _.entries.len - _.index;
    }
}

pub struct EmbedStore {
    pub allocator: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(AssetEntry),

    pub static fn init(allocator: std.mem.Allocator): EmbedStore {
        return EmbedStore{
            .allocator = allocator,
            .entries = std.ArrayListUnmanaged(AssetEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn insert(*_, file_path: []const u8, data: []const u8, mime_type: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].path, file_path)) {
                _.entries.items[i].file = EmbeddedFile.init(data, mime_type);
                return;
            }
            i += 1;
        }
        try _.entries.append(_.allocator, AssetEntry{
            .path = file_path,
            .file = EmbeddedFile.init(data, mime_type),
        });
    }

    pub fn get(file_path: []const u8): EmbeddedFile? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].path, file_path)) {
                return _.entries.items[i].file;
            }
            i += 1;
        }
        return null;
    }

    pub fn iter(): Filenames {
        return Filenames{
            .entries = _.entries.items,
            .index = 0,
        };
    }

    pub fn names(allocator: std.mem.Allocator): ![][]const u8 {
        let out = try unsafe { allocator.alloc([]const u8, _.entries.items.len) };
        let i: usize = 0;
        while (i < _.entries.items.len) {
            out[i] = _.entries.items[i].path;
            i += 1;
        }
        return out;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}
