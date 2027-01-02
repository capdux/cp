// Docker daemon TLS certificate path resolution and PEM header validation.

const std = @import("std");
import { startsWith } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { TcErr } from "./error.cp";

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub enum DockerTlsMode: u8 {
    Disabled,
    ServerVerify,
    MutualTls,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Disabled => "disabled",
            .ServerVerify => "server_verify",
            .MutualTls => "mutual_tls",
        };
    }
}

/// Resolved Docker TLS certificate file paths (`ca.pem`, `cert.pem`, `key.pem`).
pub struct DockerTlsConfig {
    mode: DockerTlsMode = .Disabled,
    ca_cert_path: ([]u8)? = null,
    client_cert_path: ([]u8)? = null,
    client_key_path: ([]u8)? = null,

    pub static fn disabled(): DockerTlsConfig {
        return DockerTlsConfig{ mode: .Disabled };
    }

    /// Derive standard Docker client TLS paths from `DOCKER_CERT_PATH`.
    pub static fn fromCertDir(alloc: std.mem.Allocator, cert_dir: []const u8, mutual: bool): DockerTlsConfig! {
        if (cert_dir.len == 0) return TcErr.InvalidConfig;
        const trimmed = std.mem.trimEnd(u8, cert_dir, "/");
        let cfg = DockerTlsConfig{
            mode: if (mutual) .MutualTls else .ServerVerify,
        };
        errdefer cfg.deinit(alloc);
        cfg.ca_cert_path = std.fmt.allocPrint(alloc, "{s}/ca.pem", .{trimmed})?;
        if (mutual) {
            cfg.client_cert_path = std.fmt.allocPrint(alloc, "{s}/cert.pem", .{trimmed})?;
            cfg.client_key_path = std.fmt.allocPrint(alloc, "{s}/key.pem", .{trimmed})?;
        }
        return cfg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.ca_cert_path) freeBytes(alloc, p);
        if (p := _.client_cert_path) freeBytes(alloc, p);
        if (p := _.client_key_path) freeBytes(alloc, p);
    }

    pub fn isEnabled(): bool {
        return _.mode != .Disabled;
    }

    pub fn isMutual(): bool {
        return _.mode == .MutualTls;
    }

    /// Validate that a PEM text buffer contains a well-formed certificate block.
    pub static fn isValidPemCertificate(pem: []const u8): bool {
        const trimmed = std.mem.trim(u8, pem, " \t\r\n");
        return startsWith(trimmed, "-----BEGIN CERTIFICATE-----") &&
            std.mem.indexOf(u8, trimmed, "-----END CERTIFICATE-----") != null;
    }

    /// Validate that a PEM text buffer contains a well-formed private key block.
    pub static fn isValidPemPrivateKey(pem: []const u8): bool {
        const trimmed = std.mem.trim(u8, pem, " \t\r\n");
        const has_begin = startsWith(trimmed, "-----BEGIN PRIVATE KEY-----") ||
            startsWith(trimmed, "-----BEGIN RSA PRIVATE KEY-----") ||
            startsWith(trimmed, "-----BEGIN EC PRIVATE KEY-----");
        const has_end = std.mem.indexOf(u8, trimmed, "-----END ") != null;
        return has_begin && has_end;
    }
}
