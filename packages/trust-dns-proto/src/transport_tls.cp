// Source: crates.io/trust-dns-proto@0.23.2 (src/rustls/*, src/openssl/*, src/native_tls/*)
// DNS-over-TLS (DoT, RFC 7858 & RFC 8310) unified transport covering:
// - rustls: TlsStream, TlsClientStream, TlsServer
// - openssl: OpensslTlsStream, OpensslTlsClientStream, OpensslTlsServer
// - native_tls: NativeTlsStream, NativeTlsClientStream
// Includes ALPN "dot", SNI validation, RFC 7858 §4.2 SPKI pinning (cap:crypto), and RFC 8467 padding.

import { bytesEq, ctEqual } from "cap:bin";
import { ManagedVec } from "cap:col";
import { sha256Raw } from "cap:crypto";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { dupeBytes } from "./serialize_binary.cp";
import { Edns } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DNS_PORT_TLS,
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";
import { DnsMultiplexer, DnsMultiplexerSerialResponse } from "./xfer_multiplexer.cp";
import {
    TcpKeepaliveConfig,
    TcpStream,
    TcpStreamState,
    TcpClientStream,
} from "./transport_tcp.cp";

const std = @import("std");

/// Standard DoT ALPN protocol identifier (RFC 7858 / IANA).
pub const DOT_ALPN_PROTOCOL: []const u8 = "dot";
/// Standard DoT port (RFC 7858 §3.1).
pub const DOT_DEFAULT_PORT: u16 = DNS_PORT_TLS;
/// RFC 8467 §4.1 recommended EDNS0 query padding block size (128 bytes).
pub const DOT_QUERY_PADDING_BLOCK: usize = 128;
/// RFC 8467 §4.1 recommended EDNS0 response padding block size (468 bytes).
pub const DOT_RESPONSE_PADDING_BLOCK: usize = 468;
/// Maximum SNI hostname length (RFC 6066).
pub const MAX_SNI_LEN: usize = 253;

// ============================================================================
// TLS Common Enums, SNI Validation & SPKI Pinning
// ============================================================================

/// TLS backend provider selector.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TlsBackend: u8 {
    Rustls = 0,
    Openssl = 1,
    NativeTls = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Rustls => "rustls",
            .Openssl => "openssl",
            .NativeTls => "native_tls",
        };
    }
}

/// Supported TLS protocol versions for DoT (RFC 7858 requires >= TLS 1.2; RFC 8996 recommends TLS 1.3).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TlsVersion: u16 {
    Tls12 = 0x0303,
    Tls13 = 0x0304,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Tls12 => "TLSv1.2",
            .Tls13 => "TLSv1.3",
        };
    }
}

/// Certificate verification policy for DoT connections (RFC 8310 Strict vs Opportunistic Privacy).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TlsVerifyMode: u8 {
    /// RFC 8310 Strict Privacy: require valid PKIX chain + SNI hostname match.
    Strict = 0,
    /// RFC 7858 §4.2 SPKI Pinning: verify peer certificate SPKI SHA-256 digest against pinned hashes.
    SpkiPinned = 1,
    /// RFC 8310 Opportunistic Privacy: encrypt channel without rejecting self-signed certs.
    Opportunistic = 2,

    pub fn requiresCertAuth(): bool {
        return _ == TlsVerifyMode.Strict || _ == TlsVerifyMode.SpkiPinned;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Strict => "Strict",
            .SpkiPinned => "SpkiPinned",
            .Opportunistic => "Opportunistic",
        };
    }
}

/// TLS handshake and session lifecycle state.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TlsHandshakeState: u8 {
    Initial = 0,
    ClientHelloSent = 1,
    ServerHelloReceived = 2,
    CertificateVerified = 3,
    Established = 4,
    Closing = 5,
    Closed = 6,
    Failed = 7,

    pub fn isEstablished(): bool { return _ == TlsHandshakeState.Established; }
    pub fn isTerminal(): bool { return _ == TlsHandshakeState.Closed || _ == TlsHandshakeState.Failed; }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Initial => "Initial",
            .ClientHelloSent => "ClientHelloSent",
            .ServerHelloReceived => "ServerHelloReceived",
            .CertificateVerified => "CertificateVerified",
            .Established => "Established",
            .Closing => "Closing",
            .Closed => "Closed",
            .Failed => "Failed",
        };
    }
}

/// Validate an RFC 6066 TLS SNI DNS hostname (non-empty, <=253 chars, valid LDH labels, not raw IP).
pub fn validateSniHostname(host: []const u8): bool {
    if (host.len == 0 || host.len > MAX_SNI_LEN) {
        return false;
    }
    let label_len: usize = 0;
    let all_digits_or_dot = true;
    let i: usize = 0;
    while (i < host.len) {
        const c = host[i];
        if (c == '.') {
            if (label_len == 0 || label_len > 63) {
                return false;
            }
            if (host[i - 1] == '-') {
                return false;
            }
            label_len = 0;
        } else {
            const is_alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            const is_digit = c >= '0' && c <= '9';
            const is_hyphen = c == '-';
            if (!is_alpha && !is_digit && !is_hyphen) {
                return false;
            }
            if (label_len == 0 && is_hyphen) {
                return false;
            }
            if (!is_digit) {
                all_digits_or_dot = false;
            }
            label_len += 1;
            if (label_len > 63) {
                return false;
            }
        }
        i += 1;
    }
    if (label_len == 0 || host[host.len - 1] == '-') {
        return false;
    }
    if (all_digits_or_dot) {
        return false;
    }
    return true;
}

/// Compute the SHA-256 SPKI pin digest of a DER-encoded SubjectPublicKeyInfo (`RFC 7858 §4.2`).
pub fn computeSpkiSha256Pin(spki_der: []const u8): [32]u8 {
    let out: [32]u8 = [0; 32];
    sha256Raw(*out, spki_der);
    return out;
}

/// Verify that a peer SPKI DER matches at least one pinned 32-byte SHA-256 digest in constant time.
pub fn verifySpkiPin(spki_der: []const u8, pins: []const [32]u8): bool {
    if (pins.len == 0) {
        return false;
    }
    const digest = computeSpkiSha256Pin(spki_der);
    let i: usize = 0;
    while (i < pins.len) {
        if (ctEqual(digest[0..32], pins[i][0..32])) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// TlsConfig & TlsSessionInfo
// ============================================================================

/// Shared DoT TLS configuration used across `rustls`, `openssl`, and `native_tls` streams.
pub struct TlsConfig {
    sni_name: [256]u8 = [0; 256];
    sni_len: usize = 0;
    alpn: [32]u8 = [0; 32];
    alpn_len: usize = 0;
    min_version: TlsVersion = TlsVersion.Tls12;
    max_version: TlsVersion = TlsVersion.Tls13;
    verify_mode: TlsVerifyMode = TlsVerifyMode.Strict;
    enable_session_resumption: bool = true;
    enable_early_data: bool = false;
    enable_edns_padding: bool = true;
    spki_pins: ManagedVec<[32]u8>? = null;
    keepalive: TcpKeepaliveConfig = TcpKeepaliveConfig.defaultConfig();

    pub static fn init(sni_name: []const u8): ProtoErr!TlsConfig {
        if (!validateSniHostname(sni_name)) {
            return error.InvalidName;
        }
        let cfg = TlsConfig {};
        let i: usize = 0;
        while (i < sni_name.len) {
            cfg.sni_name[i] = sni_name[i];
            i += 1;
        }
        cfg.sni_len = sni_name.len;
        cfg.setAlpn(DOT_ALPN_PROTOCOL)?;
        return cfg;
    }

    pub static fn opportunistic(): TlsConfig {
        let cfg = TlsConfig {
            verify_mode: TlsVerifyMode.Opportunistic,
        };
        * = cfg.setAlpn(DOT_ALPN_PROTOCOL) catch {};
        return cfg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.spki_pins != null) {
            _.spki_pins.?.deinit();
            _.spki_pins = null;
        }
    }

    pub fn setAlpn(*_, proto: []const u8): ProtoErr!void {
        if (proto.len == 0 || proto.len > 32) {
            return error.FormError;
        }
        let i: usize = 0;
        while (i < proto.len) {
            _.alpn[i] = proto[i];
            i += 1;
        }
        _.alpn_len = proto.len;
    }

    pub fn getSniName(*_): []const u8 { return _.sni_name[0.._.sni_len]; }
    pub fn getAlpn(*_): []const u8 { return _.alpn[0.._.alpn_len]; }
    pub fn getMinVersion(): TlsVersion { return _.min_version; }
    pub fn getMaxVersion(): TlsVersion { return _.max_version; }
    pub fn getVerifyMode(): TlsVerifyMode { return _.verify_mode; }
    pub fn isEdnsPaddingEnabled(): bool { return _.enable_edns_padding; }

    pub fn setMinVersion(*_, v: TlsVersion) { _.min_version = v; }
    pub fn setVerifyMode(*_, m: TlsVerifyMode) { _.verify_mode = m; }
    pub fn setEarlyData(*_, enabled: bool) { _.enable_early_data = enabled; }
    pub fn setEdnsPadding(*_, enabled: bool) { _.enable_edns_padding = enabled; }

    pub fn addSpkiPin(*_, alloc: std.mem.Allocator, pin_sha256: [32]u8): ProtoErr!void {
        if (_.spki_pins == null) {
            _.spki_pins = ManagedVec<[32]u8>.init(alloc);
        }
        _.spki_pins.?.push(pin_sha256) catch return error.OutOfMemory;
        _.verify_mode = TlsVerifyMode.SpkiPinned;
    }

    pub fn spkiPinsSlice(): []const [32]u8 {
        if (_.spki_pins == null) { return &.{}; }
        return _.spki_pins.?.items;
    }

    pub fn isAlpnMatch(offered: []const u8): bool {
        return bytesEq(_.alpn[0.._.alpn_len], offered);
    }
}

/// Negotiated TLS session metadata captured upon handshake completion.
@[Copy, Clone, Debug]
pub struct TlsSessionInfo {
    backend: TlsBackend = TlsBackend.Rustls;
    negotiated_version: TlsVersion = TlsVersion.Tls13;
    alpn_matched: bool = true;
    session_resumed: bool = false;
    peer_cert_sha256: [32]u8 = [0; 32];
    has_peer_cert: bool = false;

    pub static fn init(backend: TlsBackend, ver: TlsVersion, alpn_ok: bool): TlsSessionInfo {
        return TlsSessionInfo {
            backend: backend,
            negotiated_version: ver,
            alpn_matched: alpn_ok,
        };
    }
}

/// Apply RFC 8467 EDNS0 query padding (128-byte blocks) to an outgoing `DnsRequest` for DoT/DoH/DoQ.
pub fn applyRfc8467QueryPadding(alloc: std.mem.Allocator, request: *DnsRequest): ProtoErr!void {
    const cur_len = request.getMessage().estimatedWireSize();
    const pad_len = Edns.computePaddingLen(cur_len, DOT_QUERY_PADDING_BLOCK);
    if (pad_len > 0) {
        let ed = request.messageMut().extensionsMut();
        ed.setPadding(alloc, pad_len)?;
    }
}

// ============================================================================
// Rustls Backend: TlsStream, TlsClientStream, TlsServer (src/rustls/*)
// ============================================================================

/// DoT TLS stream backed by the `rustls` state machine & RFC 1035/7766 TCP framing
/// (mirrors `rustls::tls_stream::TlsStream`).
pub struct TlsStream {
    tcp: TcpStream;
    config: TlsConfig;
    handshake_state: TlsHandshakeState = TlsHandshakeState.Initial;
    session: TlsSessionInfo = TlsSessionInfo.init(TlsBackend.Rustls, TlsVersion.Tls13, false);

    pub static fn init(peer_addr: DnsAddr, config: TlsConfig, now_ms: u64): TlsStream {
        return TlsStream {
            tcp: TcpStream.withConfig(peer_addr, config.keepalive, now_ms),
            config: config,
            handshake_state: TlsHandshakeState.Initial,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.tcp.deinit(alloc);
        _.config.deinit(alloc);
        _.handshake_state = TlsHandshakeState.Closed;
    }

    pub fn getPeerAddr(): DnsAddr { return _.tcp.getPeerAddr(); }
    pub fn getHandshakeState(): TlsHandshakeState { return _.handshake_state; }
    pub fn getSessionInfo(): TlsSessionInfo { return _.session; }
    pub fn isEstablished(): bool { return _.handshake_state.isEstablished() && _.tcp.isUsable(); }

    /// Complete the TLS handshake with negotiated protocol parameters & optional peer SPKI DER.
    pub fn completeHandshake(
        *_,
        negotiated_version: TlsVersion,
        negotiated_alpn: []const u8,
        peer_spki_der: ([]const u8)?,
        resumed: bool,
    ): ProtoErr!void {
        if (@intFromEnum(negotiated_version) < @intFromEnum(_.config.min_version)) {
            _.handshake_state = TlsHandshakeState.Failed;
            return error.InvalidKey;
        }
        const alpn_ok = _.config.isAlpnMatch(negotiated_alpn);
        if (!alpn_ok && _.config.verify_mode == TlsVerifyMode.Strict) {
            _.handshake_state = TlsHandshakeState.Failed;
            return error.FormError;
        }
        if (_.config.verify_mode == TlsVerifyMode.SpkiPinned) {
            const spki = peer_spki_der orelse {
                _.handshake_state = TlsHandshakeState.Failed;
                return error.InvalidSignature;
            };
            if (!verifySpkiPin(spki, _.config.spkiPinsSlice())) {
                _.handshake_state = TlsHandshakeState.Failed;
                return error.InvalidSignature;
            }
        }
        _.session = TlsSessionInfo {
            backend: TlsBackend.Rustls,
            negotiated_version: negotiated_version,
            alpn_matched: alpn_ok,
            session_resumed: resumed,
            peer_cert_sha256: if (spki := peer_spki_der) computeSpkiSha256Pin(spki) else [0; 32],
            has_peer_cert: peer_spki_der != null,
        };
        _.handshake_state = TlsHandshakeState.Established;
    }

    pub fn sendSerial(*_, alloc: std.mem.Allocator, msg: *const SerialMessage, now_ms: u64): ProtoErr!void {
        if (!_.isEstablished()) {
            return error.Canceled;
        }
        return _.tcp.sendSerial(alloc, msg, now_ms);
    }

    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        return _.tcp.pollWriteBytes(dst, now_ms);
    }

    pub fn feedReadBytes(*_, alloc: std.mem.Allocator, chunk: []const u8, now_ms: u64): ProtoErr!usize {
        if (!_.isEstablished()) {
            return error.Canceled;
        }
        return _.tcp.feedReadBytes(alloc, chunk, now_ms);
    }

    pub fn popInbound(*_): SerialMessage? {
        return _.tcp.popInbound();
    }

    pub fn close(*_) {
        _.handshake_state = TlsHandshakeState.Closed;
        _.tcp.close();
    }
}

/// Client-side DoT stream (`rustls::tls_client_stream::TlsClientStream`) combining
/// `TlsStream` with `DnsMultiplexer` pipelining and RFC 8467 EDNS0 padding.
pub struct TlsClientStream {
    tls: TlsStream;
    mux: DnsMultiplexer;

    pub static fn init(peer_addr: DnsAddr, config: TlsConfig, seed: u64, now_ms: u64): TlsClientStream {
        const max_pipe = config.keepalive.max_pipelined_requests;
        return TlsClientStream {
            tls: TlsStream.init(peer_addr, config, now_ms),
            mux: DnsMultiplexer.withConfig(peer_addr, Protocol.Tls, 5000, max_pipe, seed),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.mux.deinit(alloc);
        _.tls.deinit(alloc);
    }

    pub fn tlsMut(*_): *TlsStream { return &_.tls; }
    pub fn isEstablished(): bool { return _.tls.isEstablished(); }
    pub fn inFlightCount(): usize { return _.mux.inFlightCount(); }

    pub fn sendRequest(*_, alloc: std.mem.Allocator, request: *DnsRequest, now_ms: u64): ProtoErr!u16 {
        if (!_.tls.isEstablished()) {
            return error.Canceled;
        }
        if (_.tls.config.isEdnsPaddingEnabled()) {
            applyRfc8467QueryPadding(alloc, request)?;
        }
        const wire_id = _.mux.sendRequest(alloc, request, now_ms)?;
        while (out_msg := _.mux.popOutgoing()) {
            let owned = SerialMessage { message: out_msg.message, owned: out_msg.owned, addr: out_msg.addr };
            defer owned.deinit(alloc);
            _.tls.sendSerial(alloc, &owned, now_ms)?;
        }
        return wire_id;
    }

    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        return _.tls.pollWriteBytes(dst, now_ms);
    }

    pub fn receiveBytes(
        *_,
        alloc: std.mem.Allocator,
        chunk: []const u8,
        now_ms: u64,
        out_responses: *ManagedVec<DnsMultiplexerSerialResponse>,
    ): ProtoErr!usize {
        * = _.tls.feedReadBytes(alloc, chunk, now_ms)?;
        let matched: usize = 0;
        while (in_msg := _.tls.popInbound()) {
            let owned = SerialMessage { message: in_msg.message, owned: in_msg.owned, addr: in_msg.addr };
            defer owned.deinit(alloc);
            if (demuxed := _.mux.receiveSerialMessage(alloc, &owned)?) {
                out_responses.push(demuxed) catch {
                    let tmp = demuxed;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                matched += 1;
            }
        }
        return matched;
    }

    pub fn shutdown(*_, alloc: std.mem.Allocator) {
        _.mux.shutdown(alloc);
        _.tls.close();
    }
}

/// Server-side DoT acceptor & configuration (`rustls::tls_server::TlsServer`).
pub struct TlsServer {
    bind_addr: DnsAddr = DnsAddr.unspecifiedV4(DOT_DEFAULT_PORT);
    cert_der: []u8 = "";
    key_der: []u8 = "";
    owned: bool = false;
    alpn: []const u8 = DOT_ALPN_PROTOCOL;
    min_version: TlsVersion = TlsVersion.Tls12;
    active_sessions: usize = 0;
    total_accepted: u64 = 0;

    pub static fn init(
        alloc: std.mem.Allocator,
        bind_addr: DnsAddr,
        cert_der: []const u8,
        key_der: []const u8,
    ): ProtoErr!TlsServer {
        const c = dupeBytes(alloc, cert_der)?;
        errdefer if (c.len > 0) unsafe { alloc.free(c); }
        const k = dupeBytes(alloc, key_der)?;
        return TlsServer {
            bind_addr: bind_addr,
            cert_der: c,
            key_der: k,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.cert_der.len > 0) { unsafe { alloc.free(_.cert_der); } }
            if (_.key_der.len > 0) { unsafe { alloc.free(_.key_der); } }
        }
        _.cert_der = "";
        _.key_der = "";
        _.owned = false;
    }

    pub fn getBindAddr(): DnsAddr { return _.bind_addr; }
    pub fn getAlpn(): []const u8 { return _.alpn; }
    pub fn hasCredentials(): bool { return _.cert_der.len > 0 && _.key_der.len > 0; }
    pub fn getTotalAccepted(): u64 { return _.total_accepted; }

    /// Accept a peer connection and instantiate an established server-side `TlsStream`.
    pub fn acceptConnection(*_, peer_addr: DnsAddr, now_ms: u64): ProtoErr!TlsStream {
        if (!_.hasCredentials()) {
            return error.InvalidKey;
        }
        let stream = TlsStream.init(peer_addr, TlsConfig.opportunistic(), now_ms);
        stream.completeHandshake(TlsVersion.Tls13, _.alpn, null, false)?;
        _.active_sessions += 1;
        _.total_accepted += 1;
        return stream;
    }
}

// ============================================================================
// OpenSSL Backend (src/openssl/*)
// ============================================================================

/// OpenSSL-backed DoT stream (`openssl::tls_stream::TlsStream`).
pub struct OpensslTlsStream {
    inner: TlsStream;
    cipher_list: [128]u8 = [0; 128];
    cipher_list_len: usize = 0;

    pub static fn init(peer_addr: DnsAddr, config: TlsConfig, now_ms: u64): OpensslTlsStream {
        let s = OpensslTlsStream {
            inner: TlsStream.init(peer_addr, config, now_ms),
        };
        s.inner.session.backend = TlsBackend.Openssl;
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn setCipherList(*_, ciphers: []const u8): ProtoErr!void {
        if (ciphers.len > 128) {
            return error.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < ciphers.len) {
            _.cipher_list[i] = ciphers[i];
            i += 1;
        }
        _.cipher_list_len = ciphers.len;
    }

    pub fn getCipherList(*_): []const u8 { return _.cipher_list[0.._.cipher_list_len]; }
    pub fn isEstablished(): bool { return _.inner.isEstablished(); }

    pub fn completeHandshake(*_, ver: TlsVersion, alpn: []const u8, spki: ([]const u8)?): ProtoErr!void {
        _.inner.completeHandshake(ver, alpn, spki, false)?;
        _.inner.session.backend = TlsBackend.Openssl;
    }

    pub fn sendSerial(*_, alloc: std.mem.Allocator, msg: *const SerialMessage, now_ms: u64): ProtoErr!void {
        return _.inner.sendSerial(alloc, msg, now_ms);
    }

    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        return _.inner.pollWriteBytes(dst, now_ms);
    }

    pub fn feedReadBytes(*_, alloc: std.mem.Allocator, chunk: []const u8, now_ms: u64): ProtoErr!usize {
        return _.inner.feedReadBytes(alloc, chunk, now_ms);
    }

    pub fn popInbound(*_): SerialMessage? {
        return _.inner.popInbound();
    }
}

/// OpenSSL-backed DoT client stream (`openssl::tls_client_stream::TlsClientStream`).
pub struct OpensslTlsClientStream {
    inner: TlsClientStream;

    pub static fn init(peer_addr: DnsAddr, config: TlsConfig, seed: u64, now_ms: u64): OpensslTlsClientStream {
        let c = OpensslTlsClientStream {
            inner: TlsClientStream.init(peer_addr, config, seed, now_ms),
        };
        c.inner.tls.session.backend = TlsBackend.Openssl;
        return c;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn isEstablished(): bool { return _.inner.isEstablished(); }
    pub fn tlsMut(*_): *TlsStream { return _.inner.tlsMut(); }

    pub fn sendRequest(*_, alloc: std.mem.Allocator, req: *DnsRequest, now_ms: u64): ProtoErr!u16 {
        return _.inner.sendRequest(alloc, req, now_ms);
    }

    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        return _.inner.pollWriteBytes(dst, now_ms);
    }

    pub fn receiveBytes(
        *_,
        alloc: std.mem.Allocator,
        chunk: []const u8,
        now_ms: u64,
        out_responses: *ManagedVec<DnsMultiplexerSerialResponse>,
    ): ProtoErr!usize {
        return _.inner.receiveBytes(alloc, chunk, now_ms, out_responses);
    }
}

/// OpenSSL-backed DoT server (`openssl::tls_server::TlsServer`).
pub struct OpensslTlsServer {
    inner: TlsServer;
    pkcs12_loaded: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        bind_addr: DnsAddr,
        cert_der: []const u8,
        key_der: []const u8,
    ): ProtoErr!OpensslTlsServer {
        return OpensslTlsServer {
            inner: TlsServer.init(alloc, bind_addr, cert_der, key_der)?,
            pkcs12_loaded: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn hasCredentials(): bool { return _.inner.hasCredentials(); }
    pub fn acceptConnection(*_, peer_addr: DnsAddr, now_ms: u64): ProtoErr!TlsStream {
        let s = _.inner.acceptConnection(peer_addr, now_ms)?;
        s.session.backend = TlsBackend.Openssl;
        return s;
    }
}

// ============================================================================
// Native TLS Backend (src/native_tls/*)
// ============================================================================

/// Platform native-TLS DoT stream (`native_tls::tls_stream::TlsStream`).
pub struct NativeTlsStream {
    inner: TlsStream;
    use_system_roots: bool = true;

    pub static fn init(peer_addr: DnsAddr, config: TlsConfig, now_ms: u64): NativeTlsStream {
        let s = NativeTlsStream {
            inner: TlsStream.init(peer_addr, config, now_ms),
            use_system_roots: true,
        };
        s.inner.session.backend = TlsBackend.NativeTls;
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn isEstablished(): bool { return _.inner.isEstablished(); }
    pub fn usesSystemRoots(): bool { return _.use_system_roots; }

    pub fn completeHandshake(*_, ver: TlsVersion, alpn: []const u8, spki: ([]const u8)?): ProtoErr!void {
        _.inner.completeHandshake(ver, alpn, spki, false)?;
        _.inner.session.backend = TlsBackend.NativeTls;
    }

    pub fn sendSerial(*_, alloc: std.mem.Allocator, msg: *const SerialMessage, now_ms: u64): ProtoErr!void {
        return _.inner.sendSerial(alloc, msg, now_ms);
    }

    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        return _.inner.pollWriteBytes(dst, now_ms);
    }

    pub fn feedReadBytes(*_, alloc: std.mem.Allocator, chunk: []const u8, now_ms: u64): ProtoErr!usize {
        return _.inner.feedReadBytes(alloc, chunk, now_ms);
    }

    pub fn popInbound(*_): SerialMessage? {
        return _.inner.popInbound();
    }
}

/// Platform native-TLS DoT client stream (`native_tls::tls_client_stream::TlsClientStream`).
pub struct NativeTlsClientStream {
    inner: TlsClientStream;

    pub static fn init(peer_addr: DnsAddr, config: TlsConfig, seed: u64, now_ms: u64): NativeTlsClientStream {
        let c = NativeTlsClientStream {
            inner: TlsClientStream.init(peer_addr, config, seed, now_ms),
        };
        c.inner.tls.session.backend = TlsBackend.NativeTls;
        return c;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn isEstablished(): bool { return _.inner.isEstablished(); }
    pub fn tlsMut(*_): *TlsStream { return _.inner.tlsMut(); }

    pub fn sendRequest(*_, alloc: std.mem.Allocator, req: *DnsRequest, now_ms: u64): ProtoErr!u16 {
        return _.inner.sendRequest(alloc, req, now_ms);
    }

    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        return _.inner.pollWriteBytes(dst, now_ms);
    }

    pub fn receiveBytes(
        *_,
        alloc: std.mem.Allocator,
        chunk: []const u8,
        now_ms: u64,
        out_responses: *ManagedVec<DnsMultiplexerSerialResponse>,
    ): ProtoErr!usize {
        return _.inner.receiveBytes(alloc, chunk, now_ms, out_responses);
    }
}
