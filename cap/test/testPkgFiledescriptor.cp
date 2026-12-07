// Tests for filedescriptor (crates.io/filedescriptor@0.8.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    FileDescriptor,
    Pipe,
    SocketPair,
    PollFd,
    StdioDescriptor,
    FdError,
    WinHandleType,
    WinHandleDesc,
    POLLIN,
    POLLOUT,
    POLLHUP,
    WSA_POLLIN,
    WSA_POLLOUT,
    pipe,
    socketpair,
    poll,
    pollDurationNs,
    posixEventsToWsa,
    wsaReventsToPosix,
} from "filedescriptor";

test("filedescriptor: Pipe read/write, cloexec, non-blocking, readToEnd", () => {
    const alloc = std.testing.allocator;
    let p = try Pipe.new();
    defer p.deinit();

    // Both ends have FD_CLOEXEC set atomically via pipe2
    expect(try p.read.isCloexec()).toBe(true);
    expect(try p.write.isCloexec()).toBe(true);

    // Non-blocking read on empty pipe returns WouldBlock
    try p.read.setNonBlocking(true);
    expect(try p.read.isNonBlocking()).toBe(true);
    let tmp: [16]u8 = undefined;
    let blocked = false;
    * = p.read.read(&tmp) catch |e| {
        if (e == FdError.WouldBlock) blocked = true;
        0
    };
    expect(blocked).toBe(true);

    // Write data, close write end, readToEnd returns exact bytes
    try p.read.setNonBlocking(false);
    try p.write.writeAll("hello pipe world");
    p.closeWrite();

    const data = try p.read.readToEnd(alloc, 1024);
    defer alloc.free(data);
    expect(std.mem.eql(u8, data, "hello pipe world")).toBe(true);
});

test("filedescriptor: socketpair bidirectional I/O and poll readiness", () => {
    let sp = try socketpair();
    defer sp.deinit();

    expect(try sp.first.isCloexec()).toBe(true);
    expect(try sp.second.isCloexec()).toBe(true);

    // Initially first is writable, second is NOT readable
    expect(try sp.first.isWritableNow()).toBe(true);
    expect(try sp.second.isReadableNow()).toBe(false);

    // Send message first -> second
    try sp.first.writeAll("ping");

    let pfds: [2]PollFd = [
        sp.first.pollFd(POLLIN),
        sp.second.pollFd(POLLIN),
    ];
    const ready = try poll(&pfds, 100);
    expect(ready).toBe(1);
    expect(pfds[0].isReadable()).toBe(false);
    expect(pfds[1].isReadable()).toBe(true);

    let buf: [16]u8 = undefined;
    const n1 = try sp.second.read(&buf);
    expect(std.mem.eql(u8, buf[0..n1], "ping")).toBe(true);

    // Reply second -> first
    try sp.second.writeAll("pong");
    const n2 = try sp.first.read(&buf);
    expect(std.mem.eql(u8, buf[0..n2], "pong")).toBe(true);
});

test("filedescriptor: dup, tryClone, intoRawFd, pollDurationNs, Windows parity", () => {
    let p = try pipe();
    defer p.deinit();

    // Clone the write end; closing original write end keeps pipe open via clone
    let w_clone = try p.write.tryClone();
    defer w_clone.deinit();
    expect(w_clone.asRawFd() != p.write.asRawFd()).toBe(true);
    expect(try w_clone.isCloexec()).toBe(true);

    try w_clone.writeAll("via clone");
    let buf: [32]u8 = undefined;
    const n = try p.read.read(&buf);
    expect(std.mem.eql(u8, buf[0..n], "via clone")).toBe(true);

    // pollDurationNs with 0ns timeout on empty pipe returns 0
    let pfds: [1]PollFd = [p.read.pollFd(POLLIN)];
    expect(try pollDurationNs(&pfds, 0)).toBe(0);

    // StdioDescriptor & Windows translation helpers
    expect(StdioDescriptor.Stdin.toRawFd()).toBe(0);
    expect(StdioDescriptor.Stdout.toRawFd()).toBe(1);
    expect(StdioDescriptor.Stderr.toRawFd()).toBe(2);
    expect(WinHandleType.Socket.supportsWsaPoll()).toBe(true);
    expect(WinHandleType.File.usesCloseHandle()).toBe(true);
    expect(posixEventsToWsa(POLLIN | POLLOUT)).toBe(WSA_POLLIN | WSA_POLLOUT);
    expect(wsaReventsToPosix(WSA_POLLIN | WSA_POLLOUT)).toBe(POLLIN | POLLOUT);
});
