// Parallel and serial execution kernels for rayon-cond using std.Thread.

const std = @import("std");
import { ExecMode, ParallelConfig } from "./types.cp";

pub fn execForEach(
    comptime T: type,
    items: []const T,
    mode: ExecMode,
    config: ParallelConfig,
    op: *const fn (T) void,
) {
    const n: usize = items.len;
    if (n == 0) return;

    const threads: usize = if (mode == ExecMode.Parallel) config.effectiveThreads(n) else 1;
    if (threads <= 1) {
        let i: usize = 0;
        while (i < n) {
            op(items[i]);
            i += 1;
        }
        return;
    }

    const WorkerCtx = struct {
        slice: []const T,
        func: *const fn (T) void,
        static fn run(ctx: @This()) {
            let i: usize = 0;
            while (i < ctx.slice.len) {
                ctx.func(ctx.slice[i]);
                i += 1;
            }
        }
    };

    const chunk: usize = (n + threads - 1) / threads;
    let handles: [16]std.Thread? = std.mem.zeroes([16]std.Thread?);
    const max_w: usize = if (threads > 16) 16 else threads;
    let spawned: usize = 0;

    let t: usize = 1;
    while (t < max_w) {
        const start: usize = t * chunk;
        if (start >= n) break;
        const end: usize = if (start + chunk < n) start + chunk else n;
        const ctx = WorkerCtx{ slice: items[start..end], func: op };
        const maybe_h: std.Thread? = std.Thread.spawn(.{}, WorkerCtx.run, .{ctx}) catch null;
        if (h := maybe_h) {
            handles[spawned] = h;
            spawned += 1;
        } else {
            WorkerCtx.run(ctx);
        }
        t += 1;
    }

    const first_end: usize = if (chunk < n) chunk else n;
    WorkerCtx.run(WorkerCtx{ slice: items[0..first_end], func: op });

    let j: usize = 0;
    while (j < spawned) {
        if (h := handles[j]) {
            h.join();
        }
        j += 1;
    }
}

pub fn execMapInto(
    comptime T: type,
    comptime R: type,
    items: []const T,
    out: []R,
    mode: ExecMode,
    config: ParallelConfig,
    map_op: *const fn (T) R,
) {
    const n: usize = items.len;
    if (n == 0) return;

    const threads: usize = if (mode == ExecMode.Parallel) config.effectiveThreads(n) else 1;
    if (threads <= 1) {
        let i: usize = 0;
        while (i < n) {
            out[i] = map_op(items[i]);
            i += 1;
        }
        return;
    }

    const MapCtx = struct {
        src: []const T,
        dst: []R,
        func: *const fn (T) R,
        static fn run(ctx: @This()) {
            let dst = ctx.dst;
            let i: usize = 0;
            while (i < ctx.src.len) {
                dst[i] = ctx.func(ctx.src[i]);
                i += 1;
            }
        }
    };

    const chunk: usize = (n + threads - 1) / threads;
    let handles: [16]std.Thread? = std.mem.zeroes([16]std.Thread?);
    const max_w: usize = if (threads > 16) 16 else threads;
    let spawned: usize = 0;

    let t: usize = 1;
    while (t < max_w) {
        const start: usize = t * chunk;
        if (start >= n) break;
        const end: usize = if (start + chunk < n) start + chunk else n;
        const ctx = MapCtx{ src: items[start..end], dst: out[start..end], func: map_op };
        const maybe_h: std.Thread? = std.Thread.spawn(.{}, MapCtx.run, .{ctx}) catch null;
        if (h := maybe_h) {
            handles[spawned] = h;
            spawned += 1;
        } else {
            MapCtx.run(ctx);
        }
        t += 1;
    }

    const first_end: usize = if (chunk < n) chunk else n;
    MapCtx.run(MapCtx{ src: items[0..first_end], dst: out[0..first_end], func: map_op });

    let j: usize = 0;
    while (j < spawned) {
        if (h := handles[j]) {
            h.join();
        }
        j += 1;
    }
}

pub fn execUpdateInPlace(
    comptime T: type,
    items: []T,
    mode: ExecMode,
    config: ParallelConfig,
    update_op: *const fn (*T) void,
) {
    const n: usize = items.len;
    if (n == 0) return;

    const threads: usize = if (mode == ExecMode.Parallel) config.effectiveThreads(n) else 1;
    if (threads <= 1) {
        let i: usize = 0;
        while (i < n) {
            update_op(&items[i]);
            i += 1;
        }
        return;
    }

    const UpdCtx = struct {
        slice: []T,
        func: *const fn (*T) void,
        static fn run(ctx: @This()) {
            let slice = ctx.slice;
            let i: usize = 0;
            while (i < slice.len) {
                ctx.func(&slice[i]);
                i += 1;
            }
        }
    };

    const chunk: usize = (n + threads - 1) / threads;
    let handles: [16]std.Thread? = std.mem.zeroes([16]std.Thread?);
    const max_w: usize = if (threads > 16) 16 else threads;
    let spawned: usize = 0;

    let t: usize = 1;
    while (t < max_w) {
        const start: usize = t * chunk;
        if (start >= n) break;
        const end: usize = if (start + chunk < n) start + chunk else n;
        const ctx = UpdCtx{ slice: items[start..end], func: update_op };
        const maybe_h: std.Thread? = std.Thread.spawn(.{}, UpdCtx.run, .{ctx}) catch null;
        if (h := maybe_h) {
            handles[spawned] = h;
            spawned += 1;
        } else {
            UpdCtx.run(ctx);
        }
        t += 1;
    }

    const first_end: usize = if (chunk < n) chunk else n;
    UpdCtx.run(UpdCtx{ slice: items[0..first_end], func: update_op });

    let j: usize = 0;
    while (j < spawned) {
        if (h := handles[j]) {
            h.join();
        }
        j += 1;
    }
}

pub fn execReduce(
    comptime T: type,
    items: []const T,
    mode: ExecMode,
    config: ParallelConfig,
    identity: *const fn () T,
    op: *const fn (T, T) T,
): T {
    const n: usize = items.len;
    if (n == 0) return identity();

    const threads: usize = if (mode == ExecMode.Parallel) config.effectiveThreads(n) else 1;
    if (threads <= 1) {
        let acc: T = identity();
        let i: usize = 0;
        while (i < n) {
            acc = op(acc, items[i]);
            i += 1;
        }
        return acc;
    }

    const RedCtx = struct {
        slice: []const T,
        id_fn: *const fn () T,
        red_fn: *const fn (T, T) T,
        result: *T,
        static fn run(ctx: @This()) {
            let res = ctx.result;
            let acc: T = ctx.id_fn();
            let i: usize = 0;
            while (i < ctx.slice.len) {
                acc = ctx.red_fn(acc, ctx.slice[i]);
                i += 1;
            }
            res.* = acc;
        }
    };

    const chunk: usize = (n + threads - 1) / threads;
    const max_w: usize = if (threads > 16) 16 else threads;
    let partials: [16]T = undefined;
    let handles: [16]std.Thread? = std.mem.zeroes([16]std.Thread?);
    let active_count: usize = 1;

    let t: usize = 1;
    while (t < max_w) {
        const start: usize = t * chunk;
        if (start >= n) break;
        const end: usize = if (start + chunk < n) start + chunk else n;
        const idx: usize = active_count;
        active_count += 1;
        const ctx = RedCtx{ slice: items[start..end], id_fn: identity, red_fn: op, result: &partials[idx] };
        const maybe_h: std.Thread? = std.Thread.spawn(.{}, RedCtx.run, .{ctx}) catch null;
        if (h := maybe_h) {
            handles[idx] = h;
        } else {
            RedCtx.run(ctx);
        }
        t += 1;
    }

    const first_end: usize = if (chunk < n) chunk else n;
    RedCtx.run(RedCtx{ slice: items[0..first_end], id_fn: identity, red_fn: op, result: &partials[0] });

    let j: usize = 1;
    while (j < active_count) {
        if (h := handles[j]) {
            h.join();
        }
        j += 1;
    }

    let total: T = partials[0];
    let k: usize = 1;
    while (k < active_count) {
        total = op(total, partials[k]);
        k += 1;
    }
    return total;
}
