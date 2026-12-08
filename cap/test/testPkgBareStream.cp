import {
    StreamError,
    isStream,
    isReadable,
    isWritable,
    isEnded,
    isFinished,
    isDisturbed,
    isErrored,
    getStreamError,
    AbortSignal,
    Readable,
    ReadableOptions,
    Writable,
    WritableOptions,
    DuplexPair,
    DuplexOptions,
    Transform,
    PassThrough,
    pipeline,
    finished,
    CountQueuingStrategy,
    ByteLengthQueuingStrategy,
    ReadableStream,
    WritableStream,
    collectReadable,
    readableFromWeb,
} from "../../packages/bare-stream/src/index.cp";
const std = @import("std");

fn upperTransform(ctx: (*anyopaque)?, allocator: std.mem.Allocator, chunk: []const u8): ![]u8 {
    * = ctx;
    let out = try allocator.alloc(u8, chunk.len);
    let i: usize = 0;
    while (i < chunk.len) {
        out[i] = std.ascii.toUpper(chunk[i]);
        i += 1;
    }
    return out;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Readable push, unshift, read, state predicates
    let r = Readable.init(alloc, ReadableOptions{});
    defer r.deinit();
    try std.testing.expect(isStream(&r.state));
    try std.testing.expect(isReadable(&r.state));
    try std.testing.expect(!isDisturbed(&r.state));
    * = try r.push("world");
    try r.unshift("hello ");
    r.pushEnd();

    const full = try collectReadable(alloc, &r);
    defer alloc.free(full);
    try std.testing.expectEqualStrings("hello world", full);
    try std.testing.expect(isDisturbed(&r.state));
    try std.testing.expect(isEnded(&r.state));
    try std.testing.expect(r.closed());

    // 2. Writable + Transform + pipeline
    const chunks: [2][]const u8 = ["bare-", "stream"];
    let src = try Readable.fromChunks(alloc, &chunks);
    defer src.deinit();
    let tf = Transform.init(alloc, &upperTransform, null);
    defer tf.deinit();
    let dst = Writable.init(alloc, WritableOptions{});
    defer dst.deinit();

    const n = try pipeline(&src, &tf, &dst);
    try std.testing.expectEqual(@as(usize, 11), n);
    try std.testing.expectEqualStrings("BARE-STREAM", dst.writtenBytes());
    try std.testing.expect(isFinished(&dst.state));
    try std.testing.expect(finished(&dst.state));

    // PassThrough sanity
    let pt = PassThrough.passThrough(alloc);
    defer pt.deinit();
    * = try pt.write("pass");
    try pt.end(null);
    const pchunk = pt.read().?;
    defer alloc.free(pchunk);
    try std.testing.expectEqualStrings("pass", pchunk);

    // 3. DuplexPair bidirectional communication
    let pair = try DuplexPair.init(alloc, DuplexOptions{});
    defer pair.deinit();
    * = try pair.a.write("ping");
    const got_b = pair.b.read().?;
    defer alloc.free(got_b);
    try std.testing.expectEqualStrings("ping", got_b);
    * = try pair.b.write("pong");
    const got_a = pair.a.read().?;
    defer alloc.free(got_a);
    try std.testing.expectEqualStrings("pong", got_a);

    // 4. Web Streams: ReadableStream, controller, reader, lock, tee, WritableStream, pipeTo
    let rs = ReadableStream.init(alloc, 1024);
    defer rs.deinit();
    let ctrl = rs.controller();
    try ctrl.enqueue("one");
    try ctrl.enqueue("two");
    ctrl.close();

    let branches = try rs.tee(alloc);
    defer branches[0].deinit();
    defer branches[1].deinit();

    let reader = try branches[0].getReader();
    try std.testing.expect(branches[0].locked);
    try std.testing.expectError(StreamError.StreamLocked, branches[0].getReader());
    const r1 = try reader.read();
    defer alloc.free(r1.value.?);
    try std.testing.expect(!r1.done);
    try std.testing.expectEqualStrings("one", r1.value.?);
    reader.releaseLock();
    try std.testing.expect(!branches[0].locked);

    let ws = WritableStream.init(alloc, 1024);
    defer ws.deinit();
    const piped = try branches[1].pipeTo(&ws);
    try std.testing.expectEqual(@as(usize, 6), piped);
    try std.testing.expectEqualStrings("onetwo", ws.inner.writtenBytes());

    // 5. Queuing strategies + AbortSignal + fromWeb
    const cqs = CountQueuingStrategy{};
    const bqs = ByteLengthQueuingStrategy{};
    try std.testing.expectEqual(@as(usize, 1), cqs.size("abc"));
    try std.testing.expectEqual(@as(usize, 3), bqs.size("abc"));

    let rs2 = ReadableStream.init(alloc, 64);
    defer rs2.deinit();
    let sig = AbortSignal.init();
    sig.abort("cancelled");
    const node_r = readableFromWeb(&rs2, "utf8", &sig);
    try std.testing.expect(isErrored(&node_r.state));
    try std.testing.expectEqualStrings("cancelled", getStreamError(&node_r.state).?);
}
