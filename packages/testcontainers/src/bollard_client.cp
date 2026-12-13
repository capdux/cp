// Docker client factory, API version negotiator, and connection settings (src/core/client/bollard_client.rs, factory.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { TcConfig, DockerEndpoint } from "./env_config.cp";
import { DockerTlsConfig } from "./tls_config.cp";
import { DockerClient } from "./client.cp";

pub const MIN_SUPPORTED_API_MAJOR: u16 = 1;
pub const MIN_SUPPORTED_API_MINOR: u16 = 24;
pub const DEFAULT_API_MAJOR: u16 = 1;
pub const DEFAULT_API_MINOR: u16 = 44;

/// Parsed Docker Engine API version (`major.minor`, e.g. `1.44`).
pub struct DockerApiVersion {
    major: u16 = DEFAULT_API_MAJOR,
    minor: u16 = DEFAULT_API_MINOR,

    pub static fn parse(raw: []const u8): DockerApiVersion! {
        const s = if (raw.len > 0 && (raw[0] == 'v' || raw[0] == 'V')) raw[1..] else raw;
        const dot = std.mem.indexOfScalar(u8, s, '.') orelse return TcErr.InvalidConfig;
        const maj = std.fmt.parseInt(u16, s[0..dot], 10) catch return TcErr.InvalidConfig;
        const min = std.fmt.parseInt(u16, s[dot + 1 ..], 10) catch return TcErr.InvalidConfig;
        return DockerApiVersion{ major: maj, minor: min };
    }

    pub fn isAtLeast(maj: u16, min: u16): bool {
        if (_.major != maj) return _.major > maj;
        return _.minor >= min;
    }

    pub fn supportsMountTmpfsOptions(): bool {
        return _.isAtLeast(1, 30);
    }

    pub fn supportsCgroupnsMode(): bool {
        return _.isAtLeast(1, 41);
    }

    pub fn supportsHealthStartInterval(): bool {
        return _.isAtLeast(1, 44);
    }

    pub fn formatTag(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "v{d}.{d}", .{ _.major, _.minor });
    }
}

/// Negotiates the highest mutually supported Docker API version between client and daemon.
pub fn negotiateApiVersion(client_max: DockerApiVersion, daemon_max: DockerApiVersion, daemon_min: DockerApiVersion): DockerApiVersion! {
    let chosen = client_max;
    if (daemon_max.major < chosen.major || (daemon_max.major == chosen.major && daemon_max.minor < chosen.minor)) {
        chosen = daemon_max;
    }
    if (!chosen.isAtLeast(daemon_min.major, daemon_min.minor)) {
        return TcErr.ClientError;
    }
    if (!chosen.isAtLeast(MIN_SUPPORTED_API_MAJOR, MIN_SUPPORTED_API_MINOR)) {
        return TcErr.ClientError;
    }
    return chosen;
}

/// Connection settings resolved by `ClientFactory` for connecting to a Docker daemon.
pub struct DockerConnectionInfo {
    endpoint: DockerEndpoint = DockerEndpoint{},
    tls: DockerTlsConfig = DockerTlsConfig.disabled(),
    api_version: DockerApiVersion = DockerApiVersion{},
    connect_timeout_ms: u64 = 10_000,
    request_timeout_ms: u64 = 120_000,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.endpoint.deinit(alloc);
        _.tls.deinit(alloc);
    }

    pub fn isSecure(): bool {
        return _.endpoint.isTls() || _.tls.isEnabled();
    }
}

/// Factory constructing configured `DockerClient` and `DockerConnectionInfo` instances
/// from `TcConfig` (mirrors `src/core/client/factory.rs`).
pub struct ClientFactory {
    connect_timeout_ms: u64 = 10_000,
    request_timeout_ms: u64 = 120_000,
    api_version: DockerApiVersion = DockerApiVersion{},

    pub static fn init(): ClientFactory {
        return ClientFactory{};
    }

    pub fn withConnectTimeoutMs(*_, ms: u64): *ClientFactory { _.connect_timeout_ms = ms; return _; }
    pub fn withRequestTimeoutMs(*_, ms: u64): *ClientFactory { _.request_timeout_ms = ms; return _; }
    pub fn withApiVersion(*_, ver: DockerApiVersion): *ClientFactory { _.api_version = ver; return _; }

    pub fn resolveConnection(alloc: std.mem.Allocator, cfg: *const TcConfig): DockerConnectionInfo! {
        let ep = cfg.resolveEndpoint(alloc)?;
        errdefer ep.deinit(alloc);
        let tls = DockerTlsConfig.disabled();
        if (cfg.tls_verify) {
            if (cp := cfg.cert_path) {
                tls = DockerTlsConfig.fromCertDir(alloc, cp, true)?;
            }
        }
        return DockerConnectionInfo{
            endpoint: ep,
            tls: tls,
            api_version: _.api_version,
            connect_timeout_ms: _.connect_timeout_ms,
            request_timeout_ms: _.request_timeout_ms,
        };
    }

    pub fn createClient(alloc: std.mem.Allocator, session_id: []const u8): DockerClient! {
        let cfg = TcConfig.defaultConfig(alloc)?;
        errdefer cfg.deinit(alloc);
        return DockerClient.init(alloc, cfg, session_id);
    }
}
