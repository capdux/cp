// through2/web — Web Streams TransformStream & { readable, writable } pair utilities
const std = @import("std");

pub const WebStreamError = error {
    StreamClosed, StreamErrored, StreamCancelled, StreamAborted,
    BackpressureFull, TransformFailed, FlushFailed, OutOfMemory,
}

pub const WebChunk = union(enum) {
    bytes: []const u8,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    null_val: void,

    pub fn eql(other: WebChunk): bool {
        return switch (_) {
            .bytes => |a| switch (other) { .bytes => |b| std.mem.eql(u8, a, b), else => false },
            .int_val => |a| switch (other) { .int_val => |b| a == b, else => false },
            .float_val => |a| switch (other) { .float_val => |b| a == b, else => false },
            .bool_val => |a| switch (other) { .bool_val => |b| a == b, else => false },
            .null_val => switch (other) { .null_val => true, else => false },
        };
    }

    pub fn asBytes(): ([]const u8)? {
        return switch (_) { .bytes => |b| b, else => null };
    }
}

pub enum WebFnKind { classic, async_map, async_gen, passthrough }
pub enum WebStreamState { open, closed, errored, cancelled }

pub struct WebController {
    output: *std.ArrayListUnmanaged(WebChunk),
    alloc: std.mem.Allocator,
    hwm: usize,
    state: *WebStreamState,
    err_reason: *(([]const u8)?),

    pub fn enqueue(*_, chunk: WebChunk): WebStreamError!void {
        if (_.state.* != .open) return WebStreamError.StreamClosed;
        _.output.append(_.alloc, chunk) catch return WebStreamError.OutOfMemory;
    }

    pub fn desiredSize(): isize {
        if (_.state.* != .open) return 0;
        const h: isize = @intCast(_.hwm);
        const l: isize = @intCast(_.output.items.len);
        return h - l;
    }

    pub fn terminate(*_) {
        if (_.state.* == .open) { _.state.* = .closed; }
    }

    pub fn errorStream(*_, reason: []const u8) {
        _.state.* = .errored;
        _.err_reason.* = reason;
    }
}

pub const WebUserCtx = (*anyopaque)?;
pub const OptWebChunk = WebChunk?;
pub const WebClassicTransformFn = *const fn (user_ctx: WebUserCtx, chunk: WebChunk, controller: *WebController) WebStreamError!void;
pub const WebMapTransformFn = *const fn (user_ctx: WebUserCtx, chunk: WebChunk) WebStreamError!OptWebChunk;
pub const WebGenTransformFn = *const fn (user_ctx: WebUserCtx, input: *std.ArrayListUnmanaged(WebChunk), head: *usize, source_ended: bool, controller: *WebController) WebStreamError!bool;
pub const WebClassicFlushFn = *const fn (user_ctx: WebUserCtx, controller: *WebController) WebStreamError!void;
pub const WebMapFlushFn = *const fn (user_ctx: WebUserCtx) WebStreamError!OptWebChunk;

pub struct WebTransformPair {
    alloc: std.mem.Allocator,
    kind: WebFnKind,
    hwm: usize,
    user_ctx: (*anyopaque)?,
    classic_fn: WebClassicTransformFn?,
    map_fn: WebMapTransformFn?,
    gen_fn: WebGenTransformFn?,
    classic_flush: WebClassicFlushFn?,
    map_flush: WebMapFlushFn?,
    in_queue: std.ArrayListUnmanaged(WebChunk),
    in_head: usize,
    out_queue: std.ArrayListUnmanaged(WebChunk),
    out_head: usize,
    readable_state: WebStreamState,
    writable_state: WebStreamState,
    source_ended: bool,
    flushed: bool,
    terminating: bool,
    err_reason: ([]const u8)?,

    pub static fn init(
        alloc: std.mem.Allocator,
        kind: WebFnKind,
        hwm: usize,
        user_ctx: (*anyopaque)?,
        classic_fn: WebClassicTransformFn?,
        map_fn: WebMapTransformFn?,
        gen_fn: WebGenTransformFn?,
        classic_flush: WebClassicFlushFn?,
        map_flush: WebMapFlushFn?,
    ): WebTransformPair {
        return WebTransformPair {
            alloc: alloc, kind: kind, hwm: if (hwm == 0) 16 else hwm, user_ctx: user_ctx,
            classic_fn: classic_fn, map_fn: map_fn, gen_fn: gen_fn,
            classic_flush: classic_flush, map_flush: map_flush,
            in_queue: .empty, in_head: 0, out_queue: .empty, out_head: 0,
            readable_state: .open, writable_state: .open,
            source_ended: false, flushed: false, terminating: false, err_reason: null,
        };
    }

    pub fn deinit(*_) {
        _.in_queue.deinit(_.alloc);
        _.out_queue.deinit(_.alloc);
    }

    fn makeController(*_): WebController {
        return WebController {
            output: &_.out_queue, alloc: _.alloc, hwm: _.hwm,
            state: &_.readable_state, err_reason: &_.err_reason,
        };
    }

    pub fn queuedInputLen(): usize { return _.in_queue.items.len - _.in_head; }
    pub fn queuedOutputLen(): usize { return _.out_queue.items.len - _.out_head; }

    pub fn write(*_, chunk: WebChunk): WebStreamError!bool {
        if (_.writable_state != .open) return WebStreamError.StreamClosed;
        if (_.readable_state == .errored || _.readable_state == .cancelled) return WebStreamError.StreamCancelled;
        let ctrl = _.makeController();
        switch (_.kind) {
            .passthrough => { try ctrl.enqueue(chunk); },
            .classic => {
                if (f := _.classic_fn) { try f(_.user_ctx, chunk, &ctrl); }
                else { try ctrl.enqueue(chunk); }
            },
            .async_map => {
                if (f := _.map_fn) {
                    const out_opt = try f(_.user_ctx, chunk);
                    if (val := out_opt) { try ctrl.enqueue(val); }
                }
            },
            .async_gen => {
                _.in_queue.append(_.alloc, chunk) catch return WebStreamError.OutOfMemory;
                return _.queuedInputLen() < _.hwm;
            },
        }
        return _.queuedOutputLen() < _.hwm;
    }

    pub fn closeWritable(*_): WebStreamError!void {
        if (_.writable_state != .open) return;
        _.writable_state = .closed;
        _.source_ended = true;
        if (_.kind == .async_gen) { try _.driveGeneratorUntilDone(); }
        try _.runFlush();
        if (_.readable_state == .open) { _.readable_state = .closed; }
    }

    fn driveGeneratorUntilDone(*_): WebStreamError!void {
        if (f := _.gen_fn) {
            let ctrl = _.makeController();
            while (true) {
                const produced = try f(_.user_ctx, &_.in_queue, &_.in_head, _.source_ended, &ctrl);
                if (!produced || _.readable_state != .open) break;
            }
        }
    }

    fn runFlush(*_): WebStreamError!void {
        if (_.flushed) return;
        _.flushed = true;
        if (_.readable_state != .open) return;
        let ctrl = _.makeController();
        if (cf := _.classic_flush) {
            try cf(_.user_ctx, &ctrl);
        } else if (mf := _.map_flush) {
            const out_opt = try mf(_.user_ctx);
            if (val := out_opt) { try ctrl.enqueue(val); }
        }
    }

    pub fn pull(*_): WebStreamError!WebChunk? {
        if (_.out_head < _.out_queue.items.len) {
            const c = _.out_queue.items[_.out_head];
            _.out_head += 1;
            return c;
        }
        if (_.kind == .async_gen && _.readable_state == .open) {
            if (f := _.gen_fn) {
                let ctrl = _.makeController();
                * = try f(_.user_ctx, &_.in_queue, &_.in_head, _.source_ended, &ctrl);
                if (_.out_head < _.out_queue.items.len) {
                    const c = _.out_queue.items[_.out_head];
                    _.out_head += 1;
                    return c;
                }
            }
            if (_.source_ended) {
                try _.runFlush();
                if (_.out_head < _.out_queue.items.len) {
                    const c = _.out_queue.items[_.out_head];
                    _.out_head += 1;
                    return c;
                }
                _.readable_state = .closed;
            }
        }
        return null;
    }

    fn finalize(*_, reason: []const u8, from_readable: bool) {
        if (_.terminating) return;
        _.terminating = true;
        _.source_ended = true;
        _.err_reason = reason;
        if (from_readable) {
            _.readable_state = .cancelled;
            if (_.writable_state == .open) { _.writable_state = .errored; }
        } else {
            _.writable_state = .cancelled;
            if (_.readable_state == .open) { _.readable_state = .errored; }
        }
    }

    pub fn cancelReadable(*_, reason: []const u8) { _.finalize(reason, true); }
    pub fn abortWritable(*_, reason: []const u8) { _.finalize(reason, false); }
}

pub fn webTransform(alloc: std.mem.Allocator, transform_fn: WebClassicTransformFn?, flush_fn: WebClassicFlushFn?, user_ctx: (*anyopaque)?): WebTransformPair {
    const kind: WebFnKind = if (transform_fn == null) .passthrough else .classic;
    return WebTransformPair.init(alloc, kind, 16, user_ctx, transform_fn, null, null, flush_fn, null);
}

pub fn webTransformMap(alloc: std.mem.Allocator, map_fn: WebMapTransformFn, flush_fn: WebMapFlushFn?, user_ctx: (*anyopaque)?): WebTransformPair {
    return WebTransformPair.init(alloc, .async_map, 16, user_ctx, null, map_fn, null, null, flush_fn);
}

pub fn webTransformGen(alloc: std.mem.Allocator, gen_fn: WebGenTransformFn, flush_fn: WebClassicFlushFn?, user_ctx: (*anyopaque)?): WebTransformPair {
    return WebTransformPair.init(alloc, .async_gen, 16, user_ctx, null, null, gen_fn, flush_fn, null);
}

pub fn webPassthrough(alloc: std.mem.Allocator): WebTransformPair {
    return WebTransformPair.init(alloc, .passthrough, 16, null, null, null, null, null, null);
}

pub fn pipeThrough(src: *WebTransformPair, dst: *WebTransformPair): WebStreamError!usize {
    let count: usize = 0;
    while (chunk := try src.pull()) {
        * = try dst.write(chunk);
        count += 1;
    }
    return count;
}
