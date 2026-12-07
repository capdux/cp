// Read-only accessors and iterators on a single commit-graph `File`.
// Ported 1:1 from `gix-commitgraph/src/file/access.rs`.

const std = @import("std");
import { Kind as HashKind, Oid, Ordering } from "gix-hash";
import {
    File,
    FilePosition,
    COMMIT_DATA_ENTRY_SIZE_SANS_HASH,
} from "./file_mod.cp";
import { Commit } from "./file_commit.cp";

/// Iterator over base graph checksum `Oid`s stored in a `File`'s BASE chunk.
export struct BaseGraphIdIter {
    pub file: *const File,
    pub index: usize,

    pub fn next(*_): Oid? {
        const count = @as(usize, @intCast(_.file.base_graph_count));
        if (_.index >= count) {
            return null;
        }
        const start_base = _.file.base_graphs_list_offset orelse 0;
        const off = start_base + (_.index * _.file.hash_len);
        _.index += 1;
        return Oid.fromBytesUnchecked(_.file.data[off..(off + _.file.hash_len)]);
    }
}

/// Iterator over all `Commit`s stored in a single `File`.
export struct FileCommitIter {
    pub file: *const File,
    pub index: u32,
    pub total: u32,

    pub fn next(*_): Commit? {
        if (_.index >= _.total) {
            return null;
        }
        const pos = FilePosition.new(_.index);
        _.index += 1;
        return Commit.new(_.file, pos);
    }
}

/// Iterator over all commit `Oid`s stored in a single `File` (in lexicographical order).
export struct FileIdIter {
    pub file: *const File,
    pub index: u32,
    pub total: u32,

    pub fn next(*_): Oid? {
        if (_.index >= _.total) {
            return null;
        }
        const pos = FilePosition.new(_.index);
        _.index += 1;
        return fileIdAt(_.file, pos);
    }
}

/// Returns the number of base graphs this `File` depends on.
export fn fileBaseGraphCount(file: *const File): u8 {
    return file.base_graph_count;
}

/// Returns the `Commit` at lexicographical position `pos` in `file`.
export fn fileCommitAt(file: *const File, pos: FilePosition): Commit {
    return Commit.new(file, pos);
}

/// Returns the hash kind used by `file`.
export fn fileObjectHash(file: *const File): HashKind {
    return file.object_hash;
}

/// Returns the `Oid` at lexicographical position `pos` in `file`.
export fn fileIdAt(file: *const File, pos: FilePosition): Oid {
    const num = file.fan[255];
    if (pos.value >= num) {
        @panic("gix-commitgraph: lexicographical position out of bounds");
    }
    const idx: usize = @as(usize, @intCast(pos.value));
    const start = file.oid_lookup_offset + (idx * file.hash_len);
    return Oid.fromBytesUnchecked(file.data[start..(start + file.hash_len)]);
}

/// Returns an iterator over all base graph IDs referenced by `file`.
export fn fileIterBaseGraphIds(file: *const File): BaseGraphIdIter {
    return BaseGraphIdIter {
        file: file,
        index: 0,
    };
}

/// Returns an iterator over all commits in `file`.
export fn fileIterCommits(file: *const File): FileCommitIter {
    return FileCommitIter {
        file: file,
        index: 0,
        total: file.fan[255],
    };
}

/// Returns an iterator over all commit IDs in `file`.
export fn fileIterIds(file: *const File): FileIdIter {
    return FileIdIter {
        file: file,
        index: 0,
        total: file.fan[255],
    };
}

/// Binary-search `id` in `file` using the OIDF fanout table + OIDL chunk.
export fn fileLookup(file: *const File, id: Oid): FilePosition? {
    if (id.bytes.len != file.hash_len) {
        return null;
    }
    const first_byte: usize = @as(usize, @intCast(id.firstByte()));
    let upper_bound: u32 = file.fan[first_byte];
    let lower_bound: u32 = if (first_byte != 0) file.fan[first_byte - 1] else 0;

    while (lower_bound < upper_bound) {
        const mid = lower_bound + ((upper_bound - lower_bound) / 2);
        const mid_sha = fileIdAt(file, FilePosition.new(mid));
        switch (id.cmp(mid_sha)) {
            Ordering.Less => upper_bound = mid,
            Ordering.Equal => return FilePosition.new(mid),
            Ordering.Greater => lower_bound = mid + 1,
        }
    }
    return null;
}

/// Returns the number of commits stored in `file`.
export fn fileNumCommits(file: *const File): u32 {
    return file.fan[255];
}

/// Returns the path associated with `file`.
export fn filePath(file: *const File): []const u8 {
    return file.path_str;
}

/// Returns the raw byte slice in the CDAT chunk for `pos`.
export fn fileCommitDataBytes(file: *const File, pos: FilePosition): []const u8 {
    const num = file.fan[255];
    if (pos.value >= num) {
        @panic("gix-commitgraph: commit data position out of bounds");
    }
    const entry_size = file.hash_len + COMMIT_DATA_ENTRY_SIZE_SANS_HASH;
    const start = file.commit_data_offset + (@as(usize, @intCast(pos.value)) * entry_size);
    return file.data[start..(start + entry_size)];
}

/// Returns the raw byte slice of the EDGE chunk, if present.
export fn fileExtraEdgesData(file: *const File): ([]const u8)? {
    const r = file.extra_edges_list_range orelse return null;
    return file.data[r.start..r.end];
}
