import {
    PromiseError, PromiseState, PromiseValue, HandlerOutcome, TransformFn, FinallyFn, NodeCallbackFn,
} from "./value.cp";
import { AsapQueue, Microtask } from "./scheduler.cp";
import { RejectionTracker } from "./rejection_tracking.cp";
const std = @import("std");

pub struct DeferredHandler {
    pub on_fulfilled: TransformFn? = null,
    pub on_rejected: TransformFn? = null,
    pub on_finally: FinallyFn? = null,
    pub ctx: (*anyopaque)? = null,
    pub next_promise: usize,
    pub is_done_terminal: bool = false,
}

pub struct PromiseNode {
    pub state: PromiseState = PromiseState.pending,
    pub value: PromiseValue = PromiseValue{ .none = {} },
    pub handled: bool = false,
    pub rejection_id: usize? = null,
    pub deferreds: std.ArrayListUnmanaged(DeferredHandler),
}

pub struct PromisePool {
    pub allocator: std.mem.Allocator,
    pub nodes: std.ArrayListUnmanaged(PromiseNode),
    pub queue: AsapQueue,
    pub tracker: RejectionTracker,
    pub now_ms: u64 = 0,
    pub synchronous_enabled: bool = true,
    scheduled_handlers: std.ArrayListUnmanaged(DeferredHandler),
    owned_lists: std.ArrayListUnmanaged([]PromiseValue),

    pub static fn init(allocator: std.mem.Allocator): PromisePool {
        return PromisePool{
            .allocator = allocator,
            .nodes = .empty,
            .queue = AsapQueue.init(allocator),
            .tracker = RejectionTracker.init(allocator),
            .scheduled_handlers = .empty,
            .owned_lists = .empty,
        };
    }

    pub fn deinit(*_) {
        for (*n in _.nodes.items) {
            n.deferreds.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
        _.scheduled_handlers.deinit(_.allocator);
        for (lst in _.owned_lists.items) {
            unsafe { _.allocator.free(lst); }
        }
        _.owned_lists.deinit(_.allocator);
        _.queue.deinit();
        _.tracker.deinit();
    }

    pub fn allocValueList(*_, items: []const PromiseValue): ![]const PromiseValue {
        const dup = try unsafe { _.allocator.dupe(PromiseValue, items) };
        try _.owned_lists.append(_.allocator, dup);
        return dup;
    }

    pub fn create(*_): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(_.allocator, PromiseNode{ .deferreds = .empty });
        return id;
    }

    pub fn resolveValue(*_, val: PromiseValue): !usize {
        const id = try _.create();
        try _.resolve(id, val);
        return id;
    }

    pub fn rejectReason(*_, reason: PromiseValue): !usize {
        const id = try _.create();
        try _.reject(id, reason);
        return id;
    }

    fn unwrapAdopted(id: usize): usize {
        let cur = id;
        while (cur < _.nodes.items.len and _.nodes.items[cur].state == PromiseState.adopted) {
            cur = switch (_.nodes.items[cur].value) {
                .promise_id => |target| target,
                else => break,
            };
        }
        return cur;
    }

    pub fn resolve(*_, id: usize, new_val: PromiseValue): !void {
        if (id >= _.nodes.items.len) return PromiseError.InvalidHandle;
        if (_.nodes.items[id].state != PromiseState.pending) return;

        switch (new_val) {
            .promise_id => |target_id| {
                if (target_id == id) {
                    try _.reject(id, PromiseValue.errStr("TypeError: A promise cannot be resolved with itself."));
                    return;
                }
                _.nodes.items[id].state = PromiseState.adopted;
                _.nodes.items[id].value = new_val;
                try _.finale(id);
                return;
            },
            else => {},
        }
        _.nodes.items[id].state = PromiseState.fulfilled;
        _.nodes.items[id].value = new_val;
        try _.finale(id);
    }

    pub fn reject(*_, id: usize, reason: PromiseValue): !void {
        if (id >= _.nodes.items.len) return PromiseError.InvalidHandle;
        if (_.nodes.items[id].state != PromiseState.pending) return;
        _.nodes.items[id].state = PromiseState.rejected;
        _.nodes.items[id].value = reason;
        if (!_.nodes.items[id].handled and _.nodes.items[id].deferreds.items.len == 0) {
            _.nodes.items[id].rejection_id = try _.tracker.onReject(reason, _.now_ms);
        }
        try _.finale(id);
    }

    fn finale(*_, id: usize): !void {
        const count = _.nodes.items[id].deferreds.items.len;
        let i: usize = 0;
        while (i < count) {
            const h = _.nodes.items[id].deferreds.items[i];
            try _.handle(id, h);
            i += 1;
        }
        _.nodes.items[id].deferreds.clearRetainingCapacity();
    }

    fn handle(*_, raw_id: usize, handler: DeferredHandler): !void {
        const id = _.unwrapAdopted(raw_id);
        _.nodes.items[id].handled = true;
        if (rid := _.nodes.items[id].rejection_id) {
            _.tracker.onHandle(rid);
            _.nodes.items[id].rejection_id = null;
        }
        if (_.nodes.items[id].state == PromiseState.pending) {
            try _.nodes.items[id].deferreds.append(_.allocator, handler);
            return;
        }
        const h_idx = _.scheduled_handlers.items.len;
        try _.scheduled_handlers.append(_.allocator, handler);
        try _.queue.enqueue(Microtask{
            .run = &runDeferredMicrotask,
            .ctx = _,
            .arg0 = id,
            .arg1 = h_idx,
        });
    }

    pub fn then(*_, id: usize, on_fulfilled: TransformFn?, on_rejected: TransformFn?, ctx: (*anyopaque)?): !usize {
        if (id >= _.nodes.items.len) return PromiseError.InvalidHandle;
        const next_id = try _.create();
        try _.handle(id, DeferredHandler{
            .on_fulfilled = on_fulfilled,
            .on_rejected = on_rejected,
            .ctx = ctx,
            .next_promise = next_id,
        });
        return next_id;
    }

    pub fn catchError(*_, id: usize, on_rejected: TransformFn, ctx: (*anyopaque)?): !usize {
        return try _.then(id, null, on_rejected, ctx);
    }

    pub fn finallyHook(*_, id: usize, on_finally: FinallyFn, ctx: (*anyopaque)?): !usize {
        if (id >= _.nodes.items.len) return PromiseError.InvalidHandle;
        const next_id = try _.create();
        try _.handle(id, DeferredHandler{
            .on_finally = on_finally,
            .ctx = ctx,
            .next_promise = next_id,
        });
        return next_id;
    }

    pub fn done(*_, id: usize, on_fulfilled: TransformFn?, on_rejected: TransformFn?, ctx: (*anyopaque)?): !void {
        if (id >= _.nodes.items.len) return PromiseError.InvalidHandle;
        const sink_id = try _.create();
        try _.handle(id, DeferredHandler{
            .on_fulfilled = on_fulfilled,
            .on_rejected = on_rejected,
            .ctx = ctx,
            .next_promise = sink_id,
            .is_done_terminal = true,
        });
    }

    pub fn flush(*_): usize {
        return _.queue.flush();
    }

    pub fn getState(id: usize): PromiseState {
        const cur = _.unwrapAdopted(id);
        return _.nodes.items[cur].state;
    }

    pub fn isPending(id: usize): bool { return _.getState(id) == PromiseState.pending; }
    pub fn isFulfilled(id: usize): bool { return _.getState(id) == PromiseState.fulfilled; }
    pub fn isRejected(id: usize): bool { return _.getState(id) == PromiseState.rejected; }

    pub fn getValue(id: usize): !PromiseValue {
        const cur = _.unwrapAdopted(id);
        if (_.nodes.items[cur].state != PromiseState.fulfilled) return PromiseError.NotFulfilled;
        return _.nodes.items[cur].value;
    }

    pub fn getReason(id: usize): !PromiseValue {
        const cur = _.unwrapAdopted(id);
        if (_.nodes.items[cur].state != PromiseState.rejected) return PromiseError.NotRejected;
        return _.nodes.items[cur].value;
    }
}

fn runDeferredMicrotask(ctx: (*anyopaque)?, id: usize, h_idx: usize) {
    let pool: *PromisePool = unsafe { @ptrCast(@alignCast(ctx.?)) };
    const node = &pool.nodes.items[id];
    const h = pool.scheduled_handlers.items[h_idx];
    const state = node.state;
    const val = node.value;

    if (fin := h.on_finally) {
        fin(h.ctx);
        if (state == PromiseState.fulfilled) {
            pool.resolve(h.next_promise, val) catch {};
        } else {
            pool.reject(h.next_promise, val) catch {};
        }
        return;
    }

    const cb = if (state == PromiseState.fulfilled) h.on_fulfilled else h.on_rejected;
    if (cb == null) {
        if (state == PromiseState.fulfilled) {
            pool.resolve(h.next_promise, val) catch {};
        } else {
            pool.reject(h.next_promise, val) catch {};
        }
        return;
    }
    const outcome = cb.?(h.ctx, val);
    if (outcome.is_error) {
        pool.reject(h.next_promise, outcome.value) catch {};
    } else {
        pool.resolve(h.next_promise, outcome.value) catch {};
    }
}
