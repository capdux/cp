// Commit description (`git describe`) algorithm and formatting.
// Ported 1:1 from `gix-revision/src/describe.rs`.

const std = @import("std");
import { ObjectId, Oid, hexEncode } from "../../gix-hash/src/index.cp";
import { RevGraph, GraphObjectKind, IdMap, parseRawCommit } from "./graph.cp";
import { RevisionError, RevisionErrorKind } from "./spec.cp";

pub type DescribeFlags = u32;
pub const MAX_CANDIDATES: usize = 32;
pub type DescribeGraph = RevGraph(DescribeFlags);
pub type NameByOidMap = IdMap([]const u8);

pub struct DescribeFormat {
    pub name: ([]const u8)?,
    pub id: ObjectId,
    pub hex_len: usize,
    pub depth: u32,
    pub long: bool = false,
    pub dirty_suffix: ([]const u8)? = null,

    pub fn isExactMatch(): bool { return _.depth == 0; }
    pub fn setLong(*_, long_val: bool): *DescribeFormat { _.long = long_val; return _; }
    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        let hex_buf: [64]u8 = undefined;
        const raw = _.id.asSlice();
        hexEncode(raw, hex_buf[0..(raw.len * 2)]);
        const full_hex = hex_buf[0..(raw.len * 2)];
        const abbrev = full_hex[0..@min(_.hex_len, full_hex.len)];

        if (n := _.name) {
            if (!_.long && _.isExactMatch()) try out.appendSlice(alloc, n); else {
                try out.appendSlice(alloc, n);
                try out.append(alloc, '-');
                let num_buf: [24]u8 = undefined;
                const depth_str = std.fmt.bufPrint(&num_buf, "{d}", .{_.depth}) catch "";
                try out.appendSlice(alloc, depth_str);
                try out.appendSlice(alloc, "-g");
                try out.appendSlice(alloc, abbrev);
            }
        } else try out.appendSlice(alloc, abbrev);
        if (suffix := _.dirty_suffix) {
            try out.append(alloc, '-');
            try out.appendSlice(alloc, suffix);
        }
        return out.toOwnedSlice(alloc);
    }
}

pub struct DescribeOutcome {
    pub name: ([]const u8)?,
    pub id: ObjectId,
    pub depth: u32,
    pub commits_seen: u32,

    pub fn intoFormat(hex_len: usize): DescribeFormat {
        return DescribeFormat { name: _.name, id: _.id, hex_len: hex_len, depth: _.depth };
    }
}

pub struct DescribeOptions {
    pub name_by_oid: *const NameByOidMap,
    pub max_candidates: usize = 10,
    pub fallback_to_oid: bool = false,
    pub first_parent: bool = false,
}

pub struct DescribeResult {
    pub outcome: DescribeOutcome? = null,
    pub err: RevisionError = RevisionError.ok(),
    pub fn isOk(): bool { return _.err.isOk(); }
}

struct Candidate {
    pub name: []const u8,
    pub commits_in_its_future: DescribeFlags,
    pub identity_bit: DescribeFlags,
    pub order: usize,
}

struct DescribeQueueEntry {
    pub key: u32,
    pub value: ObjectId,
}

struct DescribeQueue {
    pub items: std.ArrayList(DescribeQueueEntry),

    pub static fn init(): DescribeQueue { return DescribeQueue { items: .empty }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.items.deinit(alloc); }
    pub fn isEmpty(): bool { return _.items.items.len == 0; }
    pub fn insert(*_, alloc: std.mem.Allocator, key: u32, value: ObjectId): !void {
        try _.items.append(alloc, DescribeQueueEntry { key: key, value: value });
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.items.items[idx].key > _.items.items[parent].key) {
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[parent];
                _.items.items[parent] = tmp;
                idx = parent;
            } else break;
        }
    }

    pub fn popValue(*_): ObjectId? {
        if (_.items.items.len == 0) return null;
        const top = _.items.items[0].value;
        const last = _.items.pop().?;
        if (_.items.items.len > 0) {
            _.items.items[0] = last;
            const n = _.items.items.len;
            let idx: usize = 0;
            while (true) {
                const left = idx * 2 + 1;
                const right = left + 1;
                let largest = idx;
                if (left < n && _.items.items[left].key > _.items.items[largest].key) largest = left;
                if (right < n && _.items.items[right].key > _.items.items[largest].key) largest = right;
                if (largest == idx) break;
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[largest];
                _.items.items[largest] = tmp;
                idx = largest;
            }
        }
        return top;
    }
}

fn parentsByDateOntoQueueAndTrackNames(
    alloc: std.mem.Allocator,
    graph: *DescribeGraph,
    queue: *DescribeQueue,
    commit_id: ObjectId,
    commit_flags: DescribeFlags,
    first_parent: bool,
): RevisionError {
    const found = graph.find.find(commit_id.asOid(), &graph.buf, alloc) orelse {
        return RevisionError.withKind(RevisionErrorKind.GraphError, "commit not found in graph", "");
    };
    if (found.kind != GraphObjectKind.Commit) return RevisionError.withKind(RevisionErrorKind.GraphError, "object is not a commit", "");
    let parsed = parseRawCommit(alloc, found.data) catch return RevisionError.outOfMemory();
    defer parsed.parents.deinit(alloc);

    for (parent_id of parsed.parents.items) {
        let gop = graph.map.getOrPut(alloc, parent_id) catch return RevisionError.outOfMemory();
        if (!gop.found_existing) {
            const pfound = graph.find.find(parent_id.asOid(), &graph.parent_buf, alloc);
            if (pf := pfound) {
                let pinfo = parseRawCommit(alloc, pf.data) catch return RevisionError.outOfMemory();
                pinfo.parents.deinit(alloc);
                const ts: u32 = if (pinfo.commit_time < 0) 0 else @intCast(@min(pinfo.commit_time, std.math.maxInt(u32)));
                queue.insert(alloc, ts, parent_id) catch return RevisionError.outOfMemory();
                gop.value_ptr.* = commit_flags;
            } else * = graph.map.remove(parent_id);
        } else gop.value_ptr.* |= commit_flags;
        if (first_parent) break;
    }
    return RevisionError.ok();
}

fn finishDepthComputation(
    alloc: std.mem.Allocator,
    queue: *DescribeQueue,
    graph: *DescribeGraph,
    best_candidate: *Candidate,
    first_parent: bool,
    commits_seen_out: *u32,
): RevisionError {
    let commits_seen: u32 = 0;
    while (commit_id := queue.popValue()) {
        commits_seen += 1;
        const flags = graph.get(commit_id) orelse 0;
        if ((flags & best_candidate.identity_bit) == best_candidate.identity_bit) {
            let all_marked = true;
            for (entry of queue.items.items) {
                const ef = graph.get(entry.value) orelse 0;
                if ((ef & best_candidate.identity_bit) != best_candidate.identity_bit) {
                    all_marked = false;
                    break;
                }
            }
            if (all_marked) break;
        } else best_candidate.commits_in_its_future += 1;
        const perr = parentsByDateOntoQueueAndTrackNames(alloc, graph, queue, commit_id, flags, first_parent);
        if (perr.isErr()) return perr;
    }
    commits_seen_out.* = commits_seen;
    return RevisionError.ok();
}

/// Describe `commit_oid` using candidate names in `options.name_by_oid`.
pub fn describe(alloc: std.mem.Allocator, commit_oid: Oid, graph: *DescribeGraph, options: DescribeOptions,): DescribeResult {
    const commit_id = ObjectId.fromOid(commit_oid);
    const max_candidates = @min(options.max_candidates, MAX_CANDIDATES);

    if (exact_name := options.name_by_oid.get(commit_id)) {
        return DescribeResult {
            outcome: DescribeOutcome { name: exact_name, id: commit_id, depth: 0, commits_seen: 0 },
        };
    }
    if (max_candidates == 0 || options.name_by_oid.count() == 0) {
        if (options.fallback_to_oid) {
            return DescribeResult {
                outcome: DescribeOutcome { name: null, id: commit_id, depth: 0, commits_seen: 0 },
            };
        }
        return DescribeResult { outcome: null };
    }

    let queue = DescribeQueue.init();
    defer queue.deinit(alloc);
    queue.insert(alloc, std.math.maxInt(u32), commit_id) catch return DescribeResult { err: RevisionError.outOfMemory() };

    let candidates: std.ArrayList(Candidate) = .empty;
    defer candidates.deinit(alloc);
    let commits_seen: u32 = 0;
    let gave_up_on_commit: ObjectId? = null;

    graph.clear();
    * = graph.insert(alloc, commit_id, 0) catch return DescribeResult { err: RevisionError.outOfMemory() };

    while (cur_commit := queue.popValue()) {
        commits_seen += 1;
        let flags: DescribeFlags = 0;
        if (name := options.name_by_oid.get(cur_commit)) {
            if (candidates.items.len < max_candidates) {
                const shift: u5 = @intCast(candidates.items.len);
                const identity_bit: DescribeFlags = @as(DescribeFlags, 1) << shift;
                candidates.append(alloc, Candidate {
                    name: name,
                    commits_in_its_future: commits_seen - 1,
                    identity_bit: identity_bit,
                    order: candidates.items.len,
                }) catch return DescribeResult { err: RevisionError.outOfMemory() };
                let fptr = graph.getMut(cur_commit).?;
                fptr.* |= identity_bit;
                flags = fptr.*;
            } else {
                gave_up_on_commit = cur_commit;
                break;
            }
        } else flags = graph.get(cur_commit) orelse 0;

        for (i of 0..candidates.items.len) {
            if ((flags & candidates.items[i].identity_bit) != candidates.items[i].identity_bit) candidates.items[i].commits_in_its_future += 1;
        }

        if (queue.isEmpty() && candidates.items.len > 0) {
            let shortest_depth: DescribeFlags = std.math.maxInt(DescribeFlags);
            let best_at_same_depth: DescribeFlags = 0;
            for (cand of candidates.items) {
                if (cand.commits_in_its_future < shortest_depth) {
                    shortest_depth = cand.commits_in_its_future;
                    best_at_same_depth = cand.identity_bit;
                } else if (cand.commits_in_its_future == shortest_depth) best_at_same_depth |= cand.identity_bit;
            }
            if ((flags & best_at_same_depth) == best_at_same_depth) break;
        }

        const perr = parentsByDateOntoQueueAndTrackNames(alloc, graph, &queue, cur_commit, flags, options.first_parent);
        if (perr.isErr()) return DescribeResult { err: perr };
    }

    if (candidates.items.len == 0) {
        if (options.fallback_to_oid) {
            return DescribeResult {
                outcome: DescribeOutcome { name: null, id: commit_id, depth: 0, commits_seen: commits_seen },
            };
        }
        return DescribeResult { outcome: null };
    }

    for (i of 1..candidates.items.len) {
        const key = candidates.items[i];
        let j = i;
        while (j > 0) {
            const prev = candidates.items[j - 1];
            const prev_greater = prev.commits_in_its_future > key.commits_in_its_future ||
                (prev.commits_in_its_future == key.commits_in_its_future && prev.order > key.order);
            if (prev_greater) {
                candidates.items[j] = prev;
                j -= 1;
            } else break;
        }
        candidates.items[j] = key;
    }

    if (guc := gave_up_on_commit) {
        queue.insert(alloc, std.math.maxInt(u32), guc) catch return DescribeResult { err: RevisionError.outOfMemory() };
        commits_seen -= 1;
    }

    let extra_seen: u32 = 0;
    const ferr = finishDepthComputation(alloc, &queue, graph, &candidates.items[0], options.first_parent, &extra_seen);
    if (ferr.isErr()) return DescribeResult { err: ferr };
    commits_seen += extra_seen;

    const best = candidates.items[0];
    return DescribeResult {
        outcome: DescribeOutcome { name: best.name, id: commit_id, depth: best.commits_in_its_future, commits_seen: commits_seen },
    };
}
