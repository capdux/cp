// Skipping negotiation algorithm with exponential TTL backoff (1:1 port of gix-negotiate/src/skipping.rs)
const std = @import("std");
import { ObjectId } from "gix-hash";
import {
    Flags,
    Metadata,
    Graph,
    CommitQueue,
    getOrInsertCommit,
} from "./index";

/// Skipping negotiator skips commits using exponential TTL backoff to converge faster.
pub struct Skipping {
    revs: CommitQueue,
    non_common_revs: usize = 0,

    pub static fn new(): Skipping {
        return Skipping {
            revs: CommitQueue.new(),
            non_common_revs: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.revs.deinit(alloc);
    }

    fn addToQueue(*_, alloc: std.mem.Allocator, id: ObjectId, mark: Flags, graph: *Graph): !bool {
        const maybe_commit = try getOrInsertCommit(graph, alloc, id);
        if (maybe_commit == null) {
            return false;
        }
        let commit = maybe_commit.?;
        commit.data.flags.insert(mark.unionWith(Flags.fromBits(Flags.SEEN)));
        try _.revs.insert(alloc, commit.commit_time, id);
        if (!mark.containsBits(Flags.COMMON)) {
            _.non_common_revs += 1;
        }
        return true;
    }

    fn markCommon(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void {
        const maybe_commit = try getOrInsertCommit(graph, alloc, id);
        if (maybe_commit == null) return;
        let commit = maybe_commit.?;
        const was_common = commit.data.flags.containsBits(Flags.COMMON);
        commit.data.flags.insertBits(Flags.COMMON);
        if (was_common) return;

        let queue = CommitQueue.new();
        defer queue.deinit(alloc);
        try queue.insert(alloc, commit.commit_time, id);

        while (cur_id := queue.popValue()) {
            const maybe_cur = try getOrInsertCommit(graph, alloc, cur_id);
            if (maybe_cur != null) {
                let cur = maybe_cur.?;
                if (!cur.data.flags.containsBits(Flags.POPPED)) {
                    _.non_common_revs -= 1;
                }
                let parents_copy: std.ArrayList(ObjectId) = .empty;
                defer parents_copy.deinit(alloc);
                try parents_copy.appendSlice(alloc, cur.parents.items);

                for (parent_id of parents_copy.items) {
                    if (!graph.contains(parent_id)) {
                        continue;
                    }
                    const maybe_parent = try getOrInsertCommit(graph, alloc, parent_id);
                    if (maybe_parent != null) {
                        let parent = maybe_parent.?;
                        const was_unseen_or_common =
                            !parent.data.flags.containsBits(Flags.SEEN) ||
                            parent.data.flags.containsBits(Flags.COMMON);
                        parent.data.flags.insertBits(Flags.COMMON);
                        if (!was_unseen_or_common) {
                            try queue.insert(alloc, parent.commit_time, parent_id);
                        }
                    }
                }
            }
        }
    }

    fn pushParent(*_, alloc: std.mem.Allocator, entry: Metadata, parent_id: ObjectId, graph: *Graph): !bool {
        const existing = graph.get(parent_id);
        const was_seen = if (p := existing) p.data.flags.containsBits(Flags.SEEN) else false;
        if (was_seen) {
            if (existing.?.data.flags.containsBits(Flags.POPPED)) {
                return false;
            }
        } else {
            const queued = try _.addToQueue(alloc, parent_id, Flags.empty(), graph);
            if (!queued) {
                return false;
            }
        }

        if (entry.flags.intersectsBits(Flags.COMMON | Flags.ADVERTISED)) {
            try _.markCommon(alloc, parent_id, graph);
        } else {
            const new_original_ttl: u16 = if (entry.ttl > 0)
                entry.original_ttl
            else
                entry.original_ttl * 3 / 2 + 1;
            const new_ttl: u16 = if (entry.ttl > 0) entry.ttl - 1 else new_original_ttl;
            let parent = graph.getMut(parent_id).?;
            if (parent.data.original_ttl < new_original_ttl) {
                parent.data.original_ttl = new_original_ttl;
                parent.data.ttl = new_ttl;
            }
        }
        return true;
    }

    pub fn knownCommon(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void {
        if (c := graph.get(id)) {
            if (c.data.flags.containsBits(Flags.SEEN)) return;
        }
        * = try _.addToQueue(alloc, id, Flags.fromBits(Flags.ADVERTISED), graph);
    }

    pub fn addTip(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void {
        if (c := graph.get(id)) {
            if (c.data.flags.containsBits(Flags.SEEN)) return;
        }
        * = try _.addToQueue(alloc, id, Flags.empty(), graph);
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

            if (!commit.data.flags.containsBits(Flags.COMMON)) {
                _.non_common_revs -= 1;
            }
            let to_send: ObjectId? = null;
            if (!commit.data.flags.containsBits(Flags.COMMON) && commit.data.ttl == 0) {
                to_send = id;
            }

            const data = commit.data;
            let parents_copy: std.ArrayList(ObjectId) = .empty;
            defer parents_copy.deinit(alloc);
            try parents_copy.appendSlice(alloc, commit.parents.items);

            let parent_pushed = false;
            for (parent_id of parents_copy.items) {
                const pushed = try _.pushParent(alloc, data, parent_id, graph);
                if (pushed) {
                    parent_pushed = true;
                }
            }

            if (!data.flags.containsBits(Flags.COMMON) && !parent_pushed) {
                to_send = id;
            }

            if (to_send != null) {
                return to_send;
            }
        }
    }

    pub fn inCommonWithRemote(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !bool {
        let was_seen = false;
        let known_to_be_common = false;
        if (c := graph.get(id)) {
            was_seen = c.data.flags.containsBits(Flags.SEEN);
            known_to_be_common = c.data.flags.containsBits(Flags.COMMON);
        }
        if (!was_seen) {
            return error.UnseenAck;
        }
        try _.markCommon(alloc, id, graph);
        return known_to_be_common;
    }
}
