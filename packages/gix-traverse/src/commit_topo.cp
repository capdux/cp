// Topological commit traversal (`Topo`, `TopoBuilder`, `TopoSorting`, `WalkFlags`).

const std = @import("std");
import { Oid, ObjectId } from "gix-hash";
import {
    GENERATION_NUMBER_INFINITY,
    ObjectFinder,
    ObjectIdContext,
    SecondsSinceUnixEpoch,
    PriorityQueueI128,
    TraverseError,
    Parents,
    CommitInfo,
    CommitPredicate,
    IdSet,
    findCommitMeta,
    sortObjectIds,
} from "./commit_common.cp";
import { computeHiddenFrontier } from "./commit_simple.cp";

/// Walk state bitflags matching Git's `revision.h` and `gix_traverse::commit::topo::WalkFlags`.
pub const WALK_SEEN: u16 = 1 << 0;
pub const WALK_EXPLORED: u16 = 1 << 1;
pub const WALK_IN_DEGREE: u16 = 1 << 2;
pub const WALK_UNINTERESTING: u16 = 1 << 3;
pub const WALK_BOTTOM: u16 = 1 << 4;
pub const WALK_ADDED: u16 = 1 << 5;
pub const WALK_PRUNED: u16 = 1 << 6;
pub const WALK_SELECTED: u16 = 1 << 7;
pub const WALK_REJECTED: u16 = 1 << 8;

/// Sorting mode for topological commit traversal.
pub enum TopoSorting {
    /// Equivalent to `git rev-list --date-order`.
    DateOrder,
    /// Equivalent to `git rev-list --topo-order`.
    TopoOrder,

    pub static fn defaultValue(): TopoSorting {
        return TopoSorting.DateOrder;
    }
}

struct TopoParent {
    pub commit_id: ObjectId,
    pub generation: u32,
    pub commit_time: SecondsSinceUnixEpoch,
}

struct TopoQueueItem {
    pub commit_time: SecondsSinceUnixEpoch,
    pub info: CommitInfo,
}

fn genTimeKey(gen: u32, ts: SecondsSinceUnixEpoch): i128 {
    return (@as(i128, @intCast(gen)) << 64) | (@as(i128, @as(u64, @bitCast(ts))));
}

fn genFromKey(k: i128): u32 {
    return @as(u32, @intCast(k >> 64));
}

/// Internal queue supporting `DateOrder` (max-heap by timestamp) and `TopoOrder` (LIFO stack).
struct TopoQueue {
    pub sorting: TopoSorting,
    pub date_q: std.ArrayList(TopoQueueItem),
    pub topo_stack: std.ArrayList(TopoQueueItem),

    pub static fn init(s: TopoSorting): TopoQueue {
        return TopoQueue {
            sorting: s,
            date_q: std.ArrayList(TopoQueueItem).empty,
            topo_stack: std.ArrayList(TopoQueueItem).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.date_q.items.len) {
            _.date_q.items[i].info.deinit(alloc);
        }
        _.date_q.deinit(alloc);
        for (i of 0.._.topo_stack.items.len) {
            _.topo_stack.items[i].info.deinit(alloc);
        }
        _.topo_stack.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, commit_time: SecondsSinceUnixEpoch, info: CommitInfo): !void {
        switch (_.sorting) {
            TopoSorting.DateOrder => {
                _.date_q.append(alloc, TopoQueueItem {
                    commit_time: commit_time,
                    info: info,
                }) catch return error.OutOfMemory;
                let idx = _.date_q.items.len - 1;
                while (idx > 0) {
                    const parent = (idx - 1) / 2;
                    if (_.date_q.items[idx].commit_time > _.date_q.items[parent].commit_time) {
                        const tmp = _.date_q.items[idx];
                        _.date_q.items[idx] = _.date_q.items[parent];
                        _.date_q.items[parent] = tmp;
                        idx = parent;
                    } else {
                        break;
                    }
                }
            },
            TopoSorting.TopoOrder => {
                _.topo_stack.append(alloc, TopoQueueItem {
                    commit_time: commit_time,
                    info: info,
                }) catch return error.OutOfMemory;
            },
        }
    }

    pub fn pop(*_): CommitInfo? {
        switch (_.sorting) {
            TopoSorting.DateOrder => {
                if (_.date_q.items.len == 0) return null;
                const top = _.date_q.items[0].info;
                const last = _.date_q.pop().?;
                if (_.date_q.items.len > 0) {
                    _.date_q.items[0] = last;
                    let idx: usize = 0;
                    const n = _.date_q.items.len;
                    while (true) {
                        const left = 2 * idx + 1;
                        const right = 2 * idx + 2;
                        let largest = idx;
                        if (left < n && _.date_q.items[left].commit_time > _.date_q.items[largest].commit_time) {
                            largest = left;
                        }
                        if (right < n && _.date_q.items[right].commit_time > _.date_q.items[largest].commit_time) {
                            largest = right;
                        }
                        if (largest == idx) break;
                        const tmp = _.date_q.items[idx];
                        _.date_q.items[idx] = _.date_q.items[largest];
                        _.date_q.items[largest] = tmp;
                        idx = largest;
                    }
                }
                return top;
            },
            TopoSorting.TopoOrder => {
                if (_.topo_stack.items.len == 0) return null;
                return _.topo_stack.pop().?.info;
            },
        }
    }

    /// Sorts initial tips ascending by commit time so LIFO pop yields newest first.
    pub fn initialSort(*_) {
        if (_.sorting != TopoSorting.TopoOrder) return;
        let items = _.topo_stack.items;
        let i: usize = 1;
        while (i < items.len) {
            const key = items[i];
            let j = i;
            while (j > 0 && items[j - 1].commit_time > key.commit_time) {
                items[j] = items[j - 1];
                j -= 1;
            }
            items[j] = key;
            i += 1;
        }
    }
}

/// Evaluates and memoizes `predicate` in `states` (`WALK_SELECTED` / `WALK_REJECTED`).
fn isSelected(
    alloc: std.mem.Allocator,
    states: *std.HashMapUnmanaged(ObjectId, u16, ObjectIdContext, 80),
    predicate: CommitPredicate,
    id: ObjectId,
): !bool {
    if (st := states.getPtr(id)) {
        if ((st.* & WALK_SELECTED) != 0) return true;
        if ((st.* & WALK_REJECTED) != 0) return false;
        const ok = predicate.eval(id.asOid());
        st.* |= if (ok) WALK_SELECTED else WALK_REJECTED;
        return ok;
    }
    const ok = predicate.eval(id.asOid());
    states.put(alloc, id, if (ok) WALK_SELECTED else WALK_REJECTED) catch return error.OutOfMemory;
    return ok;
}

/// Builder for `Topo` topological commit walker.
pub struct TopoBuilder {
    pub finder: ObjectFinder,
    pub predicate: CommitPredicate,
    pub sorting_mode: TopoSorting,
    pub parents_mode: Parents,
    pub tips: std.ArrayList(ObjectId),
    pub tips_seen: IdSet,
    pub ends: std.ArrayList(ObjectId),

    pub static fn init(finder: ObjectFinder): TopoBuilder {
        return TopoBuilder {
            finder: finder,
            predicate: CommitPredicate.acceptAll(),
            sorting_mode: TopoSorting.DateOrder,
            parents_mode: Parents.All,
            tips: std.ArrayList(ObjectId).empty,
            tips_seen: IdSet.init(),
            ends: std.ArrayList(ObjectId).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.tips.deinit(alloc);
        _.tips_seen.deinit(alloc);
        _.ends.deinit(alloc);
    }

    pub fn withPredicate(*_, pred: CommitPredicate) {
        _.predicate = pred;
    }

    pub fn withTips(*_, alloc: std.mem.Allocator, tip_ids: []const ObjectId): !void {
        for (tip of tip_ids) {
            const inserted = _.tips_seen.insert(alloc, tip) catch return error.OutOfMemory;
            if (inserted) {
                _.tips.append(alloc, tip) catch return error.OutOfMemory;
            }
        }
    }

    pub fn withEnds(*_, alloc: std.mem.Allocator, end_ids: []const ObjectId): !void {
        for (e of end_ids) {
            _.ends.append(alloc, e) catch return error.OutOfMemory;
        }
    }

    pub fn setSorting(*_, s: TopoSorting) {
        _.sorting_mode = s;
    }

    pub fn setParents(*_, p: Parents) {
        _.parents_mode = p;
    }

    /// Builds and initializes a `Topo` walker.
    pub fn build(*_, alloc: std.mem.Allocator): !Topo {
        let w = Topo {
            finder: _.finder,
            predicate: _.predicate,
            indegrees: .{},
            states: .{},
            explore_queue: PriorityQueueI128.new(),
            indegree_queue: PriorityQueueI128.new(),
            topo_queue: TopoQueue.init(_.sorting_mode),
            parents_mode: _.parents_mode,
            min_gen: GENERATION_NUMBER_INFINITY,
            buf: std.ArrayList(u8).empty,
            parents_buf: std.ArrayList(u8).empty,
        };
        errdefer w.deinit(alloc);

        // Filter tips by predicate.
        let active_tips = std.ArrayList(ObjectId).empty;
        defer active_tips.deinit(alloc);
        for (tip of _.tips.items) {
            if (try isSelected(alloc, &w.states, w.predicate, tip)) {
                active_tips.append(alloc, tip) catch return error.OutOfMemory;
            }
        }

        const tip_flags: u16 = WALK_SEEN | WALK_EXPLORED | WALK_IN_DEGREE;
        const end_flags: u16 = tip_flags | WALK_UNINTERESTING | WALK_BOTTOM;

        for (tip of active_tips.items) {
            w.indegrees.put(alloc, tip, 1) catch return error.OutOfMemory;
            let meta = try findCommitMeta(alloc, w.finder, tip.asOid(), &w.buf);
            const gen = meta.generation;
            const ts = meta.commit_time;
            meta.deinit(alloc);

            if (gen < w.min_gen) w.min_gen = gen;
            try w.orState(alloc, tip, tip_flags);
            const key = genTimeKey(gen, ts);
            w.explore_queue.insert(alloc, key, tip) catch return error.OutOfMemory;
            w.indegree_queue.insert(alloc, key, tip) catch return error.OutOfMemory;
        }

        for (end_id of _.ends.items) {
            w.indegrees.put(alloc, end_id, 1) catch return error.OutOfMemory;
            let meta = try findCommitMeta(alloc, w.finder, end_id.asOid(), &w.buf);
            const gen = meta.generation;
            const ts = meta.commit_time;
            meta.deinit(alloc);

            if (gen < w.min_gen) w.min_gen = gen;
            try w.orState(alloc, end_id, end_flags);
            const key = genTimeKey(gen, ts);
            w.explore_queue.insert(alloc, key, end_id) catch return error.OutOfMemory;
            w.indegree_queue.insert(alloc, key, end_id) catch return error.OutOfMemory;
        }

        if (_.ends.items.len > 0) {
            let sorted_tips = std.ArrayList(ObjectId).empty;
            defer sorted_tips.deinit(alloc);
            sorted_tips.appendSlice(alloc, active_tips.items) catch return error.OutOfMemory;
            sortObjectIds(sorted_tips.items);

            let hidden = try computeHiddenFrontier(
                alloc,
                sorted_tips.items,
                _.ends.items,
                w.finder,
                w.parents_mode,
                w.predicate,
            );
            defer hidden.deinit(alloc);

            let hit = hidden.map.keyIterator();
            while (hid := hit.next()) {
                try w.orState(alloc, hid.*, WALK_SEEN | WALK_UNINTERESTING | WALK_PRUNED);
            }
            for (end_id of _.ends.items) {
                try w.orState(alloc, end_id, WALK_SEEN | WALK_UNINTERESTING | WALK_PRUNED);
            }
        }

        try w.computeIndegreesToDepth(alloc, w.min_gen);

        for (tip of active_tips.items) {
            const deg = w.indegrees.get(tip) orelse return error.MissingIndegree;
            const st = w.states.get(tip) orelse 0;
            if (deg != 1 || (st & WALK_UNINTERESTING) != 0) continue;

            let meta = try findCommitMeta(alloc, w.finder, tip.asOid(), &w.buf);
            defer meta.deinit(alloc);
            const gen_opt: u32? = if (meta.generation != GENERATION_NUMBER_INFINITY) meta.generation else null;
            let info = CommitInfo.init(tip, gen_opt, meta.commit_time);
            errdefer info.deinit(alloc);
            let pidx: usize = 0;
            while (pidx < meta.parents.items.len) {
                info.parent_ids.append(alloc, meta.parents.items[pidx]) catch return error.OutOfMemory;
                pidx += 1;
                if (w.parents_mode == Parents.First) break;
            }
            try w.topo_queue.push(alloc, meta.commit_time, info);
        }

        w.topo_queue.initialSort();
        return w;
    }
}

/// Topological commit walker implementing `--topo-order` and `--date-order`.
pub struct Topo {
    pub finder: ObjectFinder,
    pub predicate: CommitPredicate,
    pub indegrees: std.HashMapUnmanaged(ObjectId, i32, ObjectIdContext, 80),
    pub states: std.HashMapUnmanaged(ObjectId, u16, ObjectIdContext, 80),
    pub explore_queue: PriorityQueueI128,
    pub indegree_queue: PriorityQueueI128,
    pub topo_queue: TopoQueue,
    pub parents_mode: Parents,
    pub min_gen: u32,
    pub buf: std.ArrayList(u8),
    pub parents_buf: std.ArrayList(u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.indegrees.deinit(alloc);
        _.states.deinit(alloc);
        _.explore_queue.deinit(alloc);
        _.indegree_queue.deinit(alloc);
        _.topo_queue.deinit(alloc);
        _.buf.deinit(alloc);
        _.parents_buf.deinit(alloc);
    }

    fn orState(*_, alloc: std.mem.Allocator, id: ObjectId, flags: u16): !void {
        if (ptr := _.states.getPtr(id)) {
            ptr.* |= flags;
        } else {
            _.states.put(alloc, id, flags) catch return error.OutOfMemory;
        }
    }

    fn collectParentsFiltered(
        *_,
        alloc: std.mem.Allocator,
        id: ObjectId,
        first_only: bool,
        ignore_predicate: bool,
    ): !std.ArrayList(TopoParent) {
        let out = std.ArrayList(TopoParent).empty;
        errdefer out.deinit(alloc);

        let meta = try findCommitMeta(alloc, _.finder, id.asOid(), &_.buf);
        defer meta.deinit(alloc);

        let pidx: usize = 0;
        while (pidx < meta.parents.items.len) {
            const pid = meta.parents.items[pidx];
            pidx += 1;

            if (ignore_predicate || (try isSelected(alloc, &_.states, _.predicate, pid))) {
                let pmeta = try findCommitMeta(alloc, _.finder, pid.asOid(), &_.parents_buf);
                const pgen = pmeta.generation;
                const pts = pmeta.commit_time;
                pmeta.deinit(alloc);
                out.append(alloc, TopoParent {
                    commit_id: pid,
                    generation: pgen,
                    commit_time: pts,
                }) catch return error.OutOfMemory;
            }
            if (first_only) break;
        }
        return out;
    }

    fn collectParents(*_, alloc: std.mem.Allocator, id: ObjectId): !std.ArrayList(TopoParent) {
        const st = _.states.get(id) orelse 0;
        if ((st & WALK_PRUNED) != 0) {
            return std.ArrayList(TopoParent).empty;
        }
        const uninteresting = (st & WALK_UNINTERESTING) != 0;
        const first_only = (_.parents_mode == Parents.First) && !uninteresting;
        return _.collectParentsFiltered(alloc, id, first_only, uninteresting);
    }

    fn collectAllParents(*_, alloc: std.mem.Allocator, id: ObjectId): !std.ArrayList(TopoParent) {
        return _.collectParentsFiltered(alloc, id, false, true);
    }

    fn computeIndegreesToDepth(*_, alloc: std.mem.Allocator, gen_cutoff: u32): !void {
        while (top := _.indegree_queue.peek()) {
            const gen = genFromKey(top.key);
            if (gen >= gen_cutoff) {
                try _.indegreeWalkStep(alloc);
            } else {
                break;
            }
        }
    }

    fn indegreeWalkStep(*_, alloc: std.mem.Allocator): !void {
        if (popped := _.indegree_queue.pop()) {
            const gen = genFromKey(popped.key);
            const id = popped.value;
            try _.exploreToDepth(alloc, gen);

            let parents = try _.collectParents(alloc, id);
            defer parents.deinit(alloc);

            for (parent of parents.items) {
                if (deg := _.indegrees.getPtr(parent.commit_id)) {
                    deg.* += 1;
                } else {
                    _.indegrees.put(alloc, parent.commit_id, 2) catch return error.OutOfMemory;
                }

                let pst = _.states.getPtr(parent.commit_id) orelse return error.MissingState;
                if ((pst.* & WALK_IN_DEGREE) == 0) {
                    pst.* |= WALK_IN_DEGREE;
                    _.indegree_queue.insert(
                        alloc,
                        genTimeKey(parent.generation, parent.commit_time),
                        parent.commit_id,
                    ) catch return error.OutOfMemory;
                }
            }
        }
    }

    fn exploreToDepth(*_, alloc: std.mem.Allocator, gen_cutoff: u32): !void {
        while (top := _.explore_queue.peek()) {
            const gen = genFromKey(top.key);
            if (gen >= gen_cutoff) {
                try _.exploreWalkStep(alloc);
            } else {
                break;
            }
        }
    }

    fn exploreWalkStep(*_, alloc: std.mem.Allocator): !void {
        if (popped := _.explore_queue.pop()) {
            const id = popped.value;
            let parents = try _.collectParents(alloc, id);
            defer parents.deinit(alloc);
            try _.processParents(alloc, id, parents.items);

            for (parent of parents.items) {
                let pst = _.states.getPtr(parent.commit_id) orelse return error.MissingState;
                if ((pst.* & WALK_EXPLORED) == 0) {
                    pst.* |= WALK_EXPLORED;
                    _.explore_queue.insert(
                        alloc,
                        genTimeKey(parent.generation, parent.commit_time),
                        parent.commit_id,
                    ) catch return error.OutOfMemory;
                }
            }
        }
    }

    fn processParents(*_, alloc: std.mem.Allocator, id: ObjectId, parents: []const TopoParent): !void {
        let st_ptr = _.states.getPtr(id) orelse return error.MissingState;
        if ((st_ptr.* & WALK_ADDED) != 0) return;
        st_ptr.* |= WALK_ADDED;
        const is_uninteresting = (st_ptr.* & WALK_UNINTERESTING) != 0;

        if (is_uninteresting) {
            for (parent of parents) {
                let grand = try _.collectAllParents(alloc, parent.commit_id);
                defer grand.deinit(alloc);
                for (gp of grand.items) {
                    try _.markUninteresting(alloc, gp);
                }
                try _.markUninteresting(alloc, parent);
            }
        } else {
            for (parent of parents) {
                if (!_.states.contains(parent.commit_id)) {
                    _.states.put(alloc, parent.commit_id, WALK_SEEN) catch return error.OutOfMemory;
                }
            }
        }
    }

    fn markUninteresting(*_, alloc: std.mem.Allocator, parent: TopoParent): !void {
        if (!_.states.contains(parent.commit_id)) {
            _.states.put(alloc, parent.commit_id, WALK_SEEN) catch return error.OutOfMemory;
        }
        let st = _.states.getPtr(parent.commit_id).?;
        if ((st.* & WALK_UNINTERESTING) != 0) return;
        st.* |= WALK_UNINTERESTING;
        if ((st.* & WALK_ADDED) != 0) {
            st.* &= ~WALK_ADDED;
            _.explore_queue.insert(
                alloc,
                genTimeKey(parent.generation, parent.commit_time),
                parent.commit_id,
            ) catch return error.OutOfMemory;
        }
    }

    fn expandTopoWalk(*_, alloc: std.mem.Allocator, id: ObjectId): !void {
        let parents = try _.collectParents(alloc, id);
        defer parents.deinit(alloc);
        try _.processParents(alloc, id, parents.items);

        for (p of parents.items) {
            const pst = _.states.get(p.commit_id) orelse return error.MissingState;
            if ((pst & WALK_UNINTERESTING) != 0) continue;

            if (p.generation < _.min_gen) {
                _.min_gen = p.generation;
                try _.computeIndegreesToDepth(alloc, _.min_gen);
            }

            let deg = _.indegrees.getPtr(p.commit_id) orelse return error.MissingIndegree;
            deg.* -= 1;
            if (deg.* != 1) continue;

            let pmeta = try findCommitMeta(alloc, _.finder, p.commit_id.asOid(), &_.buf);
            defer pmeta.deinit(alloc);

            const gen_opt: u32? = if (p.generation != GENERATION_NUMBER_INFINITY) p.generation else null;
            let info = CommitInfo.init(p.commit_id, gen_opt, p.commit_time);
            errdefer info.deinit(alloc);
            let pidx: usize = 0;
            while (pidx < pmeta.parents.items.len) {
                info.parent_ids.append(alloc, pmeta.parents.items[pidx]) catch return error.OutOfMemory;
                pidx += 1;
                if (_.parents_mode == Parents.First) break;
            }
            try _.topo_queue.push(alloc, p.commit_time, info);
        }
    }

    /// Advances the topological walker and returns the next `CommitInfo`, or `null` when done.
    pub fn next(*_, alloc: std.mem.Allocator): !CommitInfo? {
        const commit = _.topo_queue.pop() orelse return null;
        let deg = _.indegrees.getPtr(commit.id) orelse {
            let owned = commit;
            owned.deinit(alloc);
            return error.MissingIndegree;
        };
        deg.* = 0;
        _.expandTopoWalk(alloc, commit.id) catch |e| {
            let owned = commit;
            owned.deinit(alloc);
            return e;
        };
        return commit;
    }

    /// Collects all commits yielded by this topological walker.
    pub fn collectAll(*_, alloc: std.mem.Allocator): !std.ArrayList(CommitInfo) {
        let out = std.ArrayList(CommitInfo).empty;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[i].deinit(alloc);
            }
            out.deinit(alloc);
        }
        while (info := try _.next(alloc)) {
            out.append(alloc, info) catch {
                let owned = info;
                owned.deinit(alloc);
                return error.OutOfMemory;
            };
        }
        return out;
    }
}
