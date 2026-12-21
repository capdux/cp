// Source: crates.io/futures-rustls@0.26.0 (https://github.com/quininer/futures-rustls, MIT/Apache-2.0) | Upstream LOC: 1424 -> CP LOC: 1173 (82.4%)
// Asynchronous TLS/SSL streams for futures using Rustls (Client/Server TlsStream, Connector, Acceptor, LazyConfigAcceptor).

const std = @import("std");
export * from "./common.cp";
export * from "./handshake.cp";
export * from "./client.cp";
export * from "./server.cp";
export * from "./adapters.cp";

import { MemoryTransport, PollSize, PollStatus, TlsSession } from "./common.cp";
import { ClientTlsStream } from "./client.cp";
import { ServerTlsStream } from "./server.cp";

/// Unified TLS stream abstracting over both `ClientTlsStream` and `ServerTlsStream`.
pub enum TlsStreamKind {
    Client,
    Server,
}

pub struct TlsStream {
    pub kind: TlsStreamKind,
    pub client_stream: ClientTlsStream?,
    pub server_stream: ServerTlsStream?,

    pub static fn fromClient(s: ClientTlsStream): TlsStream {
        return .{ .kind = .Client, .client_stream = s, .server_stream = null };
    }

    pub static fn fromServer(s: ServerTlsStream): TlsStream {
        return .{ .kind = .Server, .client_stream = null, .server_stream = s };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.client_stream != null) _.client_stream.?.deinit(allocator);
        if (_.server_stream != null) _.server_stream.?.deinit(allocator);
    }

    pub fn isClient(): bool {
        return _.kind == .Client;
    }

    pub fn isServer(): bool {
        return _.kind == .Server;
    }

    pub fn sessionMut(*_): *TlsSession {
        return switch (_.kind) {
            .Client => &_.client_stream.?.session,
            .Server => &_.server_stream.?.session,
        };
    }

    pub fn ioMut(*_): *MemoryTransport {
        return switch (_.kind) {
            .Client => &_.client_stream.?.io,
            .Server => &_.server_stream.?.io,
        };
    }

    pub fn pollRead(*_, allocator: std.mem.Allocator, buf: []u8): !PollSize {
        return switch (_.kind) {
            .Client => _.client_stream.?.pollRead(allocator, buf),
            .Server => _.server_stream.?.pollRead(allocator, buf),
        };
    }

    pub fn pollWrite(*_, allocator: std.mem.Allocator, buf: []const u8): !PollSize {
        return switch (_.kind) {
            .Client => _.client_stream.?.pollWrite(allocator, buf),
            .Server => _.server_stream.?.pollWrite(allocator, buf),
        };
    }

    pub fn pollWriteVectored(*_, allocator: std.mem.Allocator, bufs: []const []const u8): !PollSize {
        return switch (_.kind) {
            .Client => _.client_stream.?.pollWriteVectored(allocator, bufs),
            .Server => _.server_stream.?.pollWriteVectored(allocator, bufs),
        };
    }

    pub fn pollFlush(*_, allocator: std.mem.Allocator): !PollStatus {
        return switch (_.kind) {
            .Client => _.client_stream.?.pollFlush(allocator),
            .Server => _.server_stream.?.pollFlush(allocator),
        };
    }

    pub fn pollClose(*_, allocator: std.mem.Allocator): !PollStatus {
        return switch (_.kind) {
            .Client => _.client_stream.?.pollClose(allocator),
            .Server => _.server_stream.?.pollClose(allocator),
        };
    }
}

/// Transfer all pending outgoing bytes from `src` into `dst`'s incoming buffer (duplex loopback helper).
pub fn pumpWire(allocator: std.mem.Allocator, src: *MemoryTransport, dst: *MemoryTransport): !usize {
    const wire = try src.takeOutgoing(allocator);
    defer { unsafe { allocator.free(wire); } }
    if (wire.len > 0) {
        try dst.pushIncoming(allocator, wire);
    }
    return wire.len;
}
