// Tests for select-hose (npm/select-hose@2.0.0)
const std = @import("std");
import {
    ERR_NOT_ENOUGH_DATA,
    FilterDecision,
    HoseSocket,
    Hose,
} from "../../packages/select-hose/src/index.cp";

struct TestState {
    selected: ([]const u8)? = null,
    err_msg: ([]const u8)? = null,
    received: std.ArrayListUnmanaged(u8) = .empty,
    allocator: std.mem.Allocator,
}

fn onDataCollect(chunk: []const u8, ctx: *anyopaque) {
    let state: *TestState = unsafe { @ptrCast(@alignCast(ctx)) };
    state.received.appendSlice(state.allocator, chunk) catch {};
}

fn onSelectAttach(proto: []const u8, sock: *HoseSocket, ctx: *anyopaque) {
    let state: *TestState = unsafe { @ptrCast(@alignCast(ctx)) };
    state.selected = proto;
    sock.onData(onDataCollect, ctx);
}

fn onErrRecord(msg: []const u8, ctx: *anyopaque) {
    let state: *TestState = unsafe { @ptrCast(@alignCast(ctx)) };
    state.err_msg = msg;
}

fn filterFirstByte(data: []const u8): FilterDecision {
    if (data.len == 0) return FilterDecision.pending();
    if (data[0] == 0x80) return FilterDecision.select("spdy");
    return FilterDecision.select("http");
}

fn filterTwoBytes(data: []const u8): FilterDecision {
    if (data.len < 2) return FilterDecision.pending();
    if (data[0] == 0x80 && data[1] == 0x03) return FilterDecision.select("spdy");
    if (data[0] == 'a' && data[1] == 'b') return FilterDecision.select("spdy");
    return FilterDecision.select("http");
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Select handler using first byte
    {
        let sock = HoseSocket.init(allocator);
        defer sock.deinit();
        let hose = Hose.create(&sock, filterFirstByte);
        defer hose.deinit();
        let state = TestState { allocator: allocator };
        defer state.received.deinit(allocator);
        hose.onSelect(onSelectAttach, unsafe { @ptrCast(&state) });

        try hose.onData("\x80\x03\x00\x01");
        try std.testing.expectEqualStrings("spdy", state.selected.?);
        try std.testing.expectEqualStrings("\x80\x03\x00\x01", state.received.items);
        try std.testing.expect(hose.detached);
        try std.testing.expect(!sock.paused);
    }

    // 2. Select handler using two packets
    {
        let sock = HoseSocket.init(allocator);
        defer sock.deinit();
        let hose = Hose.create(&sock, filterTwoBytes);
        defer hose.deinit();
        let state = TestState { allocator: allocator };
        defer state.received.deinit(allocator);
        hose.onSelect(onSelectAttach, unsafe { @ptrCast(&state) });

        try hose.onData("\x80");
        try std.testing.expect(state.selected == null);
        try hose.onData("\x03\x00\x01");
        try std.testing.expectEqualStrings("spdy", state.selected.?);
        try std.testing.expectEqualStrings("\x80\x03\x00\x01", state.received.items);
    }

    // 3. Read excessive packets after selection
    {
        let sock = HoseSocket.init(allocator);
        defer sock.deinit();
        let hose = Hose.create(&sock, filterTwoBytes);
        defer hose.deinit();
        let state = TestState { allocator: allocator };
        defer state.received.deinit(allocator);
        hose.onSelect(onSelectAttach, unsafe { @ptrCast(&state) });

        try hose.onData("a");
        try hose.onData("b");
        try hose.onData("cd");
        try std.testing.expectEqualStrings("spdy", state.selected.?);
        try std.testing.expectEqualStrings("abcd", state.received.items);
    }

    // 4. Re-emit errors & onEnd before selection
    {
        let sock = HoseSocket.init(allocator);
        defer sock.deinit();
        let hose = Hose.create(&sock, filterTwoBytes);
        defer hose.deinit();
        let state = TestState { allocator: allocator };
        defer state.received.deinit(allocator);
        hose.onErrorListener(onErrRecord, unsafe { @ptrCast(&state) });

        hose.onError("socket error 123");
        try std.testing.expectEqualStrings("socket error 123", state.err_msg.?);
        try std.testing.expect(hose.detached);
    }

    {
        let sock = HoseSocket.init(allocator);
        defer sock.deinit();
        let hose = Hose.create(&sock, filterTwoBytes);
        defer hose.deinit();
        let state = TestState { allocator: allocator };
        defer state.received.deinit(allocator);
        hose.onErrorListener(onErrRecord, unsafe { @ptrCast(&state) });

        try hose.onData("a");
        hose.onEnd();
        try std.testing.expectEqualStrings(ERR_NOT_ENOUGH_DATA, state.err_msg.?);
    }
}
