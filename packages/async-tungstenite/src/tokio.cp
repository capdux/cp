// async-tungstenite/src/tokio.cp
// Tokio runtime integration: TokioAdapter (bidirectional futures_io <-> tokio::io ReadBuf),
// client_async, accept_async, accept_hdr_async, client_async_tls, and connect_async variants.

const std = @import("std");
import { IoError, WsError } from "./error.cp";
import {
    WebSocketConfig,
    ClientRequest,
    domain,
    port,
    uriMode,
} from "./protocol.cp";
import {
    PollSize,
    PollUnit,
    TaskContext,
    MemoryTransport,
} from "./compat.cp";
import { ReadBuf } from "./bytes.cp";
import { TlsBackend } from "./stream.cp";
import {
    HeaderCallback,
    NoCallback,
    MidClientHandshake,
    MidServerHandshake,
    clientAsyncWithConfig,
    acceptHdrAsyncWithConfig,
} from "./handshake.cp";
import {
    TlsConnector,
    TlsClientHandshake,
    clientAsyncTlsWithConnectorAndConfig,
} from "./tls.cp";

/// Bidirectional adapter between `futures_io::AsyncRead/AsyncWrite` and `tokio::io::AsyncRead/AsyncWrite`.
/// Mirrors `async_tungstenite::tokio::TokioAdapter<T>`.
pub struct TokioAdapter {
    inner: MemoryTransport = undefined,
    shutdown_called: bool = false,

    static fn new(inner: MemoryTransport): TokioAdapter {
        return TokioAdapter{ inner: inner, shutdown_called: false };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn intoInner(): MemoryTransport {
        return _.inner;
    }

    fn getMut(*_): *MemoryTransport {
        return *_.inner;
    }

    /// `futures_io::AsyncRead::poll_read`
    fn pollRead(*_, cx: *TaskContext, buf: []u8): PollSize {
        return _.inner.pollRead(cx, buf);
    }

    /// `tokio::io::AsyncRead::poll_read` using `ReadBuf`
    fn pollReadBuf(*_, cx: *TaskContext, read_buf: *ReadBuf): PollUnit {
        const slice = read_buf.unfilledSlice();
        const res = _.inner.pollRead(cx, slice);
        if (res.isPending()) return PollUnit.pending();
        if (e := res.err_val) return PollUnit.readyErr(e);
        read_buf.advance(res.value);
        return PollUnit.readyOk();
    }

    /// `AsyncWrite::poll_write`
    fn pollWrite(*_, cx: *TaskContext, buf: []const u8): PollSize {
        return _.inner.pollWrite(cx, buf);
    }

    /// `AsyncWrite::poll_flush`
    fn pollFlush(*_, cx: *TaskContext): PollUnit {
        return _.inner.pollFlush(cx);
    }

    /// `futures_io::AsyncWrite::poll_close`
    fn pollClose(*_, cx: *TaskContext): PollUnit {
        _.shutdown_called = true;
        return _.inner.pollClose(cx);
    }

    /// `tokio::io::AsyncWrite::poll_shutdown`
    fn pollShutdown(*_, cx: *TaskContext): PollUnit {
        return _.pollClose(cx);
    }
}

pub struct TokioConnectEndpoint {
    host: []const u8 = "",
    port: u16 = 80,
    is_tls: bool = false,
    tls_backend: TlsBackend = .None,
}

/// Resolves host, port, and TLS mode for a Tokio `connect_async` request.
pub fn tokioResolveEndpoint(uri: []const u8, connector: TlsConnector?): TokioConnectEndpoint! {
    const req = ClientRequest.fromUri(uri)?;
    const h = domain(req)?;
    const p = port(req)?;
    const mode = uriMode(req.uri)?;
    const conn = connector ?? TlsConnector.rustls();
    return TokioConnectEndpoint{
        host: h,
        port: p,
        is_tls: mode.isTls(),
        tls_backend: if (mode.isTls()) conn.backend() else .None,
    };
}

pub fn tokioClientAsync(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: TokioAdapter,
): MidClientHandshake! {
    return tokioClientAsyncWithConfig(alloc, uri, stream, null);
}

pub fn tokioClientAsyncWithConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: TokioAdapter,
    config: WebSocketConfig?,
): MidClientHandshake! {
    return clientAsyncWithConfig(alloc, uri, stream.intoInner(), config);
}

pub fn tokioAcceptAsync(
    alloc: std.mem.Allocator,
    stream: TokioAdapter,
): MidServerHandshake {
    return tokioAcceptHdrAsyncWithConfig(alloc, stream, NoCallback.instance(), null);
}

pub fn tokioAcceptAsyncWithConfig(
    alloc: std.mem.Allocator,
    stream: TokioAdapter,
    config: WebSocketConfig?,
): MidServerHandshake {
    return tokioAcceptHdrAsyncWithConfig(alloc, stream, NoCallback.instance(), config);
}

pub fn tokioAcceptHdrAsync(
    alloc: std.mem.Allocator,
    stream: TokioAdapter,
    callback: HeaderCallback,
): MidServerHandshake {
    return tokioAcceptHdrAsyncWithConfig(alloc, stream, callback, null);
}

pub fn tokioAcceptHdrAsyncWithConfig(
    alloc: std.mem.Allocator,
    stream: TokioAdapter,
    callback: HeaderCallback,
    config: WebSocketConfig?,
): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, stream.intoInner(), callback, config);
}

pub fn tokioClientAsyncTls(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: TokioAdapter,
): TlsClientHandshake! {
    return tokioClientAsyncTlsWithConnectorAndConfig(alloc, uri, stream, TlsConnector.rustls(), null);
}

pub fn tokioClientAsyncTlsWithConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: TokioAdapter,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    return tokioClientAsyncTlsWithConnectorAndConfig(alloc, uri, stream, TlsConnector.rustls(), config);
}

pub fn tokioClientAsyncTlsWithConnector(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: TokioAdapter,
    connector: TlsConnector?,
): TlsClientHandshake! {
    return tokioClientAsyncTlsWithConnectorAndConfig(alloc, uri, stream, connector, null);
}

pub fn tokioClientAsyncTlsWithConnectorAndConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: TokioAdapter,
    connector: TlsConnector?,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    const conn = connector ?? TlsConnector.rustls();
    return clientAsyncTlsWithConnectorAndConfig(alloc, uri, stream.intoInner(), conn, config);
}

pub fn tokioConnectAsyncWithTransport(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    const conn = connector ?? TlsConnector.rustls();
    return clientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, conn, config);
}
