// Simple commit ancestry traversal (`Simple`, `CommitTimeOrder`, `SimpleSorting`, `computeHiddenFrontier`).

const std = @import("std");
import { Kind as HashKind, Oid, ObjectId } from "gix-hash";
import {
    GENERATION_NUMBER_INFINITY,
    GENERATION_NUMBER_MAX,
    ObjectFinder,
    ObjectIdContext,
    SecondsSinceUnixEpoch,
    PriorityQueueI64,
    PriorityQueueI128,
    TraverseError,
    Parents,
    CommitInfo,
    CommitPredicate,
    IdSet,
    findCommitMeta,
    binarySearchObjectId,
    sortObjectIds,
} from "./commit_common.cp";

/// Order in which to prioritize commits when sorting by commit time.
pub enum CommitTimeOrder {
    /// Sort commits newest first.
    NewestFirst,
    /// Sort commits oldest first.
    OldestFirst,

    pub static fn defaultValue(): CommitTimeOrder {
        return CommitTimeOrder.NewestFirst;
    }
}

/// Specify how to sort commits during a `Simple` traversal.
pub enum SimpleSorting {
    /// Commits are yielded in breadth-first graph order.
    breadth_first: void,
    /// Commits are yielded ordered by commit timestamp.
    by_commit_time: CommitTimeOrder,
    /// Ordered by commit timestamp, stopping once queued commits are older than `seconds`.
    by_commit_time_cutoff: struct {
        order: CommitTimeOrder,
        seconds: SecondsSinceUnixEpoch,
    },

    pub static fn defaultValue(): SimpleSorting {
        return SimpleSorting.breadth_first;
    }
}

/// Paint flags used by `computeHiddenFrontier`.
pub const PAINT_VISIBLE: u8 = 1 << 0;
pub const PAINT_HIDDEN: u8 = 1 << 1;
pub const PAINT_STALE: u8 = 1 << 2;

struct PaintNode {
    pub flags: u8,
    pub generation: u32,
    pub commit_time: SecondsSinceUnixEpoch,
    pub parents: std.ArrayList(ObjectId),
}

fn paintPriorityKey(gen: u32, ts: SecondsSinceUnixEpoch): i128 {
    return (@as(i128, @intCast(gen)) << 64) | (@as(i128, @as(u64, @bitCast(ts))));
}

fn timeQueueKey(ts: SecondsSinceUnixEpoch, order: CommitTimeOrder): i64 {
    return switch (order) {
        CommitTimeOrder.NewestFirst => ts,
        CommitTimeOrder.OldestFirst => if (ts == std.math.minInt(i64)) std.math.maxInt(i64) else -ts,
    };
}

fn loadOrInsertPaintNode(
    alloc: std.mem.Allocator,
    nodes: *std.HashMapUnmanaged(ObjectId, PaintNode, ObjectIdContext, 80),
    finder: ObjectFinder,
    buf: *std.ArrayList(u8),
    id: ObjectId,
): !*PaintNode {
    if (existing := nodes.getPtr(id)) {
        return existing;
    }
    let meta = try findCommitMeta(alloc, finder, id.asOid(), buf);
    errdefer meta.deinit(alloc);
    nodes.put(alloc, id, PaintNode {
        flags: 0,
        generation: meta.generation,
        commit_time: meta.commit_time,
        parents: meta.parents,
    }) catch return error.OutOfMemory;
    return nodes.getPtr(id).?;
}

/// Computes the hidden frontier where visible ancestry meets hidden ancestry,
/// matching Git's `limit_list()` / `gix_traverse::commit::simple::compute_hidden_frontier`.
pub fn computeHiddenFrontier(
    alloc: std.mem.Allocator,
    visible_tips_sorted: []const ObjectId,
    hidden_tips: []const ObjectId,
    finder: ObjectFinder,
    parents_mode: Parents,
    predicate: CommitPredicate,
): !IdSet {
    let nodes: std.HashMapUnmanaged(ObjectId, PaintNode, ObjectIdContext, 80) = .{};
    defer {
        let it = nodes.valueIterator();
        while (node := it.next()) {
            node.parents.deinit(alloc);
        }
        nodes.deinit(alloc);
    }

    let queue = PriorityQueueI128.new();
    defer queue.deinit(alloc);

    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(alloc);

    let unhidden_tips: usize = visible_tips_sorted.len;
    let last_visible_time: SecondsSinceUnixEpoch = std.math.maxInt(SecondsSinceUnixEpoch);
    let slop: usize = 5;
    let stopped_on_date = false;
    let visible_only = IdSet.init();
    defer visible_only.deinit(alloc);

    for (vis of visible_tips_sorted) {
        let node = try loadOrInsertPaintNode(alloc, &nodes, finder, &buf, vis);
        node.flags |= PAINT_VISIBLE;
        * = visible_only.insert(alloc, vis) catch return error.OutOfMemory;
        queue.insert(alloc, paintPriorityKey(node.generation, node.commit_time), vis) catch return error.OutOfMemory;
    }

    for (hid of hidden_tips) {
        let node = try loadOrInsertPaintNode(alloc, &nodes, finder, &buf, hid);
        if (node.flags == PAINT_VISIBLE) {
            if (unhidden_tips > 0) unhidden_tips -= 1;
            * = visible_only.remove(hid);
        }
        node.flags |= PAINT_HIDDEN;
        queue.insert(alloc, paintPriorityKey(node.generation, node.commit_time), hid) catch return error.OutOfMemory;
    }

    while (!queue.isEmpty()) {
        // Check if any queued commit still needs propagation.
        let any_active = false;
        for (item of queue.items.items) {
            if (n := nodes.getPtr(item.value)) {
                const valid_gen = n.generation >= 1 && n.generation < GENERATION_NUMBER_MAX;
                if ((n.flags & PAINT_STALE) == 0 || !valid_gen) {
                    any_active = true;
                    break;
                }
            }
        }
        if (!any_active || unhidden_tips == 0) break;

        const popped = queue.pop() orelse break;
        const commit_id = popped.value;
        const commit_ptr = nodes.getPtr(commit_id) orelse continue;

        let flags = commit_ptr.flags;
        const commit_time = commit_ptr.commit_time;
        const use_date_cutoff = !(commit_ptr.generation >= 1 && commit_ptr.generation < GENERATION_NUMBER_MAX);

        // Copy parent ids so HashMap mutation cannot invalidate slice.
        let parent_copy = std.ArrayList(ObjectId).empty;
        defer parent_copy.deinit(alloc);
        parent_copy.appendSlice(alloc, commit_ptr.parents.items) catch return error.OutOfMemory;

        if ((flags & PAINT_HIDDEN) == 0) {
            last_visible_time = commit_time;
            * = visible_only.remove(commit_id);
        }
        if (flags == (PAINT_VISIBLE | PAINT_HIDDEN)) {
            flags |= PAINT_STALE;
        }

        let pidx: usize = 0;
        while (pidx < parent_copy.items.len) {
            const pid = parent_copy.items[pidx];
            pidx += 1;

            if ((flags & PAINT_HIDDEN) == 0) {
                if (pidx > 1 && parents_mode == Parents.First) break;
                if (!predicate.eval(pid.asOid())) continue;
            }

            let pnode = try loadOrInsertPaintNode(alloc, &nodes, finder, &buf, pid);
            if ((pnode.flags & flags) != flags) {
                if ((flags & PAINT_HIDDEN) != 0 && pnode.flags == PAINT_VISIBLE) {
                    * = visible_only.remove(pid);
                    if (binarySearchObjectId(visible_tips_sorted, pid) && unhidden_tips > 0) {
                        unhidden_tips -= 1;
                    }
                }
                pnode.flags |= flags;
                if (pnode.flags == PAINT_VISIBLE) {
                    * = visible_only.insert(alloc, pid) catch return error.OutOfMemory;
                }
                queue.insert(alloc, paintPriorityKey(pnode.generation, pnode.commit_time), pid) catch return error.OutOfMemory;
            }
        }

        if (use_date_cutoff && (flags & PAINT_HIDDEN) != 0) {
            let keep_going = false;
            for (item of queue.items.items) {
                if (n := nodes.getPtr(item.value)) {
                    if ((n.flags & PAINT_HIDDEN) == 0 || n.commit_time >= last_visible_time) {
                        keep_going = true;
                        break;
                    }
                }
            }
            if (keep_going) {
                slop = 5;
            } else {
                slop -= 1;
                if (slop == 0) {
                    stopped_on_date = true;
                    break;
                }
            }
        }
    }

    let hidden_set = IdSet.init();
    errdefer hidden_set.deinit(alloc);

    if (stopped_on_date) {
        // Also include all commits currently painted HIDDEN.
        let it = nodes.iterator();
        while (entry := it.next()) {
            if ((entry.value_ptr.flags & PAINT_HIDDEN) != 0) {
                * = hidden_set.insert(alloc, entry.key_ptr.*) catch return error.OutOfMemory;
            }
        }
    } else {
        let it = nodes.iterator();
        while (entry := it.next()) {
            if ((entry.value_ptr.flags & PAINT_HIDDEN) != 0) {
                * = hidden_set.insert(alloc, entry.key_ptr.*) catch return error.OutOfMemory;
            }
        }
    }

    return hidden_set;
}

/// Reusable state for `Simple` commit traversals.
pub struct SimpleState {
    pub next: std.ArrayList(ObjectId),
    pub next_head: usize,
    pub queue: PriorityQueueI64,
    pub buf: std.ArrayList(u8),
    pub object_hash: HashKind,
    pub seen: IdSet,
    pub hidden: IdSet,
    pub hidden_tips: std.ArrayList(ObjectId),
    pub parents_buf: std.ArrayList(u8),

    pub static fn init(): SimpleState {
        return SimpleState {
            next: std.ArrayList(ObjectId).empty,
            next_head: 0,
            queue: PriorityQueueI64.new(),
            buf: std.ArrayList(u8).empty,
            object_hash: HashKind.Sha1,
            seen: IdSet.init(),
            hidden: IdSet.init(),
            hidden_tips: std.ArrayList(ObjectId).empty,
            parents_buf: std.ArrayList(u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.next.deinit(alloc);
        _.queue.deinit(alloc);
        _.buf.deinit(alloc);
        _.seen.deinit(alloc);
        _.hidden.deinit(alloc);
        _.hidden_tips.deinit(alloc);
        _.parents_buf.deinit(alloc);
    }

    pub fn clear(*_) {
        _.next.clearRetainingCapacity();
        _.next_head = 0;
        _.queue.clear();
        _.buf.clearRetainingCapacity();
        _.seen.clear();
        _.hidden.clear();
        _.hidden_tips.clearRetainingCapacity();
        _.parents_buf.clearRetainingCapacity();
    }

    fn pushNext(*_, alloc: std.mem.Allocator, id: ObjectId): !void {
        _.next.append(alloc, id) catch return error.OutOfMemory;
    }

    fn popNext(*_): ObjectId? {
        if (_.next_head >= _.next.items.len) return null;
        const item = _.next.items[_.next_head];
        _.next_head += 1;
        if (_.next_head == _.next.items.len) {
            _.next.clearRetainingCapacity();
            _.next_head = 0;
        }
        return item;
    }
}

/// Fast iterator over the ancestors of one or more starting commits.
pub struct Simple {
    pub finder: ObjectFinder,
    pub predicate: CommitPredicate,
    pub state: SimpleState,
    pub parents_mode: Parents,
    pub sorting_mode: SimpleSorting,
    pub hidden_initialized: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        tips: []const ObjectId,
        finder: ObjectFinder,
    ): !Simple {
        let walker = Simple {
            finder: finder,
            predicate: CommitPredicate.acceptAll(),
            state: SimpleState.init(),
            parents_mode: Parents.All,
            sorting_mode: SimpleSorting.breadth_first,
            hidden_initialized: false,
        };
        errdefer walker.deinit(alloc);

        for (tip of tips) {
            const added = walker.state.seen.insert(alloc, tip) catch return error.OutOfMemory;
            if (added) {
                try walker.state.pushNext(alloc, tip);
            }
        }
        return walker;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.state.deinit(alloc);
    }

    pub fn withPredicate(*_, pred: CommitPredicate) {
        _.predicate = pred;
    }

    pub fn setParents(*_, mode: Parents) {
        _.parents_mode = mode;
    }

    /// Configures commit sorting. When switching to time-based sorting, moves
    /// queued tips from `state.next` into `state.queue`.
    pub fn setSorting(*_, alloc: std.mem.Allocator, sorting: SimpleSorting): !void {
        _.sorting_mode = sorting;
        switch (sorting) {
            .breadth_first => {},
            .by_commit_time => |order| {
                while (tip := _.state.popNext()) {
                    let meta = try findCommitMeta(alloc, _.finder, tip.asOid(), &_.state.buf);
                    const ts = meta.commit_time;
                    meta.deinit(alloc);
                    _.state.queue.insert(alloc, timeQueueKey(ts, order), tip) catch return error.OutOfMemory;
                }
            },
            .by_commit_time_cutoff => |cfg| {
                while (tip := _.state.popNext()) {
                    let meta = try findCommitMeta(alloc, _.finder, tip.asOid(), &_.state.buf);
                    const ts = meta.commit_time;
                    meta.deinit(alloc);
                    _.state.queue.insert(alloc, timeQueueKey(ts, cfg.order), tip) catch return error.OutOfMemory;
                }
            },
        }
    }

    /// Registers hidden tip commits whose ancestry should be excluded from traversal.
    pub fn hide(*_, alloc: std.mem.Allocator, hidden_tips: []const ObjectId): !void {
        for (h of hidden_tips) {
            _.state.hidden_tips.append(alloc, h) catch return error.OutOfMemory;
        }
        _.hidden_initialized = false;
    }

    fn ensureHiddenFrontier(*_, alloc: std.mem.Allocator): !void {
        if (_.hidden_initialized) return;
        _.hidden_initialized = true;
        if (_.state.hidden_tips.items.len == 0) return;

        let visible_tips = std.ArrayList(ObjectId).empty;
        defer visible_tips.deinit(alloc);

        let i = _.state.next_head;
        while (i < _.state.next.items.len) {
            visible_tips.append(alloc, _.state.next.items[i]) catch return error.OutOfMemory;
            i += 1;
        }
        for (item of _.state.queue.items.items) {
            visible_tips.append(alloc, item.value) catch return error.OutOfMemory;
        }
        sortObjectIds(visible_tips.items);

        let frontier = try computeHiddenFrontier(
            alloc,
            visible_tips.items,
            _.state.hidden_tips.items,
            _.finder,
            _.parents_mode,
            _.predicate,
        );
        _.state.hidden.deinit(alloc);
        _.state.hidden = frontier;
    }

    /// Advances the traversal and returns the next `CommitInfo`, or `null` when exhausted.
    pub fn next(*_, alloc: std.mem.Allocator): !CommitInfo? {
        try _.ensureHiddenFrontier(alloc);

        return switch (_.sorting_mode) {
            .breadth_first => try _.nextByTopology(alloc),
            .by_commit_time => |order| try _.nextByCommitDate(alloc, order, null),
            .by_commit_time_cutoff => |cfg| try _.nextByCommitDate(alloc, cfg.order, cfg.seconds),
        };
    }

    fn nextByTopology(*_, alloc: std.mem.Allocator): !CommitInfo? {
        while (oid := _.state.popNext()) {
            if (_.state.hidden.contains(oid)) continue;
            if (!_.predicate.eval(oid.asOid())) continue;

            let meta = try findCommitMeta(alloc, _.finder, oid.asOid(), &_.state.buf);
            defer meta.deinit(alloc);
            _.state.object_hash = meta.object_hash;

            let info = CommitInfo.init(oid, null, null);
            errdefer info.deinit(alloc);

            let pidx: usize = 0;
            while (pidx < meta.parents.items.len) {
                const pid = meta.parents.items[pidx];
                pidx += 1;
                info.parent_ids.append(alloc, pid) catch return error.OutOfMemory;

                if (!_.state.hidden.contains(pid)) {
                    const added = _.state.seen.insert(alloc, pid) catch return error.OutOfMemory;
                    if (added) {
                        try _.state.pushNext(alloc, pid);
                    }
                }
                if (_.parents_mode == Parents.First) break;
            }
            return info;
        }
        return null;
    }

    fn nextByCommitDate(
        *_,
        alloc: std.mem.Allocator,
        order: CommitTimeOrder,
        cutoff: SecondsSinceUnixEpoch?,
    ): !CommitInfo? {
        while (entry := _.state.queue.pop()) {
            const oid = entry.value;
            if (_.state.hidden.contains(oid)) continue;
            if (!_.predicate.eval(oid.asOid())) continue;

            let meta = try findCommitMeta(alloc, _.finder, oid.asOid(), &_.state.buf);
            defer meta.deinit(alloc);
            _.state.object_hash = meta.object_hash;

            if (cut := cutoff) {
                if (meta.commit_time < cut) {
                    if (order == CommitTimeOrder.NewestFirst) {
                        _.state.queue.clear();
                        return null;
                    }
                    continue;
                }
            }

            let info = CommitInfo.init(oid, null, meta.commit_time);
            errdefer info.deinit(alloc);

            let pidx: usize = 0;
            while (pidx < meta.parents.items.len) {
                const pid = meta.parents.items[pidx];
                pidx += 1;
                info.parent_ids.append(alloc, pid) catch return error.OutOfMemory;

                if (!_.state.hidden.contains(pid)) {
                    const added = _.state.seen.insert(alloc, pid) catch return error.OutOfMemory;
                    if (added) {
                        let pmeta = try findCommitMeta(alloc, _.finder, pid.asOid(), &_.state.parents_buf);
                        const pts = pmeta.commit_time;
                        pmeta.deinit(alloc);
                        _.state.queue.insert(alloc, timeQueueKey(pts, order), pid) catch return error.OutOfMemory;
                    }
                }
                if (_.parents_mode == Parents.First) break;
            }
            return info;
        }
        return null;
    }

    /// Collects all remaining commits into an `ArrayList(CommitInfo)`.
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
