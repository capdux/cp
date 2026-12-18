// Tests for local-channel (crates.io/local-channel@0.1.7)
const std = @import("std");
import { test, expect } from "cap:test";
import { Mpsc, LocalWaker } from "local-channel";

fn testWakerCallback(ctx: *anyopaque?) {
    if (ptr := ctx) {
        unsafe {
            let counter: *usize = @ptrCast(@alignCast(ptr));
            counter.* += 1;
        }
    }
}

test("local-channel: basic FIFO send/recv and multi-sender cloning", () => {
    const alloc = std.testing.allocator;
    const IntChan = Mpsc(i32);
    let pair = try IntChan.channel(alloc);
    let tx = pair.sender;
    let rx = pair.receiver;
    defer rx.deinit();

    try tx.send(10);
    let tx2 = tx.clone();
    try tx2.send(20);
    try tx.send(30);

    expect(rx.bufferedLen()).toBe(3);
    expect(rx.tryRecv().?).toBe(10);
    expect(rx.tryRecv().?).toBe(20);
    expect(rx.tryRecv().?).toBe(30);
    expect(rx.tryRecv() == null).toBe(true);

    tx.deinit();
    tx2.deinit();
    // All senders dropped -> pollNext reports ready_closed
    const p = rx.pollNext(null, null);
    expect(p == .ready_closed).toBe(true);
});

test("local-channel: ring buffer growth and wraparound", () => {
    const alloc = std.testing.allocator;
    const UsizeChan = Mpsc(usize);
    let pair = try UsizeChan.channel(alloc);
    let tx = pair.sender;
    let rx = pair.receiver;
    defer tx.deinit();
    defer rx.deinit();

    for (i of 0..5) {
        try tx.send(@as(usize, @intCast(i)));
    }
    for (i of 0..3) {
        expect(rx.tryRecv().?).toBe(i);
    }
    for (i of 5..40) {
        try tx.send(@as(usize, @intCast(i)));
    }
    for (i of 3..40) {
        expect(rx.tryRecv().?).toBe(i);
    }
    expect(rx.bufferedLen()).toBe(0);
});

test("local-channel: sender.close drains buffered items then closes", () => {
    const alloc = std.testing.allocator;
    const StrChan = Mpsc([]const u8);
    let pair = try StrChan.channel(alloc);
    let tx = pair.sender;
    let rx = pair.receiver;
    defer tx.deinit();
    defer rx.deinit();

    try tx.send("first");
    try tx.send("second");
    tx.close();

    // Subsequent send returns SendError containing the unsent item
    const res = try tx.trySend("third");
    switch (res) {
        .ok => expect(false).toBe(true),
        .failed => |err| expect(std.mem.eql(u8, err.intoInner(), "third")).toBe(true),
    }

    // Buffered items still drain in FIFO order
    expect(std.mem.eql(u8, rx.tryRecv().?, "first")).toBe(true);
    expect(std.mem.eql(u8, rx.tryRecv().?, "second")).toBe(true);
    expect(rx.pollNext(null, null) == .ready_closed).toBe(true);
});

test("local-channel: receiver.sender() recreates sender after drop, waker fires on send", () => {
    const alloc = std.testing.allocator;
    const IntChan = Mpsc(i32);
    let pair = try IntChan.channel(alloc);
    let tx = pair.sender;
    let rx = pair.receiver;
    defer rx.deinit();

    tx.deinit();
    expect(rx.pollNext(null, null) == .ready_closed).toBe(true);

    // Recreate sender from receiver
    let tx_new = rx.sender();
    defer tx_new.deinit();

    let woken: usize = 0;
    const p1 = rx.pollNext(testWakerCallback, &woken);
    expect(p1 == .pending).toBe(true);
    expect(woken).toBe(0);

    try tx_new.send(42);
    expect(woken).toBe(1);

    const p2 = rx.pollNext(null, null);
    switch (p2) {
        .ready_item => |v| expect(v).toBe(42),
        else => expect(false).toBe(true),
    }
});

test("local-channel: receiver drop causes sender trySend to fail with SendError", () => {
    const alloc = std.testing.allocator;
    const IntChan = Mpsc(i32);
    let pair = try IntChan.channel(alloc);
    let tx = pair.sender;
    let rx = pair.receiver;
    defer tx.deinit();

    rx.deinit();
    expect(tx.isClosed()).toBe(true);
    const res = try tx.trySend(99);
    switch (res) {
        .ok => expect(false).toBe(true),
        .failed => |err| expect(err.intoInner()).toBe(99),
    }
});
