// Server-side TLS stream (`server::TlsStream`), `TlsAcceptor`, and `Accept`.

const std = @import("std");
import {
    FuturesRustlsError,
    MemoryTransport,
    PollSize,
    PollStatus,
    StreamPump,
    TlsSession,
    TlsState,
} from "./common.cp";
import { StartHandshake, driveHandshakeStep } from "./handshake.cp";

pub struct ServerConfig {
    pub alpn_protocol: ([]const u8)?,

    pub static fn defaultConfig(): ServerConfig {
        return .{ .alpn_protocol = null };
    }
}

/// Server-side async TLS stream mirroring `futures_rustls::server::TlsStream<IO>`.
pub struct ServerTlsStream {
    pub io: MemoryTransport,
    pub session: TlsSession,
    pub state: TlsState,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.io.deinit(allocator);
        _.session.deinit(allocator);
        _.state.deinit(allocator);
    }

    pub fn pollRead(*_, allocator: std.mem.Allocator, buf: []u8): !PollSize {
        switch (_.state.kind) {
            .ReadShutdown, .FullyShutdown => return PollSize.ready(0),
            .Stream, .WriteShutdown => {
                let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
                const res = pump.pollRead(allocator, buf) catch (e) {
                    if (e == FuturesRustlsError.UnexpectedEof) {
                        _.state.shutdownRead();
                    }
                    return e;
                };
                if (res.isReady() and (res.count == 0 or pump.eof)) {
                    _.state.shutdownRead();
                }
                return res;
            },
            .EarlyData => return FuturesRustlsError.TlsProtocolError,
        }
    }

    pub fn pollWrite(*_, allocator: std.mem.Allocator, buf: []const u8): !PollSize {
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollWrite(allocator, buf);
    }

    pub fn pollWriteVectored(*_, allocator: std.mem.Allocator, bufs: []const []const u8): !PollSize {
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollWriteVectored(allocator, bufs);
    }

    pub fn pollFlush(*_, allocator: std.mem.Allocator): !PollStatus {
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollFlush(allocator);
    }

    pub fn pollClose(*_, allocator: std.mem.Allocator): !PollStatus {
        if (_.state.writeable()) {
            try _.session.sendCloseNotify(allocator);
            _.state.shutdownWrite();
        }
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollClose(allocator);
    }
}

/// Future returned from `TlsAcceptor.accept`, resolving to `ServerTlsStream`.
pub struct Accept {
    pub stream: ServerTlsStream?,
    pub completed: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.stream != null) _.stream.?.deinit(allocator);
    }

    pub fn poll(*_, allocator: std.mem.Allocator): !(ServerTlsStream?) {
        if (_.completed or _.stream == null) return FuturesRustlsError.PolledAfterCompletion;
        const st = try driveHandshakeStep(
            allocator,
            &_.stream.?.state,
            &_.stream.?.io,
            &_.stream.?.session,
            false,
        );
        if (st == .Pending) return null;
        _.completed = true;
        const out = _.stream.?;
        _.stream = null;
        return out;
    }
}

/// Wrapper around `ServerConfig` providing async `accept` and `acceptFromStartHandshake`.
pub struct TlsAcceptor {
    pub config: ServerConfig,

    pub static fn fromConfig(config: ServerConfig): TlsAcceptor {
        return .{ .config = config };
    }

    pub fn accept(io: MemoryTransport): Accept {
        const session = TlsSession.initServer(_.config.alpn_protocol);
        return .{
            .stream = .{ .io = io, .session = session, .state = TlsState.stream() },
            .completed = false,
        };
    }

    /// Upgrade a `StartHandshake` produced by `LazyConfigAcceptor` into an `Accept` future.
    pub fn acceptStartHandshake(allocator: std.mem.Allocator, start: *StartHandshake): !Accept {
        let session = TlsSession.initServer(_.config.alpn_protocol);
        session.handshaking = false;
        session.handshake_steps_remaining = 0;
        try session.out_tls.appendSlice(allocator, "SHLO:OK\n");
        const io_copy = start.io;
        start.io = MemoryTransport.init();
        return .{
            .stream = .{ .io = io_copy, .session = session, .state = TlsState.stream() },
            .completed = false,
        };
    }
}
