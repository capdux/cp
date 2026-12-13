// Server address and ConsoleLayer/Server builder configuration (src/builder.rs).

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";

pub const DEFAULT_SERVER_IP: []const u8 = "127.0.0.1";
pub const DEFAULT_SERVER_PORT: u16 = 6669;
pub const DEFAULT_EVENT_BUFFER_CAPACITY: usize = 1024 * 100;
pub const DEFAULT_CLIENT_BUFFER_CAPACITY: usize = 1024;
pub const DEFAULT_PUBLISH_INTERVAL_MS: u64 = 1000;
pub const DEFAULT_RETENTION_MS: u64 = 6000;
pub const DEFAULT_POLL_DURATION_MAX_NS: u64 = 1_000_000_000;
pub const DEFAULT_SCHEDULED_DURATION_MAX_NS: u64 = 1_000_000_000;
pub const DEFAULT_FILTER_ENV_VAR: []const u8 = "RUST_LOG";

pub enum ServerAddrKind: u8 {
    IpV4,
    IpV6,
    Unix,
}

/// Bind address for the console gRPC server (IPv4, IPv6, or Unix domain socket).
pub struct ServerAddr {
    kind: ServerAddrKind = .IpV4,
    host: []const u8 = DEFAULT_SERVER_IP,
    port: u16 = DEFAULT_SERVER_PORT,
    unix_path: []const u8 = "",

    pub static fn defaultAddr(): ServerAddr {
        return ServerAddr{
            kind: .IpV4,
            host: DEFAULT_SERVER_IP,
            port: DEFAULT_SERVER_PORT,
        };
    }

    pub static fn tcpV4(host: []const u8, port: u16): ServerAddr {
        return ServerAddr{ kind: .IpV4, host: host, port: port };
    }

    pub static fn tcpV6(host: []const u8, port: u16): ServerAddr {
        return ServerAddr{ kind: .IpV6, host: host, port: port };
    }

    pub static fn unix(path: []const u8): ServerAddr {
        return ServerAddr{ kind: .Unix, host: "", port: 0, unix_path: path };
    }

    /// Parse a bind address string such as `"127.0.0.1:6669"`, `"[::1]:6669"`, or `"unix:/tmp/console.sock"`.
    pub static fn parse(raw: []const u8): ServerAddr? {
        if (startsWith(raw, "unix:")) {
            const p = raw[5..];
            if (p.len == 0) return null;
            return ServerAddr.unix(p);
        }
        if (raw.len > 2 && raw[0] == '[') {
            const close_idx = std.mem.indexOfScalar(u8, raw, ']') orelse return null;
            const host = raw[1..close_idx];
            if (close_idx + 2 >= raw.len || raw[close_idx + 1] != ':') return null;
            const port = std.fmt.parseInt(u16, raw[close_idx + 2 ..], 10) catch return null;
            return ServerAddr.tcpV6(host, port);
        }
        const colon = std.mem.lastIndexOfScalar(u8, raw, ':') orelse return null;
        const host = raw[0..colon];
        if (host.len == 0) return null;
        const port = std.fmt.parseInt(u16, raw[colon + 1 ..], 10) catch return null;
        return ServerAddr.tcpV4(host, port);
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return switch (_.kind) {
            .IpV4 => std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.host, _.port }),
            .IpV6 => std.fmt.allocPrint(alloc, "[{s}]:{d}", .{ _.host, _.port }),
            .Unix => std.fmt.allocPrint(alloc, "unix:{s}", .{_.unix_path}),
        };
    }
}

/// Fluent builder for configuring `ConsoleLayer` and its gRPC `Server` (src/builder.rs).
pub struct Builder {
    event_buffer_capacity: usize = DEFAULT_EVENT_BUFFER_CAPACITY,
    client_buffer_capacity: usize = DEFAULT_CLIENT_BUFFER_CAPACITY,
    publish_interval_ms: u64 = DEFAULT_PUBLISH_INTERVAL_MS,
    retention_ms: u64 = DEFAULT_RETENTION_MS,
    server_addr: ServerAddr = ServerAddr.defaultAddr(),
    recording_path: ([]const u8)? = null,
    filter_env_var: []const u8 = DEFAULT_FILTER_ENV_VAR,
    poll_duration_histogram_max_ns: u64 = DEFAULT_POLL_DURATION_MAX_NS,
    scheduled_duration_histogram_max_ns: u64 = DEFAULT_SCHEDULED_DURATION_MAX_NS,
    enable_self_trace: bool = false,
    enable_grpc_web: bool = false,

    pub static fn init(): Builder {
        return Builder{};
    }

    pub fn withEventBufferCapacity(*_, capacity: usize): *Builder {
        _.event_buffer_capacity = capacity;
        return _;
    }

    pub fn withClientBufferCapacity(*_, capacity: usize): *Builder {
        _.client_buffer_capacity = capacity;
        return _;
    }

    pub fn withPublishIntervalMs(*_, interval_ms: u64): *Builder {
        _.publish_interval_ms = interval_ms;
        return _;
    }

    pub fn withRetentionMs(*_, retention_ms: u64): *Builder {
        _.retention_ms = retention_ms;
        return _;
    }

    pub fn withServerAddr(*_, addr: ServerAddr): *Builder {
        _.server_addr = addr;
        return _;
    }

    pub fn withRecordingPath(*_, path: []const u8): *Builder {
        _.recording_path = path;
        return _;
    }

    pub fn withFilterEnvVar(*_, env_var: []const u8): *Builder {
        _.filter_env_var = env_var;
        return _;
    }

    pub fn withPollDurationHistogramMaxNs(*_, max_ns: u64): *Builder {
        _.poll_duration_histogram_max_ns = max_ns;
        return _;
    }

    pub fn withScheduledDurationHistogramMaxNs(*_, max_ns: u64): *Builder {
        _.scheduled_duration_histogram_max_ns = max_ns;
        return _;
    }

    pub fn withSelfTrace(*_, enabled: bool): *Builder {
        _.enable_self_trace = enabled;
        return _;
    }

    pub fn withGrpcWeb(*_, enabled: bool): *Builder {
        _.enable_grpc_web = enabled;
        return _;
    }

    /// Apply standard `TOKIO_CONSOLE_*` overrides from a key/value pair.
    pub fn applyEnvOverride(*_, key: []const u8, value: []const u8): bool {
        if (strEq(key, "TOKIO_CONSOLE_BIND")) {
            if (addr := ServerAddr.parse(value)) {
                _.server_addr = addr;
                return true;
            }
            return false;
        }
        if (strEq(key, "TOKIO_CONSOLE_RETENTION_SECS")) {
            const secs = std.fmt.parseInt(u64, value, 10) catch return false;
            _.retention_ms = secs * 1000;
            return true;
        }
        if (strEq(key, "TOKIO_CONSOLE_PUBLISH_INTERVAL_MS")) {
            const ms = std.fmt.parseInt(u64, value, 10) catch return false;
            _.publish_interval_ms = ms;
            return true;
        }
        if (strEq(key, "TOKIO_CONSOLE_RECORD_PATH")) {
            if (value.len > 0) {
                _.recording_path = value;
                return true;
            }
            return false;
        }
        if (strEq(key, "TOKIO_CONSOLE_ENABLE_GRPC_WEB")) {
            _.enable_grpc_web = strEq(value, "1") || strEq(value, "true");
            return true;
        }
        return false;
    }

    /// Validate that all configured limits and intervals are sane.
    pub fn validate(): bool {
        if (_.event_buffer_capacity == 0) return false;
        if (_.client_buffer_capacity == 0) return false;
        if (_.publish_interval_ms == 0) return false;
        if (_.poll_duration_histogram_max_ns == 0) return false;
        if (_.scheduled_duration_histogram_max_ns == 0) return false;
        return true;
    }
}
