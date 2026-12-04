// Source: crates.io/ipnet@2.12.2 (src/ipnet.rs, src/ipnet_serde.rs, src/ipnet_schemars_08.rs, src/ipnet_schemars_1.rs)
// Core IPv4/IPv6/IpNet CIDR network types, `Contains<T>` trait, subnet & host iterators,
// prefix aggregation, serde compact/readable codecs, and schemars JSON Schema metadata.

import {
    U32_MAX,
    U128_MAX,
    Ipv4Addr,
    Ipv6Addr,
    IpAddrKind,
    IpAddr,
    saturatingAddU32,
    saturatingAddU128,
    Ipv4AddrRange,
    Ipv6AddrRange,
    IpAddrRange,
} from "./ipext.cp";
import {
    leadingZerosU32,
    trailingZerosU32,
    trailingOnesU32,
    leadingZerosU128,
    trailingZerosU128,
    trailingOnesU128,
    ipv4NetmaskFromPrefix,
    ipv6NetmaskFromPrefix,
    ipv4MaskToPrefixU32,
    ipv6MaskToPrefixU128,
    ipv4MaskToPrefix,
    ipv6MaskToPrefix,
    ipMaskToPrefix,
} from "./mask.cp";
import {
    parseIpv4CidrRaw,
    parseIpv6CidrRaw,
    formatIpv4,
    formatIpv6,
    ipnWriteU8Dec,
} from "./parser.cp";

const CFG_SERDE: bool = true;
const CFG_SCHEMARS08: bool = true;
const CFG_SCHEMARS1: bool = true;

// ============================================================================
// 1. Ipv4Net (100% Backward Compatible + Full 1:1 Rust Parity)
// ============================================================================

/// An IPv4 network address (mirrors `ipnet::Ipv4Net`).
///
/// Preserves `addr: u32` and `prefix_len: u8` fields along with all legacy methods
/// while adding full 1:1 parity with crates.io `ipnet`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv4Net {
    /// Big-endian 32-bit IPv4 host or network address.
    pub addr: u32,
    /// Prefix length in bits (`0..=32`).
    pub prefix_len: u8,

    /// Creates a new IPv4 network address from a 32-bit address and prefix length (`0..=32`).
    pub static fn new(addr: u32, prefix_len: u8): Ipv4Net? {
        if (prefix_len > 32) {
            return null;
        }
        return Ipv4Net{ addr: addr, prefix_len: prefix_len };
    }

    /// Creates a new IPv4 network address, clamping invalid prefix lengths to 32 (mirrors `new_assert`).
    pub static fn newAssert(addr: Ipv4Addr, prefix_len: u8): Ipv4Net {
        const clamped: u8 = if (prefix_len > 32) { 32 } else { prefix_len };
        return Ipv4Net{ addr: addr.bits, prefix_len: clamped };
    }

    /// Creates a new IPv4 network address from an `Ipv4Addr` and netmask `Ipv4Addr`.
    pub static fn withNetmask(addr: Ipv4Addr, mask: Ipv4Addr): Ipv4Net? {
        const pfx_opt = ipv4MaskToPrefix(mask);
        if (pfx_opt == null) {
            return null;
        }
        return Ipv4Net{ addr: addr.bits, prefix_len: pfx_opt ?? 0 };
    }

    /// Creates a `/32` host network from an `Ipv4Addr` (mirrors `From<Ipv4Addr>`).
    pub static fn fromAddr(addr: Ipv4Addr): Ipv4Net {
        return Ipv4Net{ addr: addr.bits, prefix_len: 32 };
    }

    /// Returns the default IPv4 network `0.0.0.0/0` (mirrors `Default`).
    pub static fn defaultNet(): Ipv4Net {
        return Ipv4Net{ addr: 0, prefix_len: 0 };
    }

    /// Parses an IPv4 CIDR string (`a.b.c.d/prefix`), returning `null` if invalid.
    pub static fn parse(cidr: string): Ipv4Net? {
        const parsed = parseIpv4CidrRaw(cidr);
        if (parsed == null) {
            return null;
        }
        const raw = parsed ?? unreachable;
        return Ipv4Net{ addr: raw.addr, prefix_len: raw.prefix_len };
    }

    /// Returns the `Ipv4Addr` wrapper of this network's address.
    pub fn addrV4(): Ipv4Addr {
        return Ipv4Addr{ bits: _.addr };
    }

    /// Returns the prefix length (`0..=32`).
    pub fn prefixLen(): u8 {
        return _.prefix_len;
    }

    /// Returns the maximum valid prefix length for IPv4 (`32`).
    pub fn maxPrefixLen(): u8 {
        return 32;
    }

    /// Returns the 32-bit network mask.
    pub fn netmask(): u32 {
        return ipv4NetmaskFromPrefix(_.prefix_len);
    }

    /// Returns the 32-bit host mask (bitwise inverse of `netmask()`).
    pub fn hostmask(): u32 {
        return ipv4NetmaskFromPrefix(_.prefix_len) ^ U32_MAX;
    }

    /// Returns the 32-bit network address (`addr & netmask`).
    pub fn network(): u32 {
        return _.addr & ipv4NetmaskFromPrefix(_.prefix_len);
    }

    /// Returns the 32-bit broadcast address (`network | hostmask`).
    pub fn broadcast(): u32 {
        return _.network() | _.hostmask();
    }

    /// Returns a copy of the network with host bits cleared to zero.
    pub fn trunc(): Ipv4Net {
        return Ipv4Net{ addr: _.network(), prefix_len: _.prefix_len };
    }

    /// Returns `true` if `ip` belongs to this IPv4 network.
    pub fn containsIp(ip: u32): bool {
        const mask = ipv4NetmaskFromPrefix(_.prefix_len);
        return (ip & mask) == (_.addr & mask);
    }

    /// Returns `true` if `other` is completely contained within this IPv4 network.
    pub fn containsNet(other: Ipv4Net): bool {
        if (_.prefix_len > other.prefix_len) {
            return false;
        }
        return _.containsIp(other.network());
    }

    /// Returns the immediate supernet (`prefix_len - 1`), or `null` if `prefix_len == 0`.
    pub fn supernet(): Ipv4Net? {
        if (_.prefix_len == 0) {
            return null;
        }
        const new_prefix: u8 = _.prefix_len - 1;
        const new_mask = ipv4NetmaskFromPrefix(new_prefix);
        return Ipv4Net{ addr: _.addr & new_mask, prefix_len: new_prefix };
    }

    /// Returns `true` if `self` and `other` are sibling subnets sharing the same supernet
    /// and differing only in the last network prefix bit.
    pub fn isSibling(other: Ipv4Net): bool {
        if (_.prefix_len == 0 || _.prefix_len != other.prefix_len) {
            return false;
        }
        const shift: u5 = (32 - _.prefix_len) as u5;
        const diff_bit: u32 = (1 as u32) << shift;
        return (_.network() ^ other.network()) == diff_bit;
    }

    /// Returns an iterator over all subnets of `self` with prefix length `new_prefix_len`,
    /// or `null` if `new_prefix_len < self.prefix_len` or `new_prefix_len > 32`.
    pub fn subnets(new_prefix_len: u8): Ipv4Subnets? {
        if (_.prefix_len > new_prefix_len || new_prefix_len > 32) {
            return null;
        }
        return Ipv4Subnets.new(
            Ipv4Addr{ bits: _.network() },
            Ipv4Addr{ bits: _.broadcast() },
            new_prefix_len,
        );
    }

    /// Returns an iterator over the usable host addresses of this network.
    /// For `/31` and `/32`, all addresses in the prefix are yielded (RFC 3021).
    pub fn hosts(): Ipv4AddrRange {
        let start = _.network();
        let end = _.broadcast();
        if (_.prefix_len < 31) {
            start = start + 1;
            end = end - 1;
        }
        return Ipv4AddrRange.fromBits(start, end);
    }

    /// Returns the number of usable host addresses in this IPv4 network.
    pub fn hostCount(): u64 {
        if (_.prefix_len == 32) {
            return 1;
        }
        if (_.prefix_len == 31) {
            return 2;
        }
        const host_bits: u8 = 32 - _.prefix_len;
        let total: u64 = 1;
        let i: u8 = 0;
        while (i < host_bits) {
            total = total * 2;
            i += 1;
        }
        return total - 2;
    }

    /// Formats this IPv4 network in CIDR notation (`a.b.c.d/len`) into `out`, returning bytes written.
    pub fn formatCidr(out: []u8): usize {
        let p: usize = formatIpv4(_.addr, out);
        if (p < out.len) {
            out[p] = 47; // '/'
            p += 1;
        }
        p = ipnWriteU8Dec(_.prefix_len, out, p);
        return p;
    }
}

// ============================================================================
// 2. Ipv6Net (Full 1:1 Parity with Rust `ipnet::Ipv6Net`)
// ============================================================================

/// An IPv6 network address (mirrors `ipnet::Ipv6Net`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv6Net {
    /// 128-bit IPv6 host or network address.
    pub addr: u128,
    /// Prefix length in bits (`0..=128`).
    pub prefix_len: u8,

    /// Creates a new IPv6 network address from a 128-bit address and prefix length (`0..=128`).
    pub static fn new(addr: u128, prefix_len: u8): Ipv6Net? {
        if (prefix_len > 128) {
            return null;
        }
        return Ipv6Net{ addr: addr, prefix_len: prefix_len };
    }

    /// Creates a new IPv6 network address, clamping invalid prefix lengths to 128 (mirrors `new_assert`).
    pub static fn newAssert(addr: Ipv6Addr, prefix_len: u8): Ipv6Net {
        const clamped: u8 = if (prefix_len > 128) { 128 } else { prefix_len };
        return Ipv6Net{ addr: addr.bits, prefix_len: clamped };
    }

    /// Creates a new IPv6 network address from an `Ipv6Addr` and netmask `Ipv6Addr`.
    pub static fn withNetmask(addr: Ipv6Addr, mask: Ipv6Addr): Ipv6Net? {
        const pfx_opt = ipv6MaskToPrefix(mask);
        if (pfx_opt == null) {
            return null;
        }
        return Ipv6Net{ addr: addr.bits, prefix_len: pfx_opt ?? 0 };
    }

    /// Creates a `/128` host network from an `Ipv6Addr` (mirrors `From<Ipv6Addr>`).
    pub static fn fromAddr(addr: Ipv6Addr): Ipv6Net {
        return Ipv6Net{ addr: addr.bits, prefix_len: 128 };
    }

    /// Returns the default IPv6 network `::/0` (mirrors `Default`).
    pub static fn defaultNet(): Ipv6Net {
        return Ipv6Net{ addr: 0, prefix_len: 0 };
    }

    /// Parses an IPv6 CIDR string (`xxxx::/prefix`), returning `null` if invalid.
    pub static fn parse(cidr: string): Ipv6Net? {
        const parsed = parseIpv6CidrRaw(cidr);
        if (parsed == null) {
            return null;
        }
        const raw = parsed ?? unreachable;
        return Ipv6Net{ addr: raw.addr, prefix_len: raw.prefix_len };
    }

    /// Returns the `Ipv6Addr` wrapper of this network's address.
    pub fn addrV6(): Ipv6Addr {
        return Ipv6Addr{ bits: _.addr };
    }

    /// Returns the prefix length (`0..=128`).
    pub fn prefixLen(): u8 {
        return _.prefix_len;
    }

    /// Returns the maximum valid prefix length for IPv6 (`128`).
    pub fn maxPrefixLen(): u8 {
        return 128;
    }

    /// Returns the 128-bit network mask.
    pub fn netmask(): u128 {
        return ipv6NetmaskFromPrefix(_.prefix_len);
    }

    /// Returns the 128-bit host mask (bitwise inverse of `netmask()`).
    pub fn hostmask(): u128 {
        return ipv6NetmaskFromPrefix(_.prefix_len) ^ U128_MAX;
    }

    /// Returns the 128-bit network address (`addr & netmask`).
    pub fn network(): u128 {
        return _.addr & ipv6NetmaskFromPrefix(_.prefix_len);
    }

    /// Returns the 128-bit last address in the prefix (`network | hostmask`).
    pub fn broadcast(): u128 {
        return _.network() | _.hostmask();
    }

    /// Returns a copy of the network with host bits cleared to zero.
    pub fn trunc(): Ipv6Net {
        return Ipv6Net{ addr: _.network(), prefix_len: _.prefix_len };
    }

    /// Returns `true` if `ip` belongs to this IPv6 network.
    pub fn containsIp(ip: u128): bool {
        const mask = ipv6NetmaskFromPrefix(_.prefix_len);
        return (ip & mask) == (_.addr & mask);
    }

    /// Returns `true` if `other` is completely contained within this IPv6 network.
    pub fn containsNet(other: Ipv6Net): bool {
        if (_.prefix_len > other.prefix_len) {
            return false;
        }
        return _.containsIp(other.network());
    }

    /// Returns the immediate supernet (`prefix_len - 1`), or `null` if `prefix_len == 0`.
    pub fn supernet(): Ipv6Net? {
        if (_.prefix_len == 0) {
            return null;
        }
        const new_prefix: u8 = _.prefix_len - 1;
        const new_mask = ipv6NetmaskFromPrefix(new_prefix);
        return Ipv6Net{ addr: _.addr & new_mask, prefix_len: new_prefix };
    }

    /// Returns `true` if `self` and `other` are sibling IPv6 subnets sharing the same supernet.
    pub fn isSibling(other: Ipv6Net): bool {
        if (_.prefix_len == 0 || _.prefix_len != other.prefix_len) {
            return false;
        }
        const shift: u7 = (128 - _.prefix_len) as u7;
        const diff_bit: u128 = (1 as u128) << shift;
        return (_.network() ^ other.network()) == diff_bit;
    }

    /// Returns an iterator over all subnets of `self` with prefix length `new_prefix_len`,
    /// or `null` if `new_prefix_len < self.prefix_len` or `new_prefix_len > 128`.
    pub fn subnets(new_prefix_len: u8): Ipv6Subnets? {
        if (_.prefix_len > new_prefix_len || new_prefix_len > 128) {
            return null;
        }
        return Ipv6Subnets.new(
            Ipv6Addr{ bits: _.network() },
            Ipv6Addr{ bits: _.broadcast() },
            new_prefix_len,
        );
    }

    /// Returns an iterator over all host addresses in this IPv6 network (IPv6 has no broadcast address).
    pub fn hosts(): Ipv6AddrRange {
        return Ipv6AddrRange.fromBits(_.network(), _.broadcast());
    }

    /// Formats this IPv6 network in canonical RFC 5952 CIDR notation (`xxxx::/len`) into `out`.
    pub fn formatCidr(out: []u8): usize {
        let p: usize = formatIpv6(_.addr, out);
        if (p < out.len) {
            out[p] = 47; // '/'
            p += 1;
        }
        p = ipnWriteU8Dec(_.prefix_len, out, p);
        return p;
    }
}

// ============================================================================
// 3. IpNet (Unified IPv4 / IPv6 Network Type)
// ============================================================================

/// Discriminant for `IpNet`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IpNetKind {
    /// IPv4 network variant.
    V4,
    /// IPv6 network variant.
    V6,
}

/// An IP network address, either IPv4 or IPv6 (mirrors `ipnet::IpNet`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IpNet {
    /// Address family tag.
    pub kind: IpNetKind,
    /// IPv4 network payload when `kind == IpNetKind.V4`.
    pub v4: Ipv4Net,
    /// IPv6 network payload when `kind == IpNetKind.V6`.
    pub v6: Ipv6Net,

    /// Wraps an `Ipv4Net` into an `IpNet`.
    pub static fn fromV4(net: Ipv4Net): IpNet {
        return IpNet{
            kind: IpNetKind.V4,
            v4: net,
            v6: Ipv6Net.defaultNet(),
        };
    }

    /// Wraps an `Ipv6Net` into an `IpNet`.
    pub static fn fromV6(net: Ipv6Net): IpNet {
        return IpNet{
            kind: IpNetKind.V6,
            v4: Ipv4Net.defaultNet(),
            v6: net,
        };
    }

    /// Creates a new `IpNet` from an `IpAddr` and prefix length.
    pub static fn new(ip: IpAddr, prefix_len: u8): IpNet? {
        if (ip.kind == IpAddrKind.V4) {
            const n = Ipv4Net.new(ip.v4.bits, prefix_len);
            if (n == null) { return null; }
            return IpNet.fromV4(n ?? unreachable);
        }
        const n = Ipv6Net.new(ip.v6.bits, prefix_len);
        if (n == null) { return null; }
        return IpNet.fromV6(n ?? unreachable);
    }

    /// Creates a new `IpNet` from an `IpAddr` and netmask `IpAddr`.
    pub static fn withNetmask(ip: IpAddr, mask: IpAddr): IpNet? {
        const pfx = ipMaskToPrefix(mask);
        if (pfx == null) {
            return null;
        }
        return IpNet.new(ip, pfx ?? 0);
    }

    /// Parses either an IPv4 or IPv6 CIDR string into an `IpNet`.
    pub static fn parse(cidr: string): IpNet? {
        const v4 = Ipv4Net.parse(cidr);
        if (v4 != null) {
            return IpNet.fromV4(v4 ?? unreachable);
        }
        const v6 = Ipv6Net.parse(cidr);
        if (v6 != null) {
            return IpNet.fromV6(v6 ?? unreachable);
        }
        return null;
    }

    /// Returns the default `IpNet` (`0.0.0.0/0`).
    pub static fn defaultNet(): IpNet {
        return IpNet.fromV4(Ipv4Net.defaultNet());
    }

    /// Returns `true` if this is an IPv4 network.
    pub fn isV4(): bool {
        return _.kind == IpNetKind.V4;
    }

    /// Returns `true` if this is an IPv6 network.
    pub fn isV6(): bool {
        return _.kind == IpNetKind.V6;
    }

    /// Returns a copy with host bits truncated to zero.
    pub fn trunc(): IpNet {
        if (_.kind == IpNetKind.V4) {
            return IpNet.fromV4(_.v4.trunc());
        }
        return IpNet.fromV6(_.v6.trunc());
    }

    /// Returns the address as an `IpAddr`.
    pub fn addr(): IpAddr {
        if (_.kind == IpNetKind.V4) {
            return IpAddr.fromV4(_.v4.addrV4());
        }
        return IpAddr.fromV6(_.v6.addrV6());
    }

    /// Returns the prefix length.
    pub fn prefixLen(): u8 {
        if (_.kind == IpNetKind.V4) {
            return _.v4.prefixLen();
        }
        return _.v6.prefixLen();
    }

    /// Returns the maximum valid prefix length (`32` for V4, `128` for V6).
    pub fn maxPrefixLen(): u8 {
        if (_.kind == IpNetKind.V4) {
            return 32;
        }
        return 128;
    }

    /// Returns the network mask as an `IpAddr`.
    pub fn netmask(): IpAddr {
        if (_.kind == IpNetKind.V4) {
            return IpAddr.fromV4(Ipv4Addr{ bits: _.v4.netmask() });
        }
        return IpAddr.fromV6(Ipv6Addr{ bits: _.v6.netmask() });
    }

    /// Returns the host mask as an `IpAddr`.
    pub fn hostmask(): IpAddr {
        if (_.kind == IpNetKind.V4) {
            return IpAddr.fromV4(Ipv4Addr{ bits: _.v4.hostmask() });
        }
        return IpAddr.fromV6(Ipv6Addr{ bits: _.v6.hostmask() });
    }

    /// Returns the network address as an `IpAddr`.
    pub fn network(): IpAddr {
        if (_.kind == IpNetKind.V4) {
            return IpAddr.fromV4(Ipv4Addr{ bits: _.v4.network() });
        }
        return IpAddr.fromV6(Ipv6Addr{ bits: _.v6.network() });
    }

    /// Returns the broadcast address as an `IpAddr`.
    pub fn broadcast(): IpAddr {
        if (_.kind == IpNetKind.V4) {
            return IpAddr.fromV4(Ipv4Addr{ bits: _.v4.broadcast() });
        }
        return IpAddr.fromV6(Ipv6Addr{ bits: _.v6.broadcast() });
    }

    /// Returns the immediate supernet, or `null` if `prefixLen() == 0`.
    pub fn supernet(): IpNet? {
        if (_.kind == IpNetKind.V4) {
            const s = _.v4.supernet();
            if (s == null) { return null; }
            return IpNet.fromV4(s ?? unreachable);
        }
        const s = _.v6.supernet();
        if (s == null) { return null; }
        return IpNet.fromV6(s ?? unreachable);
    }

    /// Returns `true` if `self` and `other` are sibling subnets of the same family.
    pub fn isSibling(other: IpNet): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.kind == IpNetKind.V4) {
            return _.v4.isSibling(other.v4);
        }
        return _.v6.isSibling(other.v6);
    }

    /// Returns an iterator over subnets of `self` with prefix length `new_prefix_len`.
    pub fn subnets(new_prefix_len: u8): IpSubnets? {
        if (_.kind == IpNetKind.V4) {
            const s = _.v4.subnets(new_prefix_len);
            if (s == null) { return null; }
            return IpSubnets.fromV4(s ?? unreachable);
        }
        const s = _.v6.subnets(new_prefix_len);
        if (s == null) { return null; }
        return IpSubnets.fromV6(s ?? unreachable);
    }

    /// Returns an iterator over usable host addresses in this network.
    pub fn hosts(): IpAddrRange {
        if (_.kind == IpNetKind.V4) {
            return IpAddrRange.fromV4(_.v4.hosts());
        }
        return IpAddrRange.fromV6(_.v6.hosts());
    }

    /// Formats this `IpNet` in CIDR notation into `out`, returning bytes written.
    pub fn formatCidr(out: []u8): usize {
        if (_.kind == IpNetKind.V4) {
            return _.v4.formatCidr(out);
        }
        return _.v6.formatCidr(out);
    }
}

// ============================================================================
// 4. `Contains<T>` Trait & Concrete Impls (6th Trait from `ipnet`)
// ============================================================================

/// Provides a method to test if a network address contains either
/// another network address or an IP address (mirrors `ipnet::Contains<T>`).
pub trait Contains<T> {
    /// Returns `true` if `other` is contained within `self`.
    fn contains(other: T): bool;
}

impl Contains<Ipv4Net> for Ipv4Net {
    pub fn contains(other: Ipv4Net): bool {
        return _.network() <= other.network() && other.broadcast() <= _.broadcast();
    }
}

impl Contains<Ipv4Addr> for Ipv4Net {
    pub fn contains(other: Ipv4Addr): bool {
        return _.network() <= other.bits && other.bits <= _.broadcast();
    }
}

impl Contains<Ipv6Net> for Ipv6Net {
    pub fn contains(other: Ipv6Net): bool {
        return _.network() <= other.network() && other.broadcast() <= _.broadcast();
    }
}

impl Contains<Ipv6Addr> for Ipv6Net {
    pub fn contains(other: Ipv6Addr): bool {
        return _.network() <= other.bits && other.bits <= _.broadcast();
    }
}

impl Contains<IpNet> for IpNet {
    pub fn contains(other: IpNet): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.kind == IpNetKind.V4) {
            return _.v4.containsNet(other.v4);
        }
        return _.v6.containsNet(other.v6);
    }
}

impl Contains<IpAddr> for IpNet {
    pub fn contains(other: IpAddr): bool {
        if (_.kind == IpNetKind.V4 && other.kind == IpAddrKind.V4) {
            return _.v4.containsIp(other.v4.bits);
        }
        if (_.kind == IpNetKind.V6 && other.kind == IpAddrKind.V6) {
            return _.v6.containsIp(other.v6.bits);
        }
        return false;
    }
}

// ============================================================================
// 5. Subnet Iterators (`Ipv4Subnets`, `Ipv6Subnets`, `IpSubnets`)
// ============================================================================

fn maxU8(a: u8, b: u8): u8 {
    if (a > b) { return a; }
    return b;
}

/// Computes the largest valid IPv4 subnet starting at `start` that does not exceed `end`
/// and has prefix length `>= min_prefix_len` (mirrors `next_ipv4_subnet`).
pub fn nextIpv4Subnet(start: Ipv4Addr, end: Ipv4Addr, min_prefix_len: u8): Ipv4Net {
    const range: u32 = end.bits - start.bits;
    const range_lz: u32 = leadingZerosU32(range);
    const range_pl: u32 = if (range_lz + trailingOnesU32(range) == 32) { range_lz } else { range_lz + 1 };
    const start_pl: u32 = (32 as u32) - trailingZerosU32(start.bits);
    const new_prefix_len: u8 = maxU8(maxU8(range_pl as u8, start_pl as u8), min_prefix_len);
    return Ipv4Net{ addr: start.bits, prefix_len: new_prefix_len };
}

/// Computes the largest valid IPv6 subnet starting at `start` that does not exceed `end`
/// and has prefix length `>= min_prefix_len` (mirrors `next_ipv6_subnet`).
pub fn nextIpv6Subnet(start: Ipv6Addr, end: Ipv6Addr, min_prefix_len: u8): Ipv6Net {
    const range: u128 = end.bits - start.bits;
    const range_lz: u32 = leadingZerosU128(range);
    const range_pl: u32 = if (range_lz + trailingOnesU128(range) == 128) { range_lz } else { range_lz + 1 };
    const start_pl: u32 = (128 as u32) - trailingZerosU128(start.bits);
    const new_prefix_len: u8 = maxU8(maxU8(range_pl as u8, start_pl as u8), min_prefix_len);
    return Ipv6Net{ addr: start.bits, prefix_len: new_prefix_len };
}

/// An `Iterator` that generates IPv4 network addresses covering `[start, end]`
/// with prefix lengths `>= min_prefix_len` (mirrors `ipnet::Ipv4Subnets`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv4Subnets {
    /// Current inclusive lower bound.
    pub start: Ipv4Addr,
    /// Inclusive upper bound.
    pub end: Ipv4Addr,
    /// Minimum allowed prefix length.
    pub min_prefix_len: u8,
    /// Exhaustion sentinel for fused iteration.
    pub done: bool,

    /// Creates a new `Ipv4Subnets` iterator over `[start, end]`.
    pub static fn new(start: Ipv4Addr, end: Ipv4Addr, min_prefix_len: u8): Ipv4Subnets {
        return Ipv4Subnets{
            start: start,
            end: end,
            min_prefix_len: min_prefix_len,
            done: start.bits > end.bits,
        };
    }

    /// Yields the next largest valid `Ipv4Net`, or `null` when exhausted.
    pub fn next(*_): Ipv4Net? {
        if (_.done || _.start.bits > _.end.bits) {
            _.done = true;
            return null;
        }
        const net = nextIpv4Subnet(_.start, _.end, _.min_prefix_len);
        const bcast = net.broadcast();
        if (_.start.bits == _.end.bits || bcast == U32_MAX || bcast >= _.end.bits) {
            _.done = true;
        } else {
            _.start = Ipv4Addr{ bits: saturatingAddU32(bcast, 1) };
        }
        return net;
    }
}

/// An `Iterator` that generates IPv6 network addresses covering `[start, end]`
/// with prefix lengths `>= min_prefix_len` (mirrors `ipnet::Ipv6Subnets`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv6Subnets {
    /// Current inclusive lower bound.
    pub start: Ipv6Addr,
    /// Inclusive upper bound.
    pub end: Ipv6Addr,
    /// Minimum allowed prefix length.
    pub min_prefix_len: u8,
    /// Exhaustion sentinel for fused iteration.
    pub done: bool,

    /// Creates a new `Ipv6Subnets` iterator over `[start, end]`.
    pub static fn new(start: Ipv6Addr, end: Ipv6Addr, min_prefix_len: u8): Ipv6Subnets {
        return Ipv6Subnets{
            start: start,
            end: end,
            min_prefix_len: min_prefix_len,
            done: start.bits > end.bits,
        };
    }

    /// Yields the next largest valid `Ipv6Net`, or `null` when exhausted.
    pub fn next(*_): Ipv6Net? {
        if (_.done || _.start.bits > _.end.bits) {
            _.done = true;
            return null;
        }
        const net = nextIpv6Subnet(_.start, _.end, _.min_prefix_len);
        const bcast = net.broadcast();
        if (_.start.bits == _.end.bits || bcast == U128_MAX || bcast >= _.end.bits) {
            _.done = true;
        } else {
            _.start = Ipv6Addr{ bits: saturatingAddU128(bcast, 1) };
        }
        return net;
    }
}

/// An `Iterator` that generates `IpNet` addresses, either IPv4 or IPv6 (mirrors `ipnet::IpSubnets`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IpSubnets {
    /// Address family tag.
    pub kind: IpNetKind,
    /// IPv4 subnet iterator when `kind == IpNetKind.V4`.
    pub v4: Ipv4Subnets,
    /// IPv6 subnet iterator when `kind == IpNetKind.V6`.
    pub v6: Ipv6Subnets,

    /// Wraps an `Ipv4Subnets` iterator into `IpSubnets`.
    pub static fn fromV4(it: Ipv4Subnets): IpSubnets {
        return IpSubnets{
            kind: IpNetKind.V4,
            v4: it,
            v6: Ipv6Subnets.new(Ipv6Addr{ bits: 1 }, Ipv6Addr{ bits: 0 }, 0),
        };
    }

    /// Wraps an `Ipv6Subnets` iterator into `IpSubnets`.
    pub static fn fromV6(it: Ipv6Subnets): IpSubnets {
        return IpSubnets{
            kind: IpNetKind.V6,
            v4: Ipv4Subnets.new(Ipv4Addr{ bits: 1 }, Ipv4Addr{ bits: 0 }, 0),
            v6: it,
        };
    }

    /// Yields the next `IpNet`, or `null` when exhausted.
    pub fn next(*_): IpNet? {
        if (_.kind == IpNetKind.V4) {
            const nxt = _.v4.next();
            if (nxt == null) { return null; }
            return IpNet.fromV4(nxt ?? unreachable);
        }
        const nxt = _.v6.next();
        if (nxt == null) { return null; }
        return IpNet.fromV6(nxt ?? unreachable);
    }
}

// ============================================================================
// 6. Prefix Aggregation (`Ipv4Net::aggregate`, `Ipv6Net::aggregate`)
//    & Migrated Test-Helper Macros (`make_ipnet_vec!`, `make_ipv4/6_subnets_test!`)
// ============================================================================

/// Aggregates a slice of `Ipv4Net` prefixes into the minimal equivalent sorted set
/// of non-overlapping CIDR blocks, writing the result into `out` and returning the count.
pub fn aggregateIpv4Nets(input: []const Ipv4Net, out: []Ipv4Net): usize {
    if (input.len == 0 || out.len == 0) {
        return 0;
    }
    // Copy truncated intervals (start, end) and sort by start ascending
    let starts: [256]u32 = undefined;
    let ends: [256]u32 = undefined;
    const n: usize = if (input.len < 256) { input.len } else { 256 };
    let i: usize = 0;
    while (i < n) {
        const t = input[i].trunc();
        starts[i] = t.network();
        ends[i] = t.broadcast();
        i += 1;
    }
    // Insertion sort by (start, end)
    let si: usize = 1;
    while (si < n) {
        const ks = starts[si];
        const ke = ends[si];
        let j: usize = si;
        while (j > 0 && (starts[j - 1] > ks || (starts[j - 1] == ks && ends[j - 1] > ke))) {
            starts[j] = starts[j - 1];
            ends[j] = ends[j - 1];
            j -= 1;
        }
        starts[j] = ks;
        ends[j] = ke;
        si += 1;
    }
    // Merge overlapping or adjacent intervals and emit minimal CIDR blocks via Ipv4Subnets
    let out_len: usize = 0;
    let cur_start: u32 = starts[0];
    let cur_end: u32 = ends[0];
    let k: usize = 1;
    while (k < n) {
        if (starts[k] <= cur_end || (cur_end < U32_MAX && starts[k] == cur_end + 1)) {
            if (ends[k] > cur_end) {
                cur_end = ends[k];
            }
        } else {
            let sub = Ipv4Subnets.new(Ipv4Addr{ bits: cur_start }, Ipv4Addr{ bits: cur_end }, 0);
            while (out_len < out.len) {
                const nxt = sub.next();
                if (nxt == null) { break; }
                out[out_len] = nxt ?? unreachable;
                out_len += 1;
            }
            cur_start = starts[k];
            cur_end = ends[k];
        }
        k += 1;
    }
    let last_sub = Ipv4Subnets.new(Ipv4Addr{ bits: cur_start }, Ipv4Addr{ bits: cur_end }, 0);
    while (out_len < out.len) {
        const nxt = last_sub.next();
        if (nxt == null) { break; }
        out[out_len] = nxt ?? unreachable;
        out_len += 1;
    }
    return out_len;
}

/// Aggregates a slice of `Ipv6Net` prefixes into the minimal equivalent sorted set
/// of non-overlapping CIDR blocks, writing the result into `out` and returning the count.
pub fn aggregateIpv6Nets(input: []const Ipv6Net, out: []Ipv6Net): usize {
    if (input.len == 0 || out.len == 0) {
        return 0;
    }
    let starts: [256]u128 = undefined;
    let ends: [256]u128 = undefined;
    const n: usize = if (input.len < 256) { input.len } else { 256 };
    let i: usize = 0;
    while (i < n) {
        const t = input[i].trunc();
        starts[i] = t.network();
        ends[i] = t.broadcast();
        i += 1;
    }
    let si: usize = 1;
    while (si < n) {
        const ks = starts[si];
        const ke = ends[si];
        let j: usize = si;
        while (j > 0 && (starts[j - 1] > ks || (starts[j - 1] == ks && ends[j - 1] > ke))) {
            starts[j] = starts[j - 1];
            ends[j] = ends[j - 1];
            j -= 1;
        }
        starts[j] = ks;
        ends[j] = ke;
        si += 1;
    }
    let out_len: usize = 0;
    let cur_start: u128 = starts[0];
    let cur_end: u128 = ends[0];
    let k: usize = 1;
    while (k < n) {
        if (starts[k] <= cur_end || (cur_end < U128_MAX && starts[k] == cur_end + 1)) {
            if (ends[k] > cur_end) {
                cur_end = ends[k];
            }
        } else {
            let sub = Ipv6Subnets.new(Ipv6Addr{ bits: cur_start }, Ipv6Addr{ bits: cur_end }, 0);
            while (out_len < out.len) {
                const nxt = sub.next();
                if (nxt == null) { break; }
                out[out_len] = nxt ?? unreachable;
                out_len += 1;
            }
            cur_start = starts[k];
            cur_end = ends[k];
        }
        k += 1;
    }
    let last_sub = Ipv6Subnets.new(Ipv6Addr{ bits: cur_start }, Ipv6Addr{ bits: cur_end }, 0);
    while (out_len < out.len) {
        const nxt = last_sub.next();
        if (nxt == null) { break; }
        out[out_len] = nxt ?? unreachable;
        out_len += 1;
    }
    return out_len;
}

/// Parses a slice of CIDR strings into `out` (migrated from `macro_rules! make_ipnet_vec!`).
pub fn makeIpNetList(cidrs: []const string, out: []IpNet): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < cidrs.len && count < out.len) {
        const parsed = IpNet.parse(cidrs[i]);
        if (parsed != null) {
            out[count] = parsed ?? unreachable;
            count += 1;
        }
        i += 1;
    }
    return count;
}

/// Verifies that `Ipv4Subnets::new(start, end, min_prefix_len)` produces the exact expected CIDR list
/// (migrated from `macro_rules! make_ipv4_subnets_test!`).
pub fn verifyIpv4Subnets(
    start: Ipv4Addr,
    end: Ipv4Addr,
    min_prefix_len: u8,
    expected: []const Ipv4Net,
): bool {
    let iter = Ipv4Subnets.new(start, end, min_prefix_len);
    let idx: usize = 0;
    while (idx < expected.len) {
        const got = iter.next();
        if (got == null) {
            return false;
        }
        const g = got ?? unreachable;
        if (g.addr != expected[idx].addr || g.prefix_len != expected[idx].prefix_len) {
            return false;
        }
        idx += 1;
    }
    return iter.next() == null;
}

/// Verifies that `Ipv6Subnets::new(start, end, min_prefix_len)` produces the exact expected CIDR list
/// (migrated from `macro_rules! make_ipv6_subnets_test!`).
pub fn verifyIpv6Subnets(
    start: Ipv6Addr,
    end: Ipv6Addr,
    min_prefix_len: u8,
    expected: []const Ipv6Net,
): bool {
    let iter = Ipv6Subnets.new(start, end, min_prefix_len);
    let idx: usize = 0;
    while (idx < expected.len) {
        const got = iter.next();
        if (got == null) {
            return false;
        }
        const g = got ?? unreachable;
        if (g.addr != expected[idx].addr || g.prefix_len != expected[idx].prefix_len) {
            return false;
        }
        idx += 1;
    }
    return iter.next() == null;
}

// ============================================================================
// 7. Serde Compact Binary (5-byte / 17-byte) & Readable Serialization (src/ipnet_serde.rs)
// ============================================================================

/// Serializes an `Ipv4Net` into 5 compact bytes `[o0, o1, o2, o3, prefix_len]`.
@cfg(CFG_SERDE)
pub fn serializeIpv4NetCompact(net: Ipv4Net): [5]u8 {
    const o = net.addrV4().octets();
    return [o[0], o[1], o[2], o[3], net.prefix_len];
}

/// Deserializes an `Ipv4Net` from 5 compact bytes `[o0, o1, o2, o3, prefix_len]`.
@cfg(CFG_SERDE)
pub fn deserializeIpv4NetCompact(b: [5]u8): Ipv4Net? {
    const addr = Ipv4Addr.new(b[0], b[1], b[2], b[3]);
    return Ipv4Net.new(addr.bits, b[4]);
}

/// Serializes an `Ipv6Net` into 17 compact bytes `[o0..o15, prefix_len]`.
@cfg(CFG_SERDE)
pub fn serializeIpv6NetCompact(net: Ipv6Net): [17]u8 {
    const o = net.addrV6().octets();
    let out: [17]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        out[i] = o[i];
        i += 1;
    }
    out[16] = net.prefix_len;
    return out;
}

/// Deserializes an `Ipv6Net` from 17 compact bytes `[o0..o15, prefix_len]`.
@cfg(CFG_SERDE)
pub fn deserializeIpv6NetCompact(b: [17]u8): Ipv6Net? {
    let octs: [16]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        octs[i] = b[i];
        i += 1;
    }
    const addr = Ipv6Addr.fromOctets(octs);
    return Ipv6Net.new(addr.bits, b[16]);
}

/// Serializes an `IpNet` in tagged compact binary form (`0 + 5 bytes` for V4, `1 + 17 bytes` for V6),
/// returning the number of bytes written (`6` or `18`), or `null` if `out` is too small.
@cfg(CFG_SERDE)
pub fn serializeIpNetCompact(net: IpNet, out: []u8): usize? {
    if (net.kind == IpNetKind.V4) {
        if (out.len < 6) { return null; }
        const b = serializeIpv4NetCompact(net.v4);
        out[0] = 0;
        let i: usize = 0;
        while (i < 5) {
            out[1 + i] = b[i];
            i += 1;
        }
        return 6;
    }
    if (out.len < 18) { return null; }
    const b = serializeIpv6NetCompact(net.v6);
    out[0] = 1;
    let i: usize = 0;
    while (i < 17) {
        out[1 + i] = b[i];
        i += 1;
    }
    return 18;
}

/// Deserializes an `IpNet` from tagged compact binary bytes (`0 + 5 bytes` or `1 + 17 bytes`).
@cfg(CFG_SERDE)
pub fn deserializeIpNetCompact(data: []const u8): IpNet? {
    if (data.len == 0) {
        return null;
    }
    if (data[0] == 0) {
        if (data.len < 6) { return null; }
        const b: [5]u8 = [data[1], data[2], data[3], data[4], data[5]];
        const v4 = deserializeIpv4NetCompact(b);
        if (v4 == null) { return null; }
        return IpNet.fromV4(v4 ?? unreachable);
    }
    if (data[0] == 1) {
        if (data.len < 18) { return null; }
        let b: [17]u8 = undefined;
        let i: usize = 0;
        while (i < 17) {
            b[i] = data[1 + i];
            i += 1;
        }
        const v6 = deserializeIpv6NetCompact(b);
        if (v6 == null) { return null; }
        return IpNet.fromV6(v6 ?? unreachable);
    }
    return null;
}

// ============================================================================
// 8. JSON Schema Metadata (1:1 port of ipnet_schemars_08.rs & ipnet_schemars_1.rs)
// ============================================================================

/// JSON Schema specification record mirroring `schemars::schema::SchemaObject`.
@cfg(CFG_SCHEMARS08)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct JsonSchemaSpec {
    /// Schema type name (`"Ipv4Net"`, `"Ipv6Net"`, `"IpNet"`).
    pub name: string,
    /// Human-readable title.
    pub title: string,
    /// Human-readable description.
    pub description: string,
    /// Maximum string length (`18` for IPv4 CIDR, `43` for IPv6 CIDR, `0` for union).
    pub max_length: u32,
    /// Validation regex pattern (empty for `oneOf` union).
    pub pattern: string,
    /// First example value.
    pub example_a: string,
    /// Second example value.
    pub example_b: string,
    /// `true` if this schema is a `oneOf` union of IPv4 and IPv6 schemas.
    pub is_one_of: bool,
}

/// Trait for JSON Schema generation (mirrors `schemars::JsonSchema`).
@cfg(CFG_SCHEMARS08)
pub trait JsonSchema {
    /// Returns the schema name for this type.
    static fn schemaName(): string;
    /// Returns the `JsonSchemaSpec` describing this type.
    static fn jsonSchema(): JsonSchemaSpec;
}

@cfg(CFG_SCHEMARS08)
impl JsonSchema for Ipv4Net {
    pub static fn schemaName(): string {
        return "Ipv4Net";
    }

    pub static fn jsonSchema(): JsonSchemaSpec {
        return JsonSchemaSpec{
            name: "Ipv4Net",
            title: "IPv4 network",
            description: "An IPv4 address with prefix length",
            max_length: 18,
            pattern: "^(?:(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9][0-9]|[0-9])\\.){3}(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9][0-9]|[0-9])\\/(?:3[0-2]|[1-2][0-9]|[0-9])$",
            example_a: "0.0.0.0/0",
            example_b: "192.168.0.0/24",
            is_one_of: false,
        };
    }
}

@cfg(CFG_SCHEMARS08)
impl JsonSchema for Ipv6Net {
    pub static fn schemaName(): string {
        return "Ipv6Net";
    }

    pub static fn jsonSchema(): JsonSchemaSpec {
        return JsonSchemaSpec{
            name: "Ipv6Net",
            title: "IPv6 network",
            description: "An IPv6 address with prefix length",
            max_length: 43,
            pattern: "^[0-9A-Fa-f:\\.]+\\/(?:[0-9]|[1-9][0-9]|1[0-1][0-9]|12[0-8])$",
            example_a: "::/0",
            example_b: "fd00::/32",
            is_one_of: false,
        };
    }
}

@cfg(CFG_SCHEMARS1)
impl JsonSchema for IpNet {
    pub static fn schemaName(): string {
        return "IpNet";
    }

    pub static fn jsonSchema(): JsonSchemaSpec {
        return JsonSchemaSpec{
            name: "IpNet",
            title: "IP network",
            description: "An IPv4 or IPv6 address with prefix length",
            max_length: 43,
            pattern: "",
            example_a: "192.168.0.0/24",
            example_b: "fd00::/32",
            is_one_of: true,
        };
    }
}
