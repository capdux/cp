// Source: crates.io/uncased@0.9.10 (https://github.com/SergioBenitez/uncased, MIT OR Apache-2.0) | Upstream LOC: 700 -> CP LOC: 654 (93.4%)
//
// Case-preserving, ASCII case-insensitive `no_std`-friendly string types.
//
// An *uncased* string is case-preserving. That is, the string itself contains
// cased characters, but comparison (including ordering, equality, and hashing)
// is ASCII case-insensitive.
//
// ## Unicode
//
// This package *does not* perform Unicode case-folding; only ASCII letters
// `A`..=`Z` and `a`..=`z` are folded for equality, ordering, and hashing.
// Non-ASCII UTF-8 bytes are preserved and compared verbatim.

import { CpVec } from "cap:col";

// ============================================================================
// Ordering & Hashing Primitives
// ============================================================================

/// Result of a lexicographical comparison (mirrors `core::cmp::Ordering`).
pub enum Ordering {
    /// An ordering where a compared value is less than another.
    Less,
    /// An ordering where a compared value is equal to another.
    Equal,
    /// An ordering where a compared value is greater than another.
    Greater,

    /// Returns `true` if `self` is `Ordering.Less`.
    pub fn isLt(): bool {
        return _ == Ordering.Less;
    }

    /// Returns `true` if `self` is `Ordering.Equal`.
    pub fn isEq(): bool {
        return _ == Ordering.Equal;
    }

    /// Returns `true` if `self` is `Ordering.Greater`.
    pub fn isGt(): bool {
        return _ == Ordering.Greater;
    }

    /// Reverses the `Ordering` (`Less` <-> `Greater`, `Equal` unchanged).
    pub fn reverse(): Ordering {
        return switch (_) {
            Ordering.Less => Ordering.Greater,
            Ordering.Equal => Ordering.Equal,
            Ordering.Greater => Ordering.Less,
        };
    }

    /// Chains two orderings: returns `self` if non-equal, otherwise `other`.
    pub fn then(other: Ordering): Ordering {
        return switch (_) {
            Ordering.Equal => other,
            Ordering.Less => Ordering.Less,
            Ordering.Greater => Ordering.Greater,
        };
    }
}

/// A trait for hashing an arbitrary stream of bytes (mirrors `core::hash::Hasher`).
pub trait Hasher {
    /// Returns the hash value for the values written so far.
    fn finish(): u64;

    /// Writes a slice of bytes into this `Hasher`.
    fn write(*_, bytes: []const u8);

    /// Writes a single byte into this `Hasher`.
    fn writeU8(*_, byte: u8);
}

/// FNV-1a 64-bit hasher for deterministic ASCII case-insensitive hashing.
pub struct Fnv1aHasher {
    pub state: u64 = 0xcbf29ce484222325;

    /// Creates a new `Fnv1aHasher` initialized with the FNV-1a 64-bit offset basis.
    pub static fn init(): Fnv1aHasher {
        return Fnv1aHasher { state: 0xcbf29ce484222325 };
    }

    /// Returns the finalized 64-bit FNV-1a hash digest.
    pub fn finish(): u64 {
        return _.state;
    }

    /// Writes a single byte into the hasher state.
    pub fn writeU8(*_, byte: u8) {
        _.state ^= byte as u64;
        _.state = _.state *% 0x00000100000001b3;
    }

    /// Writes a byte slice into the hasher state.
    pub fn write(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.writeU8(bytes[i]);
            i += 1;
        }
    }
}

impl Hasher for Fnv1aHasher {
    fn finish(): u64 {
        return _.state;
    }

    fn write(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.writeU8(bytes[i]);
            i += 1;
        }
    }

    fn writeU8(*_, byte: u8) {
        _.state ^= byte as u64;
        _.state = _.state *% 0x00000100000001b3;
    }
}

// ============================================================================
// ASCII Case-Insensitive Core Helpers
// ============================================================================

/// Converts a single ASCII byte to lowercase (`'A'..'Z'` -> `'a'..'z'`).
/// Non-ASCII and non-uppercase bytes are returned unchanged.
pub fn toAsciiLowercaseByte(b: u8): u8 {
    if (b >= 65 && b <= 90) {
        return b + 32;
    }
    return b;
}

/// Converts a single ASCII byte to uppercase (`'a'..'z'` -> `'A'..'Z'`).
/// Non-ASCII and non-lowercase bytes are returned unchanged.
pub fn toAsciiUppercaseByte(b: u8): u8 {
    if (b >= 97 && b <= 122) {
        return b - 32;
    }
    return b;
}

/// Returns `true` if byte slices `a` and `b` are equal ignoring ASCII case.
pub fn eqBytesIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (toAsciiLowercaseByte(a[i]) != toAsciiLowercaseByte(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Compares two byte slices lexicographically ignoring ASCII case.
///
/// Mirrors Rust `UncasedStr::cmp`, which compares characters mapped via
/// `to_ascii_lowercase()`. Because UTF-8 preserves Unicode codepoint ordering
/// and ASCII folding only affects single-byte values `0x41..=0x5A`, byte-wise
/// comparison after ASCII lowercasing yields the exact same total order.
pub fn cmpBytesIgnoreAsciiCase(a: []const u8, b: []const u8): Ordering {
    let min_len: usize = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        const ca = toAsciiLowercaseByte(a[i]);
        const cb = toAsciiLowercaseByte(b[i]);
        if (ca < cb) {
            return Ordering.Less;
        }
        if (ca > cb) {
            return Ordering.Greater;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return Ordering.Less;
    }
    if (a.len > b.len) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Hashes a byte slice after folding each byte via `toAsciiLowercaseByte`.
pub fn hashBytesIgnoreAsciiCase(bytes: []const u8): u64 {
    let hasher = Fnv1aHasher.init();
    let i: usize = 0;
    while (i < bytes.len) {
        hasher.writeU8(toAsciiLowercaseByte(bytes[i]));
        i += 1;
    }
    return hasher.finish();
}

/// Returns `true` if `s1` and `s2` are equal without considering ASCII case.
///
/// Equivalent to `UncasedStr.init(s1).equals(UncasedStr.init(s2))`.
///
/// Example:
/// - `eq("ENV", "env") == true`
/// - `eq("bRoWN", "BROWN") == true`
/// - `eq("dogs are COOL!", "DOGS are cool!") == true`
pub fn eq(s1: string, s2: string): bool {
    return eqBytesIgnoreAsciiCase(s1, s2);
}

// ============================================================================
// AsUncased Trait (mirrors `src/as_uncased.rs`)
// ============================================================================

/// Helper trait to convert string-like values to an `UncasedStr`.
///
/// Mirrors `uncased::AsUncased`.
pub trait AsUncased {
    /// Convert `self` to an `UncasedStr`.
    fn asUncased(): UncasedStr;
}

// ============================================================================
// UncasedStr — Borrowed Uncased String (mirrors `src/borrowed.rs`)
// ============================================================================

/// A cost-free reference to an uncased (case-insensitive, case-preserving)
/// ASCII string.
///
/// Mirrors `uncased::UncasedStr`.
pub struct UncasedStr {
    pub raw: string = "";

    /// Cost-free conversion from a `string` slice to an `UncasedStr`.
    pub static fn init(s: string): UncasedStr {
        return UncasedStr { raw: s };
    }

    /// Alias for `UncasedStr.init`, mirroring `From<&str> for &UncasedStr`.
    pub static fn fromStr(s: string): UncasedStr {
        return UncasedStr { raw: s };
    }

    /// Returns `self` as a `string` slice, preserving original casing.
    pub fn asStr(): string {
        return _.raw;
    }

    /// Returns the underlying UTF-8 bytes of `self`, preserving original casing.
    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    /// Returns the length, in bytes, of `self`.
    pub fn len(): usize {
        return _.raw.len;
    }

    /// Returns `true` if `self` has a length of zero bytes.
    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    /// Returns `true` if `self` starts with any ASCII casing of `prefix`;
    /// otherwise, returns `false`.
    ///
    /// Non-ASCII bytes must match exactly (e.g. `"Bèe"` starts with `"bè"`,
    /// not `"Be"`).
    pub fn startsWith(prefix: string): bool {
        if (prefix.len > _.raw.len) {
            return false;
        }
        return eqBytesIgnoreAsciiCase(_.raw[0..prefix.len], prefix);
    }

    /// Returns `true` if `self` ends with any ASCII casing of `suffix`;
    /// otherwise, returns `false`.
    pub fn endsWith(suffix: string): bool {
        if (suffix.len > _.raw.len) {
            return false;
        }
        const offset = _.raw.len - suffix.len;
        return eqBytesIgnoreAsciiCase(_.raw[offset.._.raw.len], suffix);
    }

    /// Returns a sub-slice `[start..end]` as an `UncasedStr` (mirrors `Index<Range>`).
    /// Clamps out-of-range bounds safely to avoid panics.
    pub fn slice(start: usize, end: usize): UncasedStr {
        let s = start;
        let e = end;
        if (e > _.raw.len) {
            e = _.raw.len;
        }
        if (s > e) {
            s = e;
        }
        return UncasedStr { raw: _.raw[s..e] };
    }

    /// Returns the sub-slice `[start..len]` as an `UncasedStr` (mirrors `Index<RangeFrom>`).
    pub fn sliceFrom(start: usize): UncasedStr {
        return _.slice(start, _.raw.len);
    }

    /// Returns the sub-slice `[0..end]` as an `UncasedStr` (mirrors `Index<RangeTo>`).
    pub fn sliceTo(end: usize): UncasedStr {
        return _.slice(0, end);
    }

    /// Returns `true` if `self` and `other` are equal ignoring ASCII case.
    pub fn equals(other: UncasedStr): bool {
        return eqBytesIgnoreAsciiCase(_.raw, other.raw);
    }

    /// Returns `true` if `self` equals the plain string `other` ignoring ASCII case.
    pub fn eqStr(other: string): bool {
        return eqBytesIgnoreAsciiCase(_.raw, other);
    }

    /// Compares `self` and `other` lexicographically ignoring ASCII case.
    pub fn cmp(other: UncasedStr): Ordering {
        return cmpBytesIgnoreAsciiCase(_.raw, other.raw);
    }

    /// Compares `self` with a plain string `other` ignoring ASCII case.
    pub fn cmpStr(other: string): Ordering {
        return cmpBytesIgnoreAsciiCase(_.raw, other);
    }

    /// Returns `true` if `self < other` ignoring ASCII case.
    pub fn lt(other: UncasedStr): bool {
        return _.cmp(other) == Ordering.Less;
    }

    /// Returns `true` if `self <= other` ignoring ASCII case.
    pub fn le(other: UncasedStr): bool {
        return _.cmp(other) != Ordering.Greater;
    }

    /// Returns `true` if `self > other` ignoring ASCII case.
    pub fn gt(other: UncasedStr): bool {
        return _.cmp(other) == Ordering.Greater;
    }

    /// Returns `true` if `self >= other` ignoring ASCII case.
    pub fn ge(other: UncasedStr): bool {
        return _.cmp(other) != Ordering.Less;
    }

    /// Feeds the ASCII-lowercased bytes of `self` into `hasher`
    /// (mirrors `impl Hash for UncasedStr`).
    pub fn hashWith(hasher: *Fnv1aHasher) {
        let i: usize = 0;
        while (i < _.raw.len) {
            hasher.writeU8(toAsciiLowercaseByte(_.raw[i]));
            i += 1;
        }
    }

    /// Computes a 64-bit ASCII case-insensitive hash of `self`.
    pub fn hashValue(): u64 {
        return hashBytesIgnoreAsciiCase(_.raw);
    }

    /// Converts this borrowed `UncasedStr` into a borrowed `Uncased` without allocating.
    pub fn intoUncased(): Uncased {
        return Uncased.fromBorrowed(_.raw);
    }

    /// Copies the bytes of `self` into a newly allocated owned `Uncased`.
    pub fn toOwned(): Uncased {
        return Uncased.fromOwned(_.raw);
    }

    /// Returns `self` as an `UncasedStr` (implements `AsUncased`).
    pub fn asUncased(): UncasedStr {
        return UncasedStr { raw: _.raw };
    }
}

impl AsUncased for UncasedStr {
    fn asUncased(): UncasedStr {
        return UncasedStr { raw: _.raw };
    }
}

// ============================================================================
// Uncased — Owned or Borrowed Uncased String (mirrors `src/owned.rs`)
// ============================================================================

/// Backing storage state for `Uncased`, mirroring `alloc::borrow::Cow<'s, str>`.
pub enum UncasedStorage {
    /// Holds a zero-copy borrowed `string` slice.
    Borrowed,
    /// Holds a heap-owned `CpVec<u8>` buffer.
    Owned,
}

/// An uncased (case-insensitive, case-preserving), owned *or* borrowed ASCII
/// string.
///
/// Mirrors `uncased::Uncased<'s>`.
///
/// Call `deinit()` when done to release heap memory if `isOwned()` is `true`
/// (calling `deinit()` on a borrowed `Uncased` is a safe no-op).
pub struct Uncased {
    pub storage: UncasedStorage = UncasedStorage.Borrowed;
    pub borrowed_data: string = "";
    pub owned_buf: CpVec<u8> = CpVec<u8>.new();

    /// Creates a new borrowed `Uncased` string from `s` without allocating.
    ///
    /// Mirrors `Uncased::new(&str)`.
    pub static fn init(s: string): Uncased {
        return Uncased {
            storage: UncasedStorage.Borrowed,
            borrowed_data: s,
            owned_buf: CpVec<u8>.new(),
        };
    }

    /// Creates a new `Uncased` string from a borrowed `string` without allocating.
    ///
    /// Mirrors `Uncased::from_borrowed`.
    pub static fn fromBorrowed(s: string): Uncased {
        return Uncased {
            storage: UncasedStorage.Borrowed,
            borrowed_data: s,
            owned_buf: CpVec<u8>.new(),
        };
    }

    /// Creates a new owned `Uncased` string by copying `s` into heap storage.
    ///
    /// Mirrors `Uncased::from_owned(String)`.
    pub static fn fromOwned(s: string): Uncased {
        let buf = CpVec<u8>.new();
        let i: usize = 0;
        while (i < s.len) {
            buf.push(s[i]);
            i += 1;
        }
        return Uncased {
            storage: UncasedStorage.Owned,
            borrowed_data: "",
            owned_buf: buf,
        };
    }

    /// Creates a new owned `Uncased` string taking ownership of an existing `CpVec<u8>`.
    pub static fn fromOwnedVec(buf: CpVec<u8>): Uncased {
        return Uncased {
            storage: UncasedStorage.Owned,
            borrowed_data: "",
            owned_buf: buf,
        };
    }

    /// Creates an empty borrowed `Uncased` string.
    pub static fn empty(): Uncased {
        return Uncased.fromBorrowed("");
    }

    /// Releases owned buffer memory if this `Uncased` is owned.
    pub fn deinit(*_) {
        if (_.storage == UncasedStorage.Owned) {
            _.owned_buf.deinit();
        }
    }

    /// Returns `true` if `self` is backed by a borrowed slice.
    pub fn isBorrowed(): bool {
        return _.storage == UncasedStorage.Borrowed;
    }

    /// Returns `true` if `self` owns its heap buffer.
    pub fn isOwned(): bool {
        return _.storage == UncasedStorage.Owned;
    }

    /// Returns the underlying string slice, preserving original casing.
    pub fn asStr(): string {
        if (_.storage == UncasedStorage.Owned) {
            return _.owned_buf.asSlice();
        }
        return _.borrowed_data;
    }

    /// Returns the underlying UTF-8 bytes, preserving original casing.
    pub fn asBytes(): []const u8 {
        if (_.storage == UncasedStorage.Owned) {
            return _.owned_buf.asSlice();
        }
        return _.borrowed_data;
    }

    /// Converts `self` to a borrowed `UncasedStr` view.
    ///
    /// Mirrors `Uncased::as_uncased_str` and `Deref<Target = UncasedStr>`.
    pub fn asUncasedStr(): UncasedStr {
        return UncasedStr.init(_.asStr());
    }

    /// Returns the length, in bytes, of `self`.
    pub fn len(): usize {
        return _.asStr().len;
    }

    /// Returns `true` if `self` has a length of zero bytes.
    pub fn isEmpty(): bool {
        return _.asStr().len == 0;
    }

    /// Returns `true` if `self` starts with any ASCII casing of `prefix`.
    pub fn startsWith(prefix: string): bool {
        return _.asUncasedStr().startsWith(prefix);
    }

    /// Returns `true` if `self` ends with any ASCII casing of `suffix`.
    pub fn endsWith(suffix: string): bool {
        return _.asUncasedStr().endsWith(suffix);
    }

    /// Returns a sub-slice `[start..end]` as an `UncasedStr`.
    pub fn slice(start: usize, end: usize): UncasedStr {
        return _.asUncasedStr().slice(start, end);
    }

    /// Converts `self` into an owned `Uncased`, allocating a copy of the bytes.
    ///
    /// Mirrors `Uncased::into_owned`.
    pub fn intoOwned(): Uncased {
        return Uncased.fromOwned(_.asStr());
    }

    /// Copies `self` into a newly allocated `CpVec<u8>` buffer (mirrors `Uncased::into_string`).
    pub fn intoString(): CpVec<u8> {
        const s = _.asStr();
        let out = CpVec<u8>.new();
        let i: usize = 0;
        while (i < s.len) {
            out.push(s[i]);
            i += 1;
        }
        return out;
    }

    /// Clones `self`, preserving whether the clone is borrowed or owned.
    pub fn clone(): Uncased {
        if (_.storage == UncasedStorage.Owned) {
            return Uncased.fromOwned(_.owned_buf.asSlice());
        }
        return Uncased.fromBorrowed(_.borrowed_data);
    }

    /// Returns `true` if `self` and `other` are equal ignoring ASCII case.
    pub fn equals(other: Uncased): bool {
        return eqBytesIgnoreAsciiCase(_.asBytes(), other.asBytes());
    }

    /// Returns `true` if `self` equals an `UncasedStr` ignoring ASCII case.
    pub fn eqUncasedStr(other: UncasedStr): bool {
        return eqBytesIgnoreAsciiCase(_.asBytes(), other.asBytes());
    }

    /// Returns `true` if `self` equals a plain `string` ignoring ASCII case.
    pub fn eqStr(other: string): bool {
        return eqBytesIgnoreAsciiCase(_.asBytes(), other);
    }

    /// Compares `self` and `other` lexicographically ignoring ASCII case.
    pub fn cmp(other: Uncased): Ordering {
        return cmpBytesIgnoreAsciiCase(_.asBytes(), other.asBytes());
    }

    /// Compares `self` with an `UncasedStr` ignoring ASCII case.
    pub fn cmpUncasedStr(other: UncasedStr): Ordering {
        return cmpBytesIgnoreAsciiCase(_.asBytes(), other.asBytes());
    }

    /// Compares `self` with a plain `string` ignoring ASCII case.
    pub fn cmpStr(other: string): Ordering {
        return cmpBytesIgnoreAsciiCase(_.asBytes(), other);
    }

    /// Returns `true` if `self < other` ignoring ASCII case.
    pub fn lt(other: Uncased): bool {
        return _.cmp(other) == Ordering.Less;
    }

    /// Returns `true` if `self <= other` ignoring ASCII case.
    pub fn le(other: Uncased): bool {
        return _.cmp(other) != Ordering.Greater;
    }

    /// Returns `true` if `self > other` ignoring ASCII case.
    pub fn gt(other: Uncased): bool {
        return _.cmp(other) == Ordering.Greater;
    }

    /// Returns `true` if `self >= other` ignoring ASCII case.
    pub fn ge(other: Uncased): bool {
        return _.cmp(other) != Ordering.Less;
    }

    /// Feeds the ASCII-lowercased bytes of `self` into `hasher`
    /// (mirrors `impl Hash for Uncased`).
    pub fn hashWith(hasher: *Fnv1aHasher) {
        _.asUncasedStr().hashWith(hasher);
    }

    /// Computes a 64-bit ASCII case-insensitive hash of `self`.
    pub fn hashValue(): u64 {
        return _.asUncasedStr().hashValue();
    }

    /// Returns `self` as an `UncasedStr` (implements `AsUncased`).
    pub fn asUncased(): UncasedStr {
        return _.asUncasedStr();
    }
}

impl AsUncased for Uncased {
    fn asUncased(): UncasedStr {
        return _.asUncasedStr();
    }
}

// ============================================================================
// Serde-compatible Serialization / Deserialization Helpers (mirrors `src/serde.rs`)
// ============================================================================

/// Serializes an `UncasedStr` to its case-preserving string representation.
pub fn serializeUncasedStr(s: UncasedStr): string {
    return s.asStr();
}

/// Deserializes a string slice into a borrowed `UncasedStr`.
pub fn deserializeUncasedStr(s: string): UncasedStr {
    return UncasedStr.init(s);
}

/// Serializes an `Uncased` to its case-preserving string representation.
pub fn serializeUncased(s: Uncased): string {
    return s.asStr();
}

/// Deserializes a string slice into an owned `Uncased`.
pub fn deserializeUncased(s: string): Uncased {
    return Uncased.fromOwned(s);
}
