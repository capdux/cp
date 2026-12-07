// Error types for cidr (crates.io/cidr@0.3.2 src/errors.rs)
const std = @import("std");
import { Family } from "./address.cp";

/// Unified CP error set returned by fallible `cidr` constructors and parsers.
pub const CidrError = error{
    /// Network prefix length exceeded the address family bit width (>32 for IPv4, >128 for IPv6).
    NetworkLengthTooLong,
    /// Host bits were non-zero when constructing a strict `Cidr` network.
    InvalidHostPart,
    /// Failed to parse an IPv4 or IPv6 address.
    AddrParseError,
    /// Failed to parse the `/prefix` length suffix.
    NetworkLengthParseError,
    /// Two addresses supplied to an `InetPair` do not share the same network prefix.
    NotInSharedNetwork,
    /// Mismatched IPv4 vs IPv6 address families.
    FamilyMismatch,
    /// Invalid binary tag or truncated buffer during binary deserialization.
    InvalidBinaryFormat,
    /// Destination formatting buffer was too small.
    BufferTooSmall,
    /// Allocator out of memory.
    OutOfMemory,
};

/// Detailed error info for network length overflow (mirrors `NetworkLengthTooLongError`).
pub struct NetworkLengthTooLongError {
    length: usize,
    family: Family,

    pub static fn new(length: usize, family: Family) -> NetworkLengthTooLongError {
        return NetworkLengthTooLongError {
            length: length,
            family: family,
        };
    }

    pub fn maxLen() -> u8 {
        return _.family.len();
    }

    pub fn description() -> []const u8 {
        return "network length too long";
    }

    pub fn formatBuf(buf: []u8) -> []const u8 {
        const fam_name: []const u8 = switch (_.family) {
            .Ipv4 => "Ipv4",
            .Ipv6 => "Ipv6",
        };
        return std.fmt.bufPrint(
            buf,
            "Network length {d} is too long for {s} (maximum: {d})",
            .{ _.length, fam_name, _.family.len() },
        ) catch "";
    }

    pub fn eql(other: NetworkLengthTooLongError) -> bool {
        return _.length == other.length and _.family == other.family;
    }
}

/// Detailed network parse error union (mirrors `NetworkParseError`).
pub const NetworkParseError = union(enum) {
    InvalidHostPart,
    AddrParseError,
    NetworkLengthParseError,
    NetworkLengthTooLongError: NetworkLengthTooLongError,

    pub fn description() -> []const u8 {
        return switch (_.*) {
            .InvalidHostPart => "host part of address was not zero",
            .AddrParseError => "couldn't parse address in network",
            .NetworkLengthParseError => "couldn't parse length in network",
            .NetworkLengthTooLongError => "invalid length for network",
        };
    }

    pub fn toError() -> CidrError {
        return switch (_.*) {
            .InvalidHostPart => CidrError.InvalidHostPart,
            .AddrParseError => CidrError.AddrParseError,
            .NetworkLengthParseError => CidrError.NetworkLengthParseError,
            .NetworkLengthTooLongError => CidrError.NetworkLengthTooLong,
        };
    }
};

/// Detailed error union for `InetPair` construction (mirrors `InetTupleError`).
pub const InetTupleError = union(enum) {
    NotInSharedNetwork,
    NetworkLengthTooLongError: NetworkLengthTooLongError,

    pub fn description() -> []const u8 {
        return switch (_.*) {
            .NotInSharedNetwork => "addresses not in shared network",
            .NetworkLengthTooLongError => "invalid length for network",
        };
    }

    pub fn toError() -> CidrError {
        return switch (_.*) {
            .NotInSharedNetwork => CidrError.NotInSharedNetwork,
            .NetworkLengthTooLongError => CidrError.NetworkLengthTooLong,
        };
    }
};

/// Return a human-readable description string for any `CidrError`.
pub fn errorDescription(err: CidrError) -> []const u8 {
    return switch (err) {
        CidrError.NetworkLengthTooLong => "network length too long",
        CidrError.InvalidHostPart => "host part of address was not zero",
        CidrError.AddrParseError => "couldn't parse IP address",
        CidrError.NetworkLengthParseError => "couldn't parse network length",
        CidrError.NotInSharedNetwork => "addresses not in shared network",
        CidrError.FamilyMismatch => "IP address family mismatch",
        CidrError.InvalidBinaryFormat => "invalid binary CIDR/Inet encoding",
        CidrError.BufferTooSmall => "formatting buffer too small",
        CidrError.OutOfMemory => "out of memory",
    };
}
