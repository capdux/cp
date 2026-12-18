// Low-level operations on individual commits stored in a commit-graph `File`.
// Ported 1:1 from `gix-commitgraph/src/file/commit.rs`.

const std = @import("std");
import { Oid } from "gix-hash";
import {
    File,
    Position,
    FilePosition,
    CommitGraphError,
    NO_PARENT,
    EXTENDED_EDGES_MASK,
    LAST_EXTENDED_EDGE_MASK,
    COMMIT_DATA_ENTRY_SIZE_SANS_HASH,
} from "./file_mod.cp";

fn readBeU32(b: []const u8): u32 {
    return std.mem.readInt(u32, b[0..4], std.builtin.Endian.big);
}

fn readBeU64(b: []const u8): u64 {
    return std.mem.readInt(u64, b[0..8], std.builtin.Endian.big);
}

/// Decoded inline parent edge from a CDAT entry.
export union(enum) ParentEdge {
    none: void,
    graph_position: Position,
    extra_edge_index: u32,

    pub static fn fromRaw(raw: u32): ParentEdge {
        if (raw == NO_PARENT) {
            return ParentEdge { none: {} };
        }
        if ((raw & EXTENDED_EDGES_MASK) != 0) {
            return ParentEdge { extra_edge_index: raw & (~EXTENDED_EDGES_MASK) };
        }
        return ParentEdge { graph_position: Position.new(raw) };
    }
}

/// Decoded entry from the EDGE chunk.
export union(enum) ExtraEdge {
    internal: Position,
    last: Position,

    pub static fn fromRaw(raw: u32): ExtraEdge {
        if ((raw & LAST_EXTENDED_EDGE_MASK) != 0) {
            return ExtraEdge { last: Position.new(raw & (~LAST_EXTENDED_EDGE_MASK)) };
        }
        return ExtraEdge { internal: Position.new(raw) };
    }
}

/// Result of fetching a parent position.
export union(enum) ParentPositionResult {
    ok: Position,
    err: CommitGraphError,
}

/// Result of fetching `parent1()`.
export union(enum) Parent1Result {
    ok: Position?,
    err: CommitGraphError,
}

/// Result of fetching `correctedCommitDate()`.
export union(enum) CorrectedDateResult {
    ok: u64?,
    err: CommitGraphError,
}

/// State machine for `Parents` iterator.
export union(enum) ParentIteratorState {
    first: void,
    second: void,
    extra: []const u8,
    exhausted: void,
}

/// Size hint tuple `(lower, upper?)` for `Parents` iterator.
export struct SizeHint {
    pub lower: usize,
    pub upper: usize?,
}

/// A commit as stored in a commit-graph `File`.
export struct Commit {
    pub file: *const File,
    pub pos: FilePosition,
    pub commit_timestamp: u64,
    pub generation_num: u32,
    pub parent1_edge: ParentEdge,
    pub parent2_edge: ParentEdge,
    pub root_tree: Oid,

    /// Construct a `Commit` view for the commit at `pos` inside `file`.
    pub static fn new(file: *const File, pos: FilePosition): Commit {
        const num = file.fan[255];
        if (pos.value >= num) {
            @panic("gix-commitgraph: commit file position out of bounds");
        }
        const entry_size = file.hash_len + COMMIT_DATA_ENTRY_SIZE_SANS_HASH;
        const start = file.commit_data_offset + (@as(usize, @intCast(pos.value)) * entry_size);
        const bytes = file.data[start..(start + entry_size)];
        const hlen = file.hash_len;

        const p1 = ParentEdge.fromRaw(readBeU32(bytes[hlen..(hlen + 4)]));
        const p2 = ParentEdge.fromRaw(readBeU32(bytes[(hlen + 4)..(hlen + 8)]));
        const gen = readBeU32(bytes[(hlen + 8)..(hlen + 12)]) >> 2;
        const ts = readBeU64(bytes[(hlen + 8)..(hlen + 16)]) & 0x0003_ffff_ffff;

        return Commit {
            file: file,
            pos: pos,
            commit_timestamp: ts,
            generation_num: gen,
            parent1_edge: p1,
            parent2_edge: p2,
            root_tree: Oid.fromBytesUnchecked(bytes[0..hlen]),
        };
    }

    /// Returns the committer timestamp of this commit (seconds since 1970-01-01 UTC).
    pub fn committerTimestamp(): u64 {
        return _.commit_timestamp;
    }

    /// Returns the topological generation number of this commit.
    pub fn generation(): u32 {
        return _.generation_num;
    }

    /// Returns the corrected commit date (generation numbers v2), if GDA2 is present.
    pub fn correctedCommitDate(): CorrectedDateResult {
        const start = _.file.generation_data_offset orelse {
            return CorrectedDateResult { ok: null };
        };
        const off_pos = start + (@as(usize, @intCast(_.pos.value)) * 4);
        const raw_offset = readBeU32(_.file.data[off_pos..(off_pos + 4)]);
        let offset: u64 = 0;
        if ((raw_offset & 0x8000_0000) == 0) {
            offset = @as(u64, @intCast(raw_offset));
        } else {
            const ovf_range = _.file.generation_overflow_range orelse {
                return CorrectedDateResult { err: CommitGraphError.MissingGenerationOverflow };
            };
            const ovf_data = _.file.data[ovf_range.start..ovf_range.end];
            const ovf_pos: usize = @as(usize, @intCast(raw_offset & 0x7fff_ffff));
            if (ovf_pos >= ovf_data.len / 8) {
                return CorrectedDateResult { err: CommitGraphError.GenerationOverflowOutOfBounds };
            }
            offset = readBeU64(ovf_data[(ovf_pos * 8)..(ovf_pos * 8 + 8)]);
        }

        const add_res = @addWithOverflow(_.commit_timestamp, offset);
        if (add_res[1] != 0) {
            return CorrectedDateResult { err: CommitGraphError.CorrectedDateOverflow };
        }
        const date = add_res[0];
        if (date == 0) {
            return CorrectedDateResult { err: CommitGraphError.CorrectedDateZero };
        }
        return CorrectedDateResult { ok: date };
    }

    /// Returns an iterator over the parent positions for lookup in the owning `Graph`.
    pub fn iterParents(): Parents {
        return Parents {
            commit_data: _,
            state: ParentIteratorState { first: {} },
        };
    }

    /// Returns the object hash of this commit.
    pub fn id(): Oid {
        const idx: usize = @as(usize, @intCast(_.pos.value));
        const start = _.file.oid_lookup_offset + (idx * _.file.hash_len);
        return Oid.fromBytesUnchecked(_.file.data[start..(start + _.file.hash_len)]);
    }

    /// Returns the first parent of this commit, if any.
    pub fn parent1(): Parent1Result {
        let it = _.iterParents();
        const item = it.next() orelse return Parent1Result { ok: null };
        switch (item) {
            .ok => |p| return Parent1Result { ok: p },
            .err => |e| return Parent1Result { err: e },
        }
    }

    /// Returns the lexicographical position of this commit in its owning `File`.
    pub fn position(): FilePosition {
        return _.pos;
    }

    /// Returns the root tree object ID of this commit.
    pub fn rootTreeId(): Oid {
        return _.root_tree;
    }

    /// Pointer-and-position equality matching Rust `PartialEq for Commit`.
    pub fn eql(other: Commit): bool {
        return _.file == other.file && _.pos.eql(other.pos);
    }
}

/// An iterator over parent `Position`s of a `Commit`.
export struct Parents {
    pub commit_data: Commit,
    pub state: ParentIteratorState,

    /// Yield the next parent position or a corruption error. Fuses after completion or error.
    pub fn next(*_): ParentPositionResult? {
        while (true) {
            const cur = _.state;
            _.state = ParentIteratorState { exhausted: {} };

            let out: ParentPositionResult? = null;
            switch (cur) {
                .first => {
                    switch (_.commit_data.parent1_edge) {
                        .none => {
                            switch (_.commit_data.parent2_edge) {
                                .none => {
                                    out = null;
                                },
                                .graph_position, .extra_edge_index => {
                                    out = ParentPositionResult { err: CommitGraphError.CorruptParentEdge };
                                },
                            }
                        },
                        .graph_position => |pos| {
                            _.state = ParentIteratorState { second: {} };
                            out = ParentPositionResult { ok: pos };
                        },
                        .extra_edge_index => {
                            out = ParentPositionResult { err: CommitGraphError.CorruptParentEdge };
                        },
                    }
                },
                .second => {
                    switch (_.commit_data.parent2_edge) {
                        .none => {
                            out = null;
                        },
                        .graph_position => |pos| {
                            out = ParentPositionResult { ok: pos };
                        },
                        .extra_edge_index => |extra_idx| {
                            const r = _.commit_data.file.extra_edges_list_range orelse {
                                return ParentPositionResult { err: CommitGraphError.CorruptParentEdge };
                            };
                            const edges_slice = _.commit_data.file.data[r.start..r.end];
                            const byte_off = @as(usize, @intCast(extra_idx)) * 4;
                            if (byte_off >= edges_slice.len) {
                                return ParentPositionResult { err: CommitGraphError.CorruptParentEdge };
                            }
                            _.state = ParentIteratorState { extra: edges_slice[byte_off..] };
                            continue;
                        },
                    }
                },
                .extra => |rem| {
                    if (rem.len < 4) {
                        return ParentPositionResult { err: CommitGraphError.CorruptParentEdge };
                    }
                    const raw = readBeU32(rem[0..4]);
                    switch (ExtraEdge.fromRaw(raw)) {
                        .internal => |pos| {
                            _.state = ParentIteratorState { extra: rem[4..] };
                            out = ParentPositionResult { ok: pos };
                        },
                        .last => |pos| {
                            out = ParentPositionResult { ok: pos };
                        },
                    }
                },
                .exhausted => {
                    out = null;
                },
            }

            if (res := out) {
                switch (res) {
                    .ok => |pos| {
                        if (pos.value >= _.commit_data.file.parent_position_limit) {
                            _.state = ParentIteratorState { exhausted: {} };
                            return ParentPositionResult { err: CommitGraphError.ParentOutOfRange };
                        }
                    },
                    .err => {},
                }
            }
            return out;
        }
    }

    /// Lower and optional upper bound on remaining parent count.
    pub fn sizeHint(): SizeHint {
        switch (_.state) {
            .first => {
                switch (_.commit_data.parent1_edge) {
                    .none => {
                        switch (_.commit_data.parent2_edge) {
                            .none => return SizeHint { lower: 0, upper: 0 },
                            .graph_position, .extra_edge_index => return SizeHint { lower: 1, upper: 1 },
                        }
                    },
                    .graph_position => {
                        switch (_.commit_data.parent2_edge) {
                            .none => return SizeHint { lower: 1, upper: 1 },
                            .graph_position => return SizeHint { lower: 1, upper: 2 },
                            .extra_edge_index => return SizeHint { lower: 1, upper: null },
                        }
                    },
                    .extra_edge_index => return SizeHint { lower: 1, upper: 1 },
                }
            },
            .second => {
                switch (_.commit_data.parent2_edge) {
                    .none => return SizeHint { lower: 0, upper: 0 },
                    .graph_position => return SizeHint { lower: 1, upper: 1 },
                    .extra_edge_index => return SizeHint { lower: 1, upper: null },
                }
            },
            .extra => return SizeHint { lower: 1, upper: null },
            .exhausted => return SizeHint { lower: 0, upper: 0 },
        }
    }
}
