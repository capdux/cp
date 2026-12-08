import {
    PromiseError, PromiseState, PromiseValue, SettledStatus, SettledResult, NodeCallbackFn,
} from "./value.cp";
import { PromisePool } from "./core.cp";
const std = @import("std");

pub fn all(pool: *PromisePool, ids: []const usize): !usize {
    const out_id = try pool.create();
    if (ids.len == 0) {
        const empty = try pool.allocValueList(&.{});
        try pool.resolve(out_id, PromiseValue{ .list = empty });
        return out_id;
    }
    * = pool.flush();
    let results = try pool.allocator.alloc(PromiseValue, ids.len);
    defer pool.allocator.free(results);

    let i: usize = 0;
    while (i < ids.len) {
        const st = pool.getState(ids[i]);
        if (st == PromiseState.rejected) {
            try pool.reject(out_id, try pool.getReason(ids[i]));
            return out_id;
        }
        if (st == PromiseState.pending) {
            return out_id;
        }
        results[i] = try pool.getValue(ids[i]);
        i += 1;
    }
    const stored = try pool.allocValueList(results);
    try pool.resolve(out_id, PromiseValue{ .list = stored });
    return out_id;
}

pub fn allSettled(pool: *PromisePool, allocator: std.mem.Allocator, ids: []const usize): ![]SettledResult {
    * = pool.flush();
    let out = try allocator.alloc(SettledResult, ids.len);
    let i: usize = 0;
    while (i < ids.len) {
        const st = pool.getState(ids[i]);
        if (st == PromiseState.fulfilled) {
            out[i] = SettledResult{ .status = SettledStatus.fulfilled, .value = try pool.getValue(ids[i]) };
        } else {
            out[i] = SettledResult{ .status = SettledStatus.rejected, .value = pool.getReason(ids[i]) catch PromiseValue{ .none = {} } };
        }
        i += 1;
    }
    return out;
}

pub fn race(pool: *PromisePool, ids: []const usize): !usize {
    const out_id = try pool.create();
    * = pool.flush();
    for (pid in ids) {
        const st = pool.getState(pid);
        if (st == PromiseState.fulfilled) {
            try pool.resolve(out_id, try pool.getValue(pid));
            return out_id;
        }
        if (st == PromiseState.rejected) {
            try pool.reject(out_id, try pool.getReason(pid));
            return out_id;
        }
    }
    return out_id;
}

pub fn promiseAny(pool: *PromisePool, ids: []const usize): !usize {
    const out_id = try pool.create();
    * = pool.flush();
    if (ids.len == 0) {
        try pool.reject(out_id, PromiseValue.errStr("AggregateError: All promises were rejected"));
        return out_id;
    }
    let rejected_count: usize = 0;
    for (pid in ids) {
        const st = pool.getState(pid);
        if (st == PromiseState.fulfilled) {
            try pool.resolve(out_id, try pool.getValue(pid));
            return out_id;
        }
        if (st == PromiseState.rejected) {
            rejected_count += 1;
        }
    }
    if (rejected_count == ids.len) {
        try pool.reject(out_id, PromiseValue.errStr("AggregateError: All promises were rejected"));
    }
    return out_id;
}

pub struct NodeCallback {
    pub func: NodeCallbackFn,
    pub ctx: (*anyopaque)? = null,
}

pub fn nodeify(pool: *PromisePool, id: usize, cb: NodeCallback): !void {
    * = pool.flush();
    const st = pool.getState(id);
    if (st == PromiseState.fulfilled) {
        const val = try pool.getValue(id);
        zig { cb.func(cb.ctx, null, val); }
    } else if (st == PromiseState.rejected) {
        const reason = try pool.getReason(id);
        const msg: string? = reason.asStr() ?? "Error";
        const none_val = PromiseValue{ .none = {} };
        zig { cb.func(cb.ctx, msg, none_val); }
    }
}

pub const NodeAsyncFn = *const fn (ctx: ?*anyopaque, input: PromiseValue) HandlerOutcome;

pub struct NodeAsync {
    pub func: NodeAsyncFn,
    pub ctx: (*anyopaque)? = null,
}

pub fn denodeify(pool: *PromisePool, target: NodeAsync, input: PromiseValue): !usize {
    const id = try pool.create();
    let outcome = HandlerOutcome{};
    zig { outcome = target.func(target.ctx, input); }
    if (outcome.is_error) {
        try pool.reject(id, outcome.value);
    } else {
        try pool.resolve(id, outcome.value);
    }
    return id;
}
