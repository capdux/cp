// Commit representations (`Commit<T>`, `LazyCommit`, `Parents` iterator) for revision walking.
// Ported 1:1 from `gix-revwalk/src/graph/commit.rs` and commit structs in `src/graph/mod.rs`.

const std = @import("std");
import {
    Kind as HashKind,
    ObjectId,
    HashErrorKind,
} from "gix-hash";
import {
    Graph as CommitGraph,
    Position as CommitGraphPosition,
    Parents as CommitGraphParents,
} from "gix-commitgraph";

/// Signed seconds since the Unix epoch (matching `gix_date::SecondsSinceUnixEpoch`).
export type SecondsSinceUnixEpoch = i64;

/// Topological generation number from a commit-graph.
export type Generation = u32;

/// Error classification for `gix-revwalk` operations.
export enum RevwalkError {
    None,
    NotFound,
    CorruptCommit,
    CorruptCommitGraph,
    TimestampOverflow,
    LookupFailed,
    OutOfMemory,
}

/// An owned commit detached from the underlying graph or object database.
/// Mirrors `gix_revwalk::graph::Commit<T>`.
export fn Commit(comptime T: type): type {
    return struct {
        pub parents: std.ArrayList(ObjectId),
        pub commit_time: SecondsSinceUnixEpoch,
        pub generation: Generation?,
        pub corrected_commit_date: u64?,
        pub data: T,

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.parents.deinit(alloc);
        }

        pub fn clone(alloc: std.mem.Allocator): !@This() {
            const Self = @This();
            let p: std.ArrayList(ObjectId) = .empty;
            try p.appendSlice(alloc, _.parents.items);
            return Self {
                parents: p,
                commit_time: _.commit_time,
                generation: _.generation,
                corrected_commit_date: _.corrected_commit_date,
                data: _.data,
            };
        }
    };
}

/// Result of parsing a timestamp.
export union(enum) TimestampResult {
    ok: SecondsSinceUnixEpoch,
    err: RevwalkError,
}

/// Result of parsing a corrected commit date.
export union(enum) CorrectedDateResult {
    ok: u64?,
    err: RevwalkError,
}

/// Generation + timestamp pair.
export struct GenerationAndTimestamp {
    pub generation: Generation?,
    pub commit_time: SecondsSinceUnixEpoch,
}

/// Result of `LazyCommit.generationAndTimestamp()`.
export union(enum) GenerationAndTimestampResult {
    ok: GenerationAndTimestamp,
    err: RevwalkError,
}

/// Result of yielding a parent `ObjectId`.
export union(enum) ParentIdResult {
    ok: ObjectId,
    err: RevwalkError,
}

/// Backing representation for `LazyCommit` (either raw git commit object bytes or a commit-graph entry).
export struct CacheEntry {
    pub cache: *CommitGraph,
    pub pos: CommitGraphPosition,
}

export union(enum) LazyBacking {
    raw_bytes: []const u8,
    commit_graph: CacheEntry,
}

/// Parse the committer timestamp from raw git commit object bytes.
/// Format: lines until blank line; `committer <name> <<email>> <timestamp> <tz>\n`.
export fn parseRawCommitterTimestamp(buf: []const u8): TimestampResult {
    let pos: usize = 0;
    while (pos < buf.len) {
        let line_end = pos;
        while (line_end < buf.len && buf[line_end] != '\n') line_end += 1;
        const line = buf[pos..line_end];
        if (line.len == 0) break;
        if (std.mem.startsWith(u8, line, "committer ")) {
            // Find '>' that closes the email, then parse decimal seconds after space.
            let gt_idx: usize? = null;
            for (i of 0..line.len) {
                if (line[i] == '>') gt_idx = i;
            }
            const gt = gt_idx orelse return TimestampResult { err: RevwalkError.CorruptCommit };
            let ts_start = gt + 1;
            while (ts_start < line.len && line[ts_start] == ' ') ts_start += 1;
            let ts_end = ts_start;
            if (ts_end < line.len && line[ts_end] == '-') ts_end += 1;
            while (ts_end < line.len && line[ts_end] >= '0' && line[ts_end] <= '9') ts_end += 1;
            if (ts_end == ts_start) return TimestampResult { err: RevwalkError.CorruptCommit };
            const parsed = std.fmt.parseInt(i64, line[ts_start..ts_end], 10) catch {
                return TimestampResult { err: RevwalkError.CorruptCommit };
            };
            return TimestampResult { ok: parsed };
        }
        pos = if (line_end < buf.len) line_end + 1 else buf.len;
    }
    return TimestampResult { err: RevwalkError.CorruptCommit };
}

/// Iterator over parent `ObjectId`s from either raw git commit bytes or a `gix-commitgraph` `Graph`.
export struct RawParentsIter {
    pub buf: []const u8,
    pub pos: usize,
    pub done: bool,
}

export struct GraphParentsIter {
    pub cache: *CommitGraph,
    pub inner: CommitGraphParents,
}

export union(enum) ParentsBacking {
    raw: RawParentsIter,
    graph: GraphParentsIter,
}

export struct Parents {
    pub backing: ParentsBacking,

    pub fn next(*_): ParentIdResult? {
        switch (_.backing) {
            .raw => |*r| {
                if (r.done) return null;
                while (r.pos < r.buf.len) {
                    let line_end = r.pos;
                    while (line_end < r.buf.len && r.buf[line_end] != '\n') line_end += 1;
                    const line = r.buf[r.pos..line_end];
                    r.pos = if (line_end < r.buf.len) line_end + 1 else r.buf.len;

                    if (line.len == 0) {
                        r.done = true;
                        return null;
                    }
                    if (std.mem.startsWith(u8, line, "tree ")) {
                        continue;
                    }
                    if (std.mem.startsWith(u8, line, "parent ")) {
                        const hex = line[7..];
                        const decoded = ObjectId.fromHex(hex);
                        if (!decoded.ok) {
                            r.done = true;
                            return ParentIdResult { err: RevwalkError.CorruptCommit };
                        }
                        return ParentIdResult { ok: decoded.value };
                    }
                    // After tree/parent headers come author/committer -> no more parents.
                    r.done = true;
                    return null;
                }
                r.done = true;
                return null;
            },
            .graph => |*g| {
                const item = g.inner.next() orelse return null;
                switch (item) {
                    .ok => |pos| {
                        const oid = g.cache.idAt(pos);
                        const obj_id = ObjectId.fromOid(oid);
                        return ParentIdResult { ok: obj_id };
                    },
                    .err => return ParentIdResult { err: RevwalkError.CorruptCommitGraph },
                }
            },
        }
    }
}

/// A commit handle providing lazy on-demand access to parents, timestamp, and generation data.
/// Mirrors `gix_revwalk::graph::LazyCommit`.
export struct LazyCommit {
    pub object_hash: HashKind,
    pub backing: LazyBacking,

    /// Return an iterator over the parents of this commit.
    pub fn iterParents(): Parents {
        switch (_.backing) {
            .raw_bytes => |buf| {
                return Parents {
                    backing: ParentsBacking {
                        raw: RawParentsIter { buf: buf, pos: 0, done: false },
                    },
                };
            },
            .commit_graph => |entry| {
                const commit = entry.cache.commitAt(entry.pos);
                return Parents {
                    backing: ParentsBacking {
                        graph: GraphParentsIter {
                            cache: entry.cache,
                            inner: commit.iterParents(),
                        },
                    },
                };
            },
        }
    }

    /// Return the committer timestamp (seconds since Unix epoch).
    pub fn committerTimestamp(): TimestampResult {
        switch (_.backing) {
            .raw_bytes => |buf| return parseRawCommitterTimestamp(buf),
            .commit_graph => |entry| {
                const ts = entry.cache.commitAt(entry.pos).committerTimestamp();
                return TimestampResult { ok: @as(i64, @intCast(ts)) };
            },
        }
    }

    /// Return the generation number if backed by a commit graph.
    pub fn generation(): Generation? {
        switch (_.backing) {
            .raw_bytes => return null,
            .commit_graph => |entry| return entry.cache.commitAt(entry.pos).generation(),
        }
    }

    /// Return the corrected commit date if all layers of the backing commit graph provide it.
    pub fn correctedCommitDate(): CorrectedDateResult {
        switch (_.backing) {
            .raw_bytes => return CorrectedDateResult { ok: null },
            .commit_graph => |entry| {
                if (!entry.cache.correctedCommitDatesAvailable()) {
                    return CorrectedDateResult { ok: null };
                }
                switch (entry.cache.commitAt(entry.pos).correctedCommitDate()) {
                    .ok => |d| return CorrectedDateResult { ok: d },
                    .err => return CorrectedDateResult { err: RevwalkError.CorruptCommitGraph },
                }
            },
        }
    }

    /// Return both generation (if available) and committer timestamp.
    pub fn generationAndTimestamp(): GenerationAndTimestampResult {
        switch (_.backing) {
            .raw_bytes => |buf| {
                switch (parseRawCommitterTimestamp(buf)) {
                    .ok => |ts| return GenerationAndTimestampResult {
                        ok: GenerationAndTimestamp { generation: null, commit_time: ts },
                    },
                    .err => |e| return GenerationAndTimestampResult { err: e },
                }
            },
            .commit_graph => |entry| {
                const commit = entry.cache.commitAt(entry.pos);
                return GenerationAndTimestampResult {
                    ok: GenerationAndTimestamp {
                        generation: commit.generation(),
                        commit_time: @as(i64, @intCast(commit.committerTimestamp())),
                    },
                };
            },
        }
    }

    /// Convert this lazy commit into an owned `Commit(T)` with initial payload `data`.
    pub fn toOwned(comptime T: type, alloc: std.mem.Allocator, data: T): !Commit(T) {
        let parents: std.ArrayList(ObjectId) = .empty;
        errdefer parents.deinit(alloc);

        let pit = _.iterParents();
        while (pres := pit.next()) {
            switch (pres) {
                .ok => |pid| try parents.append(alloc, pid),
                .err => return error.CorruptCommit,
            }
        }

        const ts = switch (_.committerTimestamp()) {
            .ok => |t| t,
            .err => return error.CorruptCommit,
        };
        const cdate: u64? = switch (_.correctedCommitDate()) {
            .ok => |d| if (d != null && d.? != 0) d else null,
            .err => return error.CorruptCommitGraph,
        };

        const Out = Commit(T);
        return Out {
            parents: parents,
            commit_time: ts,
            generation: _.generation(),
            corrected_commit_date: cdate,
            data: data,
        };
    }
}
