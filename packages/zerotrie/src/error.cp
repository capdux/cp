// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// Error types, builder options, feature flags, and low-level helpers for `zerotrie`.
// Mirrors Rust `zerotrie-0.2.4/src/{error.rs, options.rs, helpers.rs}`.

/// Feature flag corresponding to Cargo `alloc` feature.
pub const FEATURE_ALLOC: bool = true;
/// Feature flag corresponding to Cargo `litemap` feature.
pub const FEATURE_LITEMAP: bool = true;
/// Feature flag corresponding to Cargo `serde` feature.
pub const FEATURE_SERDE: bool = true;
/// Feature flag corresponding to Cargo `dense` feature.
pub const FEATURE_DENSE: bool = true;
/// Feature flag corresponding to Cargo `zerovec` feature.
pub const FEATURE_ZEROVEC: bool = true;
/// Feature flag corresponding to Cargo `zerofrom` feature.
pub const FEATURE_ZEROFROM: bool = true;
/// Feature flag corresponding to Cargo `databake` feature.
pub const FEATURE_DATABAKE: bool = false;
/// Feature flag corresponding to Cargo `yoke` feature.
pub const FEATURE_YOKE: bool = false;

// ============================================================================
// Core Error & Display Traits
// ============================================================================

/// Trait for types that provide a human-readable diagnostic message.
/// Mirrors `core::fmt::Display` for `ZeroTrieBuildError`.
pub trait DisplayMessage {
    /// Returns the canonical human-readable display string.
    fn displayMessage(): string;
}

/// Trait for error types in the `zerotrie` crate.
/// Mirrors `core::error::Error`.
pub trait TrieError {
    /// Returns the short error description string.
    fn description(): string;

    /// Returns a numeric error code suitable for FFI or logging.
    fn errorCode(): u8;
}

// ============================================================================
// ZeroTrieBuildError (error.rs)
// ============================================================================

/// Error types for the `zerotrie` crate.
///
/// Mirrors Rust `zerotrie::ZeroTrieBuildError` (`#[non_exhaustive]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ZeroTrieBuildError {
    /// Non-ASCII data was added to an ASCII-only trie.
    /// Display: `"Non-ASCII cannot be added to an ASCII-only trie"`
    NonAsciiError,
    /// The trie reached its maximum supported capacity.
    /// Display: `"Reached maximum capacity of trie"`
    CapacityExceeded,
    /// The builder could not solve the perfect hash function.
    /// Display: `"Failed to solve the perfect hash function. This is rare! Please report your case to the ICU4X team."`
    CouldNotSolvePerfectHash,
    /// Mixed-case data was added to a case-insensitive trie.
    /// Display: `"Mixed-case data added to case-insensitive trie"`
    MixedCase,
    /// Strings were added to a trie containing the delimiter.
    /// Display: `"Delimiter is contained in one or more strings"`
    IllegalDelimiter,

    /// Returns the human-readable display message matching `displaydoc::Display`.
    pub fn display(): string {
        match (_) {
            ZeroTrieBuildError.NonAsciiError => {
                return "Non-ASCII cannot be added to an ASCII-only trie";
            }
            ZeroTrieBuildError.CapacityExceeded => {
                return "Reached maximum capacity of trie";
            }
            ZeroTrieBuildError.CouldNotSolvePerfectHash => {
                return "Failed to solve the perfect hash function. This is rare! Please report your case to the ICU4X team.";
            }
            ZeroTrieBuildError.MixedCase => {
                return "Mixed-case data added to case-insensitive trie";
            }
            ZeroTrieBuildError.IllegalDelimiter => {
                return "Delimiter is contained in one or more strings";
            }
        }
    }

    /// Returns the stable numeric error discriminant (1..=5).
    pub fn code(): u8 {
        match (_) {
            ZeroTrieBuildError.NonAsciiError => {
                return 1;
            }
            ZeroTrieBuildError.CapacityExceeded => {
                return 2;
            }
            ZeroTrieBuildError.CouldNotSolvePerfectHash => {
                return 3;
            }
            ZeroTrieBuildError.MixedCase => {
                return 4;
            }
            ZeroTrieBuildError.IllegalDelimiter => {
                return 5;
            }
        }
    }

    /// Reconstructs a `ZeroTrieBuildError` from its numeric code, or `null` if invalid.
    pub static fn fromCode(err_code: u8): ZeroTrieBuildError? {
        if (err_code == 1) {
            return ZeroTrieBuildError.NonAsciiError;
        }
        if (err_code == 2) {
            return ZeroTrieBuildError.CapacityExceeded;
        }
        if (err_code == 3) {
            return ZeroTrieBuildError.CouldNotSolvePerfectHash;
        }
        if (err_code == 4) {
            return ZeroTrieBuildError.MixedCase;
        }
        if (err_code == 5) {
            return ZeroTrieBuildError.IllegalDelimiter;
        }
        return null;
    }

    /// Returns `true` if switching to a more general trie variant (e.g.,
    /// `ZeroTriePerfectHash` or `ZeroTrieExtendedCapacity`) can resolve this error.
    pub fn isRecoverableWithUpgradedVariant(): bool {
        match (_) {
            ZeroTrieBuildError.NonAsciiError => {
                return true;
            }
            ZeroTrieBuildError.CapacityExceeded => {
                return true;
            }
            ZeroTrieBuildError.CouldNotSolvePerfectHash => {
                return false;
            }
            ZeroTrieBuildError.MixedCase => {
                return false;
            }
            ZeroTrieBuildError.IllegalDelimiter => {
                return false;
            }
        }
    }
}

impl DisplayMessage for ZeroTrieBuildError {
    fn displayMessage(): string {
        return _.display();
    }
}

impl TrieError for ZeroTrieBuildError {
    fn description(): string {
        return _.display();
    }

    fn errorCode(): u8 {
        return _.code();
    }
}

// ============================================================================
// Builder & Reader Options (options.rs)
// ============================================================================

/// Whether to use the perfect hash function in the `ZeroTrie`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PhfMode {
    /// Use binary search for all branch nodes.
    BinaryOnly,
    /// Use the perfect hash function for large branch nodes (`N >= 16`).
    UsePhf,

    /// Encodes the PHF mode as a bitflag for Serde binary serialization.
    @cfg(FEATURE_SERDE)
    pub fn toU8Flag(): u8 {
        match (_) {
            PhfMode.BinaryOnly => {
                return 0x0;
            }
            PhfMode.UsePhf => {
                return 0x1;
            }
        }
    }

    /// Decodes `PhfMode` from a Serde flags byte.
    @cfg(FEATURE_SERDE)
    pub static fn fromU8Flag(flags: u8): PhfMode {
        if ((flags & 0x1) != 0) {
            return PhfMode.UsePhf;
        }
        return PhfMode.BinaryOnly;
    }
}

/// Whether to support non-ASCII data in the `ZeroTrie`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AsciiMode {
    /// Support only ASCII, returning `NonAsciiError` if non-ASCII is found.
    AsciiOnly,
    /// Support all data, creating span nodes for non-ASCII bytes.
    BinarySpans,

    /// Encodes the ASCII mode as a bitflag for Serde binary serialization.
    @cfg(FEATURE_SERDE)
    pub fn toU8Flag(): u8 {
        match (_) {
            AsciiMode.AsciiOnly => {
                return 0x0;
            }
            AsciiMode.BinarySpans => {
                return 0x2;
            }
        }
    }

    /// Decodes `AsciiMode` from a Serde flags byte.
    @cfg(FEATURE_SERDE)
    pub static fn fromU8Flag(flags: u8): AsciiMode {
        if ((flags & 0x2) != 0) {
            return AsciiMode.BinarySpans;
        }
        return AsciiMode.AsciiOnly;
    }
}

/// Whether to enforce a limit to the capacity of the `ZeroTrie`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CapacityMode {
    /// Return an error if the trie requires a branch of more than 2^32 bytes (`w > 3`).
    Normal,
    /// Construct the trie without returning a capacity error.
    Extended,

    /// Encodes the capacity mode as a bitflag for Serde binary serialization.
    @cfg(FEATURE_SERDE)
    pub fn toU8Flag(): u8 {
        match (_) {
            CapacityMode.Normal => {
                return 0x0;
            }
            CapacityMode.Extended => {
                return 0x4;
            }
        }
    }

    /// Decodes `CapacityMode` from a Serde flags byte.
    @cfg(FEATURE_SERDE)
    pub static fn fromU8Flag(flags: u8): CapacityMode {
        if ((flags & 0x4) != 0) {
            return CapacityMode.Extended;
        }
        return CapacityMode.Normal;
    }
}

/// How to handle strings with mixed ASCII case at a node, such as `"abc"` and `"Abc"`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CaseSensitivity {
    /// Allow all strings and sort them by byte value.
    Sensitive,
    /// Reject strings with different case and sort them as if `to_ascii_lowercase` is called.
    IgnoreCase,

    /// Encodes case sensitivity as a bitflag for Serde binary serialization.
    @cfg(FEATURE_SERDE)
    pub fn toU8Flag(): u8 {
        match (_) {
            CaseSensitivity.Sensitive => {
                return 0x0;
            }
            CaseSensitivity.IgnoreCase => {
                return 0x8;
            }
        }
    }

    /// Decodes `CaseSensitivity` from a Serde flags byte.
    @cfg(FEATURE_SERDE)
    pub static fn fromU8Flag(flags: u8): CaseSensitivity {
        if ((flags & 0x8) != 0) {
            return CaseSensitivity.IgnoreCase;
        }
        return CaseSensitivity.Sensitive;
    }
}

/// Combined internal options for building and reading a `ZeroTrie`.
///
/// Mirrors Rust `zerotrie::options::ZeroTrieBuilderOptions`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ZeroTrieBuilderOptions {
    /// Branch lookup strategy (binary search vs. perfect hash).
    pub phf_mode: PhfMode,
    /// Byte domain support (ASCII-only vs. arbitrary binary spans).
    pub ascii_mode: AsciiMode,
    /// Maximum offset width enforcement (normal <= 2^32 vs. extended).
    pub capacity_mode: CapacityMode,
    /// ASCII case matching behavior (sensitive vs. ignore-case).
    pub case_sensitivity: CaseSensitivity,

    /// Encodes all four option modes into a single Serde tag byte.
    ///
    /// Canonical tag values:
    /// - `ZeroTrieSimpleAscii`: `0x00`
    /// - `ZeroTriePerfectHash`: `0x03` (`UsePhf | BinarySpans`)
    /// - `ZeroTrieExtendedCapacity`: `0x07` (`UsePhf | BinarySpans | Extended`)
    /// - `ZeroAsciiIgnoreCaseTrie`: `0x08` (`IgnoreCase`)
    @cfg(FEATURE_SERDE)
    pub fn toU8Flags(): u8 {
        return _.phf_mode.toU8Flag()
            | _.ascii_mode.toU8Flag()
            | _.capacity_mode.toU8Flag()
            | _.case_sensitivity.toU8Flag();
    }

    /// Reconstructs options from a Serde tag byte, returning `null` if unknown high bits are set.
    @cfg(FEATURE_SERDE)
    pub static fn fromU8Flags(flags: u8): ZeroTrieBuilderOptions? {
        if ((flags & 0xF0) != 0) {
            return null;
        }
        return ZeroTrieBuilderOptions {
            phf_mode: PhfMode.fromU8Flag(flags),
            ascii_mode: AsciiMode.fromU8Flag(flags),
            capacity_mode: CapacityMode.fromU8Flag(flags),
            case_sensitivity: CaseSensitivity.fromU8Flag(flags),
        };
    }

    /// Returns `true` if binary spans are enabled.
    pub fn usesBinarySpans(): bool {
        return _.ascii_mode == AsciiMode.BinarySpans;
    }

    /// Returns `true` if perfect hash branch nodes are enabled.
    pub fn usesPhf(): bool {
        return _.phf_mode == PhfMode.UsePhf;
    }

    /// Returns `true` if extended capacity (`w > 3`) is enabled.
    pub fn usesExtendedCapacity(): bool {
        return _.capacity_mode == CapacityMode.Extended;
    }

    /// Returns `true` if ASCII case-insensitive matching is enabled.
    pub fn isIgnoreCase(): bool {
        return _.case_sensitivity == CaseSensitivity.IgnoreCase;
    }

    /// Preset options for `ZeroTrieSimpleAscii` (`flags = 0x00`).
    pub static fn simpleAscii(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions {
            phf_mode: PhfMode.BinaryOnly,
            ascii_mode: AsciiMode.AsciiOnly,
            capacity_mode: CapacityMode.Normal,
            case_sensitivity: CaseSensitivity.Sensitive,
        };
    }

    /// Preset options for `ZeroAsciiIgnoreCaseTrie` (`flags = 0x08`).
    pub static fn asciiIgnoreCase(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions {
            phf_mode: PhfMode.BinaryOnly,
            ascii_mode: AsciiMode.AsciiOnly,
            capacity_mode: CapacityMode.Normal,
            case_sensitivity: CaseSensitivity.IgnoreCase,
        };
    }

    /// Preset options for `ZeroTriePerfectHash` (`flags = 0x03`).
    pub static fn perfectHash(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions {
            phf_mode: PhfMode.UsePhf,
            ascii_mode: AsciiMode.BinarySpans,
            capacity_mode: CapacityMode.Normal,
            case_sensitivity: CaseSensitivity.Sensitive,
        };
    }

    /// Preset options for `ZeroTrieExtendedCapacity` (`flags = 0x07`).
    pub static fn extendedCapacity(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions {
            phf_mode: PhfMode.UsePhf,
            ascii_mode: AsciiMode.BinarySpans,
            capacity_mode: CapacityMode.Extended,
            case_sensitivity: CaseSensitivity.Sensitive,
        };
    }
}

/// Canonical Serde flags byte for `ZeroTrieSimpleAscii`.
pub const FLAGS_SIMPLE_ASCII: u8 = 0x00;
/// Canonical Serde flags byte for `ZeroTriePerfectHash`.
pub const FLAGS_PERFECT_HASH: u8 = 0x03;
/// Canonical Serde flags byte for `ZeroTrieExtendedCapacity`.
pub const FLAGS_EXTENDED_CAPACITY: u8 = 0x07;
/// Canonical Serde flags byte for `ZeroAsciiIgnoreCaseTrie`.
pub const FLAGS_ASCII_IGNORE_CASE: u8 = 0x08;

/// Trait implemented by each concrete `ZeroTrie` variant to expose its compile-time options.
///
/// Mirrors Rust `zerotrie::options::ZeroTrieWithOptions`.
pub trait ZeroTrieWithOptions {
    /// Returns the builder/reader options governing this trie variant.
    fn trieOptions(): ZeroTrieBuilderOptions;

    /// Returns the Serde binary format flags byte for this trie variant.
    fn trieFlags(): u8;
}

// ============================================================================
// Low-level Slice, Unwrap, Formatting, and ASCII Helpers (helpers.rs)
// ============================================================================

/// Result of splitting a byte slice into `(left, right)` at an index.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ByteSliceSplit {
    /// Prefix subslice `[0..mid]`.
    pub left: []const u8,
    /// Suffix subslice `[mid..len]`.
    pub right: []const u8,
    /// `true` if `mid <= slice.len`, `false` if clamped due to GIGO/corrupt trie data.
    pub in_bounds: bool,
}

/// Result of splitting off the first byte from a byte slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ByteSplitFirst {
    /// The first byte of the slice (0 if empty).
    pub first: u8,
    /// Remaining bytes after the first byte.
    pub rest: []const u8,
    /// `true` if the slice was non-empty.
    pub ok: bool,
}

/// Trait providing bounds-safe GIGO slice splitting.
/// Mirrors Rust `zerotrie::helpers::MaybeSplitAt`.
pub trait MaybeSplitAt {
    /// Like `slice::split_at`, but never panics in release mode: returns `(self, &[])`
    /// when `mid > self.len`.
    fn debugSplitAt(mid: usize): ByteSliceSplit;
}

/// Trait providing GIGO option unwrapping with a fallback value.
/// Mirrors Rust `zerotrie::helpers::DebugUnwrapOr`.
pub trait DebugUnwrapOrUsize {
    /// Unwraps the value or returns `gigo_value` when absent.
    fn debugUnwrapOr(gigo_value: usize): usize;
}

/// Splits `slice` at `mid`. If `mid > slice.len`, returns `(slice, &[])` with
/// `in_bounds = false` (matching Rust `MaybeSplitAt::debug_split_at`).
pub fn debugSplitAt(slice: []const u8, mid: usize): ByteSliceSplit {
    if (mid <= slice.len) {
        return ByteSliceSplit {
            left: slice[0..mid],
            right: slice[mid..slice.len],
            in_bounds: true,
        };
    }
    return ByteSliceSplit {
        left: slice,
        right: slice[slice.len..slice.len],
        in_bounds: false,
    };
}

/// Checked split at `mid`, returning `null` if `mid > slice.len`.
/// Mirrors Rust `slice::split_at_checked`.
pub fn splitAtChecked(slice: []const u8, mid: usize): ByteSliceSplit? {
    if (mid > slice.len) {
        return null;
    }
    return ByteSliceSplit {
        left: slice[0..mid],
        right: slice[mid..slice.len],
        in_bounds: true,
    };
}

/// Splits off the first byte of `slice`, returning `ok = false` if empty.
/// Mirrors Rust `slice::split_first`.
pub fn splitFirstByte(slice: []const u8): ByteSplitFirst {
    if (slice.len == 0) {
        return ByteSplitFirst {
            first: 0,
            rest: slice,
            ok: false,
        };
    }
    return ByteSplitFirst {
        first: slice[0],
        rest: slice[1..slice.len],
        ok: true,
    };
}

/// Safe subslice `slice[start..end]`, returning an empty slice on invalid bounds.
/// Mirrors Rust `slice.get(p..q).debug_unwrap_or(&[])`.
pub fn debugSubslice(slice: []const u8, start: usize, end: usize): []const u8 {
    if (start <= end && end <= slice.len) {
        return slice[start..end];
    }
    return slice[0..0];
}

// ============================================================================
// Migrated Rust `macro_rules! debug_unwrap!` (`helpers.rs:39-61`)
// ============================================================================

/// Migrated from Rust `macro_rules! debug_unwrap!` (`helpers.rs:39`).
/// Unwraps an optional `usize`, returning `fallback` when `null`.
pub fn debugUnwrapUsize(opt: usize?, fallback: usize): usize {
    if (v := opt) {
        return v;
    }
    return fallback;
}

/// Migrated from Rust `macro_rules! debug_unwrap!` (`helpers.rs:39`).
/// Unwraps an optional `u8`, returning `fallback` when `null`.
pub fn debugUnwrapByte(opt: u8?, fallback: u8): u8 {
    if (v := opt) {
        return v;
    }
    return fallback;
}

/// Migrated from Rust `macro_rules! debug_unwrap!` (`helpers.rs:39`).
/// Safely reads `slice[idx]`, returning `fallback` when `idx >= slice.len`.
pub fn debugGetByteOr(slice: []const u8, idx: usize, fallback: u8): u8 {
    if (idx < slice.len) {
        return slice[idx];
    }
    return fallback;
}

/// Safely reads `slice[idx]`, returning `null` when `idx >= slice.len`.
pub fn getByteChecked(slice: []const u8, idx: usize): u8? {
    if (idx < slice.len) {
        return slice[idx];
    }
    return null;
}

/// The maximum number of base-10 digits required for rendering a `usize` (64-bit: 20 digits).
/// Mirrors Rust `zerotrie::helpers::MAX_USIZE_LEN_AS_DIGITS`.
pub const MAX_USIZE_LEN_AS_DIGITS: usize = 20;

/// Formatted integer buffer returned by `constFmtInt`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FmtIntBuffer {
    /// Fixed-capacity ASCII buffer (prefix + decimal digits, space-padded).
    pub bytes: [64]u8,
    /// Active length of the formatted output.
    pub len: usize,

    /// Returns the formatted bytes as a slice.
    pub fn asSlice(): []const u8 {
        return _.bytes[0.._.len];
    }
}

/// Formats a `usize` into a space-padded ASCII buffer with the given `prefix`
/// and target total length `target_len`.
///
/// Mirrors Rust `zerotrie::helpers::const_fmt_int`.
pub fn constFmtInt(prefix: []const u8, value: usize, target_len: usize): FmtIntBuffer {
    let out_len: usize = if (target_len <= 64) { target_len } else { 64 };
    let output: [64]u8 = [0x20; 64];
    let i: usize = 0;
    while (i < prefix.len && i < out_len) {
        output[i] = prefix[i];
        i = i + 1;
    }
    let int_only: [MAX_USIZE_LEN_AS_DIGITS]u8 = [0x20; MAX_USIZE_LEN_AS_DIGITS];
    let val: usize = value;
    let pos: usize = MAX_USIZE_LEN_AS_DIGITS - 1;
    while (true) {
        let digit: u8 = (val % 10) as u8;
        int_only[pos] = digit + 48;
        val = val / 10;
        if (val == 0) {
            break;
        }
        if (pos == 0) {
            break;
        }
        pos = pos - 1;
    }
    let j: usize = prefix.len;
    while (pos < MAX_USIZE_LEN_AS_DIGITS && j < out_len) {
        output[j] = int_only[pos];
        j = j + 1;
        pos = pos + 1;
    }
    return FmtIntBuffer {
        bytes: output,
        len: out_len,
    };
}

// ============================================================================
// ASCII & Byte Comparison / Binary Search Utilities
// ============================================================================

/// Returns `true` if `b` is a 7-bit ASCII byte (`0x00..=0x7F`).
pub fn isAsciiByte(b: u8): bool {
    return b < 128;
}

/// Returns `true` if `b` is an ASCII alphabetic character (`A-Z` or `a-z`).
pub fn isAsciiAlphabetic(b: u8): bool {
    return (b >= 65 && b <= 90) || (b >= 97 && b <= 122);
}

/// Converts an ASCII uppercase byte (`A-Z`) to lowercase (`a-z`); leaves other bytes unchanged.
pub fn toAsciiLowercase(b: u8): u8 {
    if (b >= 65 && b <= 90) {
        return b + 32;
    }
    return b;
}

/// Returns `true` if two bytes are equal ignoring ASCII case.
pub fn eqIgnoreAsciiCase(a: u8, b: u8): bool {
    return toAsciiLowercase(a) == toAsciiLowercase(b);
}

/// Returns `true` if all bytes in `s` are 7-bit ASCII.
pub fn isAllAsciiBytes(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] >= 128) {
            return false;
        }
        i = i + 1;
    }
    return true;
}

/// Returns `true` if `a` and `b` have identical length and byte contents.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i = i + 1;
    }
    return true;
}

/// Lexicographical comparison of two byte slices: returns `-1` if `a < b`, `0` if `a == b`, `1` if `a > b`.
pub fn cmpBytesLex(a: []const u8, b: []const u8): i8 {
    let min_len: usize = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) {
            return -1;
        }
        if (a[i] > b[i]) {
            return 1;
        }
        i = i + 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

/// Case-insensitive ASCII lexicographical comparison of two byte slices.
pub fn cmpBytesIgnoreAsciiCase(a: []const u8, b: []const u8): i8 {
    let min_len: usize = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) {
        let ca: u8 = toAsciiLowercase(a[i]);
        let cb: u8 = toAsciiLowercase(b[i]);
        if (ca < cb) {
            return -1;
        }
        if (ca > cb) {
            return 1;
        }
        i = i + 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

/// Binary searches a sorted byte slice `haystack` for `needle`.
/// Returns the matching index or `null` if not found.
pub fn binarySearchByte(haystack: []const u8, needle: u8): usize? {
    let lo: usize = 0;
    let hi: usize = haystack.len;
    while (lo < hi) {
        let mid: usize = lo + ((hi - lo) >> 1);
        let cur: u8 = haystack[mid];
        if (cur == needle) {
            return mid;
        }
        if (cur < needle) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

/// Binary searches a byte slice sorted by `toAsciiLowercase` for `needle` (case-insensitive).
/// Returns the matching index or `null` if not found.
pub fn binarySearchByteIgnoreCase(haystack: []const u8, needle: u8): usize? {
    let target: u8 = toAsciiLowercase(needle);
    let lo: usize = 0;
    let hi: usize = haystack.len;
    while (lo < hi) {
        let mid: usize = lo + ((hi - lo) >> 1);
        let cur: u8 = toAsciiLowercase(haystack[mid]);
        if (cur == target) {
            return mid;
        }
        if (cur < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

/// Computes the number of leading zero bits in a `usize` (64-bit platform).
pub fn leadingZerosUsize(v: usize): usize {
    if (v == 0) {
        return 64;
    }
    let n: usize = 0;
    let x: usize = v;
    if ((x & 0xFFFFFFFF00000000) == 0) {
        n = n + 32;
        x = x << 32;
    }
    if ((x & 0xFFFF000000000000) == 0) {
        n = n + 16;
        x = x << 16;
    }
    if ((x & 0xFF00000000000000) == 0) {
        n = n + 8;
        x = x << 8;
    }
    if ((x & 0xF000000000000000) == 0) {
        n = n + 4;
        x = x << 4;
    }
    if ((x & 0xC000000000000000) == 0) {
        n = n + 2;
        x = x << 2;
    }
    if ((x & 0x8000000000000000) == 0) {
        n = n + 1;
    }
    return n;
}

/// Computes the byte-width parameter `w` for a branch offset table of `total_length`.
/// Matches Rust `(usize::BITS - total_length.leading_zeros() - 1) / 8`.
pub fn computeOffsetWidth(total_length: usize): usize {
    if (total_length == 0) {
        return 0;
    }
    let lz: usize = leadingZerosUsize(total_length);
    if (lz >= 63) {
        return 0;
    }
    return (64 - lz - 1) / 8;
}
