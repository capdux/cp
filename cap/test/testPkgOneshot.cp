// cap/test/testPkgOneshot.cp — Comprehensive tests for oneshot package
import { test, expect } from "cap:test";
import {
    EMPTY,
    MESSAGE,
    RECEIVING,
    UNPARKING,
    DISCONNECTED,
    ChannelState,
    TryRecvError,
    RecvTimeoutError,
    FlagWaker,
    OwnedBox,
    Sender,
    Receiver,
    channel,
    asyncChannel,
    readyReceiver,
    closedReceiver,
    selectTwo,
    millisToNs,
} from "oneshot";

const std = @import("std");

test("oneshot: basic send and tryRecv / recv", () => {
    let pair = channel(i64) catch unreachable;
    let tx = pair.tx;
    let rx = pair.rx;
    defer tx.deinit();
    defer rx.deinit();

    expect(tx.isClosed()).toBe(false);
    expect(rx.isClosed()).toBe(false);
    expect(rx.hasMessage()).toBe(false);

    // Before send, tryRecv returns Empty
    const r0 = rx.tryRecv();
    expect(r0.isEmpty()).toBe(true);

    // Send value
    const sres = tx.send(42);
    expect(sres.isOk()).toBe(true);
    expect(rx.hasMessage()).toBe(true);
    expect(rx.isClosed()).toBe(false);

    // Receive value
    const r1 = rx.tryRecv();
    expect(r1.isOk()).toBe(true);
    expect(r1.unwrap() == 42).toBe(true);

    // Second tryRecv returns Disconnected
    const r2 = rx.tryRecv();
    expect(r2.isDisconnected()).toBe(true);
    expect(rx.isClosed()).toBe(true);
});

test("oneshot: drop receiver -> send returns SendError with original payload", () => {
    let pair = channel(u64) catch unreachable;
    let tx = pair.tx;
    let rx = pair.rx;
    defer tx.deinit();

    rx.deinit();
    expect(tx.isClosed()).toBe(true);

    let sres = tx.send(9999);
    expect(sres.isErr()).toBe(true);
    const recovered = sres.intoErrValue();
    expect(recovered.? == 9999).toBe(true);
});

test("oneshot: drop sender -> recv and tryRecv return Disconnected / RecvError", () => {
    let pair = channel(i32) catch unreachable;
    let tx = pair.tx;
    let rx = pair.rx;
    defer rx.deinit();

    tx.deinit();
    expect(rx.isClosed()).toBe(true);

    const r = rx.recv();
    expect(r.isErr()).toBe(true);
});

test("oneshot: recvTimeout expires cleanly and channel remains reusable", () => {
    let pair = channel(i32) catch unreachable;
    let tx = pair.tx;
    let rx = pair.rx;
    defer tx.deinit();
    defer rx.deinit();

    // Timeout after 5ms while sender is still alive
    const t1 = rx.recvTimeoutMs(5);
    expect(t1.isTimeout()).toBe(true);
    expect(rx.isClosed()).toBe(false);

    // Now send and receive successfully
    const sres = tx.send(777);
    expect(sres.isOk()).toBe(true);

    const t2 = rx.recvTimeout(millisToNs(50));
    expect(t2.isOk()).toBe(true);
    expect(t2.unwrap() == 777).toBe(true);
});

test("oneshot: cross-thread blocking recv unparked by background sender", () => {
    const ThreadCtx = struct {
        tx: Sender(u64),
    };
    const worker = struct {
        static fn run(ctx: *ThreadCtx) {
            let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 5_000_000 };
            * = std.os.linux.nanosleep(&ts, null);
            * = ctx.tx.send(123456789);
        }
    };

    let pair = channel(u64) catch unreachable;
    let ctx = ThreadCtx{ .tx = pair.tx };
    let rx = pair.rx;
    defer rx.deinit();

    const thr = std.Thread.spawn(.{}, worker.run, .{&ctx}) catch unreachable;
    const res = rx.recv();
    thr.join();

    expect(res.isOk()).toBe(true);
    expect(res.unwrap() == 123456789).toBe(true);
});

test("oneshot: AsyncReceiver poll + FlagWaker wakeup", () => {
    let pair = asyncChannel(i32) catch unreachable;
    let tx = pair.tx;
    let rx = pair.rx;
    defer tx.deinit();
    defer rx.deinit();

    let fw = FlagWaker.init();
    const w = fw.asTaskWaker();

    const p1 = rx.poll(w);
    expect(p1.isPending()).toBe(true);
    expect(fw.isWoken()).toBe(false);

    const sres = tx.send(314);
    expect(sres.isOk()).toBe(true);
    expect(fw.isWoken()).toBe(true);
    expect(fw.count() == 1).toBe(true);

    const p2 = rx.poll(w);
    expect(p2.isReady()).toBe(true);
    switch (p2) {
        .ready => |rr| {
            expect(rr.isOk()).toBe(true);
            expect(rr.unwrap() == 314).toBe(true);
        },
        .pending => expect(false).toBe(true),
    }
});

test("oneshot: intoRaw/fromRaw, readyReceiver, closedReceiver, selectTwo, OwnedBox", () => {
    let pair = channel(i32) catch unreachable;
    const raw_tx = pair.tx.intoRaw().?;
    const raw_rx = pair.rx.intoRaw().?;
    let tx2 = Sender(i32).fromRaw(raw_tx);
    let rx2 = Receiver(i32).fromRaw(raw_rx);
    defer tx2.deinit();
    defer rx2.deinit();

    expect(tx2.trySend(55)).toBe(true);
    expect(rx2.recv().unwrap() == 55).toBe(true);

    let rdy = readyReceiver(i32, 88) catch unreachable;
    let cls = closedReceiver(i32) catch unreachable;
    defer rdy.deinit();
    defer cls.deinit();

    const sel = selectTwo(i32, i32, &rdy, &cls);
    switch (sel) {
        .first => |rr| expect(rr.unwrap() == 88).toBe(true),
        else => expect(false).toBe(true),
    }

    let b = OwnedBox(i64).initDefault(1024) catch unreachable;
    expect(b.isOwned()).toBe(true);
    expect(b.replace(2048) == 1024).toBe(true);
    expect(b.intoInner() == 2048).toBe(true);

    expect(ChannelState.fromRaw(EMPTY) == ChannelState.Empty).toBe(true);
    expect(ChannelState.fromRaw(MESSAGE) == ChannelState.Message).toBe(true);
    expect(ChannelState.fromRaw(RECEIVING) == ChannelState.Receiving).toBe(true);
    expect(ChannelState.fromRaw(UNPARKING) == ChannelState.Unparking).toBe(true);
    expect(ChannelState.fromRaw(DISCONNECTED) == ChannelState.Disconnected).toBe(true);
});
