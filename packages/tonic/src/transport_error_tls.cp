// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// Transport Error types, Certificate, Identity, ClientTlsConfig, ServerTlsConfig,
// TlsConnector, TlsAcceptor, and ALPN HTTP/2 TLS configuration.

import {
    bytesEqual,
    bytesEqualIgnoreAsciiCase,
} from "./metadata_encoding.cp";
import { Code, ConnectError, Status } from "./status.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_TLS_RING: bool = true;
const FEATURE_TLS_AWS_LC: bool = true;
const FEATURE_TLS_NATIVE_ROOTS: bool = true;
const FEATURE_TLS_WEBPKI_ROOTS: bool = true;

/// ALPN protocol identifier for HTTP/2 over TLS (`"h2"`).
pub const ALPN_H2: string = "h2";

/// ALPN protocol identifier for HTTP/1.1 (`"http/1.1"`).
pub const ALPN_HTTP11: string = "http/1.1";

/// Maximum inline byte capacity for a PEM/DER certificate or private key buffer.
pub const MAX_CERT_BUF_LEN: usize = 4096;

/// Maximum number of root CA certificates stored in a `ClientTlsConfig`.
pub const MAX_CA_CERTS: usize = 8;

/// Categories of errors produced by the tonic transport layer.
/// Mirrors `tonic::transport::error::Kind`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum TransportErrorKind {
    /// Generic underlying transport I/O failure.
    Transport,
    /// Malformed endpoint or origin URI.
    InvalidUri,
    /// Invalid HTTP `user-agent` header value.
    InvalidUserAgent,
    /// TLS configuration or certificate parsing error.
    TlsConfig,
    /// TCP or Unix domain socket connection error.
    Connection,
    /// Connection or request deadline timeout.
    Timeout,
    /// TLS or HTTP/2 handshake failure.
    Handshake,
    /// Server bind or listener accept error.
    Bind,
}

/// Error returned by tonic's transport layer (`Channel`, `Endpoint`, `Server`, TLS).
/// Mirrors `tonic::transport::Error`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TransportError {
    /// High-level error classification.
    pub err_kind: TransportErrorKind,
    /// Human-readable diagnostic message.
    pub msg_buf: [256]u8,
    pub msg_len: usize,
    /// Optional underlying source error message.
    pub has_source: bool,
    pub src_buf: [256]u8,
    pub src_len: usize,

    /// Creates a new `TransportError` with the specified `kind` and message.
    pub static fn new(k: TransportErrorKind, msg: string): TransportError {
        let mbuf: [256]u8 = [0; 256];
        let mlim = msg.len;
        if (mlim > 256) { mlim = 256; }
        let i: usize = 0;
        while (i < mlim) {
            mbuf[i] = msg[i];
            i += 1;
        }
        const sbuf: [256]u8 = [0; 256];
        return TransportError {
            err_kind: k,
            msg_buf: mbuf,
            msg_len: mlim,
            has_source: false,
            src_buf: sbuf,
            src_len: 0,
        };
    }

    /// Creates an invalid URI transport error.
    pub static fn fromInvalidUri(msg: string): TransportError {
        return TransportError.new(TransportErrorKind.InvalidUri, msg);
    }

    /// Creates an invalid user-agent transport error.
    pub static fn fromInvalidUserAgent(msg: string): TransportError {
        return TransportError.new(TransportErrorKind.InvalidUserAgent, msg);
    }

    /// Creates a TLS configuration error.
    pub static fn fromTlsConfig(msg: string): TransportError {
        return TransportError.new(TransportErrorKind.TlsConfig, msg);
    }

    /// Creates a connection failure error.
    pub static fn fromConnection(msg: string): TransportError {
        return TransportError.new(TransportErrorKind.Connection, msg);
    }

    /// Creates a timeout transport error.
    pub static fn fromTimeout(msg: string): TransportError {
        return TransportError.new(TransportErrorKind.Timeout, msg);
    }

    /// Creates a handshake failure error.
    pub static fn fromHandshake(msg: string): TransportError {
        return TransportError.new(TransportErrorKind.Handshake, msg);
    }

    /// Creates a server bind/accept error.
    pub static fn fromBind(msg: string): TransportError {
        return TransportError.new(TransportErrorKind.Bind, msg);
    }

    /// Attaches a source error string to this `TransportError`.
    pub fn withSource(*_, src: string) {
        let lim = src.len;
        if (lim > 256) { lim = 256; }
        let i: usize = 0;
        while (i < lim) {
            _.src_buf[i] = src[i];
            i += 1;
        }
        _.src_len = lim;
        _.has_source = true;
    }

    /// Returns the error kind.
    pub fn kind(): TransportErrorKind {
        return _.err_kind;
    }

    /// Returns the human-readable error message.
    pub fn message(): string {
        return _.msg_buf[0.._.msg_len];
    }

    /// Returns the underlying source error message if set.
    pub fn source(): string? {
        if (!_.has_source) {
            return null;
        }
        return _.src_buf[0.._.src_len];
    }

    /// Converts this `TransportError` into an appropriate gRPC `Status`.
    pub fn toStatus(): Status {
        if (_.err_kind == TransportErrorKind.Timeout) {
            return Status.deadlineExceeded(_.message());
        }
        if (_.err_kind == TransportErrorKind.Connection || _.err_kind == TransportErrorKind.Bind) {
            return Status.unavailable(_.message());
        }
        if (_.err_kind == TransportErrorKind.InvalidUri || _.err_kind == TransportErrorKind.InvalidUserAgent) {
            return Status.invalidArgument(_.message());
        }
        if (_.err_kind == TransportErrorKind.TlsConfig || _.err_kind == TransportErrorKind.Handshake) {
            return Status.unauthenticated(_.message());
        }
        return Status.internal(_.message());
    }

    /// Converts this `TransportError` into a `ConnectError`.
    pub fn toConnectError(): ConnectError {
        return ConnectError.new(_.message());
    }
}

/// Supported TLS protocol versions.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum TlsVersion {
    Tls12,
    Tls13,
}

/// ALPN negotiated application protocol.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum AlpnProtocol {
    H2,
    Http11,
    Unknown,

    /// Returns the wire ALPN protocol string.
    pub fn asStr(): string {
        if (_ == AlpnProtocol.H2) { return ALPN_H2; }
        if (_ == AlpnProtocol.Http11) { return ALPN_HTTP11; }
        return "";
    }

    /// Parses an ALPN protocol token from wire bytes.
    pub static fn fromBytes(b: []const u8): AlpnProtocol {
        if (bytesEqual(b, ALPN_H2)) { return AlpnProtocol.H2; }
        if (bytesEqual(b, ALPN_HTTP11)) { return AlpnProtocol.Http11; }
        return AlpnProtocol.Unknown;
    }
}

/// Represents a TLS X.509 certificate in PEM or DER encoding.
/// Mirrors `tonic::transport::Certificate`.
@[Clone, Debug]
pub struct Certificate {
    /// Encoded certificate bytes (PEM or DER).
    pub data: [4096]u8,
    pub len: usize,
    /// True if stored as PEM text; false if raw DER.
    pub is_pem: bool,

    /// Creates an empty invalid certificate placeholder.
    pub static fn empty(): Certificate {
        const buf: [4096]u8 = [0; 4096];
        return Certificate { data: buf, len: 0, is_pem: true };
    }

    /// Creates a new `Certificate` from PEM-encoded bytes.
    pub static fn fromPem(pem: []const u8): Certificate {
        let buf: [4096]u8 = [0; 4096];
        let lim = pem.len;
        if (lim > MAX_CERT_BUF_LEN) { lim = MAX_CERT_BUF_LEN; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = pem[i];
            i += 1;
        }
        return Certificate { data: buf, len: lim, is_pem: true };
    }

    /// Creates a new `Certificate` from DER-encoded bytes.
    pub static fn fromDer(der: []const u8): Certificate {
        let buf: [4096]u8 = [0; 4096];
        let lim = der.len;
        if (lim > MAX_CERT_BUF_LEN) { lim = MAX_CERT_BUF_LEN; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = der[i];
            i += 1;
        }
        return Certificate { data: buf, len: lim, is_pem: false };
    }

    /// Returns the raw certificate bytes.
    pub fn asBytes(): []const u8 {
        return _.data[0.._.len];
    }

    /// Returns true if the certificate buffer is non-empty and structurally valid.
    pub fn isValid(): bool {
        if (_.len == 0) {
            return false;
        }
        if (_.is_pem) {
            return hasPemHeader(_.data[0.._.len], "-----BEGIN ");
        }
        // DER X.509 certificates begin with ASN.1 SEQUENCE tag (0x30).
        return _.data[0] == 48;
    }

    /// Computes a 64-bit FNV-1a fingerprint of the certificate bytes.
    pub fn fingerprint(): u64 {
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < _.len) {
            h = (h ^ (_.data[i] as u64)) *% 1099511628211;
            i += 1;
        }
        return h;
    }
}

/// Checks whether `buf` contains the PEM header prefix `needle`.
pub fn hasPemHeader(buf: []const u8, needle: string): bool {
    if (buf.len < needle.len) {
        return false;
    }
    let i: usize = 0;
    while (i + needle.len <= buf.len) {
        if (bytesEqual(buf[i..(i + needle.len)], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Represents a TLS identity (X.509 certificate chain + private key in PEM format).
/// Mirrors `tonic::transport::Identity`.
@[Clone, Debug]
pub struct Identity {
    /// PEM-encoded certificate chain.
    pub cert: Certificate,
    /// PEM-encoded private key.
    pub key_data: [4096]u8,
    pub key_len: usize,

    /// Creates a new `Identity` from PEM-encoded certificate and private key bytes.
    pub static fn fromPem(cert_pem: []const u8, key_pem: []const u8): Identity {
        let kbuf: [4096]u8 = [0; 4096];
        let lim = key_pem.len;
        if (lim > MAX_CERT_BUF_LEN) { lim = MAX_CERT_BUF_LEN; }
        let i: usize = 0;
        while (i < lim) {
            kbuf[i] = key_pem[i];
            i += 1;
        }
        return Identity {
            cert: Certificate.fromPem(cert_pem),
            key_data: kbuf,
            key_len: lim,
        };
    }

    /// Returns the certificate bytes.
    pub fn certBytes(): []const u8 {
        return _.cert.asBytes();
    }

    /// Returns the private key bytes.
    pub fn keyBytes(): []const u8 {
        return _.key_data[0.._.key_len];
    }

    /// Validates that both certificate and private key are present and PEM-formatted.
    pub fn isValid(): bool {
        if (!_.cert.isValid()) {
            return false;
        }
        if (_.key_len == 0) {
            return false;
        }
        return hasPemHeader(_.key_data[0.._.key_len], "-----BEGIN ");
    }
}

/// Trait implemented by pluggable TLS cryptographic providers (`ring` / `aws-lc-rs`).
pub trait TlsCryptoProvider {
    /// Returns the name of this TLS cryptographic provider.
    fn providerName(): string;

    /// Returns true if TLS 1.3 is supported.
    fn supportsTls13(): bool;
}

/// Ring-backed TLS crypto provider marker (`@cfg(FEATURE_TLS_RING)`).
@cfg(FEATURE_TLS_RING)
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RingTlsProvider {
    pub enabled: bool,

    pub static fn new(): RingTlsProvider {
        return RingTlsProvider { enabled: true };
    }
}

@cfg(FEATURE_TLS_RING)
impl TlsCryptoProvider for RingTlsProvider {
    fn providerName(): string {
        return "rustls-ring";
    }

    fn supportsTls13(): bool {
        return true;
    }
}

/// AWS-LC-backed TLS crypto provider marker (`@cfg(FEATURE_TLS_AWS_LC)`).
@cfg(FEATURE_TLS_AWS_LC)
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct AwsLcTlsProvider {
    pub enabled: bool,

    pub static fn new(): AwsLcTlsProvider {
        return AwsLcTlsProvider { enabled: true };
    }
}

@cfg(FEATURE_TLS_AWS_LC)
impl TlsCryptoProvider for AwsLcTlsProvider {
    fn providerName(): string {
        return "rustls-aws-lc";
    }

    fn supportsTls13(): bool {
        return true;
    }
}

/// Configures TLS settings for a gRPC client (`tonic::transport::ClientTlsConfig`).
@[Clone, Debug]
pub struct ClientTlsConfig {
    /// SNI domain name to verify against the server certificate.
    pub domain_buf: [256]u8,
    pub domain_len: usize,
    /// Custom root CA certificates.
    pub ca_certs: [8]Certificate,
    pub ca_cert_count: usize,
    /// Optional client mTLS identity.
    pub has_identity: bool,
    pub client_identity: Identity,
    /// Whether to assume HTTP/2 even without ALPN negotiation.
    pub assume_http2_flag: bool,
    /// Whether to load system native root certificates.
    pub with_native_roots_flag: bool,
    /// Whether to load Mozilla WebPKI root certificates.
    pub with_webpki_roots_flag: bool,

    /// Creates a new default `ClientTlsConfig`.
    pub static fn new(): ClientTlsConfig {
        const dbuf: [256]u8 = [0; 256];
        let certs: [8]Certificate = [Certificate.empty(); 8];
        const empty: [0]u8 = [];
        return ClientTlsConfig {
            domain_buf: dbuf,
            domain_len: 0,
            ca_certs: certs,
            ca_cert_count: 0,
            has_identity: false,
            client_identity: Identity.fromPem(empty[0..0], empty[0..0]),
            assume_http2_flag: false,
            with_native_roots_flag: false,
            with_webpki_roots_flag: false,
        };
    }

    /// Sets the domain name against which to verify the server's TLS certificate.
    pub fn domainName(*_, name: string) {
        let lim = name.len;
        if (lim > 256) { lim = 256; }
        let i: usize = 0;
        while (i < lim) {
            _.domain_buf[i] = name[i];
            i += 1;
        }
        _.domain_len = lim;
    }

    /// Returns the configured SNI domain name, or `null` if unset.
    pub fn domain(): string? {
        if (_.domain_len == 0) {
            return null;
        }
        return _.domain_buf[0.._.domain_len];
    }

    /// Adds a custom CA certificate to the root trust store.
    pub fn caCertificate(*_, cert: Certificate): bool {
        if (_.ca_cert_count >= MAX_CA_CERTS) {
            return false;
        }
        _.ca_certs[_.ca_cert_count] = cert;
        _.ca_cert_count += 1;
        return true;
    }

    /// Configures a client certificate + key `Identity` for mutual TLS (mTLS).
    pub fn identity(*_, ident: Identity) {
        _.client_identity = ident;
        _.has_identity = true;
    }

    /// Sets whether to assume HTTP/2 without ALPN negotiation.
    pub fn assumeHttp2(*_, assume: bool) {
        _.assume_http2_flag = assume;
    }

    /// Enables platform native root certificates (`@cfg(FEATURE_TLS_NATIVE_ROOTS)`).
    @cfg(FEATURE_TLS_NATIVE_ROOTS)
    pub fn withNativeRoots(*_) {
        _.with_native_roots_flag = true;
    }

    /// Enables bundled WebPKI root certificates (`@cfg(FEATURE_TLS_WEBPKI_ROOTS)`).
    @cfg(FEATURE_TLS_WEBPKI_ROOTS)
    pub fn withWebpkiRoots(*_) {
        _.with_webpki_roots_flag = true;
    }

    /// Enables all compiled-in root certificate stores.
    pub fn withEnabledRoots(*_) {
        _.with_native_roots_flag = true;
        _.with_webpki_roots_flag = true;
    }

    /// Validates this `ClientTlsConfig` before establishing a TLS connection.
    pub fn validate(): TransportError? {
        if (_.ca_cert_count == 0 && !_.with_native_roots_flag && !_.with_webpki_roots_flag) {
            return TransportError.fromTlsConfig("No root CA certificates configured");
        }
        let i: usize = 0;
        while (i < _.ca_cert_count) {
            if (!_.ca_certs[i].isValid()) {
                return TransportError.fromTlsConfig("Invalid CA certificate in ClientTlsConfig");
            }
            i += 1;
        }
        if (_.has_identity && !_.client_identity.isValid()) {
            return TransportError.fromTlsConfig("Invalid client mTLS identity");
        }
        return null;
    }
}

/// Configures TLS settings for a gRPC server (`tonic::transport::ServerTlsConfig`).
@[Clone, Debug]
pub struct ServerTlsConfig {
    /// Server certificate + private key identity.
    pub has_identity: bool,
    pub server_identity: Identity,
    /// Optional client CA root for mutual TLS verification.
    pub has_client_ca: bool,
    pub client_ca_root_cert: Certificate,
    /// Whether client certificate authentication is optional.
    pub client_auth_optional_flag: bool,
    /// Whether TLS session keys should be logged via `SSLKEYLOGFILE`.
    pub use_key_log_flag: bool,

    /// Creates a new default `ServerTlsConfig`.
    pub static fn new(): ServerTlsConfig {
        const empty: [0]u8 = [];
        return ServerTlsConfig {
            has_identity: false,
            server_identity: Identity.fromPem(empty[0..0], empty[0..0]),
            has_client_ca: false,
            client_ca_root_cert: Certificate.empty(),
            client_auth_optional_flag: false,
            use_key_log_flag: false,
        };
    }

    /// Sets the server's TLS `Identity`.
    pub fn identity(*_, ident: Identity) {
        _.server_identity = ident;
        _.has_identity = true;
    }

    /// Sets a CA root certificate for verifying client certificates (mTLS).
    pub fn clientCaRoot(*_, cert: Certificate) {
        _.client_ca_root_cert = cert;
        _.has_client_ca = true;
    }

    /// Sets whether client certificate authentication is optional when `clientCaRoot` is set.
    pub fn clientAuthOptional(*_, optional: bool) {
        _.client_auth_optional_flag = optional;
    }

    /// Enables writing TLS key log entries for debugging.
    pub fn useKeyLog(*_) {
        _.use_key_log_flag = true;
    }

    /// Validates this `ServerTlsConfig` before starting the TLS acceptor.
    pub fn validate(): TransportError? {
        if (!_.has_identity || !_.server_identity.isValid()) {
            return TransportError.fromTlsConfig("ServerTlsConfig requires a valid server Identity");
        }
        if (_.has_client_ca && !_.client_ca_root_cert.isValid()) {
            return TransportError.fromTlsConfig("Invalid client CA root certificate");
        }
        return null;
    }
}

/// Negotiated TLS session metadata attached to a stream or connection.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TlsStreamInfo {
    pub version: TlsVersion,
    pub alpn: AlpnProtocol,
    pub peer_cert_count: usize,
    pub peer_cert_fingerprint: u64,
    pub handshake_complete: bool,

    /// Creates a completed HTTP/2 TLS 1.3 stream info record.
    pub static fn negotiatedH2(peer_certs: usize, fp: u64): TlsStreamInfo {
        return TlsStreamInfo {
            version: TlsVersion.Tls13,
            alpn: AlpnProtocol.H2,
            peer_cert_count: peer_certs,
            peer_cert_fingerprint: fp,
            handshake_complete: true,
        };
    }
}

/// Client-side TLS connector (`tonic::transport::channel::service::TlsConnector`).
@[Clone, Debug]
pub struct TlsConnector {
    pub config: ClientTlsConfig,
    pub alpn_h2: bool,

    /// Builds a `TlsConnector` from a validated `ClientTlsConfig`.
    pub static fn new(cfg: ClientTlsConfig): TlsConnector {
        return TlsConnector { config: cfg, alpn_h2: true };
    }

    /// Performs TLS configuration validation and returns negotiated `TlsStreamInfo` or error.
    pub fn verifyHandshake(sni_host: string): TlsStreamInfo? {
        if (_.config.validate() != null) {
            return null;
        }
        if (_.config.domain_len == 0 && sni_host.len == 0) {
            return null;
        }
        return TlsStreamInfo.negotiatedH2(_.config.ca_cert_count, 0);
    }
}

/// Server-side TLS acceptor (`tonic::transport::server::service::TlsAcceptor`).
@[Clone, Debug]
pub struct TlsAcceptor {
    pub config: ServerTlsConfig,
    pub require_h2_alpn: bool,

    /// Builds a `TlsAcceptor` from a `ServerTlsConfig`.
    pub static fn new(cfg: ServerTlsConfig): TlsAcceptor {
        return TlsAcceptor { config: cfg, require_h2_alpn: true };
    }

    /// Validates server TLS identity and returns accepted `TlsStreamInfo` or `null`.
    pub fn acceptHandshake(client_cert_fp: u64): TlsStreamInfo? {
        if (_.config.validate() != null) {
            return null;
        }
        if (_.config.has_client_ca && !_.config.client_auth_optional_flag && client_cert_fp == 0) {
            return null;
        }
        const cert_cnt: usize = if (client_cert_fp != 0) 1 else 0;
        return TlsStreamInfo.negotiatedH2(cert_cnt, client_cert_fp);
    }
}
