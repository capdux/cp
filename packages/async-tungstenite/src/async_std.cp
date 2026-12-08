// async-tungstenite/src/async_std.cp
// `async-std` runtime integration (native-tls / async-tls / dummy-tls client & connect helpers).

const std = @import("std");
import { WebSocketConfig, ClientRequest, domain, port, uriMode } from "./protocol.cp";
import { MemoryTransport } from "./compat.cp";
import { TlsBackend } from "./stream.cp";
import {
    TlsConnector,
    TlsClientHandshake,
    clientAsyncTlsWithConnectorAndConfig,
} from "./tls.cp";

pub struct AsyncStdEndpoint {
    host: []const u8 = "",
    port: u16 = 80,
    is_tls: bool = false,
    tls_backend: TlsBackend = .None,
}

pub fn asyncStdResolveEndpoint(uri: []const u8, connector: TlsConnector?): AsyncStdEndpoint! {
    const req = ClientRequest.fromUri(uri)?;
    const h = domain(req)?;
    const p = port(req)?;
    const mode = uriMode(req.uri)?;
    const conn = connector ?? TlsConnector.nativeTls();
    return AsyncStdEndpoint{
        host: h,
        port: p,
        is_tls: mode.isTls(),
        tls_backend: if (mode.isTls()) conn.backend() else .None,
    };
}

pub fn asyncStdClientAsyncTls(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
): TlsClientHandshake! {
    return asyncStdClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, null, null);
}

pub fn asyncStdClientAsyncTlsWithConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    return asyncStdClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, null, config);
}

pub fn asyncStdClientAsyncTlsWithConnector(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
): TlsClientHandshake! {
    return asyncStdClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, connector, null);
}

pub fn asyncStdClientAsyncTlsWithConnectorAndConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    const conn = connector ?? TlsConnector.nativeTls();
    return clientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, conn, config);
}

pub fn asyncStdConnectAsyncWithTransport(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    return asyncStdClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, connector, config);
}
