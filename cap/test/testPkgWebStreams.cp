// ============================================================================
// cap/test/testPkgWebStreams.cp — Unit Tests for packages/web-streams
// ============================================================================

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    StreamError,
    ReadableState,
    WritableState,
    StreamReadResult,
    ByobReadResult,
    PipeOptions,
    QueuingStrategyKind,
    QueuingStrategy,
    CountQueuingStrategy,
    ByteLengthQueuingStrategy,
    StrategySnapshot,
    QueueTotalSize,
    validateHighWaterMark,
    validateQueueSize,
    UnderlyingSource,
    ReadableStream,
    ReadableStreamDefaultReader,
    ReadableStreamBYOBReader,
    UnderlyingSink,
    WritableStream,
    WritableStreamDefaultWriter,
    Transformer,
    TransformStreamController,
    TransformStream,
    pipeTo,
    pipeThrough,
    TeePair,
    tee,
    TeeCoordinator,
} from "cap:web/streams";

// --- Test Helpers & Callbacks ---

struct PullContext {
    step: usize = 0,
    canceled: bool = false,
}

fn testPullCallback(stream: *ReadableStream, ctx: usize): bool {
    unsafe {
        const state = ctx as *PullContext!;
        if (state.step == 0) {
            state.step = 1;
            stream.enqueue("pull-1") catch return false;
            return true;
        }
        if (state.step == 1) {
            state.step = 2;
            stream.enqueue("pull-2") catch return false;
            return true;
        }
        stream.close() catch return false;
        return true;
    }
}

fn testCancelCallback(reason: []const u8, ctx: usize) {
    * = reason;
    unsafe {
        const state = ctx as *PullContext!;
        state.canceled = true;
    }
}

struct SinkContext {
    total_bytes: usize = 0,
    write_calls: usize = 0,
    closed: bool = false,
    aborted: bool = false,
    fail_next: bool = false,
}

fn testSinkWrite(chunk: []const u8, ctx: usize): bool {
    unsafe {
        const sc = ctx as *SinkContext!;
        if (sc.fail_next) return false;
        sc.total_bytes += chunk.len;
        sc.write_calls += 1;
        return true;
    }
}

fn testSinkClose(ctx: usize): bool {
    unsafe {
        const sc = ctx as *SinkContext!;
        sc.closed = true;
        return true;
    }
}

fn testSinkAbort(reason: []const u8, ctx: usize) {
    * = reason;
    unsafe {
        const sc = ctx as *SinkContext!;
        sc.aborted = true;
    }
}

fn uppercaseTransform(chunk: []const u8, controller: *TransformStreamController, ctx: usize): bool {
    * = ctx;
    let buf: [256]u8 = undefined;
    const n = if (chunk.len < 256) chunk.len else 256;
    let i: usize = 0;
    while (i < n) {
        let c = chunk[i];
        if (c >= 'a' && c <= 'z') {
            c -= 32;
        }
        buf[i] = c;
        i += 1;
    }
    controller.enqueue(buf[0..n]) catch return false;
    return true;
}

fn suffixFlush(controller: *TransformStreamController, ctx: usize): bool {
    * = ctx;
    controller.enqueue("!") catch return false;
    return true;
}

fn bracketTransform(chunk: []const u8, controller: *TransformStreamController, ctx: usize): bool {
    * = ctx;
    let buf: [258]u8 = undefined;
    const n = if (chunk.len < 256) chunk.len else 256;
    buf[0] = '[';
    @memcpy(buf[1..1 + n], chunk[0..n]);
    buf[1 + n] = ']';
    controller.enqueue(buf[0..n + 2]) catch return false;
    return true;
}

fn customDoubleSize(chunk: []const u8): f64 {
    return f64(chunk.len) * 2.0;
}

// ============================================================================
// 1. QueuingStrategy & Backpressure Tests
// ============================================================================

test("web-streams: queuing strategies and desiredSize backpressure", () => {
    const c_strat = CountQueuingStrategy(3.0) catch unreachable;
    expect_eq(c_strat.high_water_mark, 3.0);
    const s1 = c_strat.size("hello") catch unreachable;
    expect_eq(s1, 1.0);

    const b_strat = ByteLengthQueuingStrategy(16.0) catch unreachable;
    expect_eq(b_strat.high_water_mark, 16.0);
    const s2 = b_strat.size("hello") catch unreachable;
    expect_eq(s2, 5.0);

    const custom_strat = QueuingStrategy.custom(20.0, customDoubleSize) catch unreachable;
    const s3 = custom_strat.size("abc") catch unreachable;
    expect_eq(s3, 6.0);

    // Invalid HWM checks
    let neg_err = false;
    * = validateHighWaterMark(-1.0) catch {
        neg_err = true;
    };
    expect_eq(neg_err, true);

    let nan_err = false;
    * = validateHighWaterMark(std.math.nan(f64)) catch {
        nan_err = true;
    };
    expect_eq(nan_err, true);

    // +inf HWM is valid per WHATWG Streams
    const inf_hwm = validateHighWaterMark(std.math.inf(f64)) catch unreachable;
    const inf_snap = StrategySnapshot.init(inf_hwm, 1000000.0);
    expect_eq(inf_snap.hasCapacity(), true);
    expect_eq(inf_snap.appliesBackpressure(), false);

    // Queue size validation
    let non_finite_err = false;
    * = validateQueueSize(std.math.inf(f64)) catch {
        non_finite_err = true;
    };
    expect_eq(non_finite_err, true);

    // Backpressure boundary at desiredSize == 0
    const snap_cap = StrategySnapshot.init(4.0, 2.0);
    expect_eq(snap_cap.desiredSize(), 2.0);
    expect_eq(snap_cap.hasCapacity(), true);
    expect_eq(snap_cap.appliesBackpressure(), false);

    const snap_zero = StrategySnapshot.init(4.0, 4.0);
    expect_eq(snap_zero.desiredSize(), 0.0);
    expect_eq(snap_zero.hasCapacity(), false);
    expect_eq(snap_zero.appliesBackpressure(), true);

    const snap_over = StrategySnapshot.init(4.0, 6.0);
    expect_eq(snap_over.desiredSize(), -2.0);
    expect_eq(snap_over.appliesBackpressure(), true);

    // QueueTotalSize clamping
    const qt = QueueTotalSize.fromStored(3.0).subtract(10.0);
    expect_eq(qt.value, 0.0);
});

// ============================================================================
// 2. ReadableStream & DefaultReader Tests
// ============================================================================

test("web-streams: ReadableStream enqueue, backpressure, lock & DefaultReader", () => {
    const allocator = std.testing.allocator;
    const strat = CountQueuingStrategy(2.0) catch unreachable;
    let rs = ReadableStream.init(allocator, strat);
    defer rs.deinit();

    expect_eq(rs.isLocked(), false);
    expect_eq(rs.desiredSize() ?? -999.0, 2.0);
    expect_eq(rs.appliesBackpressure(), false);

    rs.enqueue("chunk-1") catch unreachable;
    expect_eq(rs.desiredSize() ?? -999.0, 1.0);
    expect_eq(rs.appliesBackpressure(), false);

    rs.enqueue("chunk-2") catch unreachable;
    expect_eq(rs.desiredSize() ?? -999.0, 0.0);
    expect_eq(rs.appliesBackpressure(), true);

    rs.enqueue("chunk-3") catch unreachable;
    expect_eq(rs.desiredSize() ?? -999.0, -1.0);
    expect_eq(rs.appliesBackpressure(), true);

    rs.close() catch unreachable;

    // Acquire reader & verify locking
    let reader = rs.getReader() catch unreachable;
    expect_eq(rs.isLocked(), true);
    expect_eq(reader.isLocked(), true);

    let second_lock_failed = false;
    * = rs.getReader() catch {
        second_lock_failed = true;
    };
    expect_eq(second_lock_failed, true);

    // Read chunk-1
    const r1 = reader.read() catch unreachable;
    expect_eq(r1.done, false);
    const v1 = r1.value.?;
    expect_eq(std.mem.eql(u8, v1, "chunk-1"), true);
    rs.freeChunk(v1);
    expect_eq(rs.desiredSize() ?? -999.0, 0.0);

    // Release lock and acquire a new reader mid-stream
    reader.releaseLock();
    expect_eq(rs.isLocked(), false);
    expect_eq(reader.isLocked(), false);

    let read_after_release_failed = false;
    * = reader.read() catch {
        read_after_release_failed = true;
    };
    expect_eq(read_after_release_failed, true);

    let reader2 = rs.getReader() catch unreachable;
    defer reader2.releaseLock();

    const r2 = reader2.read() catch unreachable;
    const v2 = r2.value.?;
    expect_eq(std.mem.eql(u8, v2, "chunk-2"), true);
    rs.freeChunk(v2);

    const r3 = reader2.read() catch unreachable;
    const v3 = r3.value.?;
    expect_eq(std.mem.eql(u8, v3, "chunk-3"), true);
    rs.freeChunk(v3);

    // Stream should now be closed and return done=true
    const r4 = reader2.read() catch unreachable;
    expect_eq(r4.done, true);
    expect_eq(rs.isClosed(), true);
    expect_eq(rs.desiredSize() ?? -999.0, 0.0);
});

test("web-streams: ReadableStream pull source, cancel & errorStream", () => {
    const allocator = std.testing.allocator;
    let ctx = PullContext{};
    let src = UnderlyingSource{};
    src.setPull(testPullCallback);
    src.setCancel(testCancelCallback);
    unsafe {
        src.ctx = (*ctx as *PullContext!) as usize;
    }

    let rs = ReadableStream.initWithSource(allocator, src, CountQueuingStrategy(1.0) catch unreachable);
    defer rs.deinit();

    let reader = rs.getReader() catch unreachable;
    const r1 = reader.read() catch unreachable;
    expect_eq(r1.done, false);
    const v1 = r1.value.?;
    expect_eq(std.mem.eql(u8, v1, "pull-1"), true);
    rs.freeChunk(v1);

    // Cancel via reader should invoke source.cancel
    reader.cancel("stop now") catch unreachable;
    expect_eq(ctx.canceled, true);
    expect_eq(rs.isClosed(), true);
    reader.releaseLock();

    // Error stream check
    let rs2 = ReadableStream.initDefault(allocator);
    defer rs2.deinit();
    rs2.errorStream("boom");
    expect_eq(rs2.isErrored(), true);
    expect_eq(std.mem.eql(u8, rs2.errorReason(), "boom"), true);
    expect_eq(rs2.desiredSize() == null, true);

    let reader2 = rs2.getReader() catch unreachable;
    defer reader2.releaseLock();
    let errored = false;
    * = reader2.read() catch {
        errored = true;
    };
    expect_eq(errored, true);
});

// ============================================================================
// 3. ReadableStreamBYOBReader Zero-Copy Tests
// ============================================================================

test("web-streams: ReadableStreamBYOBReader zero-copy readInto partial & multi-chunk", () => {
    const allocator = std.testing.allocator;
    let rs = ReadableStream.initByteStream(allocator, 32.0) catch unreachable;
    defer rs.deinit();

    rs.enqueue("Hello, ") catch unreachable;
    rs.enqueue("WHATWG ") catch unreachable;
    rs.enqueue("Streams!") catch unreachable;
    rs.close() catch unreachable;

    // 7 + 7 + 8 = 22 bytes queued => desiredSize = 32 - 22 = 10
    expect_eq(rs.desiredSize() ?? -999.0, 10.0);

    let byob = rs.getByobReader() catch unreachable;
    defer byob.releaseLock();
    expect_eq(rs.isLocked(), true);

    // Empty buffer rejected
    let empty_buf: [0]u8 = [];
    let empty_err = false;
    * = byob.readInto(empty_buf[0..0]) catch {
        empty_err = true;
    };
    expect_eq(empty_err, true);

    // Read first 10 bytes (spans chunk 1 "Hello, " + 3 bytes of chunk 2 "WHA")
    let out1: [10]u8 = undefined;
    const res1 = byob.readInto(out1[0..10]) catch unreachable;
    expect_eq(res1.done, false);
    expect_eq(res1.bytes_read, 10);
    expect_eq(std.mem.eql(u8, out1[0..10], "Hello, WHA"), true);

    // Read next 8 bytes ("TWG Stre")
    let out2: [8]u8 = undefined;
    const res2 = byob.readInto(out2[0..8]) catch unreachable;
    expect_eq(res2.done, false);
    expect_eq(res2.bytes_read, 8);
    expect_eq(std.mem.eql(u8, out2[0..8], "TWG Stre"), true);

    // Read remaining 4 bytes into larger buffer ("ams!")
    let out3: [16]u8 = undefined;
    const res3 = byob.readInto(out3[0..16]) catch unreachable;
    expect_eq(res3.done, false);
    expect_eq(res3.bytes_read, 4);
    expect_eq(std.mem.eql(u8, out3[0..4], "ams!"), true);

    // EOF
    const res4 = byob.readInto(out3[0..16]) catch unreachable;
    expect_eq(res4.done, true);
    expect_eq(res4.bytes_read, 0);
    expect_eq(rs.isClosed(), true);
});

// ============================================================================
// 4. WritableStream & DefaultWriter Tests
// ============================================================================

test("web-streams: WritableStream write, close, abort, ready & backpressure", () => {
    const allocator = std.testing.allocator;

    // 4a. Buffered WritableStream backpressure & ready()
    let ws = WritableStream.initBuffered(allocator, ByteLengthQueuingStrategy(8.0) catch unreachable);
    defer ws.deinit();

    let writer = ws.getWriter() catch unreachable;
    expect_eq(ws.isLocked(), true);
    expect_eq(writer.ready(), true);
    expect_eq(writer.desiredSize() ?? -999.0, 8.0);

    writer.write("1234") catch unreachable;
    expect_eq(writer.ready(), true);
    expect_eq(writer.desiredSize() ?? -999.0, 4.0);

    writer.write("5678") catch unreachable;
    // Queue total == 8 == highWaterMark => backpressure active!
    expect_eq(writer.ready(), false);
    expect_eq(writer.desiredSize() ?? -999.0, 0.0);

    // Drain restores ready()
    const drained = ws.drain() catch unreachable;
    expect_eq(drained, 8);
    expect_eq(writer.ready(), true);
    expect_eq(writer.desiredSize() ?? -999.0, 8.0);
    expect_eq(std.mem.eql(u8, ws.collected(), "12345678"), true);

    writer.close() catch unreachable;
    expect_eq(ws.isClosed(), true);
    expect_eq(writer.isClosed(), true);
    writer.releaseLock();
    expect_eq(ws.isLocked(), false);

    // 4b. UnderlyingSink callbacks + abort
    let sc = SinkContext{};
    let sink = UnderlyingSink{};
    sink.setWrite(testSinkWrite);
    sink.setClose(testSinkClose);
    sink.setAbort(testSinkAbort);
    unsafe {
        sink.ctx = (*sc as *SinkContext!) as usize;
    }

    let ws2 = WritableStream.initWithSink(allocator, sink, CountQueuingStrategy(2.0) catch unreachable);
    defer ws2.deinit();

    let w2 = ws2.getWriter() catch unreachable;
    w2.write("abc") catch unreachable;
    w2.write("de") catch unreachable;
    expect_eq(sc.write_calls, 2);
    expect_eq(sc.total_bytes, 5);

    w2.abort("user aborted") catch unreachable;
    expect_eq(sc.aborted, true);
    expect_eq(ws2.isErrored(), true);
    expect_eq(std.mem.eql(u8, ws2.errorReason(), "user aborted"), true);
    expect_eq(w2.desiredSize() == null, true);
    w2.releaseLock();
});

// ============================================================================
// 5. TransformStream + pipeThrough + pipeTo Tests
// ============================================================================

test("web-streams: TransformStream chained pipeThrough and pipeTo", () => {
    const allocator = std.testing.allocator;

    // Source stream
    let src = ReadableStream.initDefault(allocator);
    defer src.deinit();
    src.enqueue("hello") catch unreachable;
    src.enqueue(" world") catch unreachable;
    src.close() catch unreachable;

    // Stage 1: uppercase + flush "!"
    let tf1 = Transformer{};
    tf1.setTransform(uppercaseTransform);
    tf1.setFlush(suffixFlush);
    let ts1 = TransformStream.initDefault(allocator, tf1);
    defer ts1.deinit();

    // Stage 2: wrap each chunk in [...]
    let tf2 = Transformer{};
    tf2.setTransform(bracketTransform);
    let ts2 = TransformStream.initDefault(allocator, tf2);
    defer ts2.deinit();

    // Destination stream
    let dst = WritableStream.initDefault(allocator);
    defer dst.deinit();

    const in1 = pipeThrough(*src, *ts1, PipeOptions.default()) catch unreachable;
    expect_eq(in1, 11);

    const in2 = pipeThrough(*ts1.readable, *ts2, PipeOptions.default()) catch unreachable;
    expect_eq(in2, 12); // "HELLO" + " WORLD" + "!"

    const out_bytes = pipeTo(*ts2.readable, *dst, PipeOptions.default()) catch unreachable;
    expect_eq(out_bytes, 18); // "[HELLO][ WORLD][!]"
    expect_eq(std.mem.eql(u8, dst.collected(), "[HELLO][ WORLD][!]"), true);
    expect_eq(dst.isClosed(), true);
});

test("web-streams: pipeTo options (preventClose, preventAbort, preventCancel) and backpressure", () => {
    const allocator = std.testing.allocator;

    // PipeOptions bit encoding roundtrip
    const opts_all = PipeOptions{ prevent_close: true, prevent_abort: false, prevent_cancel: true };
    expect_eq(opts_all.bits(), 5);
    const decoded = PipeOptions.fromBits(5).?;
    expect_eq(decoded.prevent_close, true);
    expect_eq(decoded.prevent_abort, false);
    expect_eq(decoded.prevent_cancel, true);
    expect_eq(PipeOptions.fromBits(8) == null, true);

    // 5a. preventClose keeps destination open after source EOF
    let src1 = ReadableStream.initDefault(allocator);
    defer src1.deinit();
    src1.enqueue("part1") catch unreachable;
    src1.close() catch unreachable;

    let dst1 = WritableStream.initDefault(allocator);
    defer dst1.deinit();

    const n1 = pipeTo(*src1, *dst1, PipeOptions{ prevent_close: true }) catch unreachable;
    expect_eq(n1, 5);
    expect_eq(dst1.isClosed(), false);
    expect_eq(std.mem.eql(u8, dst1.collected(), "part1"), true);

    // 5b. preventAbort keeps destination un-errored when source is errored
    let src2 = ReadableStream.initDefault(allocator);
    defer src2.deinit();
    src2.errorStream("source fail");

    let dst2 = WritableStream.initDefault(allocator);
    defer dst2.deinit();

    let pipe_errored = false;
    * = pipeTo(*src2, *dst2, PipeOptions{ prevent_abort: true }) catch {
        pipe_errored = true;
    };
    expect_eq(pipe_errored, true);
    expect_eq(dst2.isErrored(), false);

    // Without preventAbort, destination is aborted
    let dst3 = WritableStream.initDefault(allocator);
    defer dst3.deinit();
    * = pipeTo(*src2, *dst3, PipeOptions.default()) catch {};
    expect_eq(dst3.isErrored(), true);

    // 5c. Backpressure propagation into buffered WritableStream
    let src3 = ReadableStream.initDefault(allocator);
    defer src3.deinit();
    src3.enqueue("AAAA") catch unreachable;
    src3.enqueue("BBBB") catch unreachable;
    src3.close() catch unreachable;

    let dst_bp = WritableStream.initBuffered(allocator, ByteLengthQueuingStrategy(4.0) catch unreachable);
    defer dst_bp.deinit();

    // First pipeTo pumps 4 bytes ("AAAA"), hits backpressure (desiredSize == 0), and pauses
    const p1 = pipeTo(*src3, *dst_bp, PipeOptions.default()) catch unreachable;
    expect_eq(p1, 4);
    expect_eq(dst_bp.isReady(), false);
    expect_eq(src3.isClosed(), false);

    // Drain destination, then resume pipeTo for remaining 4 bytes ("BBBB")
    * = dst_bp.drain() catch unreachable;
    const p2 = pipeTo(*src3, *dst_bp, PipeOptions.default()) catch unreachable;
    expect_eq(p2, 4);
    expect_eq(dst_bp.isClosed(), true);
    expect_eq(std.mem.eql(u8, dst_bp.collected(), "AAAABBBB"), true);
});

// ============================================================================
// 6. tee() & TeeCoordinator Independent Branch Tests
// ============================================================================

test("web-streams: tee() independent branch consumption and non-blocking cancel", () => {
    const allocator = std.testing.allocator;

    let src = ReadableStream.initDefault(allocator);
    defer src.deinit();
    src.enqueue("alpha-") catch unreachable;
    src.enqueue("beta-") catch unreachable;
    src.enqueue("gamma") catch unreachable;
    src.close() catch unreachable;

    let pair = tee(*src, allocator) catch unreachable;
    defer pair.deinit();

    // Consume branch1 completely via pipeTo
    let dst1 = WritableStream.initDefault(allocator);
    defer dst1.deinit();
    const n1 = pipeTo(*pair.branch1, *dst1, PipeOptions.default()) catch unreachable;
    expect_eq(n1, 16);
    expect_eq(std.mem.eql(u8, dst1.collected(), "alpha-beta-gamma"), true);

    // Consume branch2 completely via BYOB reader (independent of branch1)
    let byob2 = pair.branch2.getByobReader() catch unreachable;
    defer byob2.releaseLock();
    let buf2: [32]u8 = undefined;
    const r2 = byob2.readInto(buf2[0..32]) catch unreachable;
    expect_eq(r2.bytes_read, 16);
    expect_eq(std.mem.eql(u8, buf2[0..16], "alpha-beta-gamma"), true);
    const eof2 = byob2.readInto(buf2[0..32]) catch unreachable;
    expect_eq(eof2.done, true);

    // Incremental TeeCoordinator: canceling branch1 does NOT block branch2; canceling both cancels source
    let ctx = PullContext{};
    let pull_src = UnderlyingSource{};
    pull_src.setPull(testPullCallback);
    pull_src.setCancel(testCancelCallback);
    unsafe {
        pull_src.ctx = (*ctx as *PullContext!) as usize;
    }
    let inc_src = ReadableStream.initWithSource(allocator, pull_src, CountQueuingStrategy(2.0) catch unreachable);
    defer inc_src.deinit();

    let coord = TeeCoordinator.init(*inc_src, allocator) catch unreachable;
    defer coord.deinit();

    // Pull first chunk to both branches
    const pulled1 = coord.pullOne() catch unreachable;
    expect_eq(pulled1, true);

    // Cancel branch1; source must NOT be canceled yet
    coord.cancelBranch1("done with b1");
    expect_eq(ctx.canceled, false);

    // Pull second chunk; branch2 still receives it cleanly
    const pulled2 = coord.pullOne() catch unreachable;
    expect_eq(pulled2, true);

    let dst_b2 = WritableStream.initDefault(allocator);
    defer dst_b2.deinit();
    // Pull EOF so branch2 closes
    const pulled3 = coord.pullOne() catch unreachable;
    expect_eq(pulled3, false);

    * = pipeTo(*coord.branch2, *dst_b2, PipeOptions.default()) catch unreachable;
    expect_eq(std.mem.eql(u8, dst_b2.collected(), "pull-1pull-2"), true);

    // Now cancel branch2 as well -> upstream cancel callback fires if source was still readable
    let ctx2 = PullContext{};
    let pull_src2 = UnderlyingSource{};
    pull_src2.setCancel(testCancelCallback);
    unsafe {
        pull_src2.ctx = (*ctx2 as *PullContext!) as usize;
    }
    let inc_src2 = ReadableStream.initWithSource(allocator, pull_src2, CountQueuingStrategy(2.0) catch unreachable);
    defer inc_src2.deinit();

    let coord2 = TeeCoordinator.init(*inc_src2, allocator) catch unreachable;
    defer coord2.deinit();
    coord2.cancelBranch1("c1");
    expect_eq(ctx2.canceled, false);
    coord2.cancelBranch2("c2");
    expect_eq(ctx2.canceled, true);
});
