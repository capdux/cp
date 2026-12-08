// Merge-base computation (`mergeBase`, `isAncestor`, `octopus`) and `aheadBehindCounts`.
// Ported 1:1 from `gix-revision/src/merge_base/mod.rs`, `src/merge_base/function.rs`,
// and `src/ahead_behind_counts.rs`.

const std = @import("std");
import { ObjectId, Ordering } from "../../gix-hash/src/index.cp";
import {
    RevGraph,
    CommitNode,
    GraphObjectKind,
    SecondsSinceUnixEpoch,
    Generation,
    parseRawCommit,
} from "./graph.cp";
import { RevisionError, RevisionErrorKind } from "./spec.cp";

/// Sentinel generation number indicating no commit-graph data is available.
pub const GENERATION_NUMBER_INFINITY: u32 = 0xffff_ffff;
/// Maximum saturated generation number in Git commit-graph v1/v2.
pub const GENERATION_NUMBER_MAX: u32 = 0x3fff_ffff;

/// Bitflags used in commit graph traversal for `mergeBase`, `isAncestor`, and `aheadBehindCounts`.
pub struct Flags {
    pub bits: u8 = 0,

    pub const COMMIT1: u8 = 1 << 0;
    pub const COMMIT2: u8 = 1 << 1;
    pub const STALE: u8 = 1 << 2;
    pub const RESULT: u8 = 1 << 3;
    pub const ENQUEUED: u8 = 1 << 4;

    pub static fn empty(): Flags {
        return Flags { bits: 0 };
    }

    pub static fn fromBits(b: u8): Flags {
        return Flags { bits: b };
    }

    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
    pub fn insert(*_, mask: u8) { _.bits |= mask; }
    pub fn remove(*_, mask: u8) { _.bits &= ~mask; }
    pub fn masked(mask: u8): u8 { return _.bits & mask; }
    pub fn eql(other: Flags): bool { return _.bits == other.bits; }
}

/// Type alias for a revwalk commit carrying merge-base `Flags`.
pub type FlaggedCommit = CommitNode(Flags);
/// Type alias for a revwalk graph carrying `FlaggedCommit` entries.
pub type MergeBaseGraph = RevGraph(FlaggedCommit);

/// Generation number paired with commit timestamp for topological ordering.
pub struct GenThenTime {
    pub generation: Generation,
    pub time: SecondsSinceUnixEpoch,

    pub static fn fromCommit(c: FlaggedCommit): GenThenTime {
        return GenThenTime { generation: c.generation orelse GENERATION_NUMBER_INFINITY, time: c.commit_time };
    }

    pub fn isOutsideCommitGraph(): bool { return _.generation == GENERATION_NUMBER_INFINITY; }
    pub fn hasReliableGeneration(): bool { return _.generation > 0 && _.generation < GENERATION_NUMBER_MAX; }
    pub fn cmp(other: GenThenTime): Ordering {
        if (_.generation < other.generation) return Ordering.Less;
        if (_.generation > other.generation) return Ordering.Greater;
        if (_.time < other.time) return Ordering.Less;
        if (_.time > other.time) return Ordering.Greater;
        return Ordering.Equal;
    }

    pub fn gt(other: GenThenTime): bool { return _.cmp(other) == Ordering.Greater; }
    pub fn lt(other: GenThenTime): bool { return _.cmp(other) == Ordering.Less; }
}

struct CommitWithInfo {
    pub id: ObjectId,
    pub info: GenThenTime,
}

const PaintOrder = enum {
    CorrectedCommitDate,
    TopologicalGeneration,
};

struct PaintKey {
    pub generation: u64,
    pub commit_time: SecondsSinceUnixEpoch,
    pub seq: usize,

    pub fn gt(other: PaintKey): bool {
        if (_.generation != other.generation) return _.generation > other.generation;
        if (_.commit_time != other.commit_time) return _.commit_time > other.commit_time;
        // Reverse sequence: earlier insertion has higher priority.
        return _.seq < other.seq;
    }
}

struct PaintEntry {
    pub key: PaintKey,
    pub id: ObjectId,
}

struct PaintQueue {
    pub items: std.ArrayList(PaintEntry),
    pub order: PaintOrder,
    pub next_sequence: usize,
    pub non_stale: [2]usize,

    pub static fn init(order: PaintOrder): PaintQueue {
        return PaintQueue {
            items: .empty,
            order: order,
            next_sequence: 0,
            non_stale: .{ 0, 0 },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.items.deinit(alloc); }

    fn updateCounts(*_, flags: Flags, add: bool) {
        if (flags.contains(Flags.STALE)) return;
        if (flags.contains(Flags.COMMIT1)) {
            if (add) _.non_stale[0] += 1; else _.non_stale[0] -= 1;
        }
        if (flags.contains(Flags.COMMIT2)) {
            if (add) _.non_stale[1] += 1; else _.non_stale[1] -= 1;
        }
    }

    fn pushHeap(*_, alloc: std.mem.Allocator, entry: PaintEntry): !void {
        try _.items.append(alloc, entry);
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.items.items[idx].key.gt(_.items.items[parent].key)) {
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[parent];
                _.items.items[parent] = tmp;
                idx = parent;
            } else break;
        }
    }

    fn popHeap(*_): PaintEntry? {
        if (_.items.items.len == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (_.items.items.len > 0) {
            _.items.items[0] = last;
            const n = _.items.items.len;
            let idx: usize = 0;
            while (true) {
                const left = idx * 2 + 1;
                const right = left + 1;
                let largest = idx;
                if (left < n && _.items.items[left].key.gt(_.items.items[largest].key)) largest = left;
                if (right < n && _.items.items[right].key.gt(_.items.items[largest].key)) largest = right;
                if (largest == idx) break;
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[largest];
                _.items.items[largest] = tmp;
                idx = largest;
            }
        }
        return top;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, commit_id: ObjectId, commit: *FlaggedCommit, mask: u8): !void {
        if (commit.data.contains(Flags.ENQUEUED)) _.updateCounts(commit.data, false); else {
            const gen: u64 = switch (_.order) {
                .CorrectedCommitDate => commit.corrected_commit_date orelse std.math.maxInt(u64),
                .TopologicalGeneration => @intCast(commit.generation orelse GENERATION_NUMBER_INFINITY),
            };
            const key = PaintKey { generation: gen, commit_time: commit.commit_time, seq: _.next_sequence };
            _.next_sequence += 1;
            try _.pushHeap(alloc, PaintEntry { key: key, id: commit_id });
            commit.data.insert(Flags.ENQUEUED);
        }
        commit.data.insert(mask);
        _.updateCounts(commit.data, true);
    }

    pub fn pop(*_, graph: *MergeBaseGraph): CommitWithInfo? {
        const entry = _.popHeap() orelse return null;
        let commit_ptr = graph.getMut(entry.id) orelse return null;
        const info = GenThenTime.fromCommit(commit_ptr.*);
        let topologically_ordered = false;
        switch (_.order) {
            .CorrectedCommitDate => {
                if (d := commit_ptr.corrected_commit_date) topologically_ordered = d < std.math.maxInt(u64);
            },
            .TopologicalGeneration => {
                topologically_ordered = info.hasReliableGeneration();
            },
        }
        if ((_.non_stale[0] == 0 && _.non_stale[1] == 0) ||
            (topologically_ordered && (_.non_stale[0] == 0 || _.non_stale[1] == 0)))
        {
            return null;
        }
        commit_ptr.data.remove(Flags.ENQUEUED);
        _.updateCounts(commit_ptr.data, false);
        return CommitWithInfo { id: entry.id, info: info };
    }
}

/// Ensure commit `id` is loaded as a full `FlaggedCommit` in `graph`.
/// Returns pointer to the stored `FlaggedCommit`, or `null` if the commit does not exist.
pub fn getOrInsertFullCommit(alloc: std.mem.Allocator, graph: *MergeBaseGraph, id: ObjectId,): !(*FlaggedCommit)? {
    if (existing := graph.getMut(id)) return existing;
    const found = graph.find.find(id.asOid(), &graph.buf, alloc) orelse return null;
    if (found.kind != GraphObjectKind.Commit) return null;
    const info = try parseRawCommit(alloc, found.data);
    let gop = try graph.map.getOrPut(alloc, id);
    gop.value_ptr.* = FlaggedCommit {
        parents: info.parents,
        commit_time: info.commit_time,
        generation: null,
        corrected_commit_date: null,
        data: Flags.empty(),
    };
    return gop.value_ptr;
}

/// Clear all `Flags` on every cached commit in `graph`.
pub fn clearCommitFlags(graph: *MergeBaseGraph) {
    let it = graph.map.valueIterator();
    while (val_ptr := it.next()) {
        val_ptr.data = Flags.empty();
    }
}

/// Free all owned parent lists inside `graph` and deinit the graph itself.
pub fn deinitMergeBaseGraph(alloc: std.mem.Allocator, graph: *MergeBaseGraph) {
    let it = graph.map.valueIterator();
    while (val_ptr := it.next()) {
        val_ptr.deinit(alloc);
    }
    graph.deinit(alloc);
}

fn insertInputCommits(alloc: std.mem.Allocator, first: ObjectId, others: []const ObjectId, graph: *MergeBaseGraph,): RevisionError {
    const first_ptr = getOrInsertFullCommit(alloc, graph, first) catch return RevisionError.withKind(RevisionErrorKind.GraphError, "could not insert commit into graph", "");
    if (first_ptr == null) return RevisionError.notFound("input commit could not be found for revision traversal");
    for (other of others) {
        const ptr = getOrInsertFullCommit(alloc, graph, other) catch return RevisionError.withKind(RevisionErrorKind.GraphError, "could not insert commit into graph", "");
        if (ptr == null) return RevisionError.notFound("input commit could not be found for revision traversal");
    }
    return RevisionError.ok();
}

fn paintDownToCommon(
    alloc: std.mem.Allocator,
    first: ObjectId,
    others: []const ObjectId,
    min_generation: Generation?,
    require_parents: bool,
    graph: *MergeBaseGraph,
    out: *std.ArrayList(CommitWithInfo),
): RevisionError {
    const order = PaintOrder.TopologicalGeneration;
    let queue = PaintQueue.init(order);
    defer queue.deinit(alloc);

    if (first_commit := getOrInsertFullCommit(alloc, graph, first) catch null) queue.insert(alloc, first, first_commit, Flags.COMMIT1) catch return RevisionError.outOfMemory(); else return RevisionError.notFound("could not insert first commit into graph");

    for (other of others) {
        if (other_commit := getOrInsertFullCommit(alloc, graph, other) catch null) queue.insert(alloc, other, other_commit, Flags.COMMIT2) catch return RevisionError.outOfMemory(); else return RevisionError.notFound("could not insert other commit into graph");
    }

    let parent_scratch: std.ArrayList(ObjectId) = .empty;
    defer parent_scratch.deinit(alloc);

    while (item := queue.pop(graph)) {
        if (min_gen := min_generation) {
            if (item.info.hasReliableGeneration() && item.info.generation < min_gen) break;
        }
        let commit_ptr = graph.getMut(item.id) orelse continue;
        let flags_without_result = commit_ptr.data.masked(Flags.COMMIT1 | Flags.COMMIT2 | Flags.STALE);
        if (flags_without_result == (Flags.COMMIT1 | Flags.COMMIT2)) {
            if (!commit_ptr.data.contains(Flags.RESULT)) {
                commit_ptr.data.insert(Flags.RESULT);
                out.append(alloc, item) catch return RevisionError.outOfMemory();
            }
            flags_without_result |= Flags.STALE;
        }

        parent_scratch.clearRetainingCapacity();
        parent_scratch.appendSlice(alloc, commit_ptr.parents.items) catch return RevisionError.outOfMemory();

        for (parent_id of parent_scratch.items) {
            const maybe_parent = getOrInsertFullCommit(alloc, graph, parent_id) catch return RevisionError.withKind(RevisionErrorKind.GraphError, "could not insert parent commit into graph", "");
            if (parent_ptr := maybe_parent) {
                if (parent_ptr.data.masked(flags_without_result) != flags_without_result) queue.insert(alloc, parent_id, parent_ptr, flags_without_result) catch return RevisionError.outOfMemory();
            } else if (require_parents) return RevisionError.notFound("parent commit could not be found for ancestry traversal");
        }
    }

    return RevisionError.ok();
}

fn sortCommitsByGenThenTime(items: []CommitWithInfo) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].info.gt(key.info)) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn sortCommitsById(items: []CommitWithInfo) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].id.cmp(key.id) == Ordering.Greater) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn removeRedundant(alloc: std.mem.Allocator, commits: []const CommitWithInfo, graph: *MergeBaseGraph, out: *std.ArrayList(ObjectId),): RevisionError {
    if (commits.len == 0) return RevisionError.ok();
    clearCommitFlags(graph);

    let sorted_commits: std.ArrayList(CommitWithInfo) = .empty;
    defer sorted_commits.deinit(alloc);
    sorted_commits.appendSlice(alloc, commits) catch return RevisionError.outOfMemory();
    sortCommitsByGenThenTime(sorted_commits.items);

    let min_gen_pos: usize = 0;
    let min_gen = sorted_commits.items[0].info.generation;

    let walk_start: std.ArrayList(CommitWithInfo) = .empty;
    defer walk_start.deinit(alloc);
    let parent_scratch: std.ArrayList(ObjectId) = .empty;
    defer parent_scratch.deinit(alloc);

    for (entry of commits) {
        let cptr = graph.getMut(entry.id) orelse continue;
        cptr.data.insert(Flags.RESULT);
        parent_scratch.clearRetainingCapacity();
        parent_scratch.appendSlice(alloc, cptr.parents.items) catch return RevisionError.outOfMemory();
        for (parent_id of parent_scratch.items) {
            const maybe_p = getOrInsertFullCommit(alloc, graph, parent_id) catch return RevisionError.withKind(RevisionErrorKind.GraphError, "could not insert parent commit into graph", "");
            if (pptr := maybe_p) {
                if (!pptr.data.contains(Flags.STALE)) {
                    pptr.data.insert(Flags.STALE);
                    walk_start.append(alloc, CommitWithInfo { id: parent_id, info: GenThenTime.fromCommit(pptr.*) }) catch return RevisionError.outOfMemory();
                }
            }
        }
    }

    sortCommitsById(walk_start.items);
    for (ws of walk_start.items) {
        if (cptr := graph.getMut(ws.id)) cptr.data.remove(Flags.STALE);
    }

    let count_still_independent = commits.len;
    let stack: std.ArrayList(CommitWithInfo) = .empty;
    defer stack.deinit(alloc);

    while (count_still_independent > 1 && walk_start.items.len > 0) {
        const start_item = walk_start.pop().?;
        stack.clearRetainingCapacity();
        if (cptr := graph.getMut(start_item.id)) cptr.data.insert(Flags.STALE);
        stack.append(alloc, start_item) catch return RevisionError.outOfMemory();

        while (stack.items.len > 0) {
            const top = stack.items[stack.items.len - 1];
            let cptr = graph.getMut(top.id) orelse {
                * = stack.pop();
                continue;
            };
            parent_scratch.clearRetainingCapacity();
            parent_scratch.appendSlice(alloc, cptr.parents.items) catch return RevisionError.outOfMemory();

            if (cptr.data.contains(Flags.RESULT)) {
                cptr.data.remove(Flags.RESULT);
                count_still_independent -= 1;
                if (count_still_independent <= 1) break;
                if (top.id.eql(sorted_commits.items[min_gen_pos].id)) {
                    while (min_gen_pos < commits.len - 1) {
                        const sc = graph.get(sorted_commits.items[min_gen_pos].id);
                        if (sc != null && sc.?.data.contains(Flags.STALE)) min_gen_pos += 1; else break;
                    }
                    min_gen = sorted_commits.items[min_gen_pos].info.generation;
                }
            }

            if (top.info.generation < min_gen) {
                * = stack.pop();
                continue;
            }

            const prev_len = stack.items.len;
            for (parent_id of parent_scratch.items) {
                const maybe_p = getOrInsertFullCommit(alloc, graph, parent_id) catch return RevisionError.withKind(RevisionErrorKind.GraphError, "could not insert parent commit into graph", "");
                if (pptr := maybe_p) {
                    if (!pptr.data.contains(Flags.STALE)) {
                        pptr.data.insert(Flags.STALE);
                        stack.append(alloc, CommitWithInfo { id: parent_id, info: GenThenTime.fromCommit(pptr.*) }) catch return RevisionError.outOfMemory();
                    }
                    break;
                }
            }
            if (prev_len == stack.items.len) * = stack.pop();
        }
    }

    for (entry of commits) {
        if (c := graph.get(entry.id)) {
            if (!c.data.contains(Flags.STALE)) out.append(alloc, entry.id) catch return RevisionError.outOfMemory();
        }
    }
    return RevisionError.ok();
}

/// Result of `mergeBase()`.
pub struct MergeBaseResult {
    pub bases: std.ArrayList(ObjectId),
    pub err: RevisionError = RevisionError.ok(),

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.bases.deinit(alloc); }
    pub fn isOk(): bool { return _.err.isOk(); }
    pub fn isEmpty(): bool { return _.bases.items.len == 0; }
    pub fn first(): ObjectId? {
        if (_.bases.items.len == 0) return null;
        return _.bases.items[0];
    }
}

/// Compute all merge-bases between `first` and `others`, sorted by descending commit time.
pub fn mergeBase(alloc: std.mem.Allocator, first: ObjectId, others: []const ObjectId, graph: *MergeBaseGraph,): MergeBaseResult {
    let out_bases: std.ArrayList(ObjectId) = .empty;
    const ierr = insertInputCommits(alloc, first, others, graph);
    if (ierr.isErr()) return MergeBaseResult { bases: out_bases, err: ierr };

    let first_in_others = others.len == 0;
    for (o of others) {
        if (o.eql(first)) {
            first_in_others = true;
            break;
        }
    }
    if (first_in_others) {
        out_bases.append(alloc, first) catch return MergeBaseResult { bases: out_bases, err: RevisionError.outOfMemory() };
        return MergeBaseResult { bases: out_bases };
    }

    clearCommitFlags(graph);
    let candidates: std.ArrayList(CommitWithInfo) = .empty;
    defer candidates.deinit(alloc);

    const perr = paintDownToCommon(alloc, first, others, null, false, graph, &candidates);
    if (perr.isErr()) return MergeBaseResult { bases: out_bases, err: perr };

    const rerr = removeRedundant(alloc, candidates.items, graph, &out_bases);
    if (rerr.isErr()) {
        out_bases.deinit(alloc);
        return MergeBaseResult { bases: .empty, err: rerr };
    }

    // Stable insertion sort by descending commit_time.
    if (out_bases.items.len > 1) {
        for (i of 1..out_bases.items.len) {
            const key_id = out_bases.items[i];
            const key_time = if (c := graph.get(key_id)) c.commit_time else 0;
            let j = i;
            while (j > 0) {
                const prev_time = if (c := graph.get(out_bases.items[j - 1])) c.commit_time else 0;
                if (prev_time < key_time) {
                    out_bases.items[j] = out_bases.items[j - 1];
                    j -= 1;
                } else break;
            }
            out_bases.items[j] = key_id;
        }
    }

    return MergeBaseResult { bases: out_bases };
}

/// Result of `isAncestor()`.
pub struct IsAncestorResult {
    pub is_ancestor: bool = false,
    pub err: RevisionError = RevisionError.ok(),

    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Return `true` if `ancestor_commit_id` is an ancestor of `descendant_commit_id`
/// (equivalent to `git merge-base --is-ancestor`).
pub fn isAncestor(alloc: std.mem.Allocator, ancestor_commit_id: ObjectId, descendant_commit_id: ObjectId, graph: *MergeBaseGraph,): IsAncestorResult {
    const others: [1]ObjectId = [descendant_commit_id];
    const ierr = insertInputCommits(alloc, ancestor_commit_id, &others, graph);
    if (ierr.isErr()) return IsAncestorResult { err: ierr };
    if (ancestor_commit_id.eql(descendant_commit_id)) return IsAncestorResult { is_ancestor: true };

    const anc = GenThenTime.fromCommit(graph.get(ancestor_commit_id).?);
    const desc = GenThenTime.fromCommit(graph.get(descendant_commit_id).?);
    if ((anc.isOutsideCommitGraph() && !desc.isOutsideCommitGraph()) ||
        (anc.hasReliableGeneration() && desc.hasReliableGeneration() && anc.generation >= desc.generation))
    {
        return IsAncestorResult { is_ancestor: false };
    }

    clearCommitFlags(graph);
    const min_gen: Generation? = if (anc.hasReliableGeneration()) anc.generation else null;
    let dummy: std.ArrayList(CommitWithInfo) = .empty;
    defer dummy.deinit(alloc);

    const perr = paintDownToCommon(alloc, ancestor_commit_id, &others, min_gen, true, graph, &dummy);
    if (perr.isErr()) return IsAncestorResult { err: perr };

    const anc_commit = graph.get(ancestor_commit_id).?;
    return IsAncestorResult {
        is_ancestor: anc_commit.data.contains(Flags.COMMIT2),
    };
}

/// Result of `octopus()`.
pub struct OctopusResult {
    pub base: ObjectId? = null,
    pub err: RevisionError = RevisionError.ok(),

    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Compute the octopus merge-base across `first` and all `others`.
pub fn octopus(alloc: std.mem.Allocator, first_in: ObjectId, others: []const ObjectId, graph: *MergeBaseGraph,): OctopusResult {
    const ierr = insertInputCommits(alloc, first_in, others, graph);
    if (ierr.isErr()) return OctopusResult { err: ierr };

    let current = first_in;
    for (other of others) {
        const pair: [1]ObjectId = [other];
        let mb = mergeBase(alloc, current, &pair, graph);
        defer mb.deinit(alloc);
        if (!mb.isOk()) return OctopusResult { err: mb.err };
        if (next_base := mb.first()) current = next_base; else {
            return OctopusResult { base: null };
        }
    }
    return OctopusResult { base: current };
}

/// Commit counts for a tip relative to a base (`aheadBehindCounts`).
pub struct AheadBehindOutcome {
    pub ahead: usize = 0,
    pub behind: usize = 0,
    pub err: RevisionError = RevisionError.ok(),

    pub fn isOk(): bool { return _.err.isOk(); }
}

struct GenQueue {
    pub items: std.ArrayList(CommitWithInfo),

    pub static fn init(): GenQueue {
        return GenQueue { items: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.items.deinit(alloc); }
    pub fn insert(*_, alloc: std.mem.Allocator, info: GenThenTime, id: ObjectId): !void {
        try _.items.append(alloc, CommitWithInfo { id: id, info: info });
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.items.items[idx].info.gt(_.items.items[parent].info)) {
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[parent];
                _.items.items[parent] = tmp;
                idx = parent;
            } else break;
        }
    }

    pub fn pop(*_): CommitWithInfo? {
        if (_.items.items.len == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (_.items.items.len > 0) {
            _.items.items[0] = last;
            const n = _.items.items.len;
            let idx: usize = 0;
            while (true) {
                const left = idx * 2 + 1;
                const right = left + 1;
                let largest = idx;
                if (left < n && _.items.items[left].info.gt(_.items.items[largest].info)) largest = left;
                if (right < n && _.items.items[right].info.gt(_.items.items[largest].info)) largest = right;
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

/// Count commits reachable exclusively from `tip_commit_id` (`ahead`) or `base_commit_id` (`behind`),
/// matching `git rev-list --left-right --count tip...base`.
pub fn aheadBehindCounts(alloc: std.mem.Allocator, tip_commit_id: ObjectId, base_commit_id: ObjectId, graph: *MergeBaseGraph,): AheadBehindOutcome {
    const others: [1]ObjectId = [base_commit_id];
    const ierr = insertInputCommits(alloc, tip_commit_id, &others, graph);
    if (ierr.isErr()) return AheadBehindOutcome { err: ierr };
    if (tip_commit_id.eql(base_commit_id)) return AheadBehindOutcome { ahead: 0, behind: 0 };

    clearCommitFlags(graph);
    const both = Flags.COMMIT1 | Flags.COMMIT2;
    let queue = GenQueue.init();
    defer queue.deinit(alloc);

    let pending_exclusive: usize = 2;
    let pending_uncached: usize = 0;
    let unreliable_generations = false;

    const seeds: [2]ObjectId = [tip_commit_id, base_commit_id];
    const seed_colors: [2]u8 = [Flags.COMMIT1, Flags.COMMIT2];
    for (sidx of 0..2) {
        const cid = seeds[sidx];
        const color = seed_colors[sidx];
        let cptr = graph.getMut(cid).?;
        const info = GenThenTime.fromCommit(cptr.*);
        if (info.isOutsideCommitGraph()) pending_uncached += 1;
        if (!info.hasReliableGeneration() && !info.isOutsideCommitGraph()) unreliable_generations = true;
        cptr.data = Flags.fromBits(color | Flags.ENQUEUED);
        queue.insert(alloc, info, cid) catch return AheadBehindOutcome { err: RevisionError.outOfMemory() };
    }

    let parent_scratch: std.ArrayList(ObjectId) = .empty;
    defer parent_scratch.deinit(alloc);

    while (pending_exclusive != 0 || pending_uncached != 0 || unreliable_generations) {
        const item = queue.pop() orelse break;
        if (item.info.isOutsideCommitGraph()) pending_uncached -= 1;
        let cptr = graph.getMut(item.id) orelse continue;
        const colors = cptr.data.masked(both);
        if (colors != both) pending_exclusive -= 1;
        cptr.data.remove(Flags.ENQUEUED);

        parent_scratch.clearRetainingCapacity();
        parent_scratch.appendSlice(alloc, cptr.parents.items) catch return AheadBehindOutcome { err: RevisionError.outOfMemory() };

        for (parent_id of parent_scratch.items) {
            const maybe_p = getOrInsertFullCommit(alloc, graph, parent_id) catch return AheadBehindOutcome { err: RevisionError.withKind(RevisionErrorKind.GraphError, "could not insert parent commit into graph", "") };
            if (pptr := maybe_p) {
                if (pptr.data.contains(colors)) continue;
                const pinfo = GenThenTime.fromCommit(pptr.*);
                if (!pinfo.hasReliableGeneration() && !pinfo.isOutsideCommitGraph()) unreliable_generations = true;
                if (pptr.data.contains(Flags.ENQUEUED)) if (pptr.data.masked(both) != both) pending_exclusive -= 1; else {
                    if (pinfo.isOutsideCommitGraph()) pending_uncached += 1;
                    queue.insert(alloc, pinfo, parent_id) catch return AheadBehindOutcome { err: RevisionError.outOfMemory() };
                    pptr.data.insert(Flags.ENQUEUED);
                }
                pptr.data.insert(colors);
                if (pptr.data.masked(both) != both) pending_exclusive += 1;
            }
        }
    }

    let ahead: usize = 0;
    let behind: usize = 0;
    let it = graph.map.valueIterator();
    while (val_ptr := it.next()) {
        const colors = val_ptr.data.masked(both);
        if (colors == Flags.COMMIT1) ahead += 1;
        if (colors == Flags.COMMIT2) behind += 1;
        val_ptr.data = Flags.empty();
    }

    return AheadBehindOutcome { ahead: ahead, behind: behind };
}
