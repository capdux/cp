// `MidHandshake`, `LazyConfigAcceptor`, and `StartHandshake` mirroring `common/handshake.rs` and `lib.rs`.

const std = @import("std");
import {
    FuturesRustlsError,
    MemoryTransport,
    PollStatus,
    StreamPump,
    TlsSession,
    TlsState,
} from "./common.cp";

/// TLS alert payload queued when rejecting an incoming ClientHello.
pub struct AcceptedAlert {
    pub bytes: []const u8,
    pub sent: usize,

    pub static fn init(payload: []const u8): AcceptedAlert {
        return .{ .bytes = payload, .sent = 0 };
    }

    pub fn writeTo(*_, allocator: std.mem.Allocator, io: *MemoryTransport): !PollStatus {
        while (_.sent < _.bytes.len) {
            const w = try io.pollWrite(allocator, _.bytes[_.sent..]);
            if (w.isPending()) return .Pending;
            if (w.count == 0) return .Ready;
            _.sent += w.count;
        }
        return .Ready;
    }
}

/// Parsed ClientHello metadata inspected by `LazyConfigAcceptor` before choosing `ServerConfig`.
pub struct ClientHello {
    pub server_name: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.server_name); }
    }

    pub fn serverName(): []const u8 {
        return _.server_name;
    }
}

/// Result of `LazyConfigAcceptor.poll`, holding the parsed ClientHello and underlying transport.
pub struct StartHandshake {
    pub client_hello: ClientHello,
    pub io: MemoryTransport,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.client_hello.deinit(allocator);
        _.io.deinit(allocator);
    }

    pub fn serverName(): []const u8 {
        return _.client_hello.serverName();
    }
}

/// Lazy server acceptor that reads the ClientHello before committing to a `ServerConfig`.
pub struct LazyConfigAcceptor {
    pub io: MemoryTransport?,
    pub raw_buf: std.ArrayListUnmanaged(u8),
    pub pending_alert: AcceptedAlert?,

    pub static fn init(io: MemoryTransport): LazyConfigAcceptor {
        return .{
            .io = io,
            .raw_buf = .empty,
            .pending_alert = null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.io != null) _.io.?.deinit(allocator);
        _.raw_buf.deinit(allocator);
    }

    /// Poll until a complete `CHLO:<sni>\n` header arrives, returning `StartHandshake` or `null` (Pending).
    pub fn poll(*_, allocator: std.mem.Allocator): !(StartHandshake?) {
        if (_.io == null) return FuturesRustlsError.PolledAfterAcceptance;

        if (_.pending_alert != null) {
            const st = try _.pending_alert.?.writeTo(allocator, &_.io.?);
            if (st == .Pending) return null;
            return FuturesRustlsError.InvalidData;
        }

        let tmp: [512]u8 = undefined;
        const r = try _.io.?.pollRead(&tmp);
        if (r.isPending()) return null;
        if (r.count == 0) return FuturesRustlsError.UnexpectedEof;

        try _.raw_buf.appendSlice(allocator, tmp[0..r.count]);
        const data = _.raw_buf.items;
        if (nl := std.mem.indexOfScalar(u8, data, '\n')) {
            const line = data[0..nl];
            if (!std.mem.startsWith(u8, line, "CHLO:")) {
                _.pending_alert = AcceptedAlert.init("ALERT:BAD_CHLO\n");
                return FuturesRustlsError.InvalidData;
            }
            const sni = try unsafe { allocator.dupe(u8, line[5..]) };
            const taken_io = _.io.?;
            _.io = null;
            return .{
                .client_hello = .{ .server_name = sni },
                .io = taken_io,
            };
        }
        return null;
    }
}

/// State of an in-progress TLS handshake future (`Connect` / `Accept`).
pub enum MidHandshakePhase {
    Handshaking,
    SendAlert,
    ErrorState,
    End,
}

/// Shared handshake driver used by `Connect` and `Accept`.
pub fn driveHandshakeStep(
    allocator: std.mem.Allocator,
    state: *TlsState,
    io: *MemoryTransport,
    session: *TlsSession,
    skip_handshake: bool,
): !PollStatus {
    if (skip_handshake) return .Ready;

    let pump = StreamPump.init(io, session, !state.readable());
    while (pump.session.isHandshaking()) {
        const res = try pump.handshake(allocator);
        if (res.status == .Pending) return .Pending;
    }
    return pump.pollFlush(allocator);
}
