// async-tungstenite/src/tls.cp
// Unified TLS Connector, TlsConfig, ServerName validation, and TLS backend wrappers
// for dummy_tls, native_tls, rustls (webpki/native-certs/platform-verifier/manual-roots),
// openssl, and async_tls.

const std = @import("std");
import { WsError, TlsError, UrlError } from "./error.cp";
import {
    Mode,
    WebSocketConfig,
    ClientRequest,
    domain,
    uriMode,
} from "./protocol.cp";
import { MemoryTransport } from "./compat.cp";
import { TlsBackend, StreamSwitcher, MaybeTlsStream } from "./stream.cp";
import { MidClientHandshake, clientAsyncRequestWithConfig } from "./handshake.cp";

pub enum TlsVersion: u8 {
    Tls12 = 0,
    Tls13 = 1,
}

pub enum RootCertSource: u8 {
    WebpkiRoots = 0,
    NativeCerts = 1,
    PlatformVerifier = 2,
    ManualRoots = 3,
}

/// Validated TLS SNI server name (DNS name or IP literal), mirroring `rustls_pki_types::ServerName`.
pub struct ServerName {
    raw: []const u8 = "",
    is_ip: bool = false,

    static fn tryFrom(name: []const u8): ServerName! {
        if (name.len == 0 || name.len > 253) {
            return error.InvalidDnsName;
        }
        // Check for IPv6 address (contains ':')
        if (std.mem.indexOfScalar(u8, name, ':') != null) {
            for (ch of name) {
                const ok = (ch >= '0' && ch <= '9') ||
                    (ch >= 'a' && ch <= 'f') ||
                    (ch >= 'A' && ch <= 'F') ||
                    ch == ':' || ch == '.';
                if (!ok) return error.InvalidDnsName;
            }
            return ServerName{ raw: name, is_ip: true };
        }
        // Check for IPv4 or DNS label characters
        let all_ip4 = true;
        for (ch of name) {
            const is_digit_or_dot = (ch >= '0' && ch <= '9') || ch == '.';
            if (!is_digit_or_dot) all_ip4 = false;
            const valid_dns = is_digit_or_dot ||
                (ch >= 'a' && ch <= 'z') ||
                (ch >= 'A' && ch <= 'Z') ||
                ch == '-' || ch == '_';
            if (!valid_dns) return error.InvalidDnsName;
        }
        if (name[0] == '.' || name[name.len - 1] == '.') {
            return error.InvalidDnsName;
        }
        return ServerName{ raw: name, is_ip: all_ip4 };
    }

    fn asStr(): []const u8 {
        return _.raw;
    }
}

pub struct TlsConfig {
    backend: TlsBackend = .Rustls,
    root_certs: RootCertSource = .WebpkiRoots,
    min_version: TlsVersion = .Tls12,
    max_version: TlsVersion = .Tls13,
    verify_certificates: bool = true,
    verify_hostname: bool = true,
    alpn_protocol: []const u8 = "http/1.1",
    manual_root_count: usize = 0,

    static fn defaultRustls(): TlsConfig {
        return TlsConfig{ backend: .Rustls, root_certs: .WebpkiRoots };
    }

    static fn nativeTls(): TlsConfig {
        return TlsConfig{ backend: .NativeTls, root_certs: .NativeCerts };
    }

    static fn openSsl(): TlsConfig {
        return TlsConfig{ backend: .OpenSsl, root_certs: .NativeCerts };
    }

    static fn asyncTls(): TlsConfig {
        return TlsConfig{ backend: .AsyncTls, root_certs: .WebpkiRoots };
    }

    static fn dummy(): TlsConfig {
        return TlsConfig{ backend: .None, root_certs: .ManualRoots };
    }

    fn withRootCertSource(src: RootCertSource): TlsConfig {
        return TlsConfig{
            backend: _.backend, root_certs: src, min_version: _.min_version, max_version: _.max_version,
            verify_certificates: _.verify_certificates, verify_hostname: _.verify_hostname,
            alpn_protocol: _.alpn_protocol, manual_root_count: _.manual_root_count,
        };
    }

    fn withManualRoots(count: usize): TlsConfig {
        return TlsConfig{
            backend: _.backend, root_certs: .ManualRoots, min_version: _.min_version, max_version: _.max_version,
            verify_certificates: _.verify_certificates, verify_hostname: _.verify_hostname,
            alpn_protocol: _.alpn_protocol, manual_root_count: count,
        };
    }

    fn withDangerAcceptInvalidCerts(accept: bool): TlsConfig {
        return TlsConfig{
            backend: _.backend, root_certs: _.root_certs, min_version: _.min_version, max_version: _.max_version,
            verify_certificates: !accept, verify_hostname: _.verify_hostname,
            alpn_protocol: _.alpn_protocol, manual_root_count: _.manual_root_count,
        };
    }
}

/// Unified TLS connector supporting `None` (dummy), `NativeTls`, `Rustls`, `OpenSsl`, and `AsyncTls`.
pub struct TlsConnector {
    config: TlsConfig = TlsConfig{},

    static fn new(config: TlsConfig): TlsConnector {
        return TlsConnector{ config: config };
    }

    static fn dummy(): TlsConnector {
        return TlsConnector{ config: TlsConfig.dummy() };
    }

    static fn nativeTls(): TlsConnector {
        return TlsConnector{ config: TlsConfig.nativeTls() };
    }

    static fn rustls(): TlsConnector {
        return TlsConnector{ config: TlsConfig.defaultRustls() };
    }

    static fn rustlsWithRoots(src: RootCertSource): TlsConnector {
        return TlsConnector{ config: TlsConfig.defaultRustls().withRootCertSource(src) };
    }

    static fn openSsl(): TlsConnector {
        return TlsConnector{ config: TlsConfig.openSsl() };
    }

    static fn asyncTls(): TlsConnector {
        return TlsConnector{ config: TlsConfig.asyncTls() };
    }

    fn backend(): TlsBackend {
        return _.config.backend;
    }

    fn isEnabled(): bool {
        return _.config.backend != .None;
    }

    /// Performs TLS stream wrapping according to `mode` (`Plain` vs `Tls`) and connector backend.
    fn wrapStream(
        socket: MemoryTransport,
        domain_name: []const u8,
        mode: Mode,
    ): MaybeTlsStream! {
        if (mode == .Plain) {
            return MaybeTlsStream.plain(socket);
        }
        if (_.config.backend == .None) {
            return error.TlsFeatureNotEnabled;
        }
        const sni = ServerName.tryFrom(domain_name)?;
        if (_.config.backend == .Rustls && _.config.root_certs == .ManualRoots && _.config.manual_root_count == 0 && _.config.verify_certificates) {
            return error.NoManualRootsConfigured;
        }
        return switch (_.config.backend) {
            .None => error.TlsFeatureNotEnabled,
            .NativeTls => MaybeTlsStream.nativeTls(socket, sni.asStr()),
            .Rustls => MaybeTlsStream.rustls(socket, sni.asStr()),
            .OpenSsl => MaybeTlsStream.openSsl(socket, sni.asStr()),
            .AsyncTls => MaybeTlsStream.asyncTls(socket, sni.asStr()),
        };
    }
}

pub struct TlsClientHandshake {
    tls_backend: TlsBackend = .None,
    server_name: []const u8 = "",
    handshake: MidClientHandshake = MidClientHandshake{},

    fn deinit(*_) {
        _.handshake.deinit();
    }

    fn isTls(): bool {
        return _.tls_backend != .None;
    }
}

/// Upgrades `transport` to TLS if the URI scheme is `wss://`, then initiates the WebSocket client handshake.
/// Mirrors `async_tls::client_async_tls_with_connector_and_config`.
pub fn clientAsyncTlsWithConnectorAndConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    let req = ClientRequest.fromUri(uri)?;
    defer req.deinit(alloc);

    const dom = domain(req)?;
    const mode = uriMode(req.uri)?;
    const conn = connector ?? TlsConnector.asyncTls();
    const wrapped = conn.wrapStream(transport, dom, mode)?;
    const backend = wrapped.backend();
    const sni = wrapped.serverName();
    const inner_transport = wrapped.intoTransport();
    const hs = clientAsyncRequestWithConfig(alloc, req, inner_transport, config)?;
    return TlsClientHandshake{
        tls_backend: backend,
        server_name: sni,
        handshake: hs,
    };
}

pub fn clientAsyncTls(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
): TlsClientHandshake! {
    return clientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, null, null);
}

pub fn clientAsyncTlsWithConfig(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    config: WebSocketConfig?,
): TlsClientHandshake! {
    return clientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, null, config);
}

pub fn clientAsyncTlsWithConnector(
    alloc: std.mem.Allocator,
    uri: []const u8,
    transport: MemoryTransport,
    connector: TlsConnector?,
): TlsClientHandshake! {
    return clientAsyncTlsWithConnectorAndConfig(alloc, uri, transport, connector, null);
}
