// Source: crates.io/unic-ucd-version@0.9.0 (https://github.com/open-i18n/rust-unic/, MIT/Apache-2.0) | Upstream LOC: 68 -> CP LOC: 70 (102.9%)
//
// UNIC — UCD — Version
//
// A component of `unic`: Unicode and Internationalization Crates.
// Core package indicating the version of the Unicode Character Database (UCD)
// in use across UNIC UCD components.
// Ported 1:1 from `unic-ucd-version` v0.9.0 (`src/lib.rs`, `src/pkg_info.rs`,
// `src/unicode_version.rs`, and `tables/unicode_version.rsv`).

import { UnicodeVersion, Ordering } from "unic-common";

// Re-export `UnicodeVersion` and `Ordering` from `unic-common` (mirrors `pub use unic_common::version::UnicodeVersion`).
pub { UnicodeVersion, Ordering };

// ============================================================================
// Package Metadata (mirrors `src/pkg_info.rs`)
// ============================================================================

/// UNIC component version.
pub const PKG_VERSION: string = "0.9.0";

/// UNIC component name.
pub const PKG_NAME: string = "unic-ucd-version";

/// UNIC component description.
pub const PKG_DESCRIPTION: string = "UNIC — UCD — Version";

// ============================================================================
// Unicode Version Constant (mirrors `src/unicode_version.rs` + `tables/unicode_version.rsv`)
// ============================================================================

/// The Version of The Unicode Standard (https://www.unicode.org/versions/)
/// of the Unicode Character Database in use.
///
/// Upstream `tables/unicode_version.rsv` encodes Unicode 10.0.0.
pub const UNICODE_VERSION: UnicodeVersion = UnicodeVersion {
    major: 10,
    minor: 0,
    micro: 0,
};

/// Return the UCD `UnicodeVersion` constant.
pub fn unicodeVersion(): UnicodeVersion {
    return UNICODE_VERSION;
}

/// Check whether the embedded UCD version is at least `(major, minor, micro)`.
pub fn isAtLeast(major: u16, minor: u16, micro: u16): bool {
    const target = UnicodeVersion.init(major, minor, micro);
    return !UNICODE_VERSION.lt(target);
}

/// Compare the embedded UCD version against another `UnicodeVersion`.
pub fn compareVersion(other: UnicodeVersion): Ordering {
    return UNICODE_VERSION.cmp(other);
}

/// Validate the UNIC internal release schedule invariant for `UNICODE_VERSION`:
/// major version > 0 and minor version == 0.
pub fn isValidUnicodeVersion(ver: UnicodeVersion): bool {
    return ver.major > 0 && ver.minor == 0;
}

/// Return the Unicode version as a `(u8, u8, u8)`-compatible major/minor/micro check.
pub fn matchesTuple(major: u16, minor: u16, micro: u16): bool {
    return UNICODE_VERSION.major == major &&
        UNICODE_VERSION.minor == minor &&
        UNICODE_VERSION.micro == micro;
}
