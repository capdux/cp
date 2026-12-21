// BuildKit standalone `buildkitd` remote daemon driver.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/driver/buildkitd.rs`.

const std = @import("std");
import { GrpcError } from "./error.cp";
import { BuildkitChannel, ChannelEndpointKind, BuildkitControlClient } from "./client.cp";
import { DriverKind, DefinitionSolveRequest } from "./driver_types.cp";

pub const DEFAULT_BUILDKITD_UNIX_SOCKET: []const u8 = "unix:///run/buildkit/buildkitd.sock";
pub const DEFAULT_BUILDKITD_TCP_ADDR: []const u8 = "tcp://127.0.0.1:1234";

/// TLS client configuration for connecting to a TLS-enabled `buildkitd` server.
pub struct BuildkitdTlsConfig {
    pub ca_cert_path: ([]const u8)? = null,
    pub client_cert_path: ([]const u8)? = null,
    pub client_key_path: ([]const u8)? = null,
    pub server_name: ([]const u8)? = null,
}

/// Standalone `buildkitd` gRPC driver (`remote` driver).
pub struct BuildkitDaemonDriver {
    pub endpoint_uri: []u8,
    pub endpoint_kind: ChannelEndpointKind,
    pub timeout_secs: u64,
    pub tls: BuildkitdTlsConfig?,

    /// Parse a `buildkitd` endpoint URI (`unix://...`, `tcp://...`, `http://...`, `https://...`).
    pub static fn init(alloc: std.mem.Allocator, uri: []const u8): !BuildkitDaemonResult {
        let kind = ChannelEndpointKind.Tcp;
        if (std.mem.startsWith(u8, uri, "unix://")) {
            kind = ChannelEndpointKind.UnixSocket;
        } else if (std.mem.startsWith(u8, uri, "tcp://") ||
            std.mem.startsWith(u8, uri, "http://") ||
            std.mem.startsWith(u8, uri, "https://"))
        {
            kind = ChannelEndpointKind.Tcp;
        } else {
            return BuildkitDaemonResult {
                ok: false,
                driver: BuildkitDaemonDriver {
                    endpoint_uri: [],
                    endpoint_kind: ChannelEndpointKind.Tcp,
                    timeout_secs: 300,
                    tls: null,
                },
                err: GrpcError.invalidConfig("unsupported buildkitd URI scheme"),
            };
        }

        return BuildkitDaemonResult {
            ok: true,
            driver: BuildkitDaemonDriver {
                endpoint_uri: try unsafe { alloc.dupe(u8, uri) },
                endpoint_kind: kind,
                timeout_secs: 300,
                tls: null,
            },
            err: GrpcError.ok(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.endpoint_uri.len > 0) {
            unsafe { alloc.free(_.endpoint_uri); }
            _.endpoint_uri = [];
        }
    }

    pub fn setTls(*_, tls: BuildkitdTlsConfig) {
        _.tls = tls;
    }

    pub fn setTimeoutSecs(*_, secs: u64) {
        _.timeout_secs = secs;
    }

    pub fn driverKind(): DriverKind {
        return DriverKind.BuildkitDaemon;
    }

    pub fn controlClientAlloc(alloc: std.mem.Allocator): !BuildkitControlClient {
        let ch = try BuildkitChannel.init(alloc, _.endpoint_kind, _.endpoint_uri);
        ch.timeout_secs = _.timeout_secs;
        return BuildkitControlClient.init(ch);
    }

    pub fn validateSolveRequest(req: *const DefinitionSolveRequest): GrpcError {
        return req.validate();
    }
}

/// Result of constructing a `BuildkitDaemonDriver`.
pub struct BuildkitDaemonResult {
    pub ok: bool,
    pub driver: BuildkitDaemonDriver,
    pub err: GrpcError,
}
