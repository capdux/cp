// Consecutive commit-by-commit negotiation algorithm (1:1 port of gix-negotiate/src/consecutive.rs)
const std = @import("std");
import { ObjectId } from "gix-hash";
import { PriorityQueue, SecondsSinceUnixEpoch } from "gix-revwalk";
import {
    Flags,
    Graph,
    CommitQueue,
    getOrInsertCommit,
} from "./index";

enum Mark {
    AncestorsOnly,
    ThisCommitAndAncestors,
}

enum Ancestors {
    DirectUnseen,
    AllUnseen,
}

struct MarkEntry {
    id: ObjectId,
    generation: usize,
}

/// Consecutive negotiation walks every commit in commit-time order to produce minimal packs.
pub struct Consecutive {
    revs: CommitQueue,
    non_common_revs: usize = 0,

    pub static fn new(): Consecutive {
        return Consecutive {
            revs: CommitQueue.new(),
            non_common_revs: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.revs.deinit(alloc);
    }

    fn addToQueue(*_, alloc: std.mem.Allocator, id: ObjectId, mark: Flags, graph: *Graph): !void {
        const maybe_commit = try getOrInsertCommit(graph, alloc, id);
        if (maybe_commit == null) return;
        let commit = maybe_commit.?;
        const has_mark = commit.data.flags.intersects(mark);
        commit.data.flags.insert(mark);
        const is_common = commit.data.flags.containsBits(Flags.COMMON);
        if (!has_mark) {
            try _.revs.insert(alloc, commit.commit_time, id);
            if (!is_common) {
                _.non_common_revs += 1;
            }
        }
    }

    fn markCommon(
        *_,
        alloc: std.mem.Allocator,
        id: ObjectId,
        mode: Mark,
        ancestors: Ancestors,
        graph: *Graph,
    ): !void {
        const maybe_commit = try getOrInsertCommit(graph, alloc, id);
        if (maybe_commit == null) return;
        let commit = maybe_commit.?;
        if (commit.data.flags.containsBits(Flags.COMMON)) return;

        let queue = PriorityQueue(SecondsSinceUnixEpoch, MarkEntry).new();
        defer queue.deinit(alloc);
        try queue.insert(alloc, commit.commit_time, MarkEntry { id: id, generation: 0 });

        if (mode == .ThisCommitAndAncestors) {
            commit.data.flags.insertBits(Flags.COMMON);
            if (commit.data.flags.containsBits(Flags.SEEN) && !commit.data.flags.containsBits(Flags.POPPED)) {
                _.non_common_revs -= 1;
            }
        }

        while (entry := queue.popValue()) {
            const cur_seen = if (c := graph.get(entry.id)) c.data.flags.containsBits(Flags.SEEN) else false;
            if (!cur_seen) {
                try _.addToQueue(alloc, entry.id, Flags.fromBits(Flags.SEEN), graph);
            } else if (ancestors == .AllUnseen || entry.generation < 2) {
                const maybe_cur = try getOrInsertCommit(graph, alloc, entry.id);
                if (maybe_cur != null) {
                    const cur = maybe_cur.?;
                    let parents_copy: std.ArrayList(ObjectId) = .empty;
                    defer parents_copy.deinit(alloc);
                    try parents_copy.appendSlice(alloc, cur.parents.items);

                    for (parent_id of parents_copy.items) {
                        const maybe_parent = try getOrInsertCommit(graph, alloc, parent_id);
                        if (maybe_parent != null) {
                            let parent = maybe_parent.?;
                            const prev_flags = parent.data.flags;
                            parent.data.flags.insertBits(Flags.COMMON);
                            if (!prev_flags.containsBits(Flags.COMMON)) {
                                if (prev_flags.containsBits(Flags.SEEN) && !prev_flags.containsBits(Flags.POPPED)) {
                                    _.non_common_revs -= 1;
                                }
                                try queue.insert(alloc, parent.commit_time, MarkEntry {
                                    id: parent_id,
                                    generation: entry.generation + 1,
                                });
                            }
                        }
                    }
                }
            }
        }
    }

    pub fn knownCommon(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void {
        const seen = if (c := graph.get(id)) c.data.flags.containsBits(Flags.SEEN) else false;
        if (!seen) {
            try _.addToQueue(alloc, id, Flags.fromBits(Flags.COMMON_REF | Flags.SEEN), graph);
            try _.markCommon(alloc, id, .AncestorsOnly, .DirectUnseen, graph);
        }
    }

    pub fn addTip(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void {
        try _.addToQueue(alloc, id, Flags.fromBits(Flags.SEEN), graph);
    }

    pub fn nextHave(*_, alloc: std.mem.Allocator, graph: *Graph): !ObjectId? {
        while (true) {
            if (_.non_common_revs == 0) {
                return null;
            }
            const maybe_id = _.revs.popValue();
            if (maybe_id == null) {
                return null;
            }
            const id = maybe_id.?;
            let commit = graph.getMut(id).?;
            commit.data.flags.insertBits(Flags.POPPED);

            const is_common = commit.data.flags.containsBits(Flags.COMMON);
            if (!is_common) {
                _.non_common_revs -= 1;
            }

            let res: ObjectId? = null;
            let mark: Flags = Flags.fromBits(Flags.SEEN);
            if (is_common) {
                res = null;
                mark = Flags.fromBits(Flags.COMMON | Flags.SEEN);
            } else if (commit.data.flags.containsBits(Flags.COMMON_REF)) {
                res = id;
                mark = Flags.fromBits(Flags.COMMON | Flags.SEEN);
            } else {
                res = id;
                mark = Flags.fromBits(Flags.SEEN);
            }

            let parents_copy: std.ArrayList(ObjectId) = .empty;
            defer parents_copy.deinit(alloc);
            try parents_copy.appendSlice(alloc, commit.parents.items);

            for (parent_id of parents_copy.items) {
                const parent_seen = if (p := graph.get(parent_id)) p.data.flags.containsBits(Flags.SEEN) else false;
                if (!parent_seen) {
                    try _.addToQueue(alloc, parent_id, mark, graph);
                }
                if (mark.containsBits(Flags.COMMON)) {
                    try _.markCommon(alloc, parent_id, .AncestorsOnly, .AllUnseen, graph);
                }
            }

            if (res != null) {
                return res;
            }
        }
    }

    pub fn inCommonWithRemote(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !bool {
        const known = if (c := graph.get(id)) c.data.flags.containsBits(Flags.COMMON) else false;
        try _.markCommon(alloc, id, .ThisCommitAndAncestors, .DirectUnseen, graph);
        return known;
    }
}
