// DNS over TLS (RFC 7858 DoT) client configuration and stream wrapper (src/tls.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { DnsNetErr } from "./error.cp";
import { SocketAddr } from "./runtime.cp";
import { TcpDnsStream } from "./tcp.cp";

pub const ALPN_DOT: []const u8 = "dot";
pub const DOT_DEFAULT_PORT: u16 = 853;

/// TLS client configuration for DNS-over-TLS connections (src/tls.rs).
pub struct TlsClientConfig {
    sni_hostname: []u8 = [],
    alpn_protocols: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    verify_server_cert: bool = true,
    enable_early_data: bool = false,
    spki_pins_sha256: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, sni_hostname: []const u8): TlsClientConfig! {
        let cfg = TlsClientConfig{
            sni_hostname: unsafe { alloc.dupe(u8, sni_hostname) }?,
            alpn_protocols: ManagedVec<[]u8>.init(alloc),
            spki_pins_sha256: ManagedVec<[]u8>.init(alloc),
        };
        errdefer cfg.deinit(alloc);
        cfg.alpn_protocols.push(unsafe { alloc.dupe(u8, ALPN_DOT) }?)?;
        return cfg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.sni_hostname.len > 0) unsafe { alloc.free(_.sni_hostname); }
        for (a of _.alpn_protocols.items) unsafe { alloc.free(a); }
        _.alpn_protocols.deinit();
        for (p of _.spki_pins_sha256.items) unsafe { alloc.free(p); }
        _.spki_pins_sha256.deinit();
    }

    pub fn withEarlyData(*_, enabled: bool): *TlsClientConfig { _.enable_early_data = enabled; return _; }
    pub fn withVerifyServerCert(*_, verify: bool): *TlsClientConfig { _.verify_server_cert = verify; return _; }

    pub fn addSpkiPin(*_, alloc: std.mem.Allocator, sha256_b64: []const u8): !void {
        if (_.spki_pins_sha256.capacity() == 0) {
            _.spki_pins_sha256.alloc = alloc;
        }
        _.spki_pins_sha256.push(unsafe { alloc.dupe(u8, sha256_b64) }?)?;
    }

    pub fn matchesSpkiPin(cert_pin_b64: []const u8): bool {
        if (_.spki_pins_sha256.items.len == 0) return true;
        for (p of _.spki_pins_sha256.items) {
            if (strEq(p, cert_pin_b64)) return true;
        }
        return false;
    }

    pub fn supportsAlpn(proto: []const u8): bool {
        for (a of _.alpn_protocols.items) {
            if (strEq(a, proto)) return true;
        }
        return false;
    }
}

/// DNS-over-TLS client stream combining RFC 1035 TCP framing with TLS session metadata.
pub struct TlsClientStream {
    tcp: TcpDnsStream,
    tls_config: TlsClientConfig,
    handshake_completed: bool = false,
    negotiated_alpn: []const u8 = ALPN_DOT,

    pub static fn init(alloc: std.mem.Allocator, peer_addr: SocketAddr, sni_hostname: []const u8): TlsClientStream! {
        return TlsClientStream{
            tcp: TcpDnsStream.init(peer_addr),
            tls_config: TlsClientConfig.init(alloc, sni_hostname)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.tcp.deinit(alloc);
        _.tls_config.deinit(alloc);
    }

    pub fn completeHandshake(*_, negotiated_alpn: []const u8, server_spki_pin: ([]const u8)?): !void {
        if (pin := server_spki_pin) {
            if (!_.tls_config.matchesSpkiPin(pin)) return DnsNetErr.TlsHandshakeFailed;
        }
        if (negotiated_alpn.len > 0 && !_.tls_config.supportsAlpn(negotiated_alpn)) {
            return DnsNetErr.TlsHandshakeFailed;
        }
        _.negotiated_alpn = negotiated_alpn;
        _.handshake_completed = true;
    }

    pub fn isReady(): bool {
        return _.handshake_completed && !_.tcp.isClosed();
    }
}
