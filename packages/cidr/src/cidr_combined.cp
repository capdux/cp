// Combined IPv4/IPv6 CIDR types: IpCidr and AnyIpCidr
// Mirrors crates.io/cidr@0.3.2 src/cidr/combined.rs and src/cidr/any.rs
const std = @import("std");
import {
    Family,
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    parsePrefixLen,
} from "./address.cp";
import { CidrError } from "./errors.cp";
import { IpAddressIterator } from "./iterators.cp";
import { Ipv4Cidr } from "./cidr_v4.cp";
import { Ipv6Cidr } from "./cidr_v6.cp";

/// Represents either an IPv4 or an IPv6 CIDR network.
pub const IpCidr = union(enum) {
    V4: Ipv4Cidr,
    V6: Ipv6Cidr,

    /// Create a new `IpCidr` from an `IpAddr` and prefix length.
    pub static fn new(addr: IpAddr, len: u8) -> CidrError!IpCidr {
        return switch (addr) {
            .V4 => |a| IpCidr { .V4 = try Ipv4Cidr.new(a, len) },
            .V6 => |a| IpCidr { .V6 = try Ipv6Cidr.new(a, len) },
        };
    }

    /// Create a new `IpCidr`, masking out any non-zero host bits.
    pub static fn newMasked(addr: IpAddr, len: u8) -> CidrError!IpCidr {
        return switch (addr) {
            .V4 => |a| IpCidr { .V4 = try Ipv4Cidr.newMasked(a, len) },
            .V6 => |a| IpCidr { .V6 = try Ipv6Cidr.newMasked(a, len) },
        };
    }

    /// Create a single-host CIDR (`/32` for IPv4, `/128` for IPv6).
    pub static fn newHost(addr: IpAddr) -> IpCidr {
        return switch (addr) {
            .V4 => |a| IpCidr { .V4 = Ipv4Cidr.newHost(a) },
            .V6 => |a| IpCidr { .V6 = Ipv6Cidr.newHost(a) },
        };
    }

    /// Parse an IPv4 or IPv6 CIDR string (`192.168.0.0/16`, `2001:db8::/32`, or bare host).
    pub static fn fromStr(s: []const u8) -> CidrError!IpCidr {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const addr = IpAddr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return IpCidr.new(addr, len);
        }
        const addr = IpAddr.parse(s) orelse return CidrError.AddrParseError;
        return IpCidr.newHost(addr);
    }

    /// Parse an IPv4 or IPv6 CIDR string, ignoring non-zero host bits.
    pub static fn fromStrIgnoreHostbits(s: []const u8) -> CidrError!IpCidr {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const addr = IpAddr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return IpCidr.newMasked(addr, len);
        }
        const addr = IpAddr.parse(s) orelse return CidrError.AddrParseError;
        return IpCidr.newHost(addr);
    }

    pub fn family() -> Family {
        return switch (_.*) {
            .V4 => Family.Ipv4,
            .V6 => Family.Ipv6,
        };
    }

    pub fn isIpv4() -> bool {
        return _.* == .V4;
    }

    pub fn isIpv6() -> bool {
        return _.* == .V6;
    }

    pub fn firstAddress() -> IpAddr {
        return switch (_.*) {
            .V4 => |c| IpAddr { .V4 = c.firstAddress() },
            .V6 => |c| IpAddr { .V6 = c.firstAddress() },
        };
    }

    pub fn lastAddress() -> IpAddr {
        return switch (_.*) {
            .V4 => |c| IpAddr { .V4 = c.lastAddress() },
            .V6 => |c| IpAddr { .V6 = c.lastAddress() },
        };
    }

    pub fn networkLength() -> u8 {
        return switch (_.*) {
            .V4 => |c| c.networkLength(),
            .V6 => |c| c.networkLength(),
        };
    }

    pub fn mask() -> IpAddr {
        return switch (_.*) {
            .V4 => |c| IpAddr { .V4 = c.mask() },
            .V6 => |c| IpAddr { .V6 = c.mask() },
        };
    }

    pub fn isHostAddress() -> bool {
        return switch (_.*) {
            .V4 => |c| c.isHostAddress(),
            .V6 => |c| c.isHostAddress(),
        };
    }

    pub fn contains(addr: IpAddr) -> bool {
        return switch (_.*) {
            .V4 => |c| switch (addr) {
                .V4 => |a| c.contains(a),
                .V6 => false,
            },
            .V6 => |c| switch (addr) {
                .V4 => false,
                .V6 => |a| c.contains(a),
            },
        };
    }

    pub fn containsCidr(other: IpCidr) -> bool {
        return switch (_.*) {
            .V4 => |c| switch (other) {
                .V4 => |o| c.containsCidr(o),
                .V6 => false,
            },
            .V6 => |c| switch (other) {
                .V4 => false,
                .V6 => |o| c.containsCidr(o),
            },
        };
    }

    pub fn overlaps(other: IpCidr) -> bool {
        return switch (_.*) {
            .V4 => |c| switch (other) {
                .V4 => |o| c.overlaps(o),
                .V6 => false,
            },
            .V6 => |c| switch (other) {
                .V4 => false,
                .V6 => |o| c.overlaps(o),
            },
        };
    }

    pub fn supernet() -> IpCidr? {
        return switch (_.*) {
            .V4 => |c| blk: {
                if (p := c.supernet()) break :blk IpCidr { .V4 = p };
                break :blk null;
            },
            .V6 => |c| blk: {
                if (p := c.supernet()) break :blk IpCidr { .V6 = p };
                break :blk null;
            },
        };
    }

    pub fn addresses() -> IpAddressIterator {
        return switch (_.*) {
            .V4 => |c| IpAddressIterator { .V4 = c.addresses() },
            .V6 => |c| IpAddressIterator { .V6 = c.addresses() },
        };
    }

    pub fn eql(other: IpCidr) -> bool {
        return switch (_.*) {
            .V4 => |a| switch (other) {
                .V4 => |b| a.eql(b),
                .V6 => false,
            },
            .V6 => |a| switch (other) {
                .V4 => false,
                .V6 => |b| a.eql(b),
            },
        };
    }

    pub fn order(other: IpCidr) -> std.math.Order {
        return switch (_.*) {
            .V4 => |a| switch (other) {
                .V4 => |b| a.order(b),
                .V6 => std.math.Order.lt,
            },
            .V6 => |a| switch (other) {
                .V4 => std.math.Order.gt,
                .V6 => |b| a.order(b),
            },
        };
    }

    pub fn formatBuf(buf: []u8) -> []const u8 {
        return switch (_.*) {
            .V4 => |c| c.formatBuf(buf),
            .V6 => |c| c.formatBuf(buf),
        };
    }

    pub fn formatAltBuf(buf: []u8) -> []const u8 {
        return switch (_.*) {
            .V4 => |c| c.formatAltBuf(buf),
            .V6 => |c| c.formatAltBuf(buf),
        };
    }

    pub fn toString(alloc: std.mem.Allocator) -> CidrError![]u8 {
        let buf: [64]u8 = undefined;
        const s = _.formatBuf(&buf);
        return alloc.dupe(u8, s) catch return CidrError.OutOfMemory;
    }

    /// Encode into caller buffer (5 bytes for V4, 17 bytes for V6).
    pub fn encodeBinary(buf: []u8) -> CidrError![]const u8 {
        return switch (_.*) {
            .V4 => |c| blk: {
                if (buf.len < 5) return CidrError.BufferTooSmall;
                const enc = c.encodeBinary();
                @memcpy(buf[0..5], &enc);
                break :blk buf[0..5];
            },
            .V6 => |c| blk: {
                if (buf.len < 17) return CidrError.BufferTooSmall;
                const enc = c.encodeBinary();
                @memcpy(buf[0..17], &enc);
                break :blk buf[0..17];
            },
        };
    }

    /// Decode from upstream compact binary representation.
    pub static fn decodeBinary(raw: []const u8) -> CidrError!IpCidr {
        if (raw.len == 0) return CidrError.InvalidBinaryFormat;
        const tag = raw[0];
        if (tag <= 0x20) {
            return IpCidr { .V4 = try Ipv4Cidr.decodeBinary(raw) };
        }
        if (tag >= 0x40 and tag <= 0xc0) {
            return IpCidr { .V6 = try Ipv6Cidr.decodeBinary(raw) };
        }
        return CidrError.InvalidBinaryFormat;
    }
};

/// Represents either `Any` (matching every IPv4 and IPv6 address), an `Ipv4Cidr`, or an `Ipv6Cidr`.
/// Mirrors upstream `crates.io/cidr@0.3.2` `AnyIpCidr`.
pub const AnyIpCidr = union(enum) {
    Any,
    V4: Ipv4Cidr,
    V6: Ipv6Cidr,

    pub static fn any() -> AnyIpCidr {
        return AnyIpCidr.Any;
    }

    pub static fn new(addr: IpAddr, len: u8) -> CidrError!AnyIpCidr {
        return switch (addr) {
            .V4 => |a| AnyIpCidr { .V4 = try Ipv4Cidr.new(a, len) },
            .V6 => |a| AnyIpCidr { .V6 = try Ipv6Cidr.new(a, len) },
        };
    }

    pub static fn newHost(addr: IpAddr) -> AnyIpCidr {
        return switch (addr) {
            .V4 => |a| AnyIpCidr { .V4 = Ipv4Cidr.newHost(a) },
            .V6 => |a| AnyIpCidr { .V6 = Ipv6Cidr.newHost(a) },
        };
    }

    pub static fn fromIpCidr(c: IpCidr) -> AnyIpCidr {
        return switch (c) {
            .V4 => |v| AnyIpCidr { .V4 = v },
            .V6 => |v| AnyIpCidr { .V6 = v },
        };
    }

    /// Parse `"any"` (case-exact, matching upstream) or any valid IPv4/IPv6 CIDR string.
    pub static fn fromStr(s: []const u8) -> CidrError!AnyIpCidr {
        if (std.mem.eql(u8, s, "any")) {
            return AnyIpCidr.Any;
        }
        return AnyIpCidr.fromIpCidr(try IpCidr.fromStr(s));
    }

    pub fn isAny() -> bool {
        return _.* == .Any;
    }

    pub fn isIpv4() -> bool {
        return _.* == .V4;
    }

    pub fn isIpv6() -> bool {
        return _.* == .V6;
    }

    pub fn family() -> Family? {
        return switch (_.*) {
            .Any => null,
            .V4 => Family.Ipv4,
            .V6 => Family.Ipv6,
        };
    }

    pub fn firstAddress() -> IpAddr? {
        return switch (_.*) {
            .Any => null,
            .V4 => |c| IpAddr { .V4 = c.firstAddress() },
            .V6 => |c| IpAddr { .V6 = c.firstAddress() },
        };
    }

    pub fn lastAddress() -> IpAddr? {
        return switch (_.*) {
            .Any => null,
            .V4 => |c| IpAddr { .V4 = c.lastAddress() },
            .V6 => |c| IpAddr { .V6 = c.lastAddress() },
        };
    }

    pub fn networkLength() -> u8? {
        return switch (_.*) {
            .Any => null,
            .V4 => |c| c.networkLength(),
            .V6 => |c| c.networkLength(),
        };
    }

    pub fn isHostAddress() -> bool {
        return switch (_.*) {
            .Any => false,
            .V4 => |c| c.isHostAddress(),
            .V6 => |c| c.isHostAddress(),
        };
    }

    /// Returns true if `addr` is matched by this `AnyIpCidr` (`Any` matches everything).
    pub fn contains(addr: IpAddr) -> bool {
        return switch (_.*) {
            .Any => true,
            .V4 => |c| switch (addr) {
                .V4 => |a| c.contains(a),
                .V6 => false,
            },
            .V6 => |c| switch (addr) {
                .V4 => false,
                .V6 => |a| c.contains(a),
            },
        };
    }

    pub fn toIpCidr() -> IpCidr? {
        return switch (_.*) {
            .Any => null,
            .V4 => |c| IpCidr { .V4 = c },
            .V6 => |c| IpCidr { .V6 = c },
        };
    }

    pub fn eql(other: AnyIpCidr) -> bool {
        return switch (_.*) {
            .Any => other == .Any,
            .V4 => |a| switch (other) {
                .V4 => |b| a.eql(b),
                else => false,
            },
            .V6 => |a| switch (other) {
                .V6 => |b| a.eql(b),
                else => false,
            },
        };
    }

    pub fn formatBuf(buf: []u8) -> []const u8 {
        return switch (_.*) {
            .Any => std.fmt.bufPrint(buf, "any", .{}) catch "",
            .V4 => |c| c.formatBuf(buf),
            .V6 => |c| c.formatBuf(buf),
        };
    }

    pub fn formatAltBuf(buf: []u8) -> []const u8 {
        return switch (_.*) {
            .Any => std.fmt.bufPrint(buf, "any", .{}) catch "",
            .V4 => |c| c.formatAltBuf(buf),
            .V6 => |c| c.formatAltBuf(buf),
        };
    }

    /// Encode into caller buffer: `[0xff]` for `Any`, 5 bytes for V4, 17 bytes for V6.
    pub fn encodeBinary(buf: []u8) -> CidrError![]const u8 {
        return switch (_.*) {
            .Any => blk: {
                if (buf.len < 1) return CidrError.BufferTooSmall;
                buf[0] = 0xff;
                break :blk buf[0..1];
            },
            .V4 => |c| (IpCidr { .V4 = c }).encodeBinary(buf),
            .V6 => |c| (IpCidr { .V6 = c }).encodeBinary(buf),
        };
    }

    /// Decode from upstream compact binary representation (including tag `0xff` = `Any`).
    pub static fn decodeBinary(raw: []const u8) -> CidrError!AnyIpCidr {
        if (raw.len == 1 and raw[0] == 0xff) {
            return AnyIpCidr.Any;
        }
        return AnyIpCidr.fromIpCidr(try IpCidr.decodeBinary(raw));
    }
};
