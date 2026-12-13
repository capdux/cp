// Common async TLS state machine, duplex stream adapter, and `Stream` I/O pump mirroring `futures_rustls/src/common/mod.rs`.

const std = @import("std");

pub const FuturesRustlsError = error{
    WouldBlock,
    UnexpectedEof,
    InvalidData,
    ConnectionAborted,
    NotConnected,
    HandshakeAlert,
    PolledAfterCompletion,
    PolledAfterAcceptance,
    TlsProtocolError,
    OutOfMemory,
};

/// Non-blocking poll result status.
pub enum PollStatus {
    Ready,
    Pending,
}

/// Result of polling a read/write byte count.
pub struct PollSize {
    pub status: PollStatus,
    pub count: usize,

    pub static fn ready(n: usize): PollSize {
        return .{ .status = .Ready, .count = n };
    }

    pub static fn pending(): PollSize {
        return .{ .status = .Pending, .count = 0 };
    }

    pub fn isReady(): bool {
        return _.status == .Ready;
    }

    pub fn isPending(): bool {
        return _.status == .Pending;
    }
}

/// Result of polling handshake I/O progress `(rdlen, wrlen)`.
pub struct PollHandshake {
    pub status: PollStatus,
    pub rdlen: usize,
    pub wrlen: usize,

    pub static fn ready(rd: usize, wr: usize): PollHandshake {
        return .{ .status = .Ready, .rdlen = rd, .wrlen = wr };
    }

    pub static fn pending(): PollHandshake {
        return .{ .status = .Pending, .rdlen = 0, .wrlen = 0 };
    }
}

/// Lifecycle state of a TLS stream (mirrors `futures_rustls::common::TlsState`).
pub enum TlsStateKind {
    EarlyData,
    Stream,
    ReadShutdown,
    WriteShutdown,
    FullyShutdown,
}

pub struct TlsState {
    pub kind: TlsStateKind,
    pub early_pos: usize,
    pub early_buf: std.ArrayListUnmanaged(u8),

    pub static fn stream(): TlsState {
        return .{ .kind = .Stream, .early_pos = 0, .early_buf = .empty };
    }

    pub static fn earlyData(): TlsState {
        return .{ .kind = .EarlyData, .early_pos = 0, .early_buf = .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.early_buf.deinit(allocator);
    }

    pub fn shutdownRead(*_) {
        switch (_.kind) {
            .WriteShutdown, .FullyShutdown => _.kind = .FullyShutdown,
            else => _.kind = .ReadShutdown,
        }
    }

    pub fn shutdownWrite(*_) {
        switch (_.kind) {
            .ReadShutdown, .FullyShutdown => _.kind = .FullyShutdown,
            else => _.kind = .WriteShutdown,
        }
    }

    pub fn writeable(): bool {
        return _.kind != .WriteShutdown and _.kind != .FullyShutdown;
    }

    pub fn readable(): bool {
        return _.kind != .ReadShutdown and _.kind != .FullyShutdown;
    }

    pub fn isEarlyData(): bool {
        return _.kind == .EarlyData;
    }
}

/// Non-blocking in-memory transport buffer supporting `WouldBlock`, EOF, flush, and close.
pub struct MemoryTransport {
    pub rx_buf: std.ArrayListUnmanaged(u8),
    pub rx_pos: usize,
    pub tx_buf: std.ArrayListUnmanaged(u8),
    pub rx_eof: bool,
    pub tx_closed: bool,
    pub flushed_count: usize,
    pub would_block_read: bool,
    pub would_block_write: bool,

    pub static fn init(): MemoryTransport {
        return .{
            .rx_buf = .empty,
            .rx_pos = 0,
            .tx_buf = .empty,
            .rx_eof = false,
            .tx_closed = false,
            .flushed_count = 0,
            .would_block_read = false,
            .would_block_write = false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.rx_buf.deinit(allocator);
        _.tx_buf.deinit(allocator);
    }

    /// Feed incoming wire bytes into the receive buffer.
    pub fn pushIncoming(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        try _.rx_buf.appendSlice(allocator, data);
    }

    /// Drain all outgoing wire bytes written so far.
    pub fn takeOutgoing(*_, allocator: std.mem.Allocator): ![]u8 {
        const out = try _.tx_buf.toOwnedSlice(allocator);
        return out;
    }

    pub fn pollRead(*_, buf: []u8): !PollSize {
        if (_.would_block_read) return PollSize.pending();
        const avail = _.rx_buf.items.len - _.rx_pos;
        if (avail == 0) {
            if (_.rx_eof) return PollSize.ready(0);
            return PollSize.pending();
        }
        const n = @min(avail, buf.len);
        @memcpy(buf[0..n], _.rx_buf.items[_.rx_pos .. _.rx_pos + n]);
        _.rx_pos += n;
        return PollSize.ready(n);
    }

    pub fn pollWrite(*_, allocator: std.mem.Allocator, data: []const u8): !PollSize {
        if (_.tx_closed) return FuturesRustlsError.NotConnected;
        if (_.would_block_write) return PollSize.pending();
        try _.tx_buf.appendSlice(allocator, data);
        return PollSize.ready(data.len);
    }

    pub fn pollFlush(*_): !PollStatus {
        if (_.would_block_write) return .Pending;
        _.flushed_count += 1;
        return .Ready;
    }

    pub fn pollClose(*_): !PollStatus {
        if (_.tx_closed) return .Ready;
        _.tx_closed = true;
        return .Ready;
    }
}

/// TLS record / handshake session state machine (client or server side).
pub enum SessionSide {
    Client,
    Server,
}

pub struct TlsSession {
    pub side: SessionSide,
    pub server_name: []const u8,
    pub alpn_protocol: ([]const u8)?,
    pub handshaking: bool,
    pub peer_closed: bool,
    pub close_notify_sent: bool,
    pub early_data_enabled: bool,
    pub early_data_accepted: bool,
    pub handshake_steps_remaining: u8,
    pub out_tls: std.ArrayListUnmanaged(u8),
    pub out_pos: usize,
    pub in_plain: std.ArrayListUnmanaged(u8),
    pub in_pos: usize,

    pub static fn initClient(allocator: std.mem.Allocator, server_name: []const u8, early_data: bool): !TlsSession {
        let s = TlsSession{
            .side = .Client,
            .server_name = server_name,
            .alpn_protocol = null,
            .handshaking = true,
            .peer_closed = false,
            .close_notify_sent = false,
            .early_data_enabled = early_data,
            .early_data_accepted = false,
            .handshake_steps_remaining = 1,
            .out_tls = .empty,
            .out_pos = 0,
            .in_plain = .empty,
            .in_pos = 0,
        };
        // Queue ClientHello frame
        try s.out_tls.appendSlice(allocator, "CHLO:");
        try s.out_tls.appendSlice(allocator, server_name);
        try s.out_tls.append(allocator, '\n');
        return s;
    }

    pub static fn initServer(alpn: ([]const u8)?): TlsSession {
        return .{
            .side = .Server,
            .server_name = "",
            .alpn_protocol = alpn,
            .handshaking = true,
            .peer_closed = false,
            .close_notify_sent = false,
            .early_data_enabled = false,
            .early_data_accepted = false,
            .handshake_steps_remaining = 1,
            .out_tls = .empty,
            .out_pos = 0,
            .in_plain = .empty,
            .in_pos = 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.out_tls.deinit(allocator);
        _.in_plain.deinit(allocator);
    }

    pub fn isHandshaking(): bool {
        return _.handshaking;
    }

    pub fn wantsWrite(): bool {
        return _.out_pos < _.out_tls.items.len;
    }

    pub fn wantsRead(): bool {
        return !_.peer_closed and (_.handshaking or _.in_pos >= _.in_plain.items.len);
    }

    pub fn isEarlyDataAccepted(): bool {
        return _.early_data_accepted;
    }

    pub fn sendCloseNotify(*_, allocator: std.mem.Allocator): !void {
        if (!_.close_notify_sent) {
            _.close_notify_sent = true;
            try _.out_tls.appendSlice(allocator, "CLSN\n");
        }
    }

    /// Process incoming wire bytes (handshake frames, CloseNotify, or application records).
    pub fn ingestWireBytes(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        if (data.len == 0) return;
        if (std.mem.eql(u8, data, "CLSN\n")) {
            _.peer_closed = true;
            return;
        }
        if (_.handshaking) {
            if (_.side == .Server and std.mem.startsWith(u8, data, "CHLO:")) {
                _.handshaking = false;
                _.handshake_steps_remaining = 0;
                try _.out_tls.appendSlice(allocator, "SHLO:OK\n");
                return;
            }
            if (_.side == .Client and std.mem.startsWith(u8, data, "SHLO:")) {
                _.handshaking = false;
                _.handshake_steps_remaining = 0;
                if (std.mem.indexOf(u8, data, "0RTT") != null) {
                    _.early_data_accepted = true;
                }
                return;
            }
            return FuturesRustlsError.InvalidData;
        }
        try _.in_plain.appendSlice(allocator, data);
    }

    pub fn writePlaintext(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        try _.out_tls.appendSlice(allocator, data);
        return data.len;
    }

    pub fn readPlaintext(*_, buf: []u8): !usize {
        const avail = _.in_plain.items.len - _.in_pos;
        if (avail == 0) {
            if (_.peer_closed) return 0;
            return FuturesRustlsError.WouldBlock;
        }
        const n = @min(avail, buf.len);
        @memcpy(buf[0..n], _.in_plain.items[_.in_pos .. _.in_pos + n]);
        _.in_pos += n;
        return n;
    }
}

/// Core async TLS stream pump combining `MemoryTransport` and `TlsSession`.
pub struct StreamPump {
    pub io: *MemoryTransport,
    pub session: *TlsSession,
    pub eof: bool,

    pub static fn init(io: *MemoryTransport, session: *TlsSession, eof: bool): StreamPump {
        return .{ .io = io, .session = session, .eof = eof };
    }

    pub fn readIo(*_, allocator: std.mem.Allocator): !PollSize {
        let tmp: [4096]u8 = undefined;
        const r = try _.io.pollRead(&tmp);
        if (r.isPending()) return PollSize.pending();
        if (r.count == 0) {
            _.eof = true;
            if (_.session.isHandshaking()) return FuturesRustlsError.UnexpectedEof;
            return PollSize.ready(0);
        }
        try _.session.ingestWireBytes(allocator, tmp[0..r.count]);
        if (_.session.peer_closed and _.session.isHandshaking()) {
            return FuturesRustlsError.HandshakeAlert;
        }
        return PollSize.ready(r.count);
    }

    pub fn writeIo(*_, allocator: std.mem.Allocator): !PollSize {
        if (!_.session.wantsWrite()) return PollSize.ready(0);
        const pending = _.session.out_tls.items[_.session.out_pos..];
        const w = try _.io.pollWrite(allocator, pending);
        if (w.isPending()) return PollSize.pending();
        _.session.out_pos += w.count;
        return PollSize.ready(w.count);
    }

    pub fn handshake(*_, allocator: std.mem.Allocator): !PollHandshake {
        let rdlen: usize = 0;
        let wrlen: usize = 0;

        while (true) {
            let write_would_block = false;
            let read_would_block = false;
            let need_flush = false;

            while (_.session.wantsWrite()) {
                const w = try _.writeIo(allocator);
                if (w.isPending()) {
                    write_would_block = true;
                    break;
                }
                wrlen += w.count;
                need_flush = true;
            }

            if (need_flush) {
                const fl = try _.io.pollFlush();
                if (fl == .Pending) write_would_block = true;
            }

            while (!_.eof and _.session.wantsRead()) {
                const r = try _.readIo(allocator);
                if (r.isPending()) {
                    read_would_block = true;
                    break;
                }
                if (r.count == 0) {
                    _.eof = true;
                } else {
                    rdlen += r.count;
                }
            }

            if (_.eof and _.session.isHandshaking()) return FuturesRustlsError.UnexpectedEof;
            if (!_.session.isHandshaking()) return PollHandshake.ready(rdlen, wrlen);
            if (write_would_block or read_would_block) {
                if (rdlen != 0 or wrlen != 0) return PollHandshake.ready(rdlen, wrlen);
                return PollHandshake.pending();
            }
        }
    }

    pub fn pollRead(*_, allocator: std.mem.Allocator, buf: []u8): !PollSize {
        while (!_.eof and _.session.wantsRead()) {
            const r = try _.readIo(allocator);
            if (r.isPending() or r.count == 0) break;
        }
        const n = _.session.readPlaintext(buf) catch (e) {
            if (e == FuturesRustlsError.WouldBlock) return PollSize.pending();
            return e;
        };
        return PollSize.ready(n);
    }

    pub fn pollWrite(*_, allocator: std.mem.Allocator, buf: []const u8): !PollSize {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = try _.session.writePlaintext(allocator, buf[pos..]);
            pos += n;
            let would_block = false;
            while (_.session.wantsWrite()) {
                const w = try _.writeIo(allocator);
                if (w.isPending() or w.count == 0) {
                    would_block = true;
                    break;
                }
            }
            if (would_block) {
                if (pos == 0) return PollSize.pending();
                return PollSize.ready(pos);
            }
        }
        return PollSize.ready(pos);
    }

    pub fn pollWriteVectored(*_, allocator: std.mem.Allocator, bufs: []const []const u8): !PollSize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < bufs.len) {
            if (bufs[i].len > 0) {
                const w = try _.pollWrite(allocator, bufs[i]);
                if (w.isPending()) {
                    if (total == 0) return PollSize.pending();
                    return PollSize.ready(total);
                }
                total += w.count;
            }
            i += 1;
        }
        return PollSize.ready(total);
    }

    pub fn pollFlush(*_, allocator: std.mem.Allocator): !PollStatus {
        while (_.session.wantsWrite()) {
            const w = try _.writeIo(allocator);
            if (w.isPending()) return .Pending;
        }
        return _.io.pollFlush();
    }

    pub fn pollClose(*_, allocator: std.mem.Allocator): !PollStatus {
        while (_.session.wantsWrite()) {
            const w = try _.writeIo(allocator);
            if (w.isPending()) return .Pending;
        }
        return _.io.pollClose();
    }
}
