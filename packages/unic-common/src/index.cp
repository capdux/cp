// Source: crates.io/unic-common@0.9.0 (https://github.com/open-i18n/rust-unic/, MIT/Apache-2.0) | Upstream LOC: 110 -> CP LOC: 112 (101.8%)
//
// UNIC — Common Utilities
//
// Provides common types, algorithms, and package metadata shared across
// UNIC (Unicode and Internationalization) components.
// Ported 1:1 from `unic-common` v0.9.0 (`src/lib.rs`, `src/pkg_info.rs`, `src/version.rs`).

const std = @import("std");

// ============================================================================
// Package Metadata (mirrors `src/pkg_info.rs`)
// ============================================================================

/// UNIC component version.
pub const PKG_VERSION: string = "0.9.0";

/// UNIC component name.
pub const PKG_NAME: string = "unic-common";

/// UNIC component description.
pub const PKG_DESCRIPTION: string = "UNIC — Common Utilities";

// ============================================================================
// Version Data Types (mirrors `src/version.rs`)
// ============================================================================

/// Ordering comparison result mirroring `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Represents a *Unicode Version* type.
///
/// UNIC's *Unicode Version* type is used for Unicode datasets and specifications,
/// including The Unicode Standard (TUS), Unicode Character Database (UCD),
/// Common Local Data Repository (CLDR), IDNA, Emoji, etc.
pub struct UnicodeVersion {
    /// Major version.
    pub major: u16,
    /// Minor version.
    pub minor: u16,
    /// Micro (or Update) version.
    pub micro: u16,

    /// Construct a new `UnicodeVersion` from major, minor, and micro components.
    pub static fn init(major: u16, minor: u16, micro: u16): UnicodeVersion {
        return UnicodeVersion { major: major, minor: minor, micro: micro };
    }

    /// Default `UnicodeVersion` (`0.0.0`).
    pub static fn default(): UnicodeVersion {
        return UnicodeVersion { major: 0, minor: 0, micro: 0 };
    }

    /// Convert from `(u8, u8, u8)` (mirrors `From<core::char::UnicodeVersion>`).
    pub static fn fromU8Tuple(major: u8, minor: u8, micro: u8): UnicodeVersion {
        return UnicodeVersion {
            major: major as u16,
            minor: minor as u16,
            micro: micro as u16,
        };
    }

    /// Equality comparison (`PartialEq` / `Eq`).
    pub fn eql(other: UnicodeVersion): bool {
        return _.major == other.major && _.minor == other.minor && _.micro == other.micro;
    }

    /// Lexicographical ordering (`Ord` / `PartialOrd`).
    pub fn cmp(other: UnicodeVersion): Ordering {
        if (_.major < other.major) { return Ordering.Less; }
        if (_.major > other.major) { return Ordering.Greater; }
        if (_.minor < other.minor) { return Ordering.Less; }
        if (_.minor > other.minor) { return Ordering.Greater; }
        if (_.micro < other.micro) { return Ordering.Less; }
        if (_.micro > other.micro) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn lt(other: UnicodeVersion): bool { return _.cmp(other) == Ordering.Less; }
    pub fn le(other: UnicodeVersion): bool { return _.cmp(other) != Ordering.Greater; }
    pub fn gt(other: UnicodeVersion): bool { return _.cmp(other) == Ordering.Greater; }
    pub fn ge(other: UnicodeVersion): bool { return _.cmp(other) != Ordering.Less; }

    /// Deterministic hash (`Hash`).
    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        h = (h ^ (_.major as u64)) *% 1099511628211;
        h = (h ^ (_.minor as u64)) *% 1099511628211;
        h = (h ^ (_.micro as u64)) *% 1099511628211;
        return h;
    }

    /// Format as `"major.minor.micro"` into a caller-provided buffer (`fmt::Display`).
    pub fn fmtBuf(buf: []u8): ![]const u8 {
        return try std.fmt.bufPrint(buf, "{d}.{d}.{d}", .{ _.major, _.minor, _.micro });
    }

    /// Format as `"major.minor.micro"` allocating with `alloc`.
    pub fn fmtAlloc(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "{d}.{d}.{d}", .{ _.major, _.minor, _.micro });
    }
}

/// Convenience namespace mirroring `unic_common::version`.
const _ThisMod = @This();
pub const version = struct {
    pub const UnicodeVersion = _ThisMod.UnicodeVersion;
};
