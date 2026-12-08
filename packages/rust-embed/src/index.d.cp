// Type definitions for CP

export class Metadata {
    sha256_hash: [32]u8,
    last_modified_ts: u64?,
    created_ts: u64?,
    mime_type: &[]u8,
    fn init(data: &[]u8, last_modified_ts: u64?, created_ts: u64?, mime_type: &[]u8): Metadata;
    fn sha256Hash(): [32]u8;
    fn lastModified(): u64?;
    fn created(): u64?;
    fn mimetype(): &[]u8;
}

export class EmbeddedFile {
    data: &[]u8,
    metadata: Metadata,
    fn init(data: &[]u8, mime_type: &[]u8): EmbeddedFile;
    fn withTimestamps(data: &[]u8, last_modified: u64?, created: u64?, mime_type: &[]u8): EmbeddedFile;
}

export class AssetEntry {
    path: &[]u8,
    file: EmbeddedFile,
}

export class Filenames {
    entries: &[]AssetEntry,
    index: usize,
    fn next(_: auto): (&[]u8)?;
    fn remaining(): usize;
}

export class EmbedStore {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(AssetEntry),
    fn init(allocator: std.mem.Allocator): EmbedStore;
    fn deinit(_: auto);
    fn insert(_: auto, file_path: &[]u8, data: &[]u8, mime_type: &[]u8): !void;
    fn get(file_path: &[]u8): EmbeddedFile?;
    fn iter(): Filenames;
    fn names(allocator: std.mem.Allocator): ![]&[]u8;
    fn len(): usize;
}

