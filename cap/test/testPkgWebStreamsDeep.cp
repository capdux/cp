// ============================================================================
// cap/test/testPkgWebStreamsDeep.cp — Deep WHATWG / WPT Conformance Tests
// ============================================================================

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    StreamError,
    ReadableState,
    WritableState,
    AbortSignal,
    AbortController,
    PipeOptions,
    QueuingStrategy,
    CountQueuingStrategy,
    ByteLengthQueuingStrategy,
    ChunkQueue,
    PullIntoReaderType,
    ArrayBufferViewKind,
    PullIntoDescriptor,
    fillPullIntoDescriptorFromQueue,
    UnderlyingSource,
    ReadableStreamDefaultController,
    ReadableStreamBYOBRequest,
    ReadableByteStreamController,
    ReadableStream,
    PendingAbortState,
    UnderlyingSink,
    WritableStreamDefaultController,
    WritableStream,
    Transformer,
    TransformStreamController,
    TransformStream,
    IdentityTransformStream,
    pipeTo,
    pipeThrough,
    teeWithOptions,
    TeeCoordinator,
} from "cap:web/streams";

// ============================================================================
// Test Callbacks & Contexts
// ============================================================================

struct ByobPullCtx {
    step: usize = 0,
    use_new_view: bool = false,
}

fn byobPartialRespondPull(stream: *ReadableStream, ctx: usize): bool {
    unsafe {
        let st = ctx as *ByobPullCtx!;
        let bc = stream.byteController() catch return false;
        if (req := bc.byobRequest()) {
            let mut_req = req;
            if (st.use_new_view) {
                if (st.step == 0) {
                    st.step = 1;
                    let tmp: [5]u8 = [10, 20, 30, 40, 50];
                    mut_req.respondWithNewView(tmp[0..5]) catch return false;
                    return true;
                }
                if (st.step == 1) {
                    st.step = 2;
                    let tmp2: [3]u8 = [60, 70, 80];
                    mut_req.respondWithNewView(tmp2[0..3]) catch return false;
                    return true;
                }
                stream.close() catch return false;
                return true;
            } else {
                const maybe_view = mut_req.view();
                if (maybe_view != null) {
                    let view = maybe_view.?;
                    if (st.step == 0 && view.len >= 3) {
                        st.step = 1;
                        view[0] = 'A';
                        view[1] = 'B';
                        view[2] = 'C';
                        mut_req.respond(3) catch return false;
                        return true;
                    }
                    if (st.step == 1 && view.len >= 3) {
                        st.step = 2;
                        view[0] = 'D';
                        view[1] = 'E';
                        view[2] = 'F';
                        mut_req.respond(3) catch return false;
                        return true;
                    }
                }
                stream.close() catch return false;
                return true;
            }
        }
        return true;
    }
}

struct ReentrantPullCtx {
    calls: usize = 0,
    reentered: bool = false,
    cancel_calls: usize = 0,
    last_cancel_len: usize = 0,
    last_cancel_buf: [64]u8 = undefined,
}

fn reentrantPullFn(stream: *ReadableStream, ctx: usize): bool {
    unsafe {
        let st = ctx as *ReentrantPullCtx!;
        st.calls += 1;
        if (st.calls == 1) {
            stream.enqueue("first") catch return false;
            // Re-enter pullIfNeeded while pulling == true => should set pull_again = true
            st.reentered = stream.isPulling();
            stream.pullIfNeeded();
            return true;
        }
        if (st.calls == 2) {
            stream.enqueue("second") catch return false;
            return true;
        }
        stream.close() catch return false;
        return true;
    }
}

fn recordCancelFn(reason: []const u8, ctx: usize) {
    unsafe {
        let st = ctx as *ReentrantPullCtx!;
        st.cancel_calls += 1;
        const n = if (reason.len < 64) reason.len else 64;
        if (n > 0) {
            @memcpy(st.last_cancel_buf[0..n], reason[0..n]);
        }
        st.last_cancel_len = n;
    }
}

struct WritableRaceCtx {
    abort_calls: usize = 0,
    write_calls: usize = 0,
    close_calls: usize = 0,
    last_abort_len: usize = 0,
    last_abort_buf: [64]u8 = undefined,
    abort_controller: (*AbortController!)? = null,
    abort_on_write_n: usize = 0,
}

fn raceSinkWrite(chunk: []const u8, ctx: usize): bool {
    * = chunk;
    unsafe {
        let sc = ctx as *WritableRaceCtx!;
        sc.write_calls += 1;
        if (sc.abort_on_write_n > 0 && sc.write_calls == sc.abort_on_write_n) {
            if (ac := sc.abort_controller) {
                ac.abort("mid-pipe-abort");
            }
        }
        return true;
    }
}

fn raceSinkAbort(reason: []const u8, ctx: usize) {
    unsafe {
        let sc = ctx as *WritableRaceCtx!;
        sc.abort_calls += 1;
        const n = if (reason.len < 64) reason.len else 64;
        if (n > 0) {
            @memcpy(sc.last_abort_buf[0..n], reason[0..n]);
        }
        sc.last_abort_len = n;
    }
}

fn raceSinkClose(ctx: usize): bool {
    unsafe {
        let sc = ctx as *WritableRaceCtx!;
        sc.close_calls += 1;
        return true;
    }
}

fn terminatingTransform(chunk: []const u8, controller: *TransformStreamController, ctx: usize): bool {
    * = ctx;
    if (std.mem.eql(u8, chunk, "STOP")) {
        controller.terminate() catch return false;
        return true;
    }
    controller.enqueue(chunk) catch return false;
    return true;
}

fn erroringTransform(chunk: []const u8, controller: *TransformStreamController, ctx: usize): bool {
    * = chunk;
    * = ctx;
    controller.errorStream("tf-boom");
    return true;
}

// ============================================================================
// 1. Pull-Into Descriptor: partial fill, element_size alignment & min floor
// ============================================================================

test("web-streams deep: PullIntoDescriptor validation, partial fill & element_size alignment", () => {
    const allocator = std.testing.allocator;

    // Validation checks
    let buf12: [12]u8 = undefined;
    let zero_min_err = false;
    * = PullIntoDescriptor.forView(buf12[0..12], ArrayBufferViewKind.Uint32, 0, PullIntoReaderType.Byob) catch {
        zero_min_err = true;
    };
    expect_eq(zero_min_err, true);

    let exceed_min_err = false;
    * = PullIntoDescriptor.forView(buf12[0..12], ArrayBufferViewKind.Uint32, 4, PullIntoReaderType.Byob) catch {
        exceed_min_err = true;
    };
    expect_eq(exceed_min_err, true);

    let unaligned_err = false;
    * = PullIntoDescriptor.forView(buf12[0..10], ArrayBufferViewKind.Uint32, 1, PullIntoReaderType.Byob) catch {
        unaligned_err = true;
    };
    expect_eq(unaligned_err, true);

    // Uint32 (element_size=4), min=2 elements (8 bytes), capacity=3 elements (12 bytes)
    let desc = PullIntoDescriptor.forView(buf12[0..12], ArrayBufferViewKind.Uint32, 2, PullIntoReaderType.Byob) catch unreachable;
    expect_eq(desc.element_size, 4);
    expect_eq(desc.minimum_fill, 8);
    expect_eq(desc.isReady(), false);

    let q = ChunkQueue.init(allocator);
    defer q.deinit();

    // Enqueue 5 bytes (< min 8) => partial fill 5 bytes, not ready yet
    q.enqueue("12345", 5.0) catch unreachable;
    const ready1 = fillPullIntoDescriptorFromQueue(*desc, *q);
    expect_eq(ready1, false);
    expect_eq(desc.bytes_filled, 5);
    expect_eq(q.totalBytes(), 0);

    // Partially filled element (5 % 4 != 0) must fail validateClose()
    let partial_close_err = false;
    desc.validateClose() catch {
        partial_close_err = true;
    };
    expect_eq(partial_close_err, true);

    // Enqueue 5 more bytes (total 10 >= 8) => commits aligned 8 bytes, leaves 2 bytes in queue!
    q.enqueue("67890", 5.0) catch unreachable;
    const ready2 = fillPullIntoDescriptorFromQueue(*desc, *q);
    expect_eq(ready2, true);
    expect_eq(desc.bytes_filled, 8);
    expect_eq(std.mem.eql(u8, buf12[0..8], "12345678"), true);
    expect_eq(q.totalBytes(), 2);

    // Remaining 2 bytes are intact in queue
    let tail: [4]u8 = undefined;
    const tail_n = q.dequeueInto(tail[0..4]);
    expect_eq(tail_n, 2);
    expect_eq(std.mem.eql(u8, tail[0..2], "90"), true);
});

test("web-streams deep: ReadableByteStreamController byobRequest respond & respondWithNewView", () => {
    const allocator = std.testing.allocator;

    // 1a. Multi-pull partial respond() meeting min=6
    let ctx1 = ByobPullCtx{ step: 0, use_new_view: false };
    let src1 = UnderlyingSource{};
    src1.setPull(byobPartialRespondPull);
    unsafe {
        src1.ctx = (*ctx1 as *ByobPullCtx!) as usize;
    }
    let rs1 = ReadableStream.initByteStreamWithSource(allocator, src1, 32.0) catch unreachable;
    defer rs1.deinit();

    let byob1 = rs1.getByobReader() catch unreachable;
    defer byob1.releaseLock();
    let out1: [8]u8 = undefined;
    const res1 = byob1.readIntoMin(out1[0..8], 6) catch unreachable;
    expect_eq(res1.done, false);
    expect_eq(res1.bytes_read, 6);
    expect_eq(std.mem.eql(u8, out1[0..6], "ABCDEF"), true);

    // 1b. respondWithNewView with Uint32 alignment (5 bytes then 3 bytes -> 8 bytes aligned)
    let ctx2 = ByobPullCtx{ step: 0, use_new_view: true };
    let src2 = UnderlyingSource{};
    src2.setPull(byobPartialRespondPull);
    unsafe {
        src2.ctx = (*ctx2 as *ByobPullCtx!) as usize;
    }
    let rs2 = ReadableStream.initByteStreamWithSource(allocator, src2, 32.0) catch unreachable;
    defer rs2.deinit();

    let byob2 = rs2.getByobReader() catch unreachable;
    defer byob2.releaseLock();
    let out2: [8]u8 = undefined;
    const res2 = byob2.readIntoTyped(out2[0..8], ArrayBufferViewKind.Uint32, 2) catch unreachable;
    expect_eq(res2.done, false);
    expect_eq(res2.bytes_read, 8);
    expect_eq(out2[0], 10);
    expect_eq(out2[4], 50);
    expect_eq(out2[7], 80);

    // 1c. respond(0) while readable must fail with InvalidRespond
    let rs3 = ReadableStream.initByteStream(allocator, 16.0) catch unreachable;
    defer rs3.deinit();
    let tmp3: [4]u8 = undefined;
    const d3 = PullIntoDescriptor.forView(tmp3[0..4], ArrayBufferViewKind.Uint8, 1, PullIntoReaderType.Byob) catch unreachable;
    rs3.pull_into_descriptors.append(allocator, d3) catch unreachable;
    let bc3 = rs3.byteController() catch unreachable;
    let req3 = bc3.byobRequest().?;
    let zero_resp_err = false;
    req3.respond(0) catch {
        zero_resp_err = true;
    };
    expect_eq(zero_resp_err, true);
});

// ============================================================================
// 2. ReadableStream cancel / error / close race state machine & DefaultController
// ============================================================================

test("web-streams deep: ReadableStream pullAgain, controller & cancel/error/close races", () => {
    const allocator = std.testing.allocator;

    let ctx = ReentrantPullCtx{};
    let src = UnderlyingSource{};
    src.setPull(reentrantPullFn);
    src.setCancel(recordCancelFn);
    unsafe {
        src.ctx = (*ctx as *ReentrantPullCtx!) as usize;
    }

    let rs = ReadableStream.initWithSource(allocator, src, CountQueuingStrategy(4.0) catch unreachable);
    defer rs.deinit();

    // Re-entrant pullIfNeeded during pull triggers pullAgain => 2 pull calls on single read
    let reader = rs.getReader() catch unreachable;
    const r1 = reader.read() catch unreachable;
    expect_eq(ctx.reentered, true);
    expect_eq(ctx.calls, 2);
    expect_eq(std.mem.eql(u8, r1.value.?, "first"), true);
    rs.freeChunk(r1.value.?);

    const r2 = reader.read() catch unreachable;
    expect_eq(std.mem.eql(u8, r2.value.?, "second"), true);
    rs.freeChunk(r2.value.?);

    // Cancel while locked via stream.cancel() must fail with Locked
    let locked_cancel_err = false;
    rs.cancel("nope") catch {
        locked_cancel_err = true;
    };
    expect_eq(locked_cancel_err, true);

    // Close stream via EOF read, then cancel on closed stream must NOT call source.cancel
    const r3 = reader.read() catch unreachable;
    expect_eq(r3.done, true);
    expect_eq(rs.isClosed(), true);
    reader.cancel("after-close") catch unreachable;
    expect_eq(ctx.cancel_calls, 0);
    reader.releaseLock();

    // DefaultController enqueue/close/errorStream + errored cancel rejects with Errored
    let rs2 = ReadableStream.initDefault(allocator);
    defer rs2.deinit();
    let ctrl = rs2.defaultController();
    ctrl.enqueue("ok") catch unreachable;
    ctrl.errorStream("fatal-1");
    ctrl.errorStream("fatal-2"); // idempotent: must NOT overwrite original storedError
    expect_eq(std.mem.eql(u8, rs2.errorReason(), "fatal-1"), true);

    let errored_cancel_rejected = false;
    rs2.cancel("after-error") catch {
        errored_cancel_rejected = true;
    };
    expect_eq(errored_cancel_rejected, true);
    expect_eq(rs2.isDisturbed(), true);
});

// ============================================================================
// 3. tee() backpressure coordination, cancel1/cancel2 aggregation & cloneForBranch2
// ============================================================================

test("web-streams deep: tee backpressure, single/dual cancel aggregation & cloneForBranch2", () => {
    const allocator = std.testing.allocator;

    // 3a. Backpressure coordination + cloneForBranch2 + composite cancel reason
    let cancel_ctx = ReentrantPullCtx{};
    let src_spec = UnderlyingSource{};
    src_spec.setCancel(recordCancelFn);
    unsafe {
        src_spec.ctx = (*cancel_ctx as *ReentrantPullCtx!) as usize;
    }

    let src = ReadableStream.initWithSource(allocator, src_spec, CountQueuingStrategy(1.0) catch unreachable);
    defer src.deinit();
    src.enqueue("c1") catch unreachable;
    src.enqueue("c2") catch unreachable;
    src.enqueue("c3") catch unreachable;

    let coord = TeeCoordinator.initWithOptions(*src, allocator, true) catch unreachable;
    defer coord.deinit();

    // Initially both branches have desiredSize == 1 > 0 => shouldPull() == true
    expect_eq(coord.shouldPull(), true);
    const p1 = coord.pullIfNeeded() catch unreachable;
    expect_eq(p1, true);
    expect_eq(coord.branch2_clone_count, 1);

    // Now both branches have 1 item (HWM=1 => desiredSize == 0) => backpressured!
    expect_eq(coord.shouldPull(), false);
    const p_blocked = coord.pullIfNeeded() catch unreachable;
    expect_eq(p_blocked, false);

    // Consume 1 item from branch1 => branch1 desiredSize == 1 => shouldPull() resumes!
    let r1 = coord.branch1.getReader() catch unreachable;
    const ch1 = r1.read() catch unreachable;
    expect_eq(std.mem.eql(u8, ch1.value.?, "c1"), true);
    coord.branch1.freeChunk(ch1.value.?);
    r1.releaseLock();
    expect_eq(coord.shouldPull(), true);

    // Cancel branch1 only -> source must NOT be canceled
    coord.cancelBranch1("reason-A");
    expect_eq(coord.isSourceCanceled(), false);
    expect_eq(cancel_ctx.cancel_calls, 0);

    // Cancel branch2 as well -> source canceled ONCE with aggregated "[reason-A, reason-B]"
    coord.cancelBranch2("reason-B");
    expect_eq(coord.isSourceCanceled(), true);
    expect_eq(cancel_ctx.cancel_calls, 1);
    expect_eq(std.mem.eql(u8, coord.cancelReason1(), "reason-A"), true);
    expect_eq(std.mem.eql(u8, coord.cancelReason2(), "reason-B"), true);
    expect_eq(std.mem.eql(u8, coord.aggregatedCancelReason(), "[reason-A, reason-B]"), true);
    expect_eq(std.mem.eql(u8, cancel_ctx.last_cancel_buf[0..cancel_ctx.last_cancel_len], "[reason-A, reason-B]"), true);

    // 3b. teeWithOptions cloneForBranch2 produces independent branches
    let src2 = ReadableStream.initDefault(allocator);
    defer src2.deinit();
    src2.enqueue("hello") catch unreachable;
    src2.close() catch unreachable;
    let pair = teeWithOptions(*src2, allocator, true) catch unreachable;
    defer pair.deinit();
    let d1 = WritableStream.initDefault(allocator);
    defer d1.deinit();
    let d2 = WritableStream.initDefault(allocator);
    defer d2.deinit();
    * = pipeTo(*pair.branch1, *d1, PipeOptions.default()) catch unreachable;
    * = pipeTo(*pair.branch2, *d2, PipeOptions.default()) catch unreachable;
    expect_eq(std.mem.eql(u8, d1.collected(), "hello"), true);
    expect_eq(std.mem.eql(u8, d2.collected(), "hello"), true);
});

// ============================================================================
// 4. WritableStream four-state machine & abort() races in writing/closing
// ============================================================================

test("web-streams deep: WritableStream four states & abort during in-flight write/close", () => {
    const allocator = std.testing.allocator;

    // 4a. abort() during in-flight write: Writable -> Erroring -> (write finishes) -> Errored + sink.abort
    let sc1 = WritableRaceCtx{};
    let sink1 = UnderlyingSink{};
    sink1.setAbort(raceSinkAbort);
    unsafe {
        sink1.ctx = (*sc1 as *WritableRaceCtx!) as usize;
    }
    let ws1 = WritableStream.initWithSink(allocator, sink1, CountQueuingStrategy(2.0) catch unreachable);
    defer ws1.deinit();

    ws1.beginInFlightWrite() catch unreachable;
    expect_eq(ws1.hasInFlightWrite(), true);

    ws1.abort("abort-during-write") catch unreachable;
    // Must stay in Erroring until in-flight write settles; sink.abort NOT called yet
    expect_eq(ws1.isErroring(), true);
    expect_eq(ws1.isStrictlyErrored(), false);
    expect_eq(ws1.hasPendingAbort(), true);
    let ws1_ctrl = ws1.controller();
    expect_eq(ws1_ctrl.signal().isAborted(), true);
    expect_eq(sc1.abort_calls, 0);

    // Settle in-flight write => transitions Erroring -> Errored and invokes sink.abort
    let write_errored = false;
    ws1.finishInFlightWrite(true) catch {
        write_errored = true;
    };
    expect_eq(write_errored, true);
    expect_eq(ws1.isStrictlyErrored(), true);
    expect_eq(sc1.abort_calls, 1);
    expect_eq(std.mem.eql(u8, sc1.last_abort_buf[0..sc1.last_abort_len], "abort-during-write"), true);

    // 4b. controller.errorStream() first, then abort() while Erroring => sink.abort must NOT be called
    let sc2 = WritableRaceCtx{};
    let sink2 = UnderlyingSink{};
    sink2.setAbort(raceSinkAbort);
    unsafe {
        sink2.ctx = (*sc2 as *WritableRaceCtx!) as usize;
    }
    let ws2 = WritableStream.initWithSink(allocator, sink2, CountQueuingStrategy(2.0) catch unreachable);
    defer ws2.deinit();

    ws2.beginInFlightWrite() catch unreachable;
    let ctrl2 = ws2.controller();
    ctrl2.errorStream("orig-error");
    expect_eq(ws2.isErroring(), true);

    ws2.abort("late-abort") catch unreachable;
    expect_eq(ws2.pending_abort == PendingAbortState.AlreadyErroring, true);

    ws2.finishInFlightWrite(true) catch {};
    expect_eq(ws2.isStrictlyErrored(), true);
    expect_eq(std.mem.eql(u8, ws2.errorReason(), "orig-error"), true);
    expect_eq(sc2.abort_calls, 0);

    // 4c. abort() during in-flight close: if close succeeds, stream becomes Closed & sink.abort NOT called!
    let sc3 = WritableRaceCtx{};
    let sink3 = UnderlyingSink{};
    sink3.setAbort(raceSinkAbort);
    unsafe {
        sink3.ctx = (*sc3 as *WritableRaceCtx!) as usize;
    }
    let ws3 = WritableStream.initWithSink(allocator, sink3, CountQueuingStrategy(2.0) catch unreachable);
    defer ws3.deinit();

    ws3.beginInFlightClose() catch unreachable;
    expect_eq(ws3.hasInFlightClose(), true);
    ws3.abort("abort-during-close") catch unreachable;
    expect_eq(ws3.isErroring(), true);
    expect_eq(sc3.abort_calls, 0);

    ws3.finishInFlightClose(true) catch unreachable;
    expect_eq(ws3.isClosed(), true);
    expect_eq(ws3.isErrored(), false);
    expect_eq(sc3.abort_calls, 0);
});

// ============================================================================
// 5. pipeTo AbortSignal + preventClose/preventAbort/preventCancel combinations
// ============================================================================

test("web-streams deep: pipeTo AbortSignal pre-aborted, mid-pipe abort & prevent* combinations", () => {
    const allocator = std.testing.allocator;

    // 5a. Pre-aborted signal rejects immediately without reading source, aborts dest & cancels source
    let ac1 = AbortController.init(allocator);
    defer ac1.deinit();
    ac1.abort("pre-aborted");

    let cancel_ctx1 = ReentrantPullCtx{};
    let src_spec1 = UnderlyingSource{};
    src_spec1.setCancel(recordCancelFn);
    unsafe {
        src_spec1.ctx = (*cancel_ctx1 as *ReentrantPullCtx!) as usize;
    }
    let src1 = ReadableStream.initWithSource(allocator, src_spec1, CountQueuingStrategy(2.0) catch unreachable);
    defer src1.deinit();
    src1.enqueue("never-read") catch unreachable;
    let dst1 = WritableStream.initDefault(allocator);
    defer dst1.deinit();

    let got_aborted1 = false;
    * = pipeTo(*src1, *dst1, PipeOptions.withSignal(ac1.getSignal())) catch {
        got_aborted1 = true;
    };
    expect_eq(got_aborted1, true);
    expect_eq(dst1.isErrored(), true);
    expect_eq(std.mem.eql(u8, dst1.errorReason(), "pre-aborted"), true);
    expect_eq(cancel_ctx1.cancel_calls, 1);
    expect_eq(src1.isLocked(), false);
    expect_eq(dst1.isLocked(), false);

    // 5b. Pre-aborted signal with prevent_abort=true, prevent_cancel=true preserves both streams
    let src2 = ReadableStream.initDefault(allocator);
    defer src2.deinit();
    src2.enqueue("untouched") catch unreachable;
    let dst2 = WritableStream.initDefault(allocator);
    defer dst2.deinit();

    let opts2 = PipeOptions{
        prevent_close: false,
        prevent_abort: true,
        prevent_cancel: true,
        signal: ac1.getSignal(),
    };
    let got_aborted2 = false;
    * = pipeTo(*src2, *dst2, opts2) catch {
        got_aborted2 = true;
    };
    expect_eq(got_aborted2, true);
    expect_eq(src2.isReadable(), true);
    expect_eq(dst2.isWritable(), true);

    // 5c. Mid-pipe abort triggered during sink.write() => shutdownWithAction aborts dest & cancels source
    let ac3 = AbortController.init(allocator);
    defer ac3.deinit();

    let cancel_ctx3 = ReentrantPullCtx{};
    let src_spec3 = UnderlyingSource{};
    src_spec3.setCancel(recordCancelFn);
    unsafe {
        src_spec3.ctx = (*cancel_ctx3 as *ReentrantPullCtx!) as usize;
    }
    let src3 = ReadableStream.initWithSource(allocator, src_spec3, CountQueuingStrategy(4.0) catch unreachable);
    defer src3.deinit();
    src3.enqueue("chunk1") catch unreachable;
    src3.enqueue("chunk2") catch unreachable;
    src3.enqueue("chunk3") catch unreachable;
    src3.close() catch unreachable;

    let sc3 = WritableRaceCtx{
        abort_controller: null,
        abort_on_write_n: 1,
    };
    unsafe {
        sc3.abort_controller = (*ac3) as *AbortController!;
    }
    let sink3 = UnderlyingSink{};
    sink3.setWrite(raceSinkWrite);
    sink3.setAbort(raceSinkAbort);
    sink3.setClose(raceSinkClose);
    unsafe {
        sink3.ctx = (*sc3 as *WritableRaceCtx!) as usize;
    }
    let dst3 = WritableStream.initWithSink(allocator, sink3, CountQueuingStrategy(4.0) catch unreachable);
    defer dst3.deinit();

    let mid_aborted = false;
    * = pipeTo(*src3, *dst3, PipeOptions.withSignal(ac3.getSignal())) catch {
        mid_aborted = true;
    };
    expect_eq(mid_aborted, true);
    expect_eq(sc3.write_calls, 1); // stopped immediately after first chunk
    expect_eq(sc3.abort_calls, 1);
    expect_eq(cancel_ctx3.cancel_calls, 1);
    expect_eq(dst3.isErrored(), true);
    expect_eq(src3.isClosed(), true);
    expect_eq(src3.isLocked(), false);
    expect_eq(dst3.isLocked(), false);
});

// ============================================================================
// 6. TransformStream bidirectional backpressure, terminate/error & IdentityTransformStream
// ============================================================================

test("web-streams deep: TransformStream backpressure, terminate, error & IdentityTransformStream", () => {
    const allocator = std.testing.allocator;

    // 6a. Bidirectional backpressure: readable HWM=2 => writable becomes backpressured; readable pull relieves it
    let ts_bp = TransformStream.init(
        allocator,
        Transformer{},
        CountQueuingStrategy(4.0) catch unreachable,
        CountQueuingStrategy(2.0) catch unreachable,
    );
    defer ts_bp.deinit();
    ts_bp.attachBackpressureHook();

    expect_eq(ts_bp.isWritableReady(), true);
    ts_bp.write("one") catch unreachable;
    expect_eq(ts_bp.isWritableReady(), true);
    ts_bp.write("two") catch unreachable;
    // Readable queue now at HWM=2 => backpressure propagated to writable side!
    expect_eq(ts_bp.appliesBackpressure(), true);
    expect_eq(ts_bp.isWritableReady(), false);
    expect_eq(ts_bp.writable.hasBackpressure(), true);

    // Pull one chunk from readable side => relieves writable-side backpressure!
    const pulled = ts_bp.pullReadable() catch unreachable;
    expect_eq(pulled.done, false);
    expect_eq(std.mem.eql(u8, pulled.value.?, "one"), true);
    ts_bp.readable.freeChunk(pulled.value.?);
    expect_eq(ts_bp.appliesBackpressure(), false);
    expect_eq(ts_bp.isWritableReady(), true);
    expect_eq(ts_bp.pull_relieved_count, 1);

    // 6b. controller.terminate() closes readable and errors writable
    let tf_term = Transformer{};
    tf_term.setTransform(terminatingTransform);
    let ts_term = TransformStream.initDefault(allocator, tf_term);
    defer ts_term.deinit();

    ts_term.write("keep") catch unreachable;
    ts_term.write("STOP") catch unreachable;
    expect_eq(ts_term.writable.isErrored(), true);
    expect_eq(ts_term.readable.isCloseRequested(), true);

    let write_after_term_failed = false;
    ts_term.write("more") catch {
        write_after_term_failed = true;
    };
    expect_eq(write_after_term_failed, true);

    // Readable still yields buffered "keep" then EOF
    const t1 = ts_term.pullReadable() catch unreachable;
    expect_eq(std.mem.eql(u8, t1.value.?, "keep"), true);
    ts_term.readable.freeChunk(t1.value.?);
    const t2 = ts_term.pullReadable() catch unreachable;
    expect_eq(t2.done, true);

    // 6c. controller.errorStream() propagates to both readable and writable
    let tf_err = Transformer{};
    tf_err.setTransform(erroringTransform);
    let ts_err = TransformStream.initDefault(allocator, tf_err);
    defer ts_err.deinit();

    ts_err.write("trigger") catch {};
    expect_eq(ts_err.readable.isErrored(), true);
    expect_eq(ts_err.writable.isErrored(), true);
    expect_eq(std.mem.eql(u8, ts_err.readable.errorReason(), "tf-boom"), true);
    expect_eq(std.mem.eql(u8, ts_err.writable.errorReason(), "tf-boom"), true);

    // 6d. IdentityTransformStream zero-transform pass-through via pipeThrough + pipeTo
    let src = ReadableStream.initDefault(allocator);
    defer src.deinit();
    src.enqueue("zero-") catch unreachable;
    src.enqueue("transform-") catch unreachable;
    src.enqueue("pass") catch unreachable;
    src.close() catch unreachable;

    let id_ts = IdentityTransformStream.init(allocator);
    defer id_ts.deinit();

    let dst = WritableStream.initDefault(allocator);
    defer dst.deinit();

    const n_in = pipeThrough(*src, id_ts.asTransform(), PipeOptions.default()) catch unreachable;
    expect_eq(n_in, 19);
    const n_out = pipeTo(id_ts.readable(), *dst, PipeOptions.default()) catch unreachable;
    expect_eq(n_out, 19);
    expect_eq(std.mem.eql(u8, dst.collected(), "zero-transform-pass"), true);
    expect_eq(dst.isClosed(), true);
});
