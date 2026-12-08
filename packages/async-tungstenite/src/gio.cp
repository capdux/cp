// async-tungstenite/src/gio.cp
// `gio` (GLib/GTK) runtime integration: IOStreamAsyncReadWrite, GioSocketClient,
// GioNetworkAddress, GioError -> IoError mapping, and connect_async / accept_async helpers.

const std = @import("std");
import { IoError, IoErrorKind } from "./error.cp";
import {
    Mode,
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
import {
    HeaderCallback,
    NoCallback,
    MidClientHandshake,
    MidServerHandshake,
    clientAsyncRequestWithConfig,
    acceptHdrAsyncWithConfig,
} from "./handshake.cp";

pub enum GioErrorKind: u8 {
    NotFound = 0,
    PermissionDenied = 1,
    ConnectionRefused = 2,
    TimedOut = 3,
    WouldBlock = 4,
    BrokenPipe = 5,
    InvalidInput = 6,
    Other = 7,
}

pub struct GioError {
    kind: GioErrorKind = .Other,
    message: []const u8 = "",

    static fn new(kind: GioErrorKind, message: []const u8): GioError {
        return GioError{ kind: kind, message: message };
    }
}

/// Converts a `GioError` into an `IoError` (`to_std_io_error` in upstream `gio.rs`).
pub fn toStdIoError(err_val: GioError): IoError {
    const io_kind: IoErrorKind = switch (err_val.kind) {
        .NotFound => .NotFound,
        .PermissionDenied => .PermissionDenied,
        .ConnectionRefused => .ConnectionRefused,
        .TimedOut => .TimedOut,
        .WouldBlock => .WouldBlock,
        .BrokenPipe => .BrokenPipe,
        .InvalidInput => .InvalidInput,
        .Other => .Other,
    };
    return IoError.new(io_kind, err_val.message);
}

pub struct GioNetworkAddress {
    host: []const u8 = "",
    port: u16 = 80,

    static fn new(host: []const u8, p: u16): GioNetworkAddress {
        return GioNetworkAddress{ host: host, port: p };
    }
}

pub struct GioSocketClient {
    tls_enabled: bool = false,

    static fn new(): GioSocketClient {
        return GioSocketClient{ tls_enabled: false };
    }

    fn setTls(*_, enabled: bool) {
        _.tls_enabled = enabled;
    }

    fn isTls(): bool {
        return _.tls_enabled;
    }
}

/// Adapter for `gio::IOStream` providing `AsyncRead` and `AsyncWrite`.
/// Mirrors `async_tungstenite::gio::IOStreamAsyncReadWrite<T>`.
pub struct IOStreamAsyncReadWrite {
    inner: MemoryTransport = undefined,
    pollable_input: bool = true,
    pollable_output: bool = true,

    static fn new(transport: MemoryTransport, pollable_in: bool, pollable_out: bool): IOStreamAsyncReadWrite! {
        if (!pollable_in || !pollable_out) {
            return error.UnsupportedGioIOStream;
        }
        return IOStreamAsyncReadWrite{
            inner: transport,
            pollable_input: pollable_in,
            pollable_output: pollable_out,
        };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn intoInner(): MemoryTransport {
        return _.inner;
    }

    fn pollRead(*_, cx: *TaskContext, buf: []u8): PollSize {
        return _.inner.pollRead(cx, buf);
    }

    fn pollWrite(*_, cx: *TaskContext, buf: []const u8): PollSize {
        return _.inner.pollWrite(cx, buf);
    }

    fn pollFlush(*_, cx: *TaskContext): PollUnit {
        return _.inner.pollFlush(cx);
    }

    fn pollClose(*_, cx: *TaskContext): PollUnit {
        return _.inner.pollClose(cx);
    }
}

pub struct GioConnectPlan {
    client: GioSocketClient = GioSocketClient{},
    address: GioNetworkAddress = GioNetworkAddress{},
}

pub fn gioPlanConnect(uri: []const u8): GioConnectPlan! {
    const req = ClientRequest.fromUri(uri)?;
    const h = domain(req)?;
    const p = port(req)?;
    const mode = uriMode(req.uri)?;
    let client = GioSocketClient.new();
    client.setTls(mode == .Tls);
    return GioConnectPlan{
        client: client,
        address: GioNetworkAddress.new(h, p),
    };
}

pub fn gioConnectAsyncWithConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: IOStreamAsyncReadWrite,
    config: WebSocketConfig?,
): MidClientHandshake! {
    let req = ClientRequest.fromUri(uri)?;
    defer req.deinit(alloc);
    * = domain(req)?;
    * = port(req)?;
    * = uriMode(req.uri)?;
    return clientAsyncRequestWithConfig(alloc, req, stream.intoInner(), config);
}

pub fn gioConnectAsync(
    alloc: std.mem.Allocator,
    uri: []const u8,
    stream: IOStreamAsyncReadWrite,
): MidClientHandshake! {
    return gioConnectAsyncWithConfig(alloc, uri, stream, null);
}

pub fn gioAcceptAsync(
    alloc: std.mem.Allocator,
    stream: IOStreamAsyncReadWrite,
): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, stream.intoInner(), NoCallback.instance(), null);
}

pub fn gioAcceptAsyncWithConfig(
    alloc: std.mem.Allocator,
    stream: IOStreamAsyncReadWrite,
    config: WebSocketConfig?,
): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, stream.intoInner(), NoCallback.instance(), config);
}

pub fn gioAcceptHdrAsync(
    alloc: std.mem.Allocator,
    stream: IOStreamAsyncReadWrite,
    callback: HeaderCallback,
): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, stream.intoInner(), callback, null);
}

pub fn gioAcceptHdrAsyncWithConfig(
    alloc: std.mem.Allocator,
    stream: IOStreamAsyncReadWrite,
    callback: HeaderCallback,
    config: WebSocketConfig?,
): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, stream.intoInner(), callback, config);
}
