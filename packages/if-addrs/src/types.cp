// Core interface data types (`IfOperStatus`, `MacAddr`, `Ifv4Addr`, `Ifv6Addr`, `IfAddr`, `Interface`, `IfChangeType`).
// Ported 1:1 from crates.io/if-addrs@0.16.0 src/lib.rs.

import {
    AddressFamily,
    Ipv4Addr,
    Ipv6Addr,
    SocketAddress,
} from "../../../lib/net/address.cp";

const std = @import("std");

/// Standard POSIX / Linux `<net/if.h>` interface flags.
pub const IFF_UP: u32 = 0x1;
pub const IFF_BROADCAST: u32 = 0x2;
pub const IFF_DEBUG: u32 = 0x4;
pub const IFF_LOOPBACK: u32 = 0x8;
pub const IFF_POINTOPOINT: u32 = 0x10;
pub const IFF_NOTRAILERS: u32 = 0x20;
pub const IFF_RUNNING: u32 = 0x40;
pub const IFF_NOARP: u32 = 0x80;
pub const IFF_PROMISC: u32 = 0x100;
pub const IFF_ALLMULTI: u32 = 0x200;
pub const IFF_MULTICAST: u32 = 0x1000;
pub const IFF_LOWER_UP: u32 = 0x10000;
pub const IFF_DORMANT: u32 = 0x20000;

/// RFC 2863 section 6 operational state of a network interface.
pub enum IfOperStatus: i32 {
    Up = 1,
    Down = 2,
    Testing = 3,
    Unknown = 4,
    Dormant = 5,
    NotPresent = 6,
    LowerLayerDown = 7,

    /// Convert an RFC 2863 integer status code (1..=7) into `IfOperStatus`.
    pub static fn fromInt(val: i32): IfOperStatus {
        switch (val) {
            1 => return IfOperStatus.Up,
            2 => return IfOperStatus.Down,
            3 => return IfOperStatus.Testing,
            4 => return IfOperStatus.Unknown,
            5 => return IfOperStatus.Dormant,
            6 => return IfOperStatus.NotPresent,
            7 => return IfOperStatus.LowerLayerDown,
            else => return IfOperStatus.Unknown,
        }
    }

    /// Map Linux kernel `IFLA_OPERSTATE` (RFC 2863 kernel enum: 0=UNKNOWN, 1=NOTPRESENT,
    /// 2=DOWN, 3=LOWERLAYERDOWN, 4=TESTING, 5=DORMANT, 6=UP) into `IfOperStatus`.
    pub static fn fromLinuxOperState(state: u8): IfOperStatus {
        switch (state) {
            0 => return IfOperStatus.Unknown,
            1 => return IfOperStatus.NotPresent,
            2 => return IfOperStatus.Down,
            3 => return IfOperStatus.LowerLayerDown,
            4 => return IfOperStatus.Testing,
            5 => return IfOperStatus.Dormant,
            6 => return IfOperStatus.Up,
            else => return IfOperStatus.Unknown,
        }
    }

    pub fn isUp(): bool {
        return _ == IfOperStatus.Up;
    }

    pub fn name(): []const u8 {
        switch (_) {
            IfOperStatus.Up => return "Up",
            IfOperStatus.Down => return "Down",
            IfOperStatus.Testing => return "Testing",
            IfOperStatus.Unknown => return "Unknown",
            IfOperStatus.Dormant => return "Dormant",
            IfOperStatus.NotPresent => return "NotPresent",
            IfOperStatus.LowerLayerDown => return "LowerLayerDown",
        }
    }
}

/// A 48-bit (6-byte) hardware (MAC) address of a network interface.
pub struct MacAddr {
    pub bytes: [6]u8,

    pub static fn init(b0: u8, b1: u8, b2: u8, b3: u8, b4: u8, b5: u8): MacAddr {
        return MacAddr { bytes: [b0, b1, b2, b3, b4, b5] };
    }

    pub static fn fromBytes(b: [6]u8): MacAddr {
        return MacAddr { bytes: b };
    }

    pub static fn zero(): MacAddr {
        return MacAddr { bytes: [0, 0, 0, 0, 0, 0] };
    }

    pub fn octets(): [6]u8 {
        return _.bytes;
    }

    /// Returns `true` if all six octets are zero (common for loopback/virtual interfaces).
    pub fn isZero(): bool {
        return _.bytes[0] == 0 && _.bytes[1] == 0 && _.bytes[2] == 0 &&
            _.bytes[3] == 0 && _.bytes[4] == 0 && _.bytes[5] == 0;
    }

    pub fn isBroadcast(): bool {
        return _.bytes[0] == 0xFF && _.bytes[1] == 0xFF && _.bytes[2] == 0xFF &&
            _.bytes[3] == 0xFF && _.bytes[4] == 0xFF && _.bytes[5] == 0xFF;
    }

    pub fn isMulticast(): bool {
        return (_.bytes[0] & 0x01) != 0;
    }

    pub fn isLocallyAdministered(): bool {
        return (_.bytes[0] & 0x02) != 0;
    }

    pub fn eql(other: MacAddr): bool {
        let i: usize = 0;
        while (i < 6) {
            if (_.bytes[i] != other.bytes[i]) return false;
            i += 1;
        }
        return true;
    }

    /// Format as lowercase colon-separated hex (`aa:bb:cc:dd:ee:ff`) into a 17-byte buffer.
    pub fn formatBuf(out: *[17]u8): []const u8 {
        const hex = "0123456789abcdef";
        let i: usize = 0;
        let pos: usize = 0;
        while (i < 6) {
            if (i > 0) {
                out.*[pos] = ':';
                pos += 1;
            }
            out.*[pos] = hex[(_.bytes[i] >> 4) & 0x0F];
            out.*[pos + 1] = hex[_.bytes[i] & 0x0F];
            pos += 2;
            i += 1;
        }
        return out.*[0..17];
    }

    /// Parse a colon- or hyphen-separated MAC string (`aa:bb:cc:dd:ee:ff`).
    pub static fn parse(text: []const u8): MacAddr? {
        if (text.len != 17) return null;
        const sep = text[2];
        if (sep != ':' && sep != '-') return null;
        let out: [6]u8 = [0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 6) {
            const off = i * 3;
            if (i > 0 && text[off - 1] != sep) return null;
            const hi = parseHexNibble(text[off]);
            const lo = parseHexNibble(text[off + 1]);
            if (hi == null || lo == null) return null;
            out[i] = (hi.? << 4) | lo.?;
            i += 1;
        }
        return MacAddr { bytes: out };
    }
}

fn parseHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// IP address union (IPv4 or IPv6) backed by `cap:net`'s `Ipv4Addr` / `Ipv6Addr`.
pub struct IpAddr {
    pub is_v6: bool,
    pub v4: Ipv4Addr,
    pub v6: Ipv6Addr,

    pub static fn fromV4(addr: Ipv4Addr): IpAddr {
        return IpAddr { is_v6: false, v4: addr, v6: Ipv6Addr.any() };
    }

    pub static fn fromV6(addr: Ipv6Addr): IpAddr {
        return IpAddr { is_v6: true, v4: Ipv4Addr.any(), v6: addr };
    }

    pub static fn fromV6Bytes(b: [16]u8): IpAddr {
        let segs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            segs[i] = (@as(u16, b[i * 2]) << 8) | @as(u16, b[i * 2 + 1]);
            i += 1;
        }
        return IpAddr.fromV6(Ipv6Addr { segments: segs });
    }

    pub fn isV4(): bool { return !_.is_v6; }
    pub fn isV6(): bool { return _.is_v6; }

    pub fn isLoopback(): bool {
        if (!_.is_v6) return _.v4.octets[0] == 127;
        return _.v6.isLoopback();
    }

    pub fn isLinkLocal(): bool {
        if (!_.is_v6) return _.v4.octets[0] == 169 && _.v4.octets[1] == 254;
        return (_.v6.segments[0] & 0xFFC0) == 0xFE80;
    }

    pub fn eql(other: IpAddr): bool {
        if (_.is_v6 != other.is_v6) return false;
        if (!_.is_v6) return ipv4Eql(_.v4, other.v4);
        return ipv6Eql(_.v6, other.v6);
    }
}

pub fn ipv4Eql(a: Ipv4Addr, b: Ipv4Addr): bool {
    return a.octets[0] == b.octets[0] && a.octets[1] == b.octets[1] &&
        a.octets[2] == b.octets[2] && a.octets[3] == b.octets[3];
}

pub fn ipv6Eql(a: Ipv6Addr, b: Ipv6Addr): bool {
    let i: usize = 0;
    while (i < 8) {
        if (a.segments[i] != b.segments[i]) return false;
        i += 1;
    }
    return true;
}

/// Details about the IPv4 address of an interface on this host (`if_addrs::Ifv4Addr`).
pub struct Ifv4Addr {
    pub ip: Ipv4Addr,
    pub netmask: Ipv4Addr,
    pub prefixlen: u8,
    pub broadcast: Ipv4Addr?,

    pub fn isLoopback(): bool {
        return _.ip.octets[0] == 127;
    }

    pub fn isLinkLocal(): bool {
        return _.ip.octets[0] == 169 && _.ip.octets[1] == 254;
    }

    pub fn network(): Ipv4Addr {
        return Ipv4Addr.init(
            _.ip.octets[0] & _.netmask.octets[0],
            _.ip.octets[1] & _.netmask.octets[1],
            _.ip.octets[2] & _.netmask.octets[2],
            _.ip.octets[3] & _.netmask.octets[3],
        );
    }

    pub fn eql(other: Ifv4Addr): bool {
        if (!ipv4Eql(_.ip, other.ip)) return false;
        if (!ipv4Eql(_.netmask, other.netmask)) return false;
        if (_.prefixlen != other.prefixlen) return false;
        if (_.broadcast == null && other.broadcast == null) return true;
        if (_.broadcast == null || other.broadcast == null) return false;
        return ipv4Eql(_.broadcast.?, other.broadcast.?);
    }
}

/// Details about the IPv6 address of an interface on this host (`if_addrs::Ifv6Addr`).
pub struct Ifv6Addr {
    pub ip: Ipv6Addr,
    pub netmask: Ipv6Addr,
    pub prefixlen: u8,
    pub broadcast: Ipv6Addr?,

    pub fn isLoopback(): bool {
        return _.ip.isLoopback();
    }

    pub fn isLinkLocal(): bool {
        return (_.ip.segments[0] & 0xFF00) == 0xFE00 && (_.ip.segments[0] & 0xFFC0) == 0xFE80;
    }

    pub fn eql(other: Ifv6Addr): bool {
        if (!ipv6Eql(_.ip, other.ip)) return false;
        if (!ipv6Eql(_.netmask, other.netmask)) return false;
        if (_.prefixlen != other.prefixlen) return false;
        if (_.broadcast == null && other.broadcast == null) return true;
        if (_.broadcast == null || other.broadcast == null) return false;
        return ipv6Eql(_.broadcast.?, other.broadcast.?);
    }
}

/// Address details of an interface (`IfAddr::V4` or `IfAddr::V6`).
pub struct IfAddr {
    pub is_v6: bool,
    pub v4: Ifv4Addr,
    pub v6: Ifv6Addr,

    pub static fn makeV4(addr: Ifv4Addr): IfAddr {
        return IfAddr {
            is_v6: false,
            v4: addr,
            v6: Ifv6Addr { ip: Ipv6Addr.any(), netmask: Ipv6Addr.any(), prefixlen: 0, broadcast: null },
        };
    }

    pub static fn makeV6(addr: Ifv6Addr): IfAddr {
        return IfAddr {
            is_v6: true,
            v4: Ifv4Addr { ip: Ipv4Addr.any(), netmask: Ipv4Addr.any(), prefixlen: 0, broadcast: null },
            v6: addr,
        };
    }

    pub fn isV4(): bool { return !_.is_v6; }
    pub fn isV6(): bool { return _.is_v6; }

    pub fn isLoopback(): bool {
        if (!_.is_v6) return _.v4.isLoopback();
        return _.v6.isLoopback();
    }

    pub fn isLinkLocal(): bool {
        if (!_.is_v6) return _.v4.isLinkLocal();
        return _.v6.isLinkLocal();
    }

    pub fn ip(): IpAddr {
        if (!_.is_v6) return IpAddr.fromV4(_.v4.ip);
        return IpAddr.fromV6(_.v6.ip);
    }

    pub fn prefixlen(): u8 {
        if (!_.is_v6) return _.v4.prefixlen;
        return _.v6.prefixlen;
    }

    pub fn eql(other: IfAddr): bool {
        if (_.is_v6 != other.is_v6) return false;
        if (!_.is_v6) return _.v4.eql(other.v4);
        return _.v6.eql(other.v6);
    }
}

/// Details about a single network interface address on this host (`if_addrs::Interface`).
pub struct Interface {
    pub name: []u8,
    pub addr: IfAddr,
    pub index: u32?,
    pub oper_status: IfOperStatus,
    pub is_p2p: bool,
    pub mac_addr: MacAddr?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = _.name[0..0];
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Interface {
        const dup_name = try unsafe { alloc.dupe(u8, _.name) };
        return Interface {
            name: dup_name,
            addr: _.addr,
            index: _.index,
            oper_status: _.oper_status,
            is_p2p: _.is_p2p,
            mac_addr: _.mac_addr,
        };
    }

    pub fn isLoopback(): bool { return _.addr.isLoopback(); }
    pub fn isLinkLocal(): bool { return _.addr.isLinkLocal(); }
    pub fn ip(): IpAddr { return _.addr.ip(); }
    pub fn isOperUp(): bool { return _.oper_status == IfOperStatus.Up; }
    pub fn isP2p(): bool { return _.is_p2p; }
    pub fn macAddr(): MacAddr? { return _.mac_addr; }

    pub fn eql(other: Interface): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (!_.addr.eql(other.addr)) return false;
        if (_.index == null && other.index != null) return false;
        if (_.index != null && other.index == null) return false;
        if (_.index != null && _.index.? != other.index.?) return false;
        if (_.oper_status != other.oper_status) return false;
        if (_.is_p2p != other.is_p2p) return false;
        if (_.mac_addr == null && other.mac_addr == null) return true;
        if (_.mac_addr == null || other.mac_addr == null) return false;
        return _.mac_addr.?.eql(other.mac_addr.?);
    }
}

/// Discriminant for `IfChangeType`.
pub enum IfChangeKind {
    Added,
    Removed,
}

/// Represents an interface addition or removal event (`if_addrs::IfChangeType`).
pub struct IfChangeType {
    pub kind: IfChangeKind,
    pub iface: Interface,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.iface.deinit(alloc);
    }
}

/// Free a slice of `Interface` values and all their owned names.
pub fn freeInterfaces(alloc: std.mem.Allocator, list: []Interface) {
    let i: usize = 0;
    while (i < list.len) {
        list[i].deinit(alloc);
        i += 1;
    }
    unsafe { alloc.free(list); }
}

/// Free a slice of `IfChangeType` events and their owned interface names.
pub fn freeChanges(alloc: std.mem.Allocator, list: []IfChangeType) {
    let i: usize = 0;
    while (i < list.len) {
        list[i].deinit(alloc);
        i += 1;
    }
    unsafe { alloc.free(list); }
}
