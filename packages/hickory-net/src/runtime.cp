// Socket addresses, transport protocol enum, and runtime provider abstractions (src/runtime.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { DnsNetErr } from "./error.cp";

/// IPv4 address stored as 4 octets in network byte order.
pub struct Ipv4Addr {
    octets: [4]u8 = std.mem.zeroes([4]u8),

    pub static fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr{ octets: [a, b, c, d] };
    }

    pub static fn localhost(): Ipv4Addr { return Ipv4Addr.init(127, 0, 0, 1); }
    pub static fn unspecified(): Ipv4Addr { return Ipv4Addr.init(0, 0, 0, 0); }

    pub static fn parse(s: []const u8): Ipv4Addr! {
        let out: [4]u8 = std.mem.zeroes([4]u8);
        let idx: usize = 0;
        let pos: usize = 0;
        while (pos < s.len && idx < 4) {
            let end = pos;
            while (end < s.len && s[end] != '.') : (end += 1) {}
            const oct = std.fmt.parseInt(u8, s[pos..end], 10) catch return DnsNetErr.InvalidSocketAddr;
            out[idx] = oct;
            idx += 1;
            pos = if (end < s.len) end + 1 else s.len;
        }
        if (idx != 4 || pos < s.len) return DnsNetErr.InvalidSocketAddr;
        return Ipv4Addr{ octets: out };
    }

    pub fn eql(other: Ipv4Addr): bool {
        return _.octets[0] == other.octets[0] && _.octets[1] == other.octets[1] &&
            _.octets[2] == other.octets[2] && _.octets[3] == other.octets[3];
    }

    pub fn isMulticast(): bool { return (_.octets[0] & 0xf0) == 224; }
    pub fn isLoopback(): bool { return _.octets[0] == 127; }

    pub fn format(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}", .{
            _.octets[0], _.octets[1], _.octets[2], _.octets[3],
        });
    }
}

/// IPv6 address stored as 16 bytes in network byte order.
pub struct Ipv6Addr {
    bytes: [16]u8 = std.mem.zeroes([16]u8),

    pub static fn localhost(): Ipv6Addr {
        let b: [16]u8 = std.mem.zeroes([16]u8);
        b[15] = 1;
        return Ipv6Addr{ bytes: b };
    }

    pub static fn unspecified(): Ipv6Addr {
        return Ipv6Addr{};
    }

    /// Well-known mDNS IPv6 multicast group `ff02::fb`.
    pub static fn mdnsMulticast(): Ipv6Addr {
        let b: [16]u8 = std.mem.zeroes([16]u8);
        b[0] = 0xff;
        b[1] = 0x02;
        b[15] = 0xfb;
        return Ipv6Addr{ bytes: b };
    }

    pub fn eql(other: Ipv6Addr): bool {
        for (i of 0..16) {
            if (_.bytes[i] != other.bytes[i]) return false;
        }
        return true;
    }

    pub fn isMulticast(): bool { return _.bytes[0] == 0xff; }

    pub fn format(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}",
            .{
                _.bytes[0], _.bytes[1], _.bytes[2], _.bytes[3],
                _.bytes[4], _.bytes[5], _.bytes[6], _.bytes[7],
                _.bytes[8], _.bytes[9], _.bytes[10], _.bytes[11],
                _.bytes[12], _.bytes[13], _.bytes[14], _.bytes[15],
            },
        );
    }
}

pub enum IpAddrFamily: u8 {
    V4,
    V6,
}

pub struct SocketAddr {
    family: IpAddrFamily = .V4,
    v4: Ipv4Addr = Ipv4Addr.localhost(),
    v6: Ipv6Addr = Ipv6Addr.localhost(),
    port: u16 = 53,

    pub static fn initV4(ip: Ipv4Addr, port: u16): SocketAddr {
        return SocketAddr{ family: .V4, v4: ip, port: port };
    }

    pub static fn initV6(ip: Ipv6Addr, port: u16): SocketAddr {
        return SocketAddr{ family: .V6, v6: ip, port: port };
    }

    pub static fn parseV4(raw: []const u8): SocketAddr! {
        const colon = std.mem.lastIndexOfScalar(u8, raw, ':') orelse return DnsNetErr.InvalidSocketAddr;
        const ip = Ipv4Addr.parse(raw[0..colon])?;
        const port = std.fmt.parseInt(u16, raw[colon + 1 ..], 10) catch return DnsNetErr.InvalidSocketAddr;
        return SocketAddr.initV4(ip, port);
    }

    pub fn isIpv4(): bool { return _.family == .V4; }
    pub fn isIpv6(): bool { return _.family == .V6; }

    pub fn eql(other: SocketAddr): bool {
        if (_.family != other.family || _.port != other.port) return false;
        return if (_.family == .V4) _.v4.eql(other.v4) else _.v6.eql(other.v6);
    }

    pub fn format(alloc: std.mem.Allocator): ([]u8)! {
        if (_.family == .V4) {
            const ip_s = _.v4.format(alloc)?;
            defer { unsafe { alloc.free(ip_s); } }
            return std.fmt.allocPrint(alloc, "{s}:{d}", .{ ip_s, _.port });
        }
        const ip6_s = _.v6.format(alloc)?;
        defer { unsafe { alloc.free(ip6_s); } }
        return std.fmt.allocPrint(alloc, "[{s}]:{d}", .{ ip6_s, _.port });
    }
}

/// DNS transport protocol identifier supported by `hickory-net`.
pub enum DnsProtocol: u8 {
    Udp,
    Tcp,
    Tls,
    Https,
    Quic,
    H3,
    Mdns,

    pub fn defaultPort(): u16 {
        return switch (_) {
            .Udp, .Tcp => 53,
            .Tls, .Quic => 853,
            .Https, .H3 => 443,
            .Mdns => 5353,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Udp => "udp",
            .Tcp => "tcp",
            .Tls => "tls",
            .Https => "https",
            .Quic => "quic",
            .H3 => "h3",
            .Mdns => "mdns",
        };
    }

    pub fn isEncrypted(): bool {
        return _ == .Tls || _ == .Https || _ == .Quic || _ == .H3;
    }

    pub fn isDatagram(): bool {
        return _ == .Udp || _ == .Mdns;
    }
}

/// Deterministic clock & PRNG provider mirroring `RuntimeProvider` / `Time` in src/runtime.rs.
pub struct RuntimeContext {
    now_ms: u64 = 1_700_000_000_000,
    rng_state: u64 = 0x9e3779b97f4a7c15,
    spawned_tasks: u64 = 0,
    default_timeout_ms: u64 = 5000,

    pub static fn init(seed: u64, initial_ms: u64): RuntimeContext {
        return RuntimeContext{
            now_ms: initial_ms,
            rng_state: if (seed == 0) 0x9e3779b97f4a7c15 else seed,
        };
    }

    pub fn advanceMs(*_, delta_ms: u64) {
        _.now_ms += delta_ms;
    }

    pub fn currentTimeSecs(): u32 {
        return @truncate(_.now_ms / 1000);
    }

    /// SplitMix64 deterministic PRNG for DNS Query ID and ephemeral port randomization.
    pub fn nextU64(*_): u64 {
        _.rng_state +%= 0x9e3779b97f4a7c15;
        let z = _.rng_state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

    pub fn nextQueryId(*_): u16 {
        return @truncate(_.nextU64() & 0xffff);
    }

    pub fn nextEphemeralPort(*_): u16 {
        const span: u64 = 65535 - 1024;
        return @intCast(1024 + (_.nextU64() % span));
    }

    pub fn recordSpawn(*_) {
        _.spawned_tasks += 1;
    }
}
