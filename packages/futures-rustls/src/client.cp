// Client-side TLS stream (`client::TlsStream`), `TlsConnector`, `Connect`, and `FallibleConnect`.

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
import { driveHandshakeStep } from "./handshake.cp";

pub struct ClientConfig {
    pub enable_early_data: bool,
    pub alpn_protocol: ([]const u8)?,

    pub static fn defaultConfig(): ClientConfig {
        return .{ .enable_early_data = false, .alpn_protocol = null };
    }
}

/// Client-side async TLS stream mirroring `futures_rustls::client::TlsStream<IO>`.
pub struct ClientTlsStream {
    pub io: MemoryTransport,
    pub session: TlsSession,
    pub state: TlsState,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.io.deinit(allocator);
        _.session.deinit(allocator);
        _.state.deinit(allocator);
    }

    pub fn skipHandshake(): bool {
        return _.state.isEarlyData();
    }

    pub fn pollRead(*_, allocator: std.mem.Allocator, buf: []u8): !PollSize {
        switch (_.state.kind) {
            .EarlyData => return PollSize.pending(),
            .ReadShutdown, .FullyShutdown => return PollSize.ready(0),
            .Stream, .WriteShutdown => {
                let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
                const res = pump.pollRead(allocator, buf) catch (e) {
                    if (e == FuturesRustlsError.ConnectionAborted) {
                        _.state.shutdownRead();
                    }
                    return e;
                };
                if (res.isReady() and (res.count == 0 or pump.eof)) {
                    _.state.shutdownRead();
                }
                return res;
            },
        }
    }

    /// Handle 0-RTT early data buffering and fallback resend if rejected by server.
    fn handleEarlyData(*_, allocator: std.mem.Allocator, data: []const u8): !PollSize {
        if (!_.state.isEarlyData()) return PollSize.ready(0);

        if (_.session.isHandshaking()) {
            if (data.len > 0) {
                try _.state.early_buf.appendSlice(allocator, data);
                * = try _.session.writePlaintext(allocator, data);
                return PollSize.ready(data.len);
            }
            let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
            while (pump.session.isHandshaking()) {
                const hs = try pump.handshake(allocator);
                if (hs.status == .Pending) return PollSize.pending();
            }
        }

        if (!_.session.isEarlyDataAccepted()) {
            let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
            while (_.state.early_pos < _.state.early_buf.items.len) {
                const w = try pump.pollWrite(allocator, _.state.early_buf.items[_.state.early_pos..]);
                if (w.isPending()) return PollSize.pending();
                _.state.early_pos += w.count;
            }
        }
        _.state.kind = .Stream;
        return PollSize.ready(0);
    }

    pub fn pollWrite(*_, allocator: std.mem.Allocator, buf: []const u8): !PollSize {
        if (_.state.isEarlyData()) {
            const early = try _.handleEarlyData(allocator, buf);
            if (early.isPending() or early.count != 0) return early;
        }
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollWrite(allocator, buf);
    }

    pub fn pollWriteVectored(*_, allocator: std.mem.Allocator, bufs: []const []const u8): !PollSize {
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollWriteVectored(allocator, bufs);
    }

    pub fn pollFlush(*_, allocator: std.mem.Allocator): !PollStatus {
        if (_.state.isEarlyData()) {
            const early = try _.handleEarlyData(allocator, "");
            if (early.isPending()) return .Pending;
        }
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollFlush(allocator);
    }

    pub fn pollClose(*_, allocator: std.mem.Allocator): !PollStatus {
        if (_.state.isEarlyData()) {
            const fl = try _.pollFlush(allocator);
            if (fl == .Pending) return .Pending;
        }
        if (_.state.writeable()) {
            try _.session.sendCloseNotify(allocator);
            _.state.shutdownWrite();
        }
        let pump = StreamPump.init(&_.io, &_.session, !_.state.readable());
        return pump.pollClose(allocator);
    }
}

/// Future returned from `TlsConnector.connect`, resolving to `ClientTlsStream`.
pub struct Connect {
    pub stream: ClientTlsStream?,
    pub completed: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.stream != null) _.stream.?.deinit(allocator);
    }

    pub fn poll(*_, allocator: std.mem.Allocator): !(ClientTlsStream?) {
        if (_.completed or _.stream == null) return FuturesRustlsError.PolledAfterCompletion;
        const st = try driveHandshakeStep(
            allocator,
            &_.stream.?.state,
            &_.stream.?.io,
            &_.stream.?.session,
            _.stream.?.skipHandshake(),
        );
        if (st == .Pending) return null;
        _.completed = true;
        const out = _.stream.?;
        _.stream = null;
        return out;
    }
}

/// Wrapper around `ClientConfig` providing async `connect` with optional 0-RTT early data.
pub struct TlsConnector {
    pub config: ClientConfig,
    pub early_data: bool,

    pub static fn fromConfig(config: ClientConfig): TlsConnector {
        return .{ .config = config, .early_data = false };
    }

    pub fn withEarlyData(flag: bool): TlsConnector {
        return .{ .config = _.config, .early_data = flag };
    }

    pub fn connect(
        allocator: std.mem.Allocator,
        server_name: []const u8,
        io: MemoryTransport,
    ): !Connect {
        const use_early = _.early_data and _.config.enable_early_data;
        let session = try TlsSession.initClient(allocator, server_name, use_early);
        session.alpn_protocol = _.config.alpn_protocol;
        const state = if (use_early) TlsState.earlyData() else TlsState.stream();
        return .{
            .stream = .{ .io = io, .session = session, .state = state },
            .completed = false,
        };
    }
}
