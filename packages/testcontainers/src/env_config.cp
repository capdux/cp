// Testcontainers environment configuration, properties file parser, and Docker host endpoint (src/core/env/*.rs, endpoint.rs).

const std = @import("std");
import { strEq, startsWith, eqIgnoreCase } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub const DEFAULT_DOCKER_HOST: []const u8 = "unix:///var/run/docker.sock";
pub const DEFAULT_STARTUP_TIMEOUT_MS: u64 = 60_000;

/// Lifecycle command controlling whether containers are removed on drop.
pub enum ContainerDropCommand: u8 {
    Remove,
    Keep,

    pub fn asStr(): []const u8 {
        return switch (_) { .Remove => "remove", .Keep => "keep" };
    }

    pub static fn parse(s: []const u8): ContainerDropCommand? {
        if (eqIgnoreCase(s, "remove")) return .Remove;
        if (eqIgnoreCase(s, "keep")) return .Keep;
        return null;
    }
}

/// Parsed Docker daemon endpoint scheme (src/core/endpoint.rs).
pub enum DockerEndpointScheme: u8 {
    Unix,
    Tcp,
    Http,
    Https,
    NamedPipe,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Unix => "unix",
            .Tcp => "tcp",
            .Http => "http",
            .Https => "https",
            .NamedPipe => "npipe",
        };
    }
}

/// Parsed Docker daemon connection endpoint.
pub struct DockerEndpoint {
    scheme: DockerEndpointScheme = .Unix,
    host: []u8 = [],
    port: u16 = 0,
    path: []u8 = [],

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): DockerEndpoint! {
        if (startsWith(raw, "unix://")) {
            const p = raw[7..];
            if (p.len == 0) return TcErr.InvalidConfig;
            return DockerEndpoint{
                scheme: .Unix,
                path: dupeBytes(alloc, p)?,
            };
        }
        if (startsWith(raw, "npipe://")) {
            const p = raw[8..];
            if (p.len == 0) return TcErr.InvalidConfig;
            return DockerEndpoint{
                scheme: .NamedPipe,
                path: dupeBytes(alloc, p)?,
            };
        }
        let scheme: DockerEndpointScheme = .Tcp;
        let rest: []const u8 = raw;
        let default_port: u16 = 2375;
        if (startsWith(raw, "tcp://")) {
            scheme = .Tcp;
            rest = raw[6..];
            default_port = 2375;
        } else if (startsWith(raw, "http://")) {
            scheme = .Http;
            rest = raw[7..];
            default_port = 2375;
        } else if (startsWith(raw, "https://")) {
            scheme = .Https;
            rest = raw[8..];
            default_port = 2376;
        } else {
            return TcErr.InvalidConfig;
        }

        // Split optional path
        let hostport = rest;
        let path_part: []const u8 = "";
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            hostport = rest[0..slash];
            path_part = rest[slash..];
        }
        if (hostport.len == 0) return TcErr.InvalidConfig;

        let host_slice = hostport;
        let port: u16 = default_port;
        if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            host_slice = hostport[0..colon];
            port = std.fmt.parseInt(u16, hostport[colon + 1 ..], 10) catch return TcErr.InvalidConfig;
        }

        const host_dup = dupeBytes(alloc, host_slice)?;
        errdefer freeBytes(alloc, host_dup);
        let path_dup: []u8 = [];
        if (path_part.len > 0) { path_dup = dupeBytes(alloc, path_part)?; }
        return DockerEndpoint{
            scheme: scheme,
            host: host_dup,
            port: port,
            path: path_dup,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.host.len > 0) { freeBytes(alloc, _.host); _.host = []; }
        if (_.path.len > 0) { freeBytes(alloc, _.path); _.path = []; }
    }

    pub fn isLocalSocket(): bool {
        return _.scheme == .Unix || _.scheme == .NamedPipe;
    }

    pub fn isTls(): bool {
        return _.scheme == .Https;
    }

    /// Derive the default container-reachable host IP/name for this endpoint.
    pub fn defaultContainerHost(): []const u8 {
        if (_.isLocalSocket()) return "127.0.0.1";
        if (_.host.len > 0) return _.host;
        return "127.0.0.1";
    }
}

/// Key-value property entry parsed from `~/.testcontainers.properties`.
pub struct PropertyEntry {
    key: []u8 = [],
    value: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) { freeBytes(alloc, _.key); _.key = []; }
        if (_.value.len > 0) { freeBytes(alloc, _.value); _.value = []; }
    }
}

/// Resolved Testcontainers runtime configuration (src/core/env/config.rs `Config`).
pub struct TcConfig {
    docker_host: []u8 = [],
    tls_verify: bool = false,
    cert_path: ([]u8)? = null,
    command: ContainerDropCommand = .Remove,
    ryuk_disabled: bool = false,
    ryuk_privileged: bool = false,
    hub_image_name_prefix: ([]u8)? = null,
    host_override: ([]u8)? = null,
    properties: ManagedVec<PropertyEntry> = ManagedVec<PropertyEntry>.init(std.heap.page_allocator),

    pub static fn defaultConfig(alloc: std.mem.Allocator): TcConfig! {
        return TcConfig{
            docker_host: dupeBytes(alloc, DEFAULT_DOCKER_HOST)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.docker_host.len > 0) { freeBytes(alloc, _.docker_host); _.docker_host = []; }
        if (cp := _.cert_path) { freeBytes(alloc, cp); _.cert_path = null; }
        if (pfx := _.hub_image_name_prefix) { freeBytes(alloc, pfx); _.hub_image_name_prefix = null; }
        if (ho := _.host_override) { freeBytes(alloc, ho); _.host_override = null; }
        for (*p of _.properties.items) p.deinit(alloc);
        _.properties.deinit();
    }

    /// Parse Java `.properties` content (`key=value`, `#` and `!` comments).
    pub fn loadPropertiesText(*_, alloc: std.mem.Allocator, content: []const u8): !void {
        let pos: usize = 0;
        while (pos < content.len) {
            let end = pos;
            while (end < content.len && content[end] != '\n') : (end += 1) {}
            const raw_line = std.mem.trim(u8, content[pos..end], " \t\r");
            pos = if (end < content.len) end + 1 else content.len;
            if (raw_line.len == 0 || raw_line[0] == '#' || raw_line[0] == '!') continue;

            if (eq := std.mem.indexOfScalar(u8, raw_line, '=')) {
                const k = std.mem.trim(u8, raw_line[0..eq], " \t");
                const v = std.mem.trim(u8, raw_line[eq + 1 ..], " \t");
                if (k.len == 0) continue;
                _.applyKeyValue(alloc, k, v)?;
            }
        }
    }

    /// Apply a single configuration key/value (supporting both `.properties` keys and env var names).
    pub fn applyKeyValue(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        const k_dup = dupeBytes(alloc, key)?;
        errdefer freeBytes(alloc, k_dup);
        const v_dup = dupeBytes(alloc, value)?;
        errdefer freeBytes(alloc, v_dup);
        if (_.properties.buf.len == 0) _.properties.alloc = alloc;
        _.properties.push(PropertyEntry{ key: k_dup, value: v_dup })?;

        if (strEq(key, "docker.host") || strEq(key, "DOCKER_HOST")) {
            freeBytes(alloc, _.docker_host);
            _.docker_host = dupeBytes(alloc, value)?;
        } else if (strEq(key, "docker.tls.verify") || strEq(key, "DOCKER_TLS_VERIFY")) {
            _.tls_verify = strEq(value, "1") || eqIgnoreCase(value, "true");
        } else if (strEq(key, "docker.cert.path") || strEq(key, "DOCKER_CERT_PATH")) {
            if (old := _.cert_path) freeBytes(alloc, old);
            _.cert_path = dupeBytes(alloc, value)?;
        } else if (strEq(key, "TESTCONTAINERS_COMMAND")) {
            if (cmd := ContainerDropCommand.parse(value)) _.command = cmd;
        } else if (strEq(key, "TESTCONTAINERS_RYUK_DISABLED") || strEq(key, "ryuk.disabled")) {
            _.ryuk_disabled = strEq(value, "1") || eqIgnoreCase(value, "true");
        } else if (strEq(key, "TESTCONTAINERS_RYUK_CONTAINER_PRIVILEGED")) {
            _.ryuk_privileged = strEq(value, "1") || eqIgnoreCase(value, "true");
        } else if (strEq(key, "hub.image.name.prefix") || strEq(key, "TESTCONTAINERS_HUB_IMAGE_NAME_PREFIX")) {
            if (old := _.hub_image_name_prefix) freeBytes(alloc, old);
            _.hub_image_name_prefix = dupeBytes(alloc, value)?;
        } else if (strEq(key, "TESTCONTAINERS_HOST_OVERRIDE")) {
            if (old := _.host_override) freeBytes(alloc, old);
            _.host_override = dupeBytes(alloc, value)?;
        }
    }

    pub fn getProperty(key: []const u8): ([]const u8)? {
        let idx = _.properties.items.len;
        while (idx > 0) {
            idx -= 1;
            if (strEq(_.properties.items[idx].key, key)) {
                return _.properties.items[idx].value;
            }
        }
        return null;
    }

    pub fn resolveEndpoint(alloc: std.mem.Allocator): DockerEndpoint! {
        return DockerEndpoint.parse(alloc, _.docker_host);
    }

    /// Apply configured `hub_image_name_prefix` to an unqualified Docker Hub image name.
    pub fn applyImagePrefix(alloc: std.mem.Allocator, image_name: []const u8): ([]u8)! {
        if (pfx := _.hub_image_name_prefix) {
            if (pfx.len > 0 && !startsWith(image_name, pfx)) {
                return std.fmt.allocPrint(alloc, "{s}{s}", .{ pfx, image_name });
            }
        }
        return dupeBytes(alloc, image_name);
    }
}
