// Multi-FST archive bundle, streaming key-prefix delta codec, and FST binary framing utilities.
// Mirrors multi-FST buffer packing and streaming I/O patterns from BurntSushi/fst.
const std = @import("std");
import { readU32Le, readU64Le, appendU32Le, appendU64Le, commonPrefixLen } from "./bytes.cp";
import { maskedCrc32c } from "./crc32.cp";
import { FstError } from "./error.cp";
import { RawFst } from "./raw_fst.cp";
import { FstSet, SetBuilder } from "./set.cp";
import { FstMap, MapBuilder } from "./map.cp";

pub const ARCHIVE_MAGIC: [4]u8 = [ 'F', 'S', 'T', 'A' ];
pub const ARCHIVE_VERSION: u32 = 1;

/// Directory entry describing one FST embedded inside an `FstArchive`.
pub struct ArchiveEntry {
    pub name: []const u8,
    pub offset: usize,
    pub length: usize,
    pub checksum: u32,
}

/// Builder for packing multiple named FSTs (`FstSet` or `FstMap`) into a single contiguous binary blob
/// with a trailing directory and archive-level Castagnoli CRC32C checksum.
pub struct FstArchiveBuilder {
    pub alloc: std.mem.Allocator,
    pub payload: std.ArrayListUnmanaged(u8),
    names: std.ArrayListUnmanaged([]u8),
    offsets: std.ArrayListUnmanaged(usize),
    lengths: std.ArrayListUnmanaged(usize),
    checksums: std.ArrayListUnmanaged(u32),

    pub static fn init(alloc: std.mem.Allocator): !FstArchiveBuilder {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        errdefer p.deinit(alloc);
        try p.appendSlice(alloc, &ARCHIVE_MAGIC);
        try appendU32Le(&p, alloc, ARCHIVE_VERSION);
        return FstArchiveBuilder {
            alloc: alloc,
            payload: p,
            names: .empty,
            offsets: .empty,
            lengths: .empty,
            checksums: .empty,
        };
    }

    pub fn deinit(*_) {
        _.payload.deinit(_.alloc);
        for (i of 0.._.names.items.len) {
            unsafe { _.alloc.free(_.names.items[i]); }
        }
        _.names.deinit(_.alloc);
        _.offsets.deinit(_.alloc);
        _.lengths.deinit(_.alloc);
        _.checksums.deinit(_.alloc);
    }

    /// Appends a named `RawFst` into the archive payload.
    pub fn addFst(*_, name: []const u8, fst: RawFst): !void {
        const dup_name = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(dup_name); } }

        const off = _.payload.items.len;
        const bytes = fst.asBytes();
        try _.payload.appendSlice(_.alloc, bytes);
        try _.names.append(_.alloc, dup_name);
        try _.offsets.append(_.alloc, off);
        try _.lengths.append(_.alloc, bytes.len);
        try _.checksums.append(_.alloc, fst.checksum());
    }

    pub fn addSet(*_, name: []const u8, s: FstSet): !void {
        try _.addFst(name, s.raw);
    }

    pub fn addMap(*_, name: []const u8, m: FstMap): !void {
        try _.addFst(name, m.raw);
    }

    pub fn count(): usize {
        return _.names.items.len;
    }

    /// Finalizes the archive by writing the directory table and trailing CRC32C checksum.
    pub fn finish(*_): ![]u8 {
        const dir_offset = _.payload.items.len;
        const entry_count = _.names.items.len;
        try appendU32Le(&_.payload, _.alloc, @intCast(entry_count));

        for (i of 0..entry_count) {
            const name = _.names.items[i];
            try appendU32Le(&_.payload, _.alloc, @intCast(name.len));
            try _.payload.appendSlice(_.alloc, name);
            try appendU64Le(&_.payload, _.alloc, @intCast(_.offsets.items[i]));
            try appendU64Le(&_.payload, _.alloc, @intCast(_.lengths.items[i]));
            try appendU32Le(&_.payload, _.alloc, _.checksums.items[i]);
        }

        try appendU64Le(&_.payload, _.alloc, @intCast(dir_offset));
        const sum = maskedCrc32c(_.payload.items);
        try appendU32Le(&_.payload, _.alloc, sum);
        return try _.payload.toOwnedSlice(_.alloc);
    }
}

/// Zero-copy reader for an `FstArchive` containing multiple named FSTs.
pub struct FstArchive {
    pub data: []const u8,
    pub dir_offset: usize,
    pub entry_count: usize,
    pub checksum: u32,

    pub static fn open(data: []const u8): FstError!FstArchive {
        // Header (8) + dir_count (4) + dir_offset (8) + crc32c (4) = 24 bytes min
        if (data.len < 24) return FstError.FormatInvalid;
        if (!std.mem.eql(u8, data[0..4], &ARCHIVE_MAGIC)) return FstError.FormatInvalid;
        const ver = readU32Le(data[4..8]);
        if (ver != ARCHIVE_VERSION) return FstError.VersionMismatch;

        const csum = readU32Le(data[data.len - 4 .. data.len]);
        const dir_off: usize = @intCast(readU64Le(data[data.len - 12 .. data.len - 4]));
        if (dir_off < 8 || dir_off + 4 > data.len - 12) return FstError.FormatInvalid;
        const cnt: usize = @intCast(readU32Le(data[dir_off .. dir_off + 4]));

        return FstArchive {
            data: data,
            dir_offset: dir_off,
            entry_count: cnt,
            checksum: csum,
        };
    }

    pub fn verify(): FstError!void {
        const computed = maskedCrc32c(_.data[0 .. _.data.len - 4]);
        if (computed != _.checksum) return FstError.ChecksumMismatch;
    }

    pub fn len(): usize {
        return _.entry_count;
    }

    /// Reads the `index`-th directory entry (0-based).
    pub fn entryAt(index: usize): FstError!ArchiveEntry {
        if (index >= _.entry_count) return FstError.FormatInvalid;
        let pos = _.dir_offset + 4;
        const limit = _.data.len - 12;
        for (i of 0.._.entry_count) {
            if (pos + 4 > limit) return FstError.FormatInvalid;
            const nlen: usize = @intCast(readU32Le(_.data[pos .. pos + 4]));
            pos += 4;
            if (pos + nlen + 20 > limit) return FstError.FormatInvalid;
            const name = _.data[pos .. pos + nlen];
            pos += nlen;
            const off: usize = @intCast(readU64Le(_.data[pos .. pos + 8]));
            pos += 8;
            const length: usize = @intCast(readU64Le(_.data[pos .. pos + 8]));
            pos += 8;
            const csum = readU32Le(_.data[pos .. pos + 4]);
            pos += 4;
            if (i == index) {
                if (off + length > _.dir_offset) return FstError.FormatInvalid;
                return ArchiveEntry {
                    name: name,
                    offset: off,
                    length: length,
                    checksum: csum,
                };
            }
        }
        return FstError.FormatInvalid;
    }

    /// Looks up an embedded `RawFst` by name (zero-copy).
    pub fn getFst(name: []const u8): FstError!RawFst? {
        for (i of 0.._.entry_count) {
            const e = try _.entryAt(i);
            if (std.mem.eql(u8, e.name, name)) {
                return try RawFst.fromBytes(_.data[e.offset .. e.offset + e.length]);
            }
        }
        return null;
    }

    /// Looks up an embedded `FstSet` by name (zero-copy).
    pub fn getSet(name: []const u8): FstError!FstSet? {
        const raw = (try _.getFst(name)) orelse return null;
        return FstSet { raw: raw, owned_buf: null, alloc: null };
    }

    /// Looks up an embedded `FstMap` by name (zero-copy).
    pub fn getMap(name: []const u8): FstError!FstMap? {
        const raw = (try _.getFst(name)) orelse return null;
        return FstMap { raw: raw, owned_buf: null, alloc: null };
    }
}

/// Front-coded (prefix-compressed) sorted key-stream encoder for compact wire transfer
/// or fast external-sort spooling before building an FST.
pub struct FrontCodeEncoder {
    pub alloc: std.mem.Allocator,
    pub out: std.ArrayListUnmanaged(u8),
    prev: std.ArrayListUnmanaged(u8),
    count: usize,

    pub static fn init(alloc: std.mem.Allocator): FrontCodeEncoder {
        return FrontCodeEncoder {
            alloc: alloc,
            out: .empty,
            prev: .empty,
            count: 0,
        };
    }

    pub fn deinit(*_) {
        _.out.deinit(_.alloc);
        _.prev.deinit(_.alloc);
    }

    /// Encodes the next sorted `(key, value)` pair using shared prefix length + suffix length + suffix + value.
    pub fn push(*_, key: []const u8, value: u64): !void {
        const shared = commonPrefixLen(_.prev.items, key);
        const suffix = key[shared..];
        try appendU32Le(&_.out, _.alloc, @intCast(shared));
        try appendU32Le(&_.out, _.alloc, @intCast(suffix.len));
        try _.out.appendSlice(_.alloc, suffix);
        try appendU64Le(&_.out, _.alloc, value);

        _.prev.clearRetainingCapacity();
        try _.prev.appendSlice(_.alloc, key);
        _.count += 1;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn finish(*_): ![]u8 {
        return try _.out.toOwnedSlice(_.alloc);
    }
}

/// Decoded item from `FrontCodeDecoder`.
pub struct FrontCodeItem {
    pub key: []const u8,
    pub value: u64,
}

/// Streaming decoder for front-coded `(key, value)` streams produced by `FrontCodeEncoder`.
pub struct FrontCodeDecoder {
    pub alloc: std.mem.Allocator,
    pub data: []const u8,
    pub pos: usize,
    cur: std.ArrayListUnmanaged(u8),

    pub static fn init(alloc: std.mem.Allocator, data: []const u8): FrontCodeDecoder {
        return FrontCodeDecoder {
            alloc: alloc,
            data: data,
            pos: 0,
            cur: .empty,
        };
    }

    pub fn deinit(*_) {
        _.cur.deinit(_.alloc);
    }

    pub fn next(*_): !FrontCodeItem? {
        if (_.pos >= _.data.len) return null;
        if (_.pos + 8 > _.data.len) return FstError.FormatInvalid;
        const shared: usize = @intCast(readU32Le(_.data[_.pos .. _.pos + 4]));
        const slen: usize = @intCast(readU32Le(_.data[_.pos + 4 .. _.pos + 8]));
        _.pos += 8;
        if (shared > _.cur.items.len || _.pos + slen + 8 > _.data.len) {
            return FstError.FormatInvalid;
        }
        _.cur.items.len = shared;
        try _.cur.appendSlice(_.alloc, _.data[_.pos .. _.pos + slen]);
        _.pos += slen;
        const val = readU64Le(_.data[_.pos .. _.pos + 8]);
        _.pos += 8;
        return FrontCodeItem { key: _.cur.items, value: val };
    }

    /// Reconstructs a `FstMap` directly from a front-coded byte stream.
    pub fn buildMap(*_): !FstMap {
        let builder = try MapBuilder.memory(_.alloc);
        defer builder.deinit();
        while (item := try _.next()) {
            try builder.insert(item.key, item.value);
        }
        return builder.intoMap();
    }
}
