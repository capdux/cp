// BitString operations for IPv4/IPv6 addresses and CIDR prefixes
// Mirrors crates.io/cidr@0.3.2 bitstring feature support
const std = @import("std");
import {
    Ipv4Addr,
    Ipv6Addr,
    v4PrefixMask,
    v6PrefixMask,
} from "./address.cp";
import { Ipv4Cidr } from "./cidr_v4.cp";
import { Ipv6Cidr } from "./cidr_v6.cp";

// ============================================================================
// IPv4 BitString operations (bit 0 = MSB, bit 31 = LSB)
// ============================================================================

/// Read bit `ndx` (0 = MSB, 31 = LSB) of an `Ipv4Addr`.
pub fn v4GetBit(addr: Ipv4Addr, ndx: u8) -> bool {
    if (ndx >= 32) return false;
    const shift: u5 = @intCast(31 - ndx);
    return ((addr.toBits() >> shift) & 1) != 0;
}

/// Set or clear bit `ndx` (0 = MSB, 31 = LSB) of an `Ipv4Addr`.
pub fn v4SetBit(addr: Ipv4Addr, ndx: u8, val: bool) -> Ipv4Addr {
    if (ndx >= 32) return addr;
    const shift: u5 = @intCast(31 - ndx);
    const mask: u32 = @as(u32, 1) << shift;
    const bits = addr.toBits();
    return Ipv4Addr.fromBits(if (val) (bits | mask) else (bits & ~mask));
}

/// Flip bit `ndx` (0 = MSB, 31 = LSB) of an `Ipv4Addr`.
pub fn v4FlipBit(addr: Ipv4Addr, ndx: u8) -> Ipv4Addr {
    if (ndx >= 32) return addr;
    const shift: u5 = @intCast(31 - ndx);
    return Ipv4Addr.fromBits(addr.toBits() ^ (@as(u32, 1) << shift));
}

/// Number of leading identical bits between two `Ipv4Addr`s (`0..=32`).
pub fn v4CommonPrefixLen(a: Ipv4Addr, b: Ipv4Addr) -> u8 {
    return @intCast(@clz(a.toBits() ^ b.toBits()));
}

/// Shared prefix length between two `Ipv4Cidr` bitstrings (`0..=min(a.len, b.len)`).
pub fn v4CidrSharedPrefixLen(a: Ipv4Cidr, b: Ipv4Cidr) -> u8 {
    const common = v4CommonPrefixLen(a.firstAddress(), b.firstAddress());
    const min_len = if (a.networkLength() < b.networkLength()) a.networkLength() else b.networkLength();
    return if (common < min_len) common else min_len;
}

/// Longest common `Ipv4Cidr` prefix of `a` and `b`.
pub fn v4CidrSharedPrefix(a: Ipv4Cidr, b: Ipv4Cidr) -> Ipv4Cidr {
    const plen = v4CidrSharedPrefixLen(a, b);
    return Ipv4Cidr.newMasked(a.firstAddress(), plen) catch unreachable;
}

/// Clip an `Ipv4Cidr` to at most `new_len` bits (zeroing truncated bits).
pub fn v4CidrClip(c: Ipv4Cidr, new_len: u8) -> Ipv4Cidr {
    if (new_len >= c.networkLength()) return c;
    return Ipv4Cidr.newMasked(c.firstAddress(), new_len) catch unreachable;
}

/// Append a single bit (`false` = 0, `true` = 1) to an `Ipv4Cidr`, returning `null` if already `/32`.
pub fn v4CidrAppendBit(c: Ipv4Cidr, bit: bool) -> Ipv4Cidr? {
    const cur_len = c.networkLength();
    if (cur_len >= 32) return null;
    const addr = v4SetBit(c.firstAddress(), cur_len, bit);
    return Ipv4Cidr.newUnchecked(addr, cur_len + 1);
}

/// Return the left child (`appendBit(false)`) of an `Ipv4Cidr`, or `null` if `/32`.
pub fn v4CidrLeftChild(c: Ipv4Cidr) -> Ipv4Cidr? {
    return v4CidrAppendBit(c, false);
}

/// Return the right child (`appendBit(true)`) of an `Ipv4Cidr`, or `null` if `/32`.
pub fn v4CidrRightChild(c: Ipv4Cidr) -> Ipv4Cidr? {
    return v4CidrAppendBit(c, true);
}

/// Return the sibling prefix (flipping the last prefix bit), or `null` if `/0`.
pub fn v4CidrSibling(c: Ipv4Cidr) -> Ipv4Cidr? {
    const len = c.networkLength();
    if (len == 0) return null;
    const flipped = v4FlipBit(c.firstAddress(), len - 1);
    return Ipv4Cidr.newUnchecked(flipped, len);
}

/// Returns true if `a` and `b` are exact sibling prefixes that merge into one `/len - 1` supernet.
pub fn v4CidrAreSiblings(a: Ipv4Cidr, b: Ipv4Cidr) -> bool {
    if (a.networkLength() == 0 or a.networkLength() != b.networkLength()) return false;
    if (sib := v4CidrSibling(a)) {
        return sib.eql(b);
    }
    return false;
}

/// Returns true if bit `ndx` of `c`'s prefix is 1 (`ndx < c.networkLength()`).
pub fn v4CidrGetBit(c: Ipv4Cidr, ndx: u8) -> bool? {
    if (ndx >= c.networkLength()) return null;
    return v4GetBit(c.firstAddress(), ndx);
}

/// Lexicographical bitstring prefix check: true if `prefix` is a prefix of `target`.
pub fn v4CidrIsPrefixOf(prefix: Ipv4Cidr, target: Ipv4Cidr) -> bool {
    return prefix.containsCidr(target);
}

/// Return the next adjacent `Ipv4Cidr` of the same prefix length, or `null` on wraparound.
pub fn v4CidrNextAdjacent(c: Ipv4Cidr) -> Ipv4Cidr? {
    const last_bits = c.lastAddress().toBits();
    if (last_bits == 0xffffffff) return null;
    return Ipv4Cidr.newUnchecked(Ipv4Addr.fromBits(last_bits + 1), c.networkLength());
}

/// Return the previous adjacent `Ipv4Cidr` of the same prefix length, or `null` on underflow.
pub fn v4CidrPrevAdjacent(c: Ipv4Cidr) -> Ipv4Cidr? {
    const first_bits = c.firstAddress().toBits();
    if (first_bits == 0) return null;
    const host_size: u32 = @intCast(c.hostCount());
    return Ipv4Cidr.newUnchecked(Ipv4Addr.fromBits(first_bits - host_size), c.networkLength());
}

// ============================================================================
// IPv6 BitString operations (bit 0 = MSB, bit 127 = LSB)
// ============================================================================

/// Read bit `ndx` (0 = MSB, 127 = LSB) of an `Ipv6Addr`.
pub fn v6GetBit(addr: Ipv6Addr, ndx: u8) -> bool {
    if (ndx >= 128) return false;
    const shift: u7 = @intCast(127 - ndx);
    return ((addr.toBits() >> shift) & 1) != 0;
}

/// Set or clear bit `ndx` (0 = MSB, 127 = LSB) of an `Ipv6Addr`.
pub fn v6SetBit(addr: Ipv6Addr, ndx: u8, val: bool) -> Ipv6Addr {
    if (ndx >= 128) return addr;
    const shift: u7 = @intCast(127 - ndx);
    const mask: u128 = @as(u128, 1) << shift;
    const bits = addr.toBits();
    return Ipv6Addr.fromBits(if (val) (bits | mask) else (bits & ~mask));
}

/// Flip bit `ndx` (0 = MSB, 127 = LSB) of an `Ipv6Addr`.
pub fn v6FlipBit(addr: Ipv6Addr, ndx: u8) -> Ipv6Addr {
    if (ndx >= 128) return addr;
    const shift: u7 = @intCast(127 - ndx);
    return Ipv6Addr.fromBits(addr.toBits() ^ (@as(u128, 1) << shift));
}

/// Number of leading identical bits between two `Ipv6Addr`s (`0..=128`).
pub fn v6CommonPrefixLen(a: Ipv6Addr, b: Ipv6Addr) -> u8 {
    return @intCast(@clz(a.toBits() ^ b.toBits()));
}

/// Shared prefix length between two `Ipv6Cidr` bitstrings (`0..=min(a.len, b.len)`).
pub fn v6CidrSharedPrefixLen(a: Ipv6Cidr, b: Ipv6Cidr) -> u8 {
    const common = v6CommonPrefixLen(a.firstAddress(), b.firstAddress());
    const min_len = if (a.networkLength() < b.networkLength()) a.networkLength() else b.networkLength();
    return if (common < min_len) common else min_len;
}

/// Longest common `Ipv6Cidr` prefix of `a` and `b`.
pub fn v6CidrSharedPrefix(a: Ipv6Cidr, b: Ipv6Cidr) -> Ipv6Cidr {
    const plen = v6CidrSharedPrefixLen(a, b);
    return Ipv6Cidr.newMasked(a.firstAddress(), plen) catch unreachable;
}

/// Clip an `Ipv6Cidr` to at most `new_len` bits.
pub fn v6CidrClip(c: Ipv6Cidr, new_len: u8) -> Ipv6Cidr {
    if (new_len >= c.networkLength()) return c;
    return Ipv6Cidr.newMasked(c.firstAddress(), new_len) catch unreachable;
}

/// Append a single bit to an `Ipv6Cidr`, returning `null` if already `/128`.
pub fn v6CidrAppendBit(c: Ipv6Cidr, bit: bool) -> Ipv6Cidr? {
    const cur_len = c.networkLength();
    if (cur_len >= 128) return null;
    const addr = v6SetBit(c.firstAddress(), cur_len, bit);
    return Ipv6Cidr.newUnchecked(addr, cur_len + 1);
}

/// Return the left child (`appendBit(false)`) of an `Ipv6Cidr`, or `null` if `/128`.
pub fn v6CidrLeftChild(c: Ipv6Cidr) -> Ipv6Cidr? {
    return v6CidrAppendBit(c, false);
}

/// Return the right child (`appendBit(true)`) of an `Ipv6Cidr`, or `null` if `/128`.
pub fn v6CidrRightChild(c: Ipv6Cidr) -> Ipv6Cidr? {
    return v6CidrAppendBit(c, true);
}

/// Return the sibling prefix (flipping the last prefix bit), or `null` if `/0`.
pub fn v6CidrSibling(c: Ipv6Cidr) -> Ipv6Cidr? {
    const len = c.networkLength();
    if (len == 0) return null;
    const flipped = v6FlipBit(c.firstAddress(), len - 1);
    return Ipv6Cidr.newUnchecked(flipped, len);
}

/// Returns true if `a` and `b` are exact sibling prefixes that merge into one `/len - 1` supernet.
pub fn v6CidrAreSiblings(a: Ipv6Cidr, b: Ipv6Cidr) -> bool {
    if (a.networkLength() == 0 or a.networkLength() != b.networkLength()) return false;
    if (sib := v6CidrSibling(a)) {
        return sib.eql(b);
    }
    return false;
}

/// Returns true if bit `ndx` of `c`'s prefix is 1 (`ndx < c.networkLength()`).
pub fn v6CidrGetBit(c: Ipv6Cidr, ndx: u8) -> bool? {
    if (ndx >= c.networkLength()) return null;
    return v6GetBit(c.firstAddress(), ndx);
}

/// Lexicographical bitstring prefix check: true if `prefix` is a prefix of `target`.
pub fn v6CidrIsPrefixOf(prefix: Ipv6Cidr, target: Ipv6Cidr) -> bool {
    return prefix.containsCidr(target);
}

/// Return the next adjacent `Ipv6Cidr` of the same prefix length, or `null` on wraparound.
pub fn v6CidrNextAdjacent(c: Ipv6Cidr) -> Ipv6Cidr? {
    const last_bits = c.lastAddress().toBits();
    if (last_bits == std.math.maxInt(u128)) return null;
    return Ipv6Cidr.newUnchecked(Ipv6Addr.fromBits(last_bits + 1), c.networkLength());
}
