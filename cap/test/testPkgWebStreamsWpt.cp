// ============================================================================
// cap/test/testPkgWebStreamsWpt.cp — 36 WPT Streams Edge-Case Conformance Tests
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
    StreamIteratorStatus,
    StreamIteratorResult,
    StreamIterator,
    ArrayBuffer,
    ArrayBufferView,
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
// Shared Test Contexts & Callbacks
// ============================================================================

struct WptIterCtx {
    items: [4][]const u8 = ["aa", "bb", "cc", "dd"],
    len: usize = 3,
    index: usize = 0,
    fail_at: usize = 999,
    next_calls: usize = 0,
    return_calls: usize = 0,
    last_return_len: usize = 0,
}

fn wptIterNext(ctx: usize): StreamIteratorResult {
    unsafe {
        let st = ctx as *WptIterCtx!;
        st.next_calls += 1;
        if (st.index == st.fail_at) {
            return StreamIteratorResult.fail("iter boom");
        }
        if (st.index >= st.len) {
            return StreamIteratorResult.done();
        }
        const chunk = st.items[st.index];
        st.index += 1;
        return StreamIteratorResult.yieldChunk(chunk);
    }
}

fn wptIterReturn(reason: []const u8, ctx: usize) {
    unsafe {
        let st = ctx as *WptIterCtx!;
        st.return_calls += 1;
        st.last_return_len = reason.len;
    }
}

struct ByobMultiStepCtx {
    step: usize = 0,
    parts: [3][]const u8 = ["abc", "def", "ghijk"],
}

fn byobMultiStepPull(stream: *ReadableStream, ctx: usize): bool {
    unsafe {
        let st = ctx as *ByobMultiStepCtx!;
        let bc = stream.byteController() catch return false;
        if (st.step < 3) {
            const part = st.parts[st.step];
            st.step += 1;
            bc.enqueue(part) catch return false;
            return true;
        }
        bc.close() catch {};
        return true;
    }
}

struct RaceOrderLog {
    events: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0], // 1 = dest_abort, 2 = source_cancel, 3 = sink_write, 4 = sink_close
    count: usize = 0,
    dest_abort_count: usize = 0,
    source_cancel_count: usize = 0,
    sink_write_count: usize = 0,
    sink_close_count: usize = 0,
    abort_ctrl: (*AbortController!)? = null,
    target_source: (*ReadableStream!)? = null,
    target_dest: (*WritableStream!)? = null,
    pull_step: usize = 0,
    action_on_pull: u8 = 0, // 0=none, 1=abort_signal, 2=error_dest, 3=close_dest, 4=error_dest_and_close_source, 5=fail_pull
    action_on_write: u8 = 0, // 0=none, 1=abort_signal, 2=error_source, 3=fail_write, 4=abort_and_fail_write
    action_on_close: u8 = 0, // 0=none, 1=abort_and_succeed, 2=abort_and_fail, 3=fail_close

    fn push(*_, code: u8) {
        if (_.count < 8) {
            _.events[_.count] = code;
            _.count += 1;
        }
    }
}

fn racePullCb(stream: *ReadableStream, ctx: usize): bool {
    unsafe {
        let log = ctx as *RaceOrderLog!;
        log.pull_step += 1;
        if (log.action_on_pull == 5) {
            stream.errorStream("pull failed");
            return false;
        }
        if (log.action_on_pull == 4) {
            if (d := log.target_dest) {
                d.errorStream("dest errored on close");
            }
            stream.close() catch {};
            return true;
        }
        if (log.pull_step == 1) {
            stream.enqueue("chunk1") catch return false;
            if (log.action_on_pull == 1) {
                if (ac := log.abort_ctrl) {
                    ac.abort("abort-in-read");
                }
            } else if (log.action_on_pull == 2) {
                if (d := log.target_dest) {
                    d.errorStream("dest-err-in-read");
                }
            } else if (log.action_on_pull == 3) {
                if (d := log.target_dest) {
                    d.close_requested = true;
                    d.state = WritableState.Closed;
                }
            }
            return true;
        }
        if (log.pull_step == 2) {
            stream.enqueue("chunk2") catch return false;
            return true;
        }
        stream.close() catch {};
        return true;
    }
}

fn raceCancelCb(reason: []const u8, ctx: usize) {
    * = reason;
    unsafe {
        let log = ctx as *RaceOrderLog!;
        log.source_cancel_count += 1;
        log.push(2);
    }
}

fn raceWriteCb(chunk: []const u8, ctx: usize): bool {
    * = chunk;
    unsafe {
        let log = ctx as *RaceOrderLog!;
        log.sink_write_count += 1;
        log.push(3);
        if (log.action_on_write == 1) {
            if (ac := log.abort_ctrl) {
                ac.abort("abort-in-write");
            }
            return true;
        }
        if (log.action_on_write == 2) {
            if (s := log.target_source) {
                s.errorStream("source-err-in-write");
            }
            return true;
        }
        if (log.action_on_write == 3) {
            return false;
        }
        if (log.action_on_write == 4) {
            if (ac := log.abort_ctrl) {
                ac.abort("abort-and-fail-write");
            }
            return false;
        }
        return true;
    }
}

fn raceCloseCb(ctx: usize): bool {
    unsafe {
        let log = ctx as *RaceOrderLog!;
        log.sink_close_count += 1;
        log.push(4);
        if (log.action_on_close == 1) {
            if (ac := log.abort_ctrl) {
                ac.abort("abort-in-close-ok");
            }
            return true;
        }
        if (log.action_on_close == 2) {
            if (ac := log.abort_ctrl) {
                ac.abort("abort-in-close-fail");
            }
            return false;
        }
        if (log.action_on_close == 3) {
            return false;
        }
        return true;
    }
}

fn raceAbortCb(reason: []const u8, ctx: usize) {
    * = reason;
    unsafe {
        let log = ctx as *RaceOrderLog!;
        log.dest_abort_count += 1;
        log.push(1);
    }
}

struct SinkAbortCounter {
    abort_calls: usize = 0,
}

fn countSinkAbort(reason: []const u8, ctx: usize) {
    * = reason;
    unsafe {
        let c = ctx as *SinkAbortCounter!;
        c.abort_calls += 1;
    }
}

// ============================================================================
// Section A: BYOB respondWithNewView & Detached Buffer Validation (Tests 1-10)
// ============================================================================

test("wpt_01_arraybuffer_detach_lifecycle", () => {
    let ab = ArrayBuffer.alloc(std.testing.allocator, 8) catch unreachable;
    defer ab.deinit();

    expect_eq(ab.isDetached(), false);
    expect_eq(ab.byteLength(), 8);

    const sl = ab.slice(2, 4) catch unreachable;
    expect_eq(sl.len, 4);

    const detached_raw = ab.detach() catch unreachable;
    expect_eq(detached_raw.len, 8);
    expect_eq(ab.isDetached(), true);
    expect_eq(ab.byteLength(), 0);

    let repeat_detached = false;
    * = ab.detach() catch e => {
        if (e == StreamError.DetachedBuffer) repeat_detached = true;
    };
    expect_eq(repeat_detached, true);

    let slice_detached = false;
    * = ab.slice(0, 2) catch e => {
        if (e == StreamError.DetachedBuffer) slice_detached = true;
    };
    expect_eq(slice_detached, true);
});

test("wpt_02_byob_read_view_detaches_and_rejects_reuse", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();
    rs.enqueue("hello!") catch unreachable;

    let reader = rs.getByobReader() catch unreachable;
    defer reader.releaseLock();

    let raw_buf: [6]u8 = [0, 0, 0, 0, 0, 0];
    let ab = ArrayBuffer.wrap(raw_buf[0..6]);
    let view = ArrayBufferView.fromBuffer(*ab, ArrayBufferViewKind.Uint8) catch unreachable;

    const res = reader.readViewDefault(*view) catch unreachable;
    expect_eq(res.done, false);
    expect_eq(res.bytes_read, 6);
    expect_eq(view.isDetached(), true);
    expect_eq(ab.isDetached(), true);
    expect_eq(std.mem.eql(u8, res.filled_view.?, "hello!"), true);

    // Reusing the same detached view must throw DetachedBuffer
    let reuse_err = false;
    * = reader.readViewDefault(*view) catch e => {
        if (e == StreamError.DetachedBuffer) reuse_err = true;
    };
    expect_eq(reuse_err, true);
});

test("wpt_03_byob_read_view_rejects_detached_and_empty", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();
    rs.enqueue("abcd") catch unreachable;

    let reader = rs.getByobReader() catch unreachable;
    defer reader.releaseLock();

    // Pre-detached buffer must be rejected
    let raw1: [4]u8 = [0, 0, 0, 0];
    let ab1 = ArrayBuffer.wrap(raw1[0..4]);
    let v1 = ArrayBufferView.fromBuffer(*ab1, ArrayBufferViewKind.Uint8) catch unreachable;
    * = ab1.detach() catch unreachable;

    let err_detached = false;
    * = reader.readViewDefault(*v1) catch e => {
        if (e == StreamError.DetachedBuffer) err_detached = true;
    };
    expect_eq(err_detached, true);

    // Zero-length view must be rejected
    let raw2: [4]u8 = [0, 0, 0, 0];
    let ab2 = ArrayBuffer.wrap(raw2[0..4]);
    let v2 = ArrayBufferView.init(*ab2, 0, 0, ArrayBufferViewKind.Uint8) catch unreachable;

    let err_empty = false;
    * = reader.readViewDefault(*v2) catch e => {
        if (e == StreamError.InvalidByobBuffer) err_empty = true;
    };
    expect_eq(err_empty, true);
    expect_eq(v2.isDetached(), false);

    // Invalid min_elements must reject WITHOUT detaching the caller's buffer
    let v3 = ArrayBufferView.fromBuffer(*ab2, ArrayBufferViewKind.Uint16) catch unreachable;
    let err_min = false;
    * = reader.readView(*v3, 3) catch e => {
        if (e == StreamError.InvalidMinimumFill) err_min = true;
    };
    expect_eq(err_min, true);
    expect_eq(v3.isDetached(), false);
});

test("wpt_04_byob_enqueue_view_detaches_and_rejects_detached", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();
    let bc = rs.byteController() catch unreachable;

    let raw: [4]u8 = [1, 2, 3, 4];
    let ab = ArrayBuffer.wrap(raw[0..4]);
    let view = ArrayBufferView.fromBuffer(*ab, ArrayBufferViewKind.Uint8) catch unreachable;

    bc.enqueueView(*view) catch unreachable;
    expect_eq(view.isDetached(), true);
    expect_eq(ab.isDetached(), true);

    // Re-enqueuing detached view must fail with DetachedBuffer
    let err_det = false;
    bc.enqueueView(*view) catch e => {
        if (e == StreamError.DetachedBuffer) err_det = true;
    };
    expect_eq(err_det, true);

    // Zero-length view enqueue must fail with InvalidByobBuffer
    let raw2: [4]u8 = [5, 6, 7, 8];
    let ab2 = ArrayBuffer.wrap(raw2[0..4]);
    let empty_v = ArrayBufferView.init(*ab2, 0, 0, ArrayBufferViewKind.Uint8) catch unreachable;
    let err_zero = false;
    bc.enqueueView(*empty_v) catch e => {
        if (e == StreamError.InvalidByobBuffer) err_zero = true;
    };
    expect_eq(err_zero, true);
});

test("wpt_05_respond_with_new_view_rejects_detached_view", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();

    let target: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const desc = PullIntoDescriptor.forView(target[0..8], ArrayBufferViewKind.Uint8, 4, PullIntoReaderType.Byob) catch unreachable;
    rs.enqueuePullIntoDescriptor(desc) catch unreachable;

    let bc = rs.byteController() catch unreachable;
    let req = bc.byobRequest().?;

    let src_raw: [4]u8 = [11, 22, 33, 44];
    let src_ab = ArrayBuffer.wrap(src_raw[0..4]);
    let src_view = ArrayBufferView.fromBuffer(*src_ab, ArrayBufferViewKind.Uint8) catch unreachable;
    * = src_ab.detach() catch unreachable;

    let err_det = false;
    req.respondWithNewBufferView(*src_view) catch e => {
        if (e == StreamError.DetachedBuffer) err_det = true;
    };
    expect_eq(err_det, true);
    expect_eq(bc.pendingPullIntosCount(), 1);
});

test("wpt_06_respond_with_new_view_zero_length_only_when_closing", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();

    let target: [4]u8 = [0, 0, 0, 0];
    const desc = PullIntoDescriptor.forView(target[0..4], ArrayBufferViewKind.Uint8, 1, PullIntoReaderType.Byob) catch unreachable;
    rs.enqueuePullIntoDescriptor(desc) catch unreachable;

    let bc = rs.byteController() catch unreachable;
    let req = bc.byobRequest().?;

    // While readable (not close_requested), 0-length view must be rejected
    let empty_raw: [4]u8 = [0, 0, 0, 0];
    let empty_ab = ArrayBuffer.wrap(empty_raw[0..4]);
    let empty_v = ArrayBufferView.init(*empty_ab, 0, 0, ArrayBufferViewKind.Uint8) catch unreachable;

    let err_zero_readable = false;
    req.respondWithNewBufferView(*empty_v) catch e => {
        if (e == StreamError.InvalidRespond) err_zero_readable = true;
    };
    expect_eq(err_zero_readable, true);
    expect_eq(empty_v.isDetached(), false);

    // After close() (close_requested), non-zero view must be rejected
    bc.close() catch unreachable;
    let non_empty_v = ArrayBufferView.init(*empty_ab, 0, 2, ArrayBufferViewKind.Uint8) catch unreachable;
    let err_nonzero_closed = false;
    req.respondWithNewBufferView(*non_empty_v) catch e => {
        if (e == StreamError.InvalidRespond) err_nonzero_closed = true;
    };
    expect_eq(err_nonzero_closed, true);

    // While closing/closed, 0-length view succeeds, detaches, and advances queue
    req.respondWithNewBufferView(*empty_v) catch unreachable;
    expect_eq(empty_v.isDetached(), true);
    expect_eq(bc.pendingPullIntosCount(), 0);
});

test("wpt_07_respond_with_new_view_rejects_overflow_and_misalignment", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();

    let target: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const desc = PullIntoDescriptor.forView(target[0..8], ArrayBufferViewKind.Uint32, 1, PullIntoReaderType.Byob) catch unreachable;
    rs.enqueuePullIntoDescriptor(desc) catch unreachable;

    let bc = rs.byteController() catch unreachable;
    let req = bc.byobRequest().?;

    // Overflow: 12 bytes > remaining 8 bytes -> InvalidRespond
    let big_raw: [12]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12];
    let big_ab = ArrayBuffer.wrap(big_raw[0..12]);
    let big_v = ArrayBufferView.fromBuffer(*big_ab, ArrayBufferViewKind.Uint8) catch unreachable;
    let err_overflow = false;
    req.respondWithNewBufferView(*big_v) catch e => {
        if (e == StreamError.InvalidRespond) err_overflow = true;
    };
    expect_eq(err_overflow, true);
    expect_eq(big_v.isDetached(), false);

    // Misaligned: 5 bytes % element_size(4) != 0 -> InvalidAlignment
    let mis_v = ArrayBufferView.init(*big_ab, 0, 5, ArrayBufferViewKind.Uint8) catch unreachable;
    let err_align = false;
    req.respondWithNewBufferView(*mis_v) catch e => {
        if (e == StreamError.InvalidAlignment) err_align = true;
    };
    expect_eq(err_align, true);
    expect_eq(mis_v.isDetached(), false);

    // Aligned 4 bytes succeeds
    let ok_v = ArrayBufferView.init(*big_ab, 0, 4, ArrayBufferViewKind.Uint8) catch unreachable;
    req.respondWithNewBufferView(*ok_v) catch unreachable;
    expect_eq(ok_v.isDetached(), true);
    expect_eq(target[0], 1);
    expect_eq(target[3], 4);
});

test("wpt_08_respond_with_new_view_replaces_buffer_and_advances_queue", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();

    let buf1: [4]u8 = [0, 0, 0, 0];
    let buf2: [4]u8 = [0, 0, 0, 0];
    const d1 = PullIntoDescriptor.forView(buf1[0..4], ArrayBufferViewKind.Uint8, 4, PullIntoReaderType.Byob) catch unreachable;
    const d2 = PullIntoDescriptor.forView(buf2[0..4], ArrayBufferViewKind.Uint8, 4, PullIntoReaderType.Byob) catch unreachable;
    rs.enqueuePullIntoDescriptor(d1) catch unreachable;
    rs.enqueuePullIntoDescriptor(d2) catch unreachable;

    let bc = rs.byteController() catch unreachable;
    expect_eq(bc.pendingPullIntosCount(), 2);

    // Respond to descriptor #1 -> advances queue to descriptor #2
    let src1_raw: [4]u8 = [10, 20, 30, 40];
    let src1_ab = ArrayBuffer.wrap(src1_raw[0..4]);
    let src1_v = ArrayBufferView.fromBuffer(*src1_ab, ArrayBufferViewKind.Uint8) catch unreachable;
    let req1 = bc.byobRequest().?;
    req1.respondWithNewBufferView(*src1_v) catch unreachable;

    expect_eq(src1_v.isDetached(), true);
    expect_eq(bc.pendingPullIntosCount(), 1);
    expect_eq(buf1[0], 10);
    expect_eq(buf1[3], 40);

    // Respond to descriptor #2 -> queue becomes empty
    let src2_raw: [4]u8 = [50, 60, 70, 80];
    let src2_ab = ArrayBuffer.wrap(src2_raw[0..4]);
    let src2_v = ArrayBufferView.fromBuffer(*src2_ab, ArrayBufferViewKind.Uint8) catch unreachable;
    let req2 = bc.byobRequest().?;
    req2.respondWithNewBufferView(*src2_v) catch unreachable;

    expect_eq(src2_v.isDetached(), true);
    expect_eq(bc.pendingPullIntosCount(), 0);
    expect_eq(buf2[0], 50);
    expect_eq(buf2[3], 80);
});

test("wpt_09_pull_into_partial_fill_min_and_alignment_remainder", () => {
    let ctx = ByobMultiStepCtx{};
    let src = UnderlyingSource{};
    src.setPull(byobMultiStepPull);
    unsafe {
        src.ctx = (*ctx as *ByobMultiStepCtx!) as usize;
    }

    let rs = ReadableStream.initByteStreamWithSource(std.testing.allocator, src, 64.0) catch unreachable;
    defer rs.deinit();

    let reader = rs.getByobReader() catch unreachable;
    defer reader.releaseLock();

    // Uint32 view: 12 bytes capacity, min = 2 elements (8 bytes).
    // Pull supplies 3 + 3 + 5 = 11 bytes -> delivers 8 aligned bytes, leaves 3 bytes in queue.
    let dest: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const r1 = reader.readIntoTyped(dest[0..12], ArrayBufferViewKind.Uint32, 2) catch unreachable;
    expect_eq(r1.done, false);
    expect_eq(r1.bytes_read, 8);
    expect_eq(std.mem.eql(u8, dest[0..8], "abcdefgh"), true);

    // Remaining 3 bytes ("ijk") are preserved in queue for next Uint8 read
    let rem: [4]u8 = [0, 0, 0, 0];
    const r2 = reader.readInto(rem[0..4]) catch unreachable;
    expect_eq(r2.done, false);
    expect_eq(r2.bytes_read, 3);
    expect_eq(std.mem.eql(u8, rem[0..3], "ijk"), true);
});

test("wpt_10_pull_into_close_with_partially_filled_element_errors", () => {
    let rs = ReadableStream.initByteStream(std.testing.allocator, 64.0) catch unreachable;
    defer rs.deinit();

    let target: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    let desc = PullIntoDescriptor.forView(target[0..8], ArrayBufferViewKind.Uint32, 2, PullIntoReaderType.Byob) catch unreachable;
    desc.bytes_filled = 3; // 3 bytes != multiple of 4
    rs.enqueuePullIntoDescriptor(desc) catch unreachable;

    let err_partial = false;
    rs.close() catch e => {
        if (e == StreamError.PartiallyFilledElement) err_partial = true;
    };
    expect_eq(err_partial, true);
});

// ============================================================================
// Section B: ReadableStream.from Adapters (Tests 11-16)
// ============================================================================

test("wpt_11_from_slice_non_empty_and_empty", () => {
    let rs1 = ReadableStream.fromSlice(std.testing.allocator, "hello-from-slice") catch unreachable;
    defer rs1.deinit();

    let r1 = rs1.getReader() catch unreachable;
    defer r1.releaseLock();

    const c1 = r1.read() catch unreachable;
    expect_eq(c1.done, false);
    expect_eq(std.mem.eql(u8, c1.value.?, "hello-from-slice"), true);
    rs1.freeChunk(c1.value.?);

    const c2 = r1.read() catch unreachable;
    expect_eq(c2.done, true);
    expect_eq(rs1.isClosed(), true);

    // Empty slice produces an immediately closed stream
    let rs2 = ReadableStream.fromSlice(std.testing.allocator, "") catch unreachable;
    defer rs2.deinit();
    expect_eq(rs2.isClosed(), true);
    let r2 = rs2.getReader() catch unreachable;
    defer r2.releaseLock();
    const eof = r2.read() catch unreachable;
    expect_eq(eof.done, true);
});

test("wpt_12_from_chunks_preserves_order_and_closes", () => {
    const items: [3][]const u8 = ["one", "two", "three"];
    let rs = ReadableStream.fromChunks(std.testing.allocator, items[0..3]) catch unreachable;
    defer rs.deinit();

    let reader = rs.getReader() catch unreachable;
    defer reader.releaseLock();

    const a = reader.read() catch unreachable;
    expect_eq(std.mem.eql(u8, a.value.?, "one"), true);
    rs.freeChunk(a.value.?);

    const b = reader.read() catch unreachable;
    expect_eq(std.mem.eql(u8, b.value.?, "two"), true);
    rs.freeChunk(b.value.?);

    const c = reader.read() catch unreachable;
    expect_eq(std.mem.eql(u8, c.value.?, "three"), true);
    rs.freeChunk(c.value.?);

    const d = reader.read() catch unreachable;
    expect_eq(d.done, true);
    expect_eq(rs.isClosed(), true);
});

test("wpt_13_from_iterator_lazy_pull_and_auto_close", () => {
    let ctx = WptIterCtx{};
    let iter = StreamIterator{};
    unsafe {
        iter = StreamIterator.init(wptIterNext, wptIterReturn, (*ctx as *WptIterCtx!) as usize);
    }

    let rs = ReadableStream.fromIteratorDefault(std.testing.allocator, iter) catch unreachable;
    defer rs.deinit();
    expect_eq(ctx.next_calls, 0); // lazy: not pulled yet

    let reader = rs.getReader() catch unreachable;
    defer reader.releaseLock();

    const r1 = reader.read() catch unreachable;
    expect_eq(ctx.next_calls, 1);
    expect_eq(std.mem.eql(u8, r1.value.?, "aa"), true);
    rs.freeChunk(r1.value.?);

    const r2 = reader.read() catch unreachable;
    expect_eq(ctx.next_calls, 2);
    expect_eq(std.mem.eql(u8, r2.value.?, "bb"), true);
    rs.freeChunk(r2.value.?);

    const r3 = reader.read() catch unreachable;
    expect_eq(ctx.next_calls, 3);
    expect_eq(std.mem.eql(u8, r3.value.?, "cc"), true);
    rs.freeChunk(r3.value.?);

    const r4 = reader.read() catch unreachable;
    expect_eq(r4.done, true);
    expect_eq(rs.isClosed(), true);
    expect_eq(ctx.return_calls, 0);
});

test("wpt_14_from_iterator_error_auto_errors_stream", () => {
    let ctx = WptIterCtx{};
    ctx.fail_at = 1;
    let iter = StreamIterator{};
    unsafe {
        iter = StreamIterator.init(wptIterNext, wptIterReturn, (*ctx as *WptIterCtx!) as usize);
    }

    let rs = ReadableStream.fromIteratorDefault(std.testing.allocator, iter) catch unreachable;
    defer rs.deinit();

    let reader = rs.getReader() catch unreachable;
    defer reader.releaseLock();

    const r1 = reader.read() catch unreachable;
    expect_eq(std.mem.eql(u8, r1.value.?, "aa"), true);
    rs.freeChunk(r1.value.?);

    let got_err = false;
    * = reader.read() catch e => {
        if (e == StreamError.Errored) got_err = true;
    };
    expect_eq(got_err, true);
    expect_eq(rs.isErrored(), true);
    expect_eq(std.mem.eql(u8, rs.errorReason(), "iter boom"), true);
});

test("wpt_15_from_iterator_cancel_notifies_return_once", () => {
    let ctx = WptIterCtx{};
    let iter = StreamIterator{};
    unsafe {
        iter = StreamIterator.init(wptIterNext, wptIterReturn, (*ctx as *WptIterCtx!) as usize);
    }

    let rs = ReadableStream.fromIteratorDefault(std.testing.allocator, iter) catch unreachable;
    defer rs.deinit();

    let reader = rs.getReader() catch unreachable;
    defer reader.releaseLock();

    const r1 = reader.read() catch unreachable;
    rs.freeChunk(r1.value.?);

    reader.cancel("stop early") catch unreachable;
    expect_eq(ctx.return_calls, 1);
    expect_eq(ctx.last_return_len, 10);
    expect_eq(rs.isClosed(), true);

    // Second cancel must not invoke iterator return callback again
    reader.cancel("again") catch {};
    expect_eq(ctx.return_calls, 1);
});

test("wpt_16_from_iterator_pipe_to_writable", () => {
    let ctx = WptIterCtx{};
    let iter = StreamIterator{};
    unsafe {
        iter = StreamIterator.init(wptIterNext, wptIterReturn, (*ctx as *WptIterCtx!) as usize);
    }

    let rs = ReadableStream.fromIteratorDefault(std.testing.allocator, iter) catch unreachable;
    defer rs.deinit();
    let ws = WritableStream.initDefault(std.testing.allocator);
    defer ws.deinit();

    const total = pipeTo(*rs, *ws, PipeOptions.default()) catch unreachable;
    expect_eq(total, 6);
    expect_eq(std.mem.eql(u8, ws.collected(), "aabbcc"), true);
    expect_eq(rs.isClosed(), true);
    expect_eq(ws.isClosed(), true);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

// ============================================================================
// Section C: pipeTo Concurrent Race Conditions & Lock Guarantees (Tests 17-28)
// ============================================================================

test("wpt_17_pipe_to_dest_errors_during_in_flight_read", () => {
    let log = RaceOrderLog{};
    log.action_on_pull = 2; // error dest during source.pull()

    let src = UnderlyingSource{};
    src.setPull(racePullCb);
    src.setCancel(raceCancelCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();
    let ws = WritableStream.initDefault(std.testing.allocator);
    defer ws.deinit();
    unsafe { log.target_dest = (*ws) as *WritableStream!; }

    let got_errored = false;
    * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
        if (e == StreamError.Errored) got_errored = true;
    };
    expect_eq(got_errored, true);
    expect_eq(log.source_cancel_count, 1);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

test("wpt_18_pipe_to_source_errors_during_in_flight_write", () => {
    let log = RaceOrderLog{};
    log.action_on_write = 2; // error source during sink.write()

    let src = UnderlyingSource{};
    src.setPull(racePullCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let sink = UnderlyingSink{};
    sink.setWrite(raceWriteCb);
    sink.setAbort(raceAbortCb);
    unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();
    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();
    unsafe { log.target_source = (*rs) as *ReadableStream!; }

    let got_errored = false;
    * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
        if (e == StreamError.Errored) got_errored = true;
    };
    expect_eq(got_errored, true);
    expect_eq(log.dest_abort_count, 1);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

test("wpt_19_pipe_to_source_closes_while_dest_errored", () => {
    let log = RaceOrderLog{};
    log.action_on_pull = 4; // dest errors at the same time source closes

    let src = UnderlyingSource{};
    src.setPull(racePullCb);
    src.setCancel(raceCancelCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let sink = UnderlyingSink{};
    sink.setClose(raceCloseCb);
    unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();
    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();
    unsafe { log.target_dest = (*ws) as *WritableStream!; }

    let got_errored = false;
    * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
        if (e == StreamError.Errored) got_errored = true;
    };
    expect_eq(got_errored, true);
    expect_eq(log.sink_close_count, 0);
    expect_eq(log.source_cancel_count, 0);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

test("wpt_20_pipe_to_both_errored_priority_source_wins", () => {
    let log = RaceOrderLog{};
    let src = UnderlyingSource{};
    src.setCancel(raceCancelCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let sink = UnderlyingSink{};
    sink.setAbort(raceAbortCb);
    unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();
    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();

    rs.errorStream("source-boom");
    ws.errorStream("dest-boom");

    // Source error wins over dest error (neither cancel nor abort fires on already-errored endpoints, returns Errored)
    let got_errored = false;
    * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
        if (e == StreamError.Errored) got_errored = true;
    };
    expect_eq(got_errored, true);
    expect_eq(log.source_cancel_count, 0);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);

    // Pre-aborted AbortSignal wins over both errored streams
    let ac = AbortController.init(std.testing.allocator);
    defer ac.deinit();
    ac.abort("abort-wins");
    let got_aborted = false;
    * = pipeTo(*rs, *ws, PipeOptions.withSignal(ac.getSignal())) catch e => {
        if (e == StreamError.Aborted) got_aborted = true;
    };
    expect_eq(got_aborted, true);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

test("wpt_21_pipe_to_abort_during_in_flight_read_order", () => {
    let ac = AbortController.init(std.testing.allocator);
    defer ac.deinit();

    let log = RaceOrderLog{};
    log.action_on_pull = 1; // abort during source.pull()
    unsafe { log.abort_ctrl = (*ac) as *AbortController!; }

    let src = UnderlyingSource{};
    src.setPull(racePullCb);
    src.setCancel(raceCancelCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let sink = UnderlyingSink{};
    sink.setWrite(raceWriteCb);
    sink.setAbort(raceAbortCb);
    unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();
    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();

    let got_aborted = false;
    * = pipeTo(*rs, *ws, PipeOptions.withSignal(ac.getSignal())) catch e => {
        if (e == StreamError.Aborted) got_aborted = true;
    };
    expect_eq(got_aborted, true);
    // Strict order: dest abort (1) BEFORE source cancel (2), and sink.write never called
    expect_eq(log.sink_write_count, 0);
    expect_eq(log.dest_abort_count, 1);
    expect_eq(log.source_cancel_count, 1);
    expect_eq(log.events[0], 1);
    expect_eq(log.events[1], 2);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

test("wpt_22_pipe_to_abort_during_in_flight_write_order", () => {
    let ac = AbortController.init(std.testing.allocator);
    defer ac.deinit();

    let log = RaceOrderLog{};
    log.action_on_write = 1; // abort during sink.write()
    unsafe { log.abort_ctrl = (*ac) as *AbortController!; }

    let src = UnderlyingSource{};
    src.setPull(racePullCb);
    src.setCancel(raceCancelCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let sink = UnderlyingSink{};
    sink.setWrite(raceWriteCb);
    sink.setAbort(raceAbortCb);
    unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();
    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();

    let got_aborted = false;
    * = pipeTo(*rs, *ws, PipeOptions.withSignal(ac.getSignal())) catch e => {
        if (e == StreamError.Aborted) got_aborted = true;
    };
    expect_eq(got_aborted, true);
    // Event sequence: sink_write(3) -> dest_abort(1) -> source_cancel(2)
    expect_eq(log.events[0], 3);
    expect_eq(log.events[1], 1);
    expect_eq(log.events[2], 2);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

test("wpt_23_pipe_to_abort_during_in_flight_close_order", () => {
    // Case A: abort triggered in sink.close() which returns false
    {
        let ac = AbortController.init(std.testing.allocator);
        defer ac.deinit();
        let log = RaceOrderLog{};
        log.action_on_close = 2;
        unsafe { log.abort_ctrl = (*ac) as *AbortController!; }

        let rs = ReadableStream.fromSlice(std.testing.allocator, "x") catch unreachable;
        defer rs.deinit();
        let sink = UnderlyingSink{};
        sink.setClose(raceCloseCb);
        sink.setAbort(raceAbortCb);
        unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }
        let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
        defer ws.deinit();

        let got_aborted = false;
        * = pipeTo(*rs, *ws, PipeOptions.withSignal(ac.getSignal())) catch e => {
            if (e == StreamError.Aborted) got_aborted = true;
        };
        expect_eq(got_aborted, true);
        expect_eq(log.sink_close_count, 1);
        expect_eq(rs.isLocked(), false);
        expect_eq(ws.isLocked(), false);
    }

    // Case B: abort triggered in sink.close() which returns true
    {
        let ac = AbortController.init(std.testing.allocator);
        defer ac.deinit();
        let log = RaceOrderLog{};
        log.action_on_close = 1;
        unsafe { log.abort_ctrl = (*ac) as *AbortController!; }

        let rs = ReadableStream.fromSlice(std.testing.allocator, "y") catch unreachable;
        defer rs.deinit();
        let sink = UnderlyingSink{};
        sink.setClose(raceCloseCb);
        unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }
        let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
        defer ws.deinit();

        let got_aborted = false;
        * = pipeTo(*rs, *ws, PipeOptions.withSignal(ac.getSignal())) catch e => {
            if (e == StreamError.Aborted) got_aborted = true;
        };
        expect_eq(got_aborted, true);
        expect_eq(rs.isLocked(), false);
        expect_eq(ws.isLocked(), false);
    }
});

test("wpt_24_pipe_to_abort_all_8_prevent_flag_combinations", () => {
    let bits: u8 = 0;
    while (bits < 8) {
        let ac = AbortController.init(std.testing.allocator);
        defer ac.deinit();
        ac.abort("combo-abort");

        let log = RaceOrderLog{};
        let src = UnderlyingSource{};
        src.setCancel(raceCancelCb);
        unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

        let sink = UnderlyingSink{};
        sink.setAbort(raceAbortCb);
        unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }

        let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
        defer rs.deinit();
        rs.enqueue("data") catch unreachable;

        let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
        defer ws.deinit();

        let opts = PipeOptions.fromBits(bits).?;
        opts.signal = ac.getSignal();

        let got_aborted = false;
        * = pipeTo(*rs, *ws, opts) catch e => {
            if (e == StreamError.Aborted) got_aborted = true;
        };
        expect_eq(got_aborted, true);

        const expected_abort: usize = if (opts.prevent_abort) 0 else 1;
        const expected_cancel: usize = if (opts.prevent_cancel) 0 else 1;
        expect_eq(log.dest_abort_count, expected_abort);
        expect_eq(log.source_cancel_count, expected_cancel);
        if (expected_abort == 1 && expected_cancel == 1) {
            expect_eq(log.events[0], 1); // dest abort first
            expect_eq(log.events[1], 2); // source cancel second
        }
        expect_eq(rs.isLocked(), false);
        expect_eq(ws.isLocked(), false);
        bits += 1;
    }
});

test("wpt_25_pipe_to_normal_prevent_close_combinations", () => {
    // prevent_close = true leaves destination open and writable
    let rs1 = ReadableStream.fromSlice(std.testing.allocator, "part1") catch unreachable;
    defer rs1.deinit();
    let ws = WritableStream.initDefault(std.testing.allocator);
    defer ws.deinit();

    let opts = PipeOptions.default();
    opts.prevent_close = true;
    const n1 = pipeTo(*rs1, *ws, opts) catch unreachable;
    expect_eq(n1, 5);
    expect_eq(ws.isWritable(), true);
    expect_eq(ws.isLocked(), false);
    expect_eq(rs1.isLocked(), false);

    // Second pipeTo with prevent_close = false appends and closes destination
    let rs2 = ReadableStream.fromSlice(std.testing.allocator, "-part2") catch unreachable;
    defer rs2.deinit();
    const n2 = pipeTo(*rs2, *ws, PipeOptions.default()) catch unreachable;
    expect_eq(n2, 6);
    expect_eq(ws.isClosed(), true);
    expect_eq(std.mem.eql(u8, ws.collected(), "part1-part2"), true);
    expect_eq(ws.isLocked(), false);
});

test("wpt_26_pipe_to_dest_closes_during_in_flight_read", () => {
    let log = RaceOrderLog{};
    log.action_on_pull = 3; // close dest while source still yields data

    let src = UnderlyingSource{};
    src.setPull(racePullCb);
    src.setCancel(raceCancelCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();
    let ws = WritableStream.initDefault(std.testing.allocator);
    defer ws.deinit();
    unsafe { log.target_dest = (*ws) as *WritableStream!; }

    let got_closed = false;
    * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
        if (e == StreamError.Closed) got_closed = true;
    };
    expect_eq(got_closed, true);
    expect_eq(log.source_cancel_count, 1);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);
});

test("wpt_27_pipe_to_lock_release_on_all_error_paths", () => {
    // Path 1: source locked -> dest must remain unlocked
    {
        let rs = ReadableStream.fromSlice(std.testing.allocator, "a") catch unreachable;
        defer rs.deinit();
        let ws = WritableStream.initDefault(std.testing.allocator);
        defer ws.deinit();
        let r = rs.getReader() catch unreachable;
        defer r.releaseLock();
        let locked_err = false;
        * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
            if (e == StreamError.Locked) locked_err = true;
        };
        expect_eq(locked_err, true);
        expect_eq(ws.isLocked(), false);
    }

    // Path 2: dest locked -> source must remain unlocked
    {
        let rs = ReadableStream.fromSlice(std.testing.allocator, "a") catch unreachable;
        defer rs.deinit();
        let ws = WritableStream.initDefault(std.testing.allocator);
        defer ws.deinit();
        let w = ws.getWriter() catch unreachable;
        defer w.releaseLock();
        let locked_err = false;
        * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
            if (e == StreamError.Locked) locked_err = true;
        };
        expect_eq(locked_err, true);
        expect_eq(rs.isLocked(), false);
    }

    // Path 3: pull failure -> both unlocked
    {
        let log = RaceOrderLog{};
        log.action_on_pull = 5;
        let src = UnderlyingSource{};
        src.setPull(racePullCb);
        unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }
        let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
        defer rs.deinit();
        let ws = WritableStream.initDefault(std.testing.allocator);
        defer ws.deinit();
        * = pipeTo(*rs, *ws, PipeOptions.default()) catch {};
        expect_eq(rs.isLocked(), false);
        expect_eq(ws.isLocked(), false);
    }

    // Path 4: sink write failure -> both unlocked
    {
        let log = RaceOrderLog{};
        log.action_on_write = 3;
        let rs = ReadableStream.fromSlice(std.testing.allocator, "boom") catch unreachable;
        defer rs.deinit();
        let sink = UnderlyingSink{};
        sink.setWrite(raceWriteCb);
        unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }
        let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
        defer ws.deinit();
        let sink_failed = false;
        * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
            if (e == StreamError.SinkFailed) sink_failed = true;
        };
        expect_eq(sink_failed, true);
        expect_eq(rs.isLocked(), false);
        expect_eq(ws.isLocked(), false);
    }

    // Path 5: sink close failure -> both unlocked
    {
        let log = RaceOrderLog{};
        log.action_on_close = 3;
        let rs = ReadableStream.fromSlice(std.testing.allocator, "end") catch unreachable;
        defer rs.deinit();
        let sink = UnderlyingSink{};
        sink.setClose(raceCloseCb);
        unsafe { sink.ctx = (*log as *RaceOrderLog!) as usize; }
        let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
        defer ws.deinit();
        let close_failed = false;
        * = pipeTo(*rs, *ws, PipeOptions.default()) catch e => {
            if (e == StreamError.SinkFailed) close_failed = true;
        };
        expect_eq(close_failed, true);
        expect_eq(rs.isLocked(), false);
        expect_eq(ws.isLocked(), false);
    }
});

test("wpt_28_pipe_to_buffered_backpressure_and_resume", () => {
    const items: [3][]const u8 = ["aa", "bb", "cc"];
    let rs = ReadableStream.fromChunks(std.testing.allocator, items[0..3]) catch unreachable;
    defer rs.deinit();

    const strat = QueuingStrategy.count(1.0) catch unreachable;
    let ws = WritableStream.initBuffered(std.testing.allocator, strat);
    defer ws.deinit();

    // First pipeTo stops once backpressure hits after 1 chunk and releases both locks
    const n1 = pipeTo(*rs, *ws, PipeOptions.default()) catch unreachable;
    expect_eq(n1, 2);
    expect_eq(ws.hasBackpressure(), true);
    expect_eq(rs.isLocked(), false);
    expect_eq(ws.isLocked(), false);

    // Drain destination and resume pipeTo
    * = ws.drain() catch unreachable;
    ws.auto_drain = true;
    const n2 = pipeTo(*rs, *ws, PipeOptions.default()) catch unreachable;
    expect_eq(n2, 4);
    expect_eq(std.mem.eql(u8, ws.collected(), "aabbcc"), true);
    expect_eq(ws.isClosed(), true);
});

// ============================================================================
// Section D: tee, WritableStream Erroring/Abort, TransformStream (Tests 29-36)
// ============================================================================

test("wpt_29_tee_backpressure_halts_when_both_full_resumes_on_one", () => {
    const strat = QueuingStrategy.count(1.0) catch unreachable;
    let rs = ReadableStream.init(std.testing.allocator, strat);
    defer rs.deinit();
    rs.enqueue("c1") catch unreachable;
    rs.enqueue("c2") catch unreachable;
    rs.close() catch unreachable;

    let coord = TeeCoordinator.init(*rs, std.testing.allocator) catch unreachable;
    defer coord.deinit();

    expect_eq(coord.shouldPull(), true);
    const pulled1 = coord.pullIfNeeded() catch unreachable;
    expect_eq(pulled1, true);
    // Both branches now have 1 chunk (desiredSize == 0) -> shouldPull must be false
    expect_eq(coord.shouldPull(), false);
    const pulled2 = coord.pullIfNeeded() catch unreachable;
    expect_eq(pulled2, false);

    // Reading from branch1 relieves backpressure -> shouldPull becomes true
    let r1 = coord.branch1.getReader() catch unreachable;
    defer r1.releaseLock();
    const out1 = r1.read() catch unreachable;
    coord.branch1.freeChunk(out1.value.?);

    expect_eq(coord.shouldPull(), true);
    const pulled3 = coord.pullIfNeeded() catch unreachable;
    expect_eq(pulled3, true);
});

test("wpt_30_tee_cancel_branch2_then_branch1_composite_reason_order", () => {
    let rs = ReadableStream.fromSlice(std.testing.allocator, "tee-data") catch unreachable;
    defer rs.deinit();

    let coord = TeeCoordinator.init(*rs, std.testing.allocator) catch unreachable;
    defer coord.deinit();

    coord.cancelBranch2("r2");
    expect_eq(coord.isSourceCanceled(), false);

    coord.cancelBranch1("r1");
    expect_eq(coord.isSourceCanceled(), true);
    expect_eq(std.mem.eql(u8, coord.aggregatedCancelReason(), "[r1, r2]"), true);
});

test("wpt_31_tee_source_error_propagates_only_to_uncanceled_branch", () => {
    let log = RaceOrderLog{};
    log.action_on_pull = 5; // pull fails -> errors source
    let src = UnderlyingSource{};
    src.setPull(racePullCb);
    unsafe { src.ctx = (*log as *RaceOrderLog!) as usize; }

    let rs = ReadableStream.initWithSource(std.testing.allocator, src, QueuingStrategy{});
    defer rs.deinit();

    let coord = TeeCoordinator.init(*rs, std.testing.allocator) catch unreachable;
    defer coord.deinit();

    coord.cancelBranch1("done-b1");
    expect_eq(coord.branch1.isClosed(), true);

    let got_err = false;
    * = coord.pullOne() catch e => {
        if (e == StreamError.Errored) got_err = true;
    };
    expect_eq(got_err, true);
    expect_eq(coord.branch1.isClosed(), true);
    expect_eq(coord.branch2.isErrored(), true);
});

test("wpt_32_writable_abort_during_in_flight_write_deferred_sink_abort", () => {
    let counter = SinkAbortCounter{};
    let sink = UnderlyingSink{};
    sink.setAbort(countSinkAbort);
    unsafe { sink.ctx = (*counter as *SinkAbortCounter!) as usize; }

    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();

    ws.beginInFlightWrite() catch unreachable;
    ws.abort("abort-in-flight") catch unreachable;
    expect_eq(ws.isErroring(), true);
    expect_eq(ws.isStrictlyErrored(), false);
    expect_eq(counter.abort_calls, 0);

    let got_err = false;
    ws.finishInFlightWrite(true) catch e => {
        if (e == StreamError.Errored) got_err = true;
    };
    expect_eq(got_err, true);
    expect_eq(ws.isStrictlyErrored(), true);
    expect_eq(counter.abort_calls, 1);
});

test("wpt_33_writable_abort_during_in_flight_close_close_wins", () => {
    let counter = SinkAbortCounter{};
    let sink = UnderlyingSink{};
    sink.setAbort(countSinkAbort);
    unsafe { sink.ctx = (*counter as *SinkAbortCounter!) as usize; }

    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();

    ws.beginInFlightClose() catch unreachable;
    ws.abort("abort-while-closing") catch unreachable;
    expect_eq(ws.isErroring(), true);
    expect_eq(counter.abort_calls, 0);

    // Close fulfills -> stream becomes Closed, error cleared, sink.abort NOT called
    ws.finishInFlightClose(true) catch unreachable;
    expect_eq(ws.isClosed(), true);
    expect_eq(std.mem.eql(u8, ws.errorReason(), ""), true);
    expect_eq(counter.abort_calls, 0);
});

test("wpt_34_writable_controller_error_then_abort_no_sink_abort", () => {
    let counter = SinkAbortCounter{};
    let sink = UnderlyingSink{};
    sink.setAbort(countSinkAbort);
    unsafe { sink.ctx = (*counter as *SinkAbortCounter!) as usize; }

    let ws = WritableStream.initWithSink(std.testing.allocator, sink, QueuingStrategy{});
    defer ws.deinit();

    ws.beginInFlightWrite() catch unreachable;
    let ctrl = ws.controller();
    ctrl.errorStream("ctrl-error");
    expect_eq(ws.isErroring(), true);

    ws.abort("later-abort") catch unreachable;
    expect_eq(ws.pending_abort == PendingAbortState.AlreadyErroring, true);

    * = ws.finishInFlightWrite(true) catch {};
    expect_eq(ws.isStrictlyErrored(), true);
    expect_eq(counter.abort_calls, 0);
});

test("wpt_35_transform_backpressure_cycle_and_pull_relief", () => {
    const r_strat = QueuingStrategy.count(1.0) catch unreachable;
    const w_strat = QueuingStrategy.count(1.0) catch unreachable;
    let ts = TransformStream.init(std.testing.allocator, Transformer{}, w_strat, r_strat);
    defer ts.deinit();

    expect_eq(ts.isWritableReady(), true);
    ts.write("first") catch unreachable;
    expect_eq(ts.appliesBackpressure(), true);
    expect_eq(ts.isWritableReady(), false);

    const out = ts.pullReadable() catch unreachable;
    expect_eq(std.mem.eql(u8, out.value.?, "first"), true);
    ts.readable.freeChunk(out.value.?);

    expect_eq(ts.appliesBackpressure(), false);
    expect_eq(ts.isWritableReady(), true);
    expect_eq(ts.pull_relieved_count, 1);
});

test("wpt_36_transform_terminate_closes_readable_errors_writable_drainable", () => {
    let ts = TransformStream.initIdentity(std.testing.allocator);
    defer ts.deinit();

    ts.write("keep1") catch unreachable;
    ts.write("keep2") catch unreachable;

    ts.terminate() catch unreachable;

    // Writable side is errored and rejects further writes
    expect_eq(ts.writable.isErrored(), true);
    let write_err = false;
    ts.write("rejected") catch e => {
        if (e == StreamError.Errored) write_err = true;
    };
    expect_eq(write_err, true);

    // Readable side still drains the 2 buffered chunks and then closes cleanly
    let reader = ts.readable.getReader() catch unreachable;
    defer reader.releaseLock();

    const a = reader.read() catch unreachable;
    expect_eq(std.mem.eql(u8, a.value.?, "keep1"), true);
    ts.readable.freeChunk(a.value.?);

    const b = reader.read() catch unreachable;
    expect_eq(std.mem.eql(u8, b.value.?, "keep2"), true);
    ts.readable.freeChunk(b.value.?);

    const eof = reader.read() catch unreachable;
    expect_eq(eof.done, true);
    expect_eq(ts.readable.isClosed(), true);
});
