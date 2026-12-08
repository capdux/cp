// packages/tiny-http/src/ssl.cp — TLS/SSL configuration and backend abstractions (OpenSSL / Rustls)

const std = @import("std");
import { TinyHttpError } from "./common.cp";

/// TLS backend selection matching `tiny_http` feature flags (`ssl-openssl` / `ssl-rustls`).
pub enum SslBackend {
    None,
    OpenSsl,
    Rustls,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .OpenSsl => "openssl",
            .Rustls => "rustls",
        };
    }
}

/// Minimum/maximum supported TLS protocol versions.
pub enum TlsVersion {
    Tls12,
    Tls13,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Tls12 => "TLSv1.2",
            .Tls13 => "TLSv1.3",
        };
    }
}

/// TLS server configuration matching `tiny_http::SslConfig`.
pub struct SslConfig {
    pub certificate_pem: []const u8 = "";
    pub private_key_pem: []const u8 = "";
    pub ca_chain_pem: ([]const u8)? = null;
    pub backend: SslBackend = SslBackend.Rustls;
    pub min_version: TlsVersion = TlsVersion.Tls12;
    pub max_version: TlsVersion = TlsVersion.Tls13;
    pub require_client_cert: bool = false;

    pub static fn init(cert_pem: []const u8, key_pem: []const u8): SslConfig {
        return SslConfig {
            certificate_pem: cert_pem,
            private_key_pem: key_pem,
            ca_chain_pem: null,
            backend: SslBackend.Rustls,
            min_version: TlsVersion.Tls12,
            max_version: TlsVersion.Tls13,
            require_client_cert: false,
        };
    }

    pub fn withBackend(backend: SslBackend): SslConfig {
        return SslConfig {
            certificate_pem: _.certificate_pem,
            private_key_pem: _.private_key_pem,
            ca_chain_pem: _.ca_chain_pem,
            backend: backend,
            min_version: _.min_version,
            max_version: _.max_version,
            require_client_cert: _.require_client_cert,
        };
    }

    pub fn withCaChain(ca_pem: []const u8): SslConfig {
        return SslConfig {
            certificate_pem: _.certificate_pem,
            private_key_pem: _.private_key_pem,
            ca_chain_pem: ca_pem,
            backend: _.backend,
            min_version: _.min_version,
            max_version: _.max_version,
            require_client_cert: _.require_client_cert,
        };
    }

    pub fn withClientAuth(require: bool): SslConfig {
        return SslConfig {
            certificate_pem: _.certificate_pem,
            private_key_pem: _.private_key_pem,
            ca_chain_pem: _.ca_chain_pem,
            backend: _.backend,
            min_version: _.min_version,
            max_version: _.max_version,
            require_client_cert: require,
        };
    }

    /// Validate that certificate and private key PEM blocks are present and well-framed.
    pub fn validate(): !void {
        if (_.certificate_pem.len == 0 or _.private_key_pem.len == 0) {
            return TinyHttpError.SslConfigInvalid;
        }
        if (std.mem.indexOf(u8, _.certificate_pem, "-----BEGIN CERTIFICATE-----") == null) {
            return TinyHttpError.SslConfigInvalid;
        }
        const has_key = std.mem.indexOf(u8, _.private_key_pem, "PRIVATE KEY-----") != null;
        if (!has_key) {
            return TinyHttpError.SslConfigInvalid;
        }
    }
}

/// Runtime SSL context storing validated TLS configuration for HTTPS servers.
pub struct SslContext {
    pub config: SslConfig;
    pub active: bool = false;

    pub static fn init(cfg: SslConfig): !SslContext {
        try cfg.validate();
        return SslContext { config: cfg, active: true };
    }

    pub fn isSecure(): bool {
        return _.active and _.config.backend != SslBackend.None;
    }

    pub fn backendName(): []const u8 {
        return _.config.backend.asStr();
    }
}
