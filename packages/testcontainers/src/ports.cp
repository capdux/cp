// Container port definitions, host bindings, and Docker port spec parsing (src/core/ports.rs).

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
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

/// Transport protocol for an exposed container port.
pub enum PortProtocol: u8 {
    Tcp,
    Udp,
    Sctp,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Tcp => "tcp",
            .Udp => "udp",
            .Sctp => "sctp",
        };
    }

    pub static fn parse(s: []const u8): PortProtocol? {
        if (eqIgnoreCase(s, "tcp")) return .Tcp;
        if (eqIgnoreCase(s, "udp")) return .Udp;
        if (eqIgnoreCase(s, "sctp")) return .Sctp;
        return null;
    }
}

/// Exposed container port with protocol (mirrors `ContainerPort` in src/core/ports.rs).
pub struct ContainerPort {
    port: u16 = 0,
    protocol: PortProtocol = .Tcp,

    pub static fn tcp(port: u16): ContainerPort {
        return ContainerPort{ port: port, protocol: .Tcp };
    }

    pub static fn udp(port: u16): ContainerPort {
        return ContainerPort{ port: port, protocol: .Udp };
    }

    pub static fn sctp(port: u16): ContainerPort {
        return ContainerPort{ port: port, protocol: .Sctp };
    }

    pub fn asU16(): u16 {
        return _.port;
    }

    pub fn isTcp(): bool { return _.protocol == .Tcp; }
    pub fn isUdp(): bool { return _.protocol == .Udp; }
    pub fn isSctp(): bool { return _.protocol == .Sctp; }

    pub fn eql(other: ContainerPort): bool {
        return _.port == other.port && _.protocol == other.protocol;
    }

    /// Format as Docker port key, e.g. `"5432/tcp"` or `"53/udp"`.
    pub fn formatDockerKey(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{d}/{s}", .{ _.port, _.protocol.asStr() });
    }

    /// Parse a Docker port spec like `"8080"`, `"8080/tcp"`, `"53/udp"`, or `"9000/sctp"`.
    pub static fn parse(spec: []const u8): ContainerPort! {
        if (slash := std.mem.indexOfScalar(u8, spec, '/')) {
            const p = std.fmt.parseInt(u16, spec[0..slash], 10) catch return TcErr.InvalidPortSpec;
            const proto = PortProtocol.parse(spec[slash + 1 ..]) orelse return TcErr.InvalidPortSpec;
            return ContainerPort{ port: p, protocol: proto };
        }
        const p = std.fmt.parseInt(u16, spec, 10) catch return TcErr.InvalidPortSpec;
        return ContainerPort.tcp(p);
    }
}

/// Explicit host-to-container port mapping requested prior to container start.
pub struct PortMapping {
    host_port: u16 = 0,
    container_port: ContainerPort = ContainerPort.tcp(0),
    host_ip: ([]const u8)? = null,

    pub static fn init(host_port: u16, container_port: ContainerPort): PortMapping {
        return PortMapping{
            host_port: host_port,
            container_port: container_port,
            host_ip: null,
        };
    }

    pub static fn withIp(host_ip: []const u8, host_port: u16, container_port: ContainerPort): PortMapping {
        return PortMapping{
            host_port: host_port,
            container_port: container_port,
            host_ip: host_ip,
        };
    }

    pub fn formatCliFlag(alloc: std.mem.Allocator): ([]u8)! {
        if (ip := _.host_ip) {
            return std.fmt.allocPrint(alloc, "{s}:{d}:{d}/{s}", .{
                ip, _.host_port, _.container_port.port, _.container_port.protocol.asStr(),
            });
        }
        return std.fmt.allocPrint(alloc, "{d}:{d}/{s}", .{
            _.host_port, _.container_port.port, _.container_port.protocol.asStr(),
        });
    }
}

/// Address family of a host port binding returned by Docker inspect.
pub enum HostIpFamily: u8 {
    Ipv4,
    Ipv6,
}

/// Single host binding for a container port (e.g., `0.0.0.0:32768` or `[::]:32768`).
pub struct HostPortBinding {
    host_ip: []u8 = [],
    host_port: u16 = 0,
    family: HostIpFamily = .Ipv4,

    pub static fn init(alloc: std.mem.Allocator, host_ip: []const u8, host_port: u16): HostPortBinding! {
        const is_v6 = std.mem.indexOfScalar(u8, host_ip, ':') != null;
        return HostPortBinding{
            host_ip: dupeBytes(alloc, host_ip)?,
            host_port: host_port,
            family: if (is_v6) .Ipv6 else .Ipv4,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): HostPortBinding! {
        return HostPortBinding{
            host_ip: dupeBytes(alloc, _.host_ip)?,
            host_port: _.host_port,
            family: _.family,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.host_ip.len > 0) { freeBytes(alloc, _.host_ip); _.host_ip = []; }
    }
}

/// Entry mapping one `ContainerPort` to one or more `HostPortBinding`s.
pub struct PortBindingEntry {
    container_port: ContainerPort = ContainerPort.tcp(0),
    bindings: ManagedVec<HostPortBinding> = ManagedVec<HostPortBinding>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*b of _.bindings.items) b.deinit(alloc);
        _.bindings.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): PortBindingEntry! {
        let out = PortBindingEntry{
            container_port: _.container_port,
            bindings: ManagedVec<HostPortBinding>.init(alloc),
        };
        errdefer out.deinit(alloc);
        for (b of _.bindings.items) {
            out.bindings.push(b.clone(alloc)?)?;
        }
        return out;
    }
}

/// Collection of runtime port mappings for a started container (src/core/ports.rs `Ports`).
pub struct Ports {
    entries: ManagedVec<PortBindingEntry> = ManagedVec<PortBindingEntry>.init(std.heap.page_allocator),

    pub static fn init(): Ports {
        return Ports{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): Ports! {
        let out = Ports{ entries: ManagedVec<PortBindingEntry>.init(alloc) };
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            out.entries.push(e.clone(alloc)?)?;
        }
        return out;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Add a host binding for `container_port` (creating the entry if needed).
    pub fn addBinding(*_, alloc: std.mem.Allocator, container_port: ContainerPort, host_ip: []const u8, host_port: u16): !void {
        const binding = HostPortBinding.init(alloc, host_ip, host_port)?;
        errdefer {
            let b = binding;
            b.deinit(alloc);
        }
        for (*e of _.entries.items) {
            if (e.container_port.eql(container_port)) {
                if (e.bindings.buf.len == 0) e.bindings.alloc = alloc;
                e.bindings.push(binding)?;
                return;
            }
        }
        let entry = PortBindingEntry{
            container_port: container_port,
            bindings: ManagedVec<HostPortBinding>.init(alloc),
        };
        errdefer entry.deinit(alloc);
        entry.bindings.push(binding)?;
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(entry)?;
    }

    /// Return the first mapped IPv4 host port for `container_port`, or `null`.
    pub fn mapToHostPortIpv4(container_port: ContainerPort): u16? {
        for (e of _.entries.items) {
            if (e.container_port.eql(container_port)) {
                for (b of e.bindings.items) {
                    if (b.family == .Ipv4) return b.host_port;
                }
            }
        }
        return null;
    }

    /// Return the first mapped IPv6 host port for `container_port`, or `null`.
    pub fn mapToHostPortIpv6(container_port: ContainerPort): u16? {
        for (e of _.entries.items) {
            if (e.container_port.eql(container_port)) {
                for (b of e.bindings.items) {
                    if (b.family == .Ipv6) return b.host_port;
                }
            }
        }
        return null;
    }

    /// Return the first mapped host port (preferring IPv4, falling back to IPv6).
    pub fn mapToHostPort(container_port: ContainerPort): u16? {
        if (p4 := _.mapToHostPortIpv4(container_port)) return p4;
        return _.mapToHostPortIpv6(container_port);
    }

    /// Check whether `container_port` has at least one host binding.
    pub fn hasPort(container_port: ContainerPort): bool {
        return _.mapToHostPort(container_port) != null;
    }

    /// Serialize port bindings to a compact Docker-like JSON object string.
    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendByte('{')?;
        for (i of 0.._.entries.items.len) {
            if (i > 0) buf.appendByte(',')?;
            const e = _.entries.items[i];
            const key = e.container_port.formatDockerKey(alloc)?;
            defer freeBytes(alloc, key);
            buf.appendFmt("\"{s}\":[", .{key})?;
            for (j of 0..e.bindings.items.len) {
                if (j > 0) buf.appendByte(',')?;
                const b = e.bindings.items[j];
                buf.appendFmt("{{\"HostIp\":\"{s}\",\"HostPort\":\"{d}\"}}", .{
                    b.host_ip, b.host_port,
                })?;
            }
            buf.appendByte(']')?;
        }
        buf.appendByte('}')?;
        return buf.toOwnedSlice();
    }
}
