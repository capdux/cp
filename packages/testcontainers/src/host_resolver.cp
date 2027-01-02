// Cross-platform Docker host resolution, runtime discovery, and DinD gateway detection (src/core/containers/host.rs).

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { DockerEndpoint, DockerEndpointScheme } from "./env_config.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Resolved host address for connecting to mapped container ports (src/core/containers/host.rs `Host`).
pub enum ResolvedHostKind: u8 {
    Domain,
    Ipv4,
    Ipv6,
}

pub struct ResolvedHost {
    kind: ResolvedHostKind = .Ipv4,
    value: []u8 = [],

    pub static fn localhost(alloc: std.mem.Allocator): ResolvedHost! {
        return ResolvedHost{ kind: .Ipv4, value: dupeBytes(alloc, "127.0.0.1")? };
    }

    pub static fn ipv4(alloc: std.mem.Allocator, addr: []const u8): ResolvedHost! {
        return ResolvedHost{ kind: .Ipv4, value: dupeBytes(alloc, addr)? };
    }

    pub static fn ipv6(alloc: std.mem.Allocator, addr: []const u8): ResolvedHost! {
        return ResolvedHost{ kind: .Ipv6, value: dupeBytes(alloc, addr)? };
    }

    pub static fn domain(alloc: std.mem.Allocator, name: []const u8): ResolvedHost! {
        return ResolvedHost{ kind: .Domain, value: dupeBytes(alloc, name)? };
    }

    /// Classify an arbitrary host string into Ipv4, Ipv6, or Domain.
    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): ResolvedHost! {
        if (raw.len == 0) return TcErr.InvalidConfig;
        if (std.mem.indexOfScalar(u8, raw, ':') != null) {
            return ResolvedHost.ipv6(alloc, raw);
        }
        if (isIpv4Literal(raw)) {
            return ResolvedHost.ipv4(alloc, raw);
        }
        return ResolvedHost.domain(alloc, raw);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) { freeBytes(alloc, _.value); _.value = []; }
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    /// Format `"host:port"` (wrapping IPv6 literals in `[...]`).
    pub fn formatAuthority(alloc: std.mem.Allocator, port: u16): ([]u8)! {
        if (_.kind == .Ipv6) {
            return std.fmt.allocPrint(alloc, "[{s}]:{d}", .{ _.value, port });
        }
        return std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.value, port });
    }
}

/// Detected container runtime flavor on the host machine.
pub enum ContainerRuntimeKind: u8 {
    DockerEngine,
    DockerDesktop,
    Podman,
    Colima,
    OrbStack,
    RancherDesktop,
    Lima,
    Unknown,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .DockerEngine => "docker-engine",
            .DockerDesktop => "docker-desktop",
            .Podman => "podman",
            .Colima => "colima",
            .OrbStack => "orbstack",
            .RancherDesktop => "rancher-desktop",
            .Lima => "lima",
            .Unknown => "unknown",
        };
    }
}

/// Candidate Docker socket endpoint evaluated during host discovery.
pub struct SocketCandidate {
    runtime: ContainerRuntimeKind = .DockerEngine,
    endpoint_uri: []u8 = [],
    priority: u8 = 100,

    pub static fn init(alloc: std.mem.Allocator, rt: ContainerRuntimeKind, uri: []const u8, prio: u8): SocketCandidate! {
        return SocketCandidate{
            runtime: rt,
            endpoint_uri: dupeBytes(alloc, uri)?,
            priority: prio,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.endpoint_uri.len > 0) { freeBytes(alloc, _.endpoint_uri); _.endpoint_uri = []; }
    }
}

/// Cross-platform Docker socket discovery and host IP resolver.
pub struct HostResolver {
    inside_container: bool = false,
    default_gateway_ip: ([]u8)? = null,
    host_override: ([]u8)? = null,

    pub static fn init(): HostResolver {
        return HostResolver{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (g := _.default_gateway_ip) { freeBytes(alloc, g); _.default_gateway_ip = null; }
        if (o := _.host_override) { freeBytes(alloc, o); _.host_override = null; }
    }

    pub fn setInsideContainer(*_, inside: bool): *HostResolver {
        _.inside_container = inside;
        return _;
    }

    pub fn setDefaultGateway(*_, alloc: std.mem.Allocator, ip: []const u8): !void {
        if (old := _.default_gateway_ip) freeBytes(alloc, old);
        _.default_gateway_ip = dupeBytes(alloc, ip)?;
    }

    pub fn setHostOverride(*_, alloc: std.mem.Allocator, host: []const u8): !void {
        if (old := _.host_override) freeBytes(alloc, old);
        _.host_override = dupeBytes(alloc, host)?;
    }

    /// Resolve the effective host for connecting to exposed container ports:
    /// 1. `TESTCONTAINERS_HOST_OVERRIDE` if set;
    /// 2. Remote TCP/HTTP/HTTPS Docker host if not local socket;
    /// 3. Docker-in-Docker default gateway IP if running inside a container;
    /// 4. Fallback to `127.0.0.1`.
    pub fn resolve(alloc: std.mem.Allocator, endpoint: DockerEndpoint): ResolvedHost! {
        if (ov := _.host_override) {
            if (ov.len > 0) return ResolvedHost.parse(alloc, ov);
        }
        if (!endpoint.isLocalSocket() && endpoint.host.len > 0) {
            return ResolvedHost.parse(alloc, endpoint.host);
        }
        if (_.inside_container) {
            if (gw := _.default_gateway_ip) {
                if (gw.len > 0) return ResolvedHost.parse(alloc, gw);
            }
        }
        return ResolvedHost.localhost(alloc);
    }

    /// Parse Linux `/proc/net/route` table text to extract the default route (`00000000`)
    /// IPv4 gateway address in dotted-quad notation (little-endian hex in `/proc/net/route`).
    pub static fn parseProcNetRouteGateway(alloc: std.mem.Allocator, route_text: []const u8): ([]u8)?! {
        let pos: usize = 0;
        let line_no: usize = 0;
        while (pos < route_text.len) {
            let end = pos;
            while (end < route_text.len && route_text[end] != '\n') : (end += 1) {}
            const line = std.mem.trim(u8, route_text[pos..end], " \t\r");
            pos = if (end < route_text.len) end + 1 else route_text.len;
            line_no += 1;
            if (line_no == 1 || line.len == 0) continue; // skip header

            // Fields: Iface Destination Gateway Flags ...
            let col: usize = 0;
            let dest_hex: []const u8 = "";
            let gw_hex: []const u8 = "";
            let p: usize = 0;
            while (p < line.len) {
                while (p < line.len && (line[p] == ' ' || line[p] == '\t')) : (p += 1) {}
                if (p >= line.len) break;
                const s = p;
                while (p < line.len && line[p] != ' ' && line[p] != '\t') : (p += 1) {}
                if (col == 1) dest_hex = line[s..p];
                if (col == 2) { gw_hex = line[s..p]; break; }
                col += 1;
            }
            if (strEq(dest_hex, "00000000") && gw_hex.len == 8) {
                const raw_u32 = std.fmt.parseInt(u32, gw_hex, 16) catch continue;
                const b0: u8 = @truncate(raw_u32 & 0xFF);
                const b1: u8 = @truncate((raw_u32 >> 8) & 0xFF);
                const b2: u8 = @truncate((raw_u32 >> 16) & 0xFF);
                const b3: u8 = @truncate((raw_u32 >> 24) & 0xFF);
                return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}", .{ b0, b1, b2, b3 })?;
            }
        }
        return null;
    }

    /// Build the ordered list of standard Unix socket candidates for a given `$HOME` and `$XDG_RUNTIME_DIR`.
    pub static fn defaultSocketCandidates(alloc: std.mem.Allocator, home_dir: []const u8, xdg_runtime: []const u8): ManagedVec<SocketCandidate>! {
        let out = ManagedVec<SocketCandidate>.init(alloc);
        errdefer {
            for (*c of out.items) c.deinit(alloc);
            out.deinit();
        }
        out.push(SocketCandidate.init(alloc, .DockerEngine, "unix:///var/run/docker.sock", 10)?)?;
        if (home_dir.len > 0) {
            const dd = std.fmt.allocPrint(alloc, "unix://{s}/.docker/run/docker.sock", .{home_dir})?;
            defer freeBytes(alloc, dd);
            out.push(SocketCandidate.init(alloc, .DockerDesktop, dd, 20)?)?;

            const orb = std.fmt.allocPrint(alloc, "unix://{s}/.orbstack/run/docker.sock", .{home_dir})?;
            defer freeBytes(alloc, orb);
            out.push(SocketCandidate.init(alloc, .OrbStack, orb, 30)?)?;

            const colima = std.fmt.allocPrint(alloc, "unix://{s}/.colima/default/docker.sock", .{home_dir})?;
            defer freeBytes(alloc, colima);
            out.push(SocketCandidate.init(alloc, .Colima, colima, 40)?)?;

            const rd = std.fmt.allocPrint(alloc, "unix://{s}/.rd/docker.sock", .{home_dir})?;
            defer freeBytes(alloc, rd);
            out.push(SocketCandidate.init(alloc, .RancherDesktop, rd, 50)?)?;
        }
        if (xdg_runtime.len > 0) {
            const pod = std.fmt.allocPrint(alloc, "unix://{s}/podman/podman.sock", .{xdg_runtime})?;
            defer freeBytes(alloc, pod);
            out.push(SocketCandidate.init(alloc, .Podman, pod, 60)?)?;
        }
        return out;
    }
}

fn isIpv4Literal(s: []const u8): bool {
    let dots: usize = 0;
    let part_len: usize = 0;
    let val: u32 = 0;
    for (c of s) {
        if (c == '.') {
            if (part_len == 0 || val > 255) return false;
            dots += 1;
            part_len = 0;
            val = 0;
        } else if (c >= '0' && c <= '9') {
            val = val * 10 + @as(u32, c - '0');
            part_len += 1;
            if (part_len > 3) return false;
        } else {
            return false;
        }
    }
    return dots == 3 && part_len > 0 && val <= 255;
}
