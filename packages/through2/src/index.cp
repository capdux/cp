// Source: npm/through2@5.0.13 (https://github.com/rvagg/through2, MIT) | Upstream LOC: 534 -> CP LOC: 558 (104.5%)
const std = @import("std");
export {
    WebStreamError, WebChunk, WebFnKind, WebStreamState, WebController,
    WebClassicTransformFn, WebMapTransformFn, WebGenTransformFn,
    WebClassicFlushFn, WebMapFlushFn, WebTransformPair,
    webTransform, webTransformMap, webTransformGen, webPassthrough, pipeThrough,
} from "./web.cp";

pub const TransformError = error {
    StreamDestroyed, StreamEnded, BackpressureFull,
    TransformFailed, FlushFailed, OutOfMemory,
}

pub enum FnKind { classic, async_map, async_gen, passthrough }
pub enum TransformState { open, flushing, ended, errored, destroyed }

pub struct TransformOptions {
    object_mode: bool = false,
    high_water_mark: usize = 16384,
    writable_high_water_mark: usize? = null,
    readable_high_water_mark: usize? = null,
    allow_half_open: bool = true,
    decode_strings: bool = true,
    encoding: []const u8 = "utf8",

    pub fn effectiveWritableHwm(): usize {
        if (w := _.writable_high_water_mark) return w;
        if (_.object_mode) return if (_.high_water_mark == 16384) 16 else _.high_water_mark;
        return _.high_water_mark;
    }

    pub fn effectiveReadableHwm(): usize {
        if (r := _.readable_high_water_mark) return r;
        if (_.object_mode) return if (_.high_water_mark == 16384) 16 else _.high_water_mark;
        return _.high_water_mark;
    }

    pub fn merge(override: TransformOptions): TransformOptions {
        return TransformOptions {
            object_mode: override.object_mode || _.object_mode,
            high_water_mark: if (override.high_water_mark != 16384) override.high_water_mark else _.high_water_mark,
            writable_high_water_mark: override.writable_high_water_mark ?? _.writable_high_water_mark,
            readable_high_water_mark: override.readable_high_water_mark ?? _.readable_high_water_mark,
            allow_half_open: override.allow_half_open,
            decode_strings: override.decode_strings,
            encoding: if (override.encoding.len > 0) override.encoding else _.encoding,
        };
    }
}

pub const Chunk = union(enum) {
    bytes: []const u8,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    null_val: void,

    pub fn byteLen(): usize {
        return switch (_) { .bytes => |b| b.len, else => 1 };
    }

    pub fn asBytes(): ([]const u8)? {
        return switch (_) { .bytes => |b| b, else => null };
    }

    pub fn eql(other: Chunk): bool {
        return switch (_) {
            .bytes => |a| switch (other) { .bytes => |b| std.mem.eql(u8, a, b), else => false },
            .int_val => |a| switch (other) { .int_val => |b| a == b, else => false },
            .float_val => |a| switch (other) { .float_val => |b| a == b, else => false },
            .bool_val => |a| switch (other) { .bool_val => |b| a == b, else => false },
            .null_val => switch (other) { .null_val => true, else => false },
        };
    }
}

pub struct ChunkQueue {
    items: std.ArrayListUnmanaged(Chunk),
    head: usize,
    buffered_bytes: usize,
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): ChunkQueue {
        return ChunkQueue { items: .empty, head: 0, buffered_bytes: 0, alloc: alloc };
    }

    pub fn deinit(*_) { _.items.deinit(_.alloc); }
    pub fn len(): usize { return _.items.items.len - _.head; }
    pub fn isEmpty(): bool { return _.head >= _.items.items.len; }

    pub fn enqueue(*_, chunk: Chunk): TransformError!void {
        _.items.append(_.alloc, chunk) catch return TransformError.OutOfMemory;
        _.buffered_bytes += chunk.byteLen();
    }

    pub fn dequeue(*_): Chunk? {
        if (_.head >= _.items.items.len) return null;
        const c = _.items.items[_.head];
        _.head += 1;
        const bl = c.byteLen();
        if (_.buffered_bytes >= bl) { _.buffered_bytes -= bl; } else { _.buffered_bytes = 0; }
        if (_.head == _.items.items.len) {
            _.items.clearRetainingCapacity();
            _.head = 0;
        }
        return c;
    }
}

pub struct TransformContext {
    readable: *ChunkQueue,
    readable_hwm: usize,
    object_mode: bool,
    options: TransformOptions,
    user_ctx: (*anyopaque)?,
    destroyed: bool,

    pub fn push(*_, chunk: Chunk): TransformError!bool {
        if (_.destroyed) return false;
        try _.readable.enqueue(chunk);
        const level = if (_.object_mode) _.readable.len() else _.readable.buffered_bytes;
        return level < _.readable_hwm;
    }
}

pub const UserCtx = (*anyopaque)?;
pub const OptChunk = Chunk?;
pub const ClassicTransformFn = *const fn (ctx: *TransformContext, chunk: Chunk, enc: []const u8) TransformError!void;
pub const MapTransformFn = *const fn (user_ctx: UserCtx, chunk: Chunk, enc: []const u8) TransformError!OptChunk;
pub const GenTransformFn = *const fn (user_ctx: UserCtx, source: *ChunkQueue, source_ended: bool, out: *TransformContext) TransformError!bool;
pub const ClassicFlushFn = *const fn (ctx: *TransformContext) TransformError!void;
pub const MapFlushFn = *const fn (user_ctx: UserCtx) TransformError!OptChunk;

pub struct Transform {
    alloc: std.mem.Allocator,
    options: TransformOptions,
    kind: FnKind,
    state: TransformState,
    user_ctx: (*anyopaque)?,
    classic_fn: ClassicTransformFn?,
    map_fn: MapTransformFn?,
    gen_fn: GenTransformFn?,
    classic_flush: ClassicFlushFn?,
    map_flush: MapFlushFn?,
    writable_queue: ChunkQueue,
    readable_queue: ChunkQueue,
    writable_ended: bool,
    err_message: ([]const u8)?,

    pub static fn init(
        alloc: std.mem.Allocator,
        options: TransformOptions,
        kind: FnKind,
        user_ctx: (*anyopaque)?,
        classic_fn: ClassicTransformFn?,
        map_fn: MapTransformFn?,
        gen_fn: GenTransformFn?,
        classic_flush: ClassicFlushFn?,
        map_flush: MapFlushFn?,
    ): Transform {
        return Transform {
            alloc: alloc, options: options, kind: kind, state: .open, user_ctx: user_ctx,
            classic_fn: classic_fn, map_fn: map_fn, gen_fn: gen_fn,
            classic_flush: classic_flush, map_flush: map_flush,
            writable_queue: ChunkQueue.init(alloc), readable_queue: ChunkQueue.init(alloc),
            writable_ended: false, err_message: null,
        };
    }

    pub fn deinit(*_) {
        _.writable_queue.deinit();
        _.readable_queue.deinit();
    }

    fn makeContext(*_): TransformContext {
        return TransformContext {
            readable: &_.readable_queue, readable_hwm: _.options.effectiveReadableHwm(),
            object_mode: _.options.object_mode, options: _.options,
            user_ctx: _.user_ctx, destroyed: _.state == .destroyed,
        };
    }

    pub fn write(*_, chunk: Chunk): TransformError!bool {
        if (_.state == .destroyed) return TransformError.StreamDestroyed;
        if (_.state == .ended || _.writable_ended) return TransformError.StreamEnded;
        if (_.state == .errored) return TransformError.TransformFailed;

        let ctx = _.makeContext();
        switch (_.kind) {
            .passthrough => { * = try ctx.push(chunk); },
            .classic => {
                if (f := _.classic_fn) { try f(&ctx, chunk, _.options.encoding); }
                else { * = try ctx.push(chunk); }
            },
            .async_map => {
                if (f := _.map_fn) {
                    const out_opt = try f(_.user_ctx, chunk, _.options.encoding);
                    if (val := out_opt) { * = try ctx.push(val); }
                }
            },
            .async_gen => {
                try _.writable_queue.enqueue(chunk);
                if (f := _.gen_fn) { * = try f(_.user_ctx, &_.writable_queue, false, &ctx); }
            },
        }
        const hwm = _.options.effectiveWritableHwm();
        const level = if (_.options.object_mode) _.writable_queue.len() else _.readable_queue.buffered_bytes;
        return level < hwm;
    }

    pub fn writeBytes(*_, data: []const u8): TransformError!bool {
        return _.write(Chunk { bytes: data });
    }

    pub fn read(*_): Chunk? { return _.readable_queue.dequeue(); }
    pub fn readableLength(): usize { return _.readable_queue.len(); }

    pub fn end(*_): TransformError!void {
        if (_.state == .destroyed) return TransformError.StreamDestroyed;
        if (_.state == .ended) return;
        _.writable_ended = true;
        _.state = .flushing;
        let ctx = _.makeContext();
        if (_.kind == .async_gen) {
            if (f := _.gen_fn) {
                while (try f(_.user_ctx, &_.writable_queue, true, &ctx)) {
                    if (_.state == .destroyed) return;
                }
            }
        }
        if (cf := _.classic_flush) {
            try cf(&ctx);
        } else if (mf := _.map_flush) {
            const out_opt = try mf(_.user_ctx);
            if (val := out_opt) { * = try ctx.push(val); }
        }
        _.state = .ended;
    }

    pub fn destroy(*_, err_msg: ([]const u8)?) {
        _.writable_ended = true;
        _.err_message = err_msg;
        _.state = .destroyed;
    }

    pub fn pipe(*_, dest: *Transform): TransformError!usize {
        let count: usize = 0;
        while (chunk := _.read()) {
            * = try dest.write(chunk);
            count += 1;
        }
        return count;
    }
}

pub fn transform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (*anyopaque)?): Transform {
    const kind: FnKind = if (transform_fn == null) .passthrough else .classic;
    return Transform.init(alloc, options, kind, user_ctx, transform_fn, null, null, flush_fn, null);
}

pub fn transformMap(alloc: std.mem.Allocator, options: TransformOptions, map_fn: MapTransformFn, flush_fn: MapFlushFn?, user_ctx: (*anyopaque)?): Transform {
    return Transform.init(alloc, options, .async_map, user_ctx, null, map_fn, null, null, flush_fn);
}

pub fn transformGen(alloc: std.mem.Allocator, options: TransformOptions, gen_fn: GenTransformFn, flush_fn: ClassicFlushFn?, user_ctx: (*anyopaque)?): Transform {
    return Transform.init(alloc, options, .async_gen, user_ctx, null, null, gen_fn, flush_fn, null);
}

pub fn objectTransform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (*anyopaque)?): Transform {
    const merged = TransformOptions {
        object_mode: true,
        high_water_mark: if (options.high_water_mark == 16384) 16 else options.high_water_mark,
        writable_high_water_mark: options.writable_high_water_mark,
        readable_high_water_mark: options.readable_high_water_mark,
        allow_half_open: options.allow_half_open,
        decode_strings: options.decode_strings,
        encoding: options.encoding,
    };
    return transform(alloc, merged, transform_fn, flush_fn, user_ctx);
}

pub fn passthrough(alloc: std.mem.Allocator, options: TransformOptions): Transform {
    return Transform.init(alloc, options, .passthrough, null, null, null, null, null, null);
}

pub struct TransformerFactory {
    base_options: TransformOptions,
    transform_fn: ClassicTransformFn?,
    flush_fn: ClassicFlushFn?,
    user_ctx: (*anyopaque)?,

    pub fn create(alloc: std.mem.Allocator, override: TransformOptions?): Transform {
        const opts = if (ov := override) _.base_options.merge(ov) else _.base_options;
        return transform(alloc, opts, _.transform_fn, _.flush_fn, _.user_ctx);
    }
}

pub fn transformer(options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (*anyopaque)?): TransformerFactory {
    return TransformerFactory {
        base_options: options, transform_fn: transform_fn, flush_fn: flush_fn, user_ctx: user_ctx,
    };
}
