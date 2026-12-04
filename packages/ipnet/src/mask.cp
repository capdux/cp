// Source: crates.io/ipnet@2.12.2 (src/mask.rs)
// Network mask to prefix-length conversion, bit-counting primitives, and PrefixLenError.

import {
    U32_MAX,
    U128_MAX,
    Ipv4Addr,
    Ipv6Addr,
    IpAddrKind,
    IpAddr,
} from "./ipext.cp";

// ============================================================================
// 1. PrefixLenError & Display Trait
// ============================================================================

/// Display formatting trait for error and network types (mirrors `core::fmt::Display`).
pub trait IpDisplay {
    /// Returns a human-readable string description.
    fn fmtDisplay(): string;
}

/// An error which can be returned when the prefix length is invalid (mirrors `ipnet::PrefixLenError`).
///
/// Valid prefix lengths are 0 to 32 for IPv4 and 0 to 128 for IPv6.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixLenError {
    /// Invalid prefix length value or sentinel.
    pub code: u8,

    /// Constructs a default `PrefixLenError`.
    pub static fn init(): PrefixLenError {
        return PrefixLenError{ code: 0 };
    }

    /// Constructs a `PrefixLenError` recording the rejected prefix length.
    pub static fn withValue(prefix_len: u8): PrefixLenError {
        return PrefixLenError{ code: prefix_len };
    }
}

impl IpDisplay for PrefixLenError {
    pub fn fmtDisplay(): string {
        return "invalid IP prefix length";
    }
}

// ============================================================================
// 2. Bit-Counting Primitives (leading_ones, leading_zeros, trailing_zeros, trailing_ones)
// ============================================================================

/// Counts the number of leading 1-bits in a `u32`.
pub fn leadingOnesU32(val: u32): u32 {
    let count: u32 = 0;
    let mask: u32 = 2147483648; // 0x8000_0000
    while (count < 32 && (val & mask) != 0) {
        count += 1;
        mask = mask >> 1;
    }
    return count;
}

/// Counts the number of leading 0-bits in a `u32`.
pub fn leadingZerosU32(val: u32): u32 {
    let count: u32 = 0;
    let mask: u32 = 2147483648; // 0x8000_0000
    while (count < 32 && (val & mask) == 0) {
        count += 1;
        mask = mask >> 1;
    }
    return count;
}

/// Counts the number of trailing 0-bits in a `u32`.
pub fn trailingZerosU32(val: u32): u32 {
    if (val == 0) {
        return 32;
    }
    let count: u32 = 0;
    let v = val;
    while ((v & 1) == 0) {
        count += 1;
        v = v >> 1;
    }
    return count;
}

/// Counts the number of trailing 1-bits in a `u32`.
pub fn trailingOnesU32(val: u32): u32 {
    let count: u32 = 0;
    let v = val;
    while (count < 32 && (v & 1) != 0) {
        count += 1;
        v = v >> 1;
    }
    return count;
}

/// Counts the number of leading 1-bits in a `u128`.
pub fn leadingOnesU128(val: u128): u32 {
    let count: u32 = 0;
    let mask: u128 = (1 as u128) << 127;
    while (count < 128 && (val & mask) != 0) {
        count += 1;
        mask = mask >> 1;
    }
    return count;
}

/// Counts the number of leading 0-bits in a `u128`.
pub fn leadingZerosU128(val: u128): u32 {
    let count: u32 = 0;
    let mask: u128 = (1 as u128) << 127;
    while (count < 128 && (val & mask) == 0) {
        count += 1;
        mask = mask >> 1;
    }
    return count;
}

/// Counts the number of trailing 0-bits in a `u128`.
pub fn trailingZerosU128(val: u128): u32 {
    if (val == 0) {
        return 128;
    }
    let count: u32 = 0;
    let v = val;
    while ((v & 1) == 0) {
        count += 1;
        v = v >> 1;
    }
    return count;
}

/// Counts the number of trailing 1-bits in a `u128`.
pub fn trailingOnesU128(val: u128): u32 {
    let count: u32 = 0;
    let v = val;
    while (count < 128 && (v & 1) != 0) {
        count += 1;
        v = v >> 1;
    }
    return count;
}

// ============================================================================
// 3. Mask-to-Prefix & Prefix-to-Mask Conversions (1:1 port of src/mask.rs)
// ============================================================================

/// Builds a 32-bit IPv4 network mask from `prefix_len` (`0..=32`).
pub fn ipv4NetmaskFromPrefix(prefix_len: u8): u32 {
    if (prefix_len == 0) {
        return 0;
    }
    if (prefix_len >= 32) {
        return U32_MAX;
    }
    const shift: u5 = (32 - prefix_len) as u5;
    return U32_MAX << shift;
}

/// Builds a 128-bit IPv6 network mask from `prefix_len` (`0..=128`).
pub fn ipv6NetmaskFromPrefix(prefix_len: u8): u128 {
    if (prefix_len == 0) {
        return 0;
    }
    if (prefix_len >= 128) {
        return U128_MAX;
    }
    const shift: u7 = (128 - prefix_len) as u7;
    return U128_MAX << shift;
}

/// Converts a raw `u32` IPv4 network mask into a prefix length (`0..=32`),
/// or `null` if the mask bits are not contiguous leading ones.
pub fn ipv4MaskToPrefixU32(mask: u32): u8? {
    const prefix = leadingOnesU32(mask);
    if (prefix == 32) {
        return 32;
    }
    const shift: u5 = prefix as u5;
    if ((mask << shift) == 0) {
        return prefix as u8;
    }
    return null;
}

/// Converts a raw `u128` IPv6 network mask into a prefix length (`0..=128`),
/// or `null` if the mask bits are not contiguous leading ones.
pub fn ipv6MaskToPrefixU128(mask: u128): u8? {
    const prefix = leadingOnesU128(mask);
    if (prefix == 128) {
        return 128;
    }
    const shift: u7 = prefix as u7;
    if ((mask << shift) == 0) {
        return prefix as u8;
    }
    return null;
}

/// Converts an `Ipv4Addr` network mask into a prefix length (mirrors `ipv4_mask_to_prefix`).
///
/// Returns `null` if the mask is invalid (equivalent to `Err(PrefixLenError)`).
pub fn ipv4MaskToPrefix(mask: Ipv4Addr): u8? {
    return ipv4MaskToPrefixU32(mask.bits);
}

/// Converts an `Ipv6Addr` network mask into a prefix length (mirrors `ipv6_mask_to_prefix`).
///
/// Returns `null` if the mask is invalid (equivalent to `Err(PrefixLenError)`).
pub fn ipv6MaskToPrefix(mask: Ipv6Addr): u8? {
    return ipv6MaskToPrefixU128(mask.bits);
}

/// Converts an `IpAddr` network mask into a prefix length (mirrors `ip_mask_to_prefix`).
///
/// Returns `null` if the mask is invalid (equivalent to `Err(PrefixLenError)`).
pub fn ipMaskToPrefix(mask: IpAddr): u8? {
    if (mask.kind == IpAddrKind.V4) {
        return ipv4MaskToPrefix(mask.v4);
    }
    return ipv6MaskToPrefix(mask.v6);
}
