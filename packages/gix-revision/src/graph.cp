// Lightweight commit graph & priority queue for `gix-revision` traversal algorithms.
// Avoids cross-module generic C-export issues while maintaining 1:1 `gix_revwalk::Graph` semantics.

const std = @import("std");
import { ObjectId, Oid } from "../../gix-hash/src/index.cp";

pub type SecondsSinceUnixEpoch = i64;
pub type Generation = u32;

pub enum GraphObjectKind { Commit, Tree, Blob, Tag }

pub struct FoundObject {
    pub kind: GraphObjectKind,
    pub data: []const u8,
}

pub type FindObjectFn = fn (*anyopaque, Oid, *std.ArrayList(u8), std.mem.Allocator): FoundObject?;

pub struct ObjectFinder {
    pub ctx: *anyopaque,
    pub find_fn: FindObjectFn,

    pub fn find(id: Oid, buf: *std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject? { return _.find_fn(_.ctx, id, buf, alloc); }
}

pub struct ObjectIdContext {
    pub fn hash(key: ObjectId): u64 { return std.hash.Wyhash.hash(0, key.asSlice()); }
    pub fn eql(a: ObjectId, b: ObjectId): bool { return a.eql(b); }
}

pub fn IdMap(comptime T: type): type {
    return std.HashMapUnmanaged(ObjectId, T, ObjectIdContext, 80);
}

pub struct ParsedCommitInfo {
    pub parents: std.ArrayList(ObjectId),
    pub commit_time: SecondsSinceUnixEpoch,
}

/// Parse parent object IDs and committer timestamp from raw git commit bytes.
pub fn parseRawCommit(alloc: std.mem.Allocator, raw: []const u8): !ParsedCommitInfo {
    let parents: std.ArrayList(ObjectId) = .empty;
    errdefer parents.deinit(alloc);
    let commit_time: SecondsSinceUnixEpoch = 0;

    let pos: usize = 0;
    while (pos < raw.len) {
        let line_end = pos;
        while (line_end < raw.len && raw[line_end] != '\n') line_end += 1;
        const line = raw[pos..line_end];
        pos = if (line_end < raw.len) line_end + 1 else raw.len;
        if (line.len == 0) break;

        if (std.mem.startsWith(u8, line, "parent ")) {
            const hex = line[7..line.len];
            const decoded = ObjectId.fromHex(hex);
            if (decoded.ok) try parents.append(alloc, decoded.value);
        } else if (std.mem.startsWith(u8, line, "committer ")) {
            // Format: `committer Name <email> <timestamp> <tz>`
            if (gt_pos := std.mem.lastIndexOfScalar(u8, line, '>')) {
                let ts_start = gt_pos + 1;
                while (ts_start < line.len && line[ts_start] == ' ') ts_start += 1;
                let ts_end = ts_start;
                while (ts_end < line.len && line[ts_end] != ' ') ts_end += 1;
                if (ts_end > ts_start) {
                    if (ts := std.fmt.parseInt(i64, line[ts_start..ts_end], 10) catch null) {
                        commit_time = ts;
                    }
                }
            }
        }
    }
    return ParsedCommitInfo { parents: parents, commit_time: commit_time };
}

pub fn CommitNode(comptime T: type): type {
    return struct {
        pub parents: std.ArrayList(ObjectId),
        pub commit_time: SecondsSinceUnixEpoch,
        pub generation: Generation?,
        pub corrected_commit_date: u64?,
        pub data: T,

        pub fn deinit(*_, alloc: std.mem.Allocator) { _.parents.deinit(alloc); }
    };
}

pub fn RevGraph(comptime T: type): type {
    return struct {
        pub find: ObjectFinder,
        pub map: IdMap(T),
        pub buf: std.ArrayList(u8),
        pub parent_buf: std.ArrayList(u8),

        pub static fn new(objects: ObjectFinder): @This() {
            const Self = @This();
            return Self {
                find: objects,
                map: .{},
                buf: .empty,
                parent_buf: .empty,
            };
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.map.deinit(alloc);
            _.buf.deinit(alloc);
            _.parent_buf.deinit(alloc);
        }

        pub fn clear(*_) { _.map.clearRetainingCapacity(); }
        pub fn get(id: ObjectId): T? { return _.map.get(id); }
        pub fn getMut(*_, id: ObjectId): (*T)? { return _.map.getPtr(id); }
        pub fn insert(*_, alloc: std.mem.Allocator, id: ObjectId, value: T): !T? {
            let gop = try _.map.getOrPut(alloc, id);
            if (gop.found_existing) {
                const prev = gop.value_ptr.*;
                gop.value_ptr.* = value;
                return prev;
            }
            gop.value_ptr.* = value;
            return null;
        }
    };
}
