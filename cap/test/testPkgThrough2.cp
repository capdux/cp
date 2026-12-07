// Tests for through2 (npm/through2@5.0.13)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    TransformOptions,
    Chunk,
    ChunkQueue,
    TransformContext,
    TransformError,
    transform,
    transformMap,
    transformGen,
    objectTransform,
    passthrough,
    transformer,
    WebChunk,
    WebController,
    WebStreamError,
    webTransform,
    webTransformMap,
    webPassthrough,
    pipeThrough,
} from "through2";

fn doubleIntFn(ctx: *TransformContext, chunk: Chunk, enc: []const u8): TransformError!void {
    * = enc;
    switch (chunk) {
        .int_val => |v| { * = try ctx.push(Chunk { int_val: v * 2 }); },
        else => { * = try ctx.push(chunk); },
    }
}

fn flushSentinelFn(ctx: *TransformContext): TransformError!void {
    * = try ctx.push(Chunk { int_val: 999 });
}

fn filterEvenMapFn(user_ctx: (*anyopaque)?, chunk: Chunk, enc: []const u8): TransformError!Chunk? {
    * = user_ctx;
    * = enc;
    return switch (chunk) {
        .int_val => |v| if (@mod(v, 2) == 0) Chunk { int_val: v } else null,
        else => null,
    };
}

fn batchTwoGenFn(user_ctx: (*anyopaque)?, source: *ChunkQueue, source_ended: bool, out: *TransformContext): TransformError!bool {
    * = user_ctx;
    if (source.len() >= 2) {
        const a = source.dequeue().?.int_val;
        const b = source.dequeue().?.int_val;
        * = try out.push(Chunk { int_val: a + b });
        return true;
    }
    if (source_ended && source.len() == 1) {
        const a = source.dequeue().?.int_val;
        * = try out.push(Chunk { int_val: a });
        return true;
    }
    return false;
}

fn webDoubleFn(user_ctx: (*anyopaque)?, chunk: WebChunk, ctrl: *WebController): WebStreamError!void {
    * = user_ctx;
    switch (chunk) {
        .int_val => |v| { try ctrl.enqueue(WebChunk { int_val: v * 10 }); },
        else => { try ctrl.enqueue(chunk); },
    }
}

fn webAddOneMapFn(user_ctx: (*anyopaque)?, chunk: WebChunk): WebStreamError!WebChunk? {
    * = user_ctx;
    return switch (chunk) {
        .int_val => |v| WebChunk { int_val: v + 1 },
        else => chunk,
    };
}

test("through2: classic transform, flush, and piping", () => {
    const alloc = std.testing.allocator;
    let t1 = objectTransform(alloc, TransformOptions {}, &doubleIntFn, &flushSentinelFn, null);
    defer t1.deinit();

    * = try t1.write(Chunk { int_val: 3 });
    * = try t1.write(Chunk { int_val: 7 });
    try t1.end();

    let t2 = passthrough(alloc, TransformOptions { object_mode: true });
    defer t2.deinit();
    const piped = try t1.pipe(&t2);
    expect(piped == 3).toBe(true);
    expect(t2.read().?.int_val == 6).toBe(true);
    expect(t2.read().?.int_val == 14).toBe(true);
    expect(t2.read().?.int_val == 999).toBe(true);
    expect(t2.read() == null).toBe(true);
});

test("through2: map filter, generator batching, and transformer factory", () => {
    const alloc = std.testing.allocator;
    let mf = transformMap(alloc, TransformOptions { object_mode: true }, &filterEvenMapFn, null, null);
    defer mf.deinit();
    * = try mf.write(Chunk { int_val: 1 });
    * = try mf.write(Chunk { int_val: 2 });
    * = try mf.write(Chunk { int_val: 3 });
    * = try mf.write(Chunk { int_val: 4 });
    try mf.end();
    expect(mf.read().?.int_val == 2).toBe(true);
    expect(mf.read().?.int_val == 4).toBe(true);
    expect(mf.read() == null).toBe(true);

    let gf = transformGen(alloc, TransformOptions { object_mode: true }, &batchTwoGenFn, null, null);
    defer gf.deinit();
    * = try gf.write(Chunk { int_val: 10 });
    * = try gf.write(Chunk { int_val: 20 });
    * = try gf.write(Chunk { int_val: 5 });
    try gf.end();
    expect(gf.read().?.int_val == 30).toBe(true);
    expect(gf.read().?.int_val == 5).toBe(true);

    const factory = transformer(TransformOptions { object_mode: true, high_water_mark: 8 }, &doubleIntFn, null, null);
    let inst = factory.create(alloc, TransformOptions { high_water_mark: 32 });
    defer inst.deinit();
    expect(inst.options.object_mode).toBe(true);
    expect(inst.options.high_water_mark == 32).toBe(true);
    * = try inst.write(Chunk { int_val: 9 });
    expect(inst.read().?.int_val == 18).toBe(true);
});

test("through2/web: WebTransformPair classic, map, pipeThrough, and cancel cross-propagation", () => {
    const alloc = std.testing.allocator;
    let w1 = webTransform(alloc, &webDoubleFn, null, null);
    defer w1.deinit();
    let w2 = webTransformMap(alloc, &webAddOneMapFn, null, null);
    defer w2.deinit();

    * = try w1.write(WebChunk { int_val: 2 });
    * = try w1.write(WebChunk { int_val: 5 });
    try w1.closeWritable();

    const moved = try pipeThrough(&w1, &w2);
    expect(moved == 2).toBe(true);
    try w2.closeWritable();
    expect((try w2.pull()).?.int_val == 21).toBe(true);
    expect((try w2.pull()).?.int_val == 51).toBe(true);
    expect((try w2.pull()) == null).toBe(true);

    let w3 = webPassthrough(alloc);
    defer w3.deinit();
    w3.cancelReadable("client disconnected");
    expect(w3.readable_state == .cancelled).toBe(true);
    expect(w3.writable_state == .errored).toBe(true);
});
