// `FallibleConnect`, `FallibleAccept`, `SyncReadAdapter`, and `SyncWriteAdapter` mirroring `futures_rustls`.

const std = @import("std");
import {
    FuturesRustlsError,
    MemoryTransport,
    PollStatus,
    TlsSession,
    TlsState,
} from "./common.cp";
import { driveHandshakeStep } from "./handshake.cp";
import { ClientTlsStream, Connect } from "./client.cp";
import { Accept, ServerTlsStream } from "./server.cp";

/// Error outcome of a fallible handshake preserving the underlying `MemoryTransport`.
pub struct HandshakeFailure {
    pub err: FuturesRustlsError,
    pub io: MemoryTransport,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.io.deinit(allocator);
    }
}

/// Like `Connect`, but preserves the underlying transport on handshake failure (mirrors `FallibleConnect`).
pub struct FallibleConnect {
    pub inner: Connect,

    pub static fn fromConnect(c: Connect): FallibleConnect {
        return .{ .inner = c };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.inner.deinit(allocator);
    }

    pub fn poll(*_, allocator: std.mem.Allocator): !(ClientTlsStream?) {
        return _.inner.poll(allocator);
    }

    /// Recover the underlying `MemoryTransport` if the handshake has not completed.
    pub fn recoverIo(*_): MemoryTransport? {
        if (_.inner.stream == null) return null;
        const io = _.inner.stream.?.io;
        _.inner.stream.?.io = MemoryTransport.init();
        return io;
    }
}

/// Like `Accept`, but preserves the underlying transport on handshake failure (mirrors `FallibleAccept`).
pub struct FallibleAccept {
    pub inner: Accept,

    pub static fn fromAccept(a: Accept): FallibleAccept {
        return .{ .inner = a };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.inner.deinit(allocator);
    }

    pub fn poll(*_, allocator: std.mem.Allocator): !(ServerTlsStream?) {
        return _.inner.poll(allocator);
    }

    /// Recover the underlying `MemoryTransport` if the handshake has not completed.
    pub fn recoverIo(*_): MemoryTransport? {
        if (_.inner.stream == null) return null;
        const io = _.inner.stream.?.io;
        _.inner.stream.?.io = MemoryTransport.init();
        return io;
    }
}

/// Synchronous `Read` adapter over `MemoryTransport` converting `Pending` to `WouldBlock`
/// (mirrors `futures_rustls::common::SyncReadAdapter`).
pub struct SyncReadAdapter {
    pub io: *MemoryTransport,

    pub static fn init(io: *MemoryTransport): SyncReadAdapter {
        return .{ .io = io };
    }

    pub fn read(*_, buf: []u8): !usize {
        const res = try _.io.pollRead(buf);
        if (res.isPending()) return FuturesRustlsError.WouldBlock;
        return res.count;
    }
}

/// Synchronous `Write` adapter over `MemoryTransport` converting `Pending` to `WouldBlock`
/// (mirrors `futures_rustls::common::SyncWriteAdapter`).
pub struct SyncWriteAdapter {
    pub io: *MemoryTransport,

    pub static fn init(io: *MemoryTransport): SyncWriteAdapter {
        return .{ .io = io };
    }

    pub fn write(*_, allocator: std.mem.Allocator, buf: []const u8): !usize {
        const res = try _.io.pollWrite(allocator, buf);
        if (res.isPending()) return FuturesRustlsError.WouldBlock;
        return res.count;
    }

    pub fn writeVectored(*_, allocator: std.mem.Allocator, bufs: []const []const u8): !usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < bufs.len) {
            if (bufs[i].len > 0) {
                const n = try _.write(allocator, bufs[i]);
                total += n;
            }
            i += 1;
        }
        return total;
    }

    pub fn flush(*_): !void {
        const st = try _.io.pollFlush();
        if (st == .Pending) return FuturesRustlsError.WouldBlock;
    }
}

/// Helper to run a full in-memory client+server handshake to completion.
pub fn driveDuplexHandshake(
    allocator: std.mem.Allocator,
    connect: *Connect,
    accept: *Accept,
    max_rounds: usize,
): !bool {
    let round: usize = 0;
    while (round < max_rounds) {
        if (connect.stream != null and accept.stream != null) {
            const c_out = try connect.stream.?.io.takeOutgoing(allocator);
            defer { unsafe { allocator.free(c_out); } }
            if (c_out.len > 0) try accept.stream.?.io.pushIncoming(allocator, c_out);

            const s_out = try accept.stream.?.io.takeOutgoing(allocator);
            defer { unsafe { allocator.free(s_out); } }
            if (s_out.len > 0) try connect.stream.?.io.pushIncoming(allocator, s_out);
        }
        if (connect.completed and accept.completed) return true;
        round += 1;
    }
    return connect.completed and accept.completed;
}
