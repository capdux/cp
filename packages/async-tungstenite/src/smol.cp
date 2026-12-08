// async-tungstenite/src/smol.cp
// `smol` runtime integration (smol-native-tls / futures-rustls / dummy-tls client & connect helpers).

const std = @import("std");
import { WebSocketConfig, ClientRequest, domain, port, uriMode } from "./protocol.cp";
import { MemoryTransport } from "./compat.cp";
import { TlsBackend } from "./stream.cp";
import {
    TlsConnector,
    TlsClientHandshake,
    clientAsyncTlsWithConnectorAndConfig,
} from "./tls.cp";

pub struct SmolEndpoint {
    host: []const u8 = "",
    port: u16 = 80,
    is_tls: bool = false,
    tls_backend: TlsBackend = .None,
}

pub fn smolResolveEndpoint(uri: []const u8, connector: TlsConnector?): SmolEndpoint! {
    const req = ClientRequest.fromUri(uri)?;
    const h = domain(req)?;
    const p = port(req)?;
    const mode = uriMode(req.uri)?;
    const conn = connector ?? TlsConnector.rustls();
    return SmolEndpoint{
        host: h,
        port: p,
        is_tls: mode.isTls(),
        tls_backend: if (mode.isTls()) conn.backend() else .None,
    };
}

pub fn smolClientAsyncTls(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
): TlsClientHandshake! {
    return smolClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, null, null);
}

pub fn smolClientAsyncTlsWithConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    return smolClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, null, config);
}

pub fn smolClientAsyncTlsWithConnector(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
): TlsClientHandshake! {
    return smolClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, connector, null);
}

pub fn smolClientAsyncTlsWithConnectorAndConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    const conn = connector ?? TlsConnector.rustls();
    return clientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, conn, config);
}

pub fn smolConnectAsyncWithTransport(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    return smolClientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, connector, config);
}
