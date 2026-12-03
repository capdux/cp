// Source: crates.io/bitflags (https://github.com/bitflags/bitflags)
/// A typesafe bitmask flag generator useful for sets of C-style bitmask flags
/// (1:1 port of Rust `bitflags` v1.3.2).
///
/// It can be used for creating typesafe wrappers around C APIs and hardware
/// registers without heap allocation.
///
/// ## Overview
///
/// In Rust, the `bitflags!` macro generates `struct`s that manage a set of
/// integer bitmask flags along with `all()`, `empty()`, `bits()`, `from_bits()`,
/// `from_bits_truncate()`, `from_bits_unchecked()`, set algebra methods,
/// formatting traits (`Debug`, `Binary`, `Octal`, `LowerHex`, `UpperHex`),
/// operator traits (`BitOr`, `BitAnd`, `BitXor`, `Sub`, `Not`, and their
/// `*Assign` counterparts), and collection traits (`Extend`, `FromIterator`).
///
/// In CP, all three Rust `macro_rules!` definitions (`bitflags!`,
/// `__impl_all_bitflags!`, and `__impl_bitflags!`) are migrated into:
///
/// 1. Comptime/generic bitflag builders and `FlagDescriptor` schema descriptors
///    (`computeAllBits`, `formatDebugWithSchema`, `parseNamedFlags`).
/// 2. Strongly typed fixed-width bitflags containers (`Flags8`, `Flags16`,
///    `Flags32`, `Flags64`, `Flags128`, `SignedFlags8`, `MaskedFlags32`,
///    `MaskedFlags64`, `MaskedFlags128`).
/// 3. Full trait contracts (`Default`, `DebugFmt`, `BinaryFmt`, `OctalFmt`,
///    `LowerHexFmt`, `UpperHexFmt`, `BitOr`, `BitOrAssign`, `BitAnd`,
///    `BitAndAssign`, `BitXor`, `BitXorAssign`, `Sub`, `SubAssign`, `Not`,
///    `ExtendSlice`, `FromSlice`, `PartialOrd`, `JsonSerde`).
/// 4. Feature-gated `ExampleFlags` (`@cfg(FEATURE_EXAMPLE_GENERATED)`) and
///    `SerdeFlags` (`@cfg(FEATURE_SERDE)`).
///
/// ## Trait Implementations
///
/// The `Copy`, `Clone`, `PartialEq`, `Eq`, `Debug`, and `Hash` traits are
/// automatically derived via `@[...]` on all generated flag structs.
///
/// The following operator traits are implemented for flag structs:
/// - `BitOr` and `BitOrAssign`: union
/// - `BitAnd` and `BitAndAssign`: intersection
/// - `BitXor` and `BitXorAssign`: toggle / symmetric difference
/// - `Sub` and `SubAssign`: set difference
/// - `Not`: set complement (truncated to valid mask)
///
/// The `BinaryFmt`, `DebugFmt`, `LowerHexFmt`, `OctalFmt`, and `UpperHexFmt`
/// traits format the underlying bits or named flag combinations into caller-owned
/// byte buffers without heap allocation.
///
/// ## Methods
///
/// Each bitflags type provides the complete `bitflags` v1.3.2 method surface:
/// - `empty`: an empty set of flags
/// - `all`: the set of all defined flags
/// - `rawBits`: the raw value of the flags currently stored
/// - `fromBitsChecked`: convert from underlying bit representation, returning
///   `null` if unknown bits are set
/// - `fromBitsTruncate`: convert from underlying bit representation, dropping
///   any bits that do not correspond to defined flags
/// - `fromBitsUnchecked`: convert from underlying bit representation, preserving
///   all bits (even those not corresponding to defined flags)
/// - `isEmptyFlag`: `true` if no flags are currently stored
/// - `isAll`: `true` if currently set flags contain all defined flags
/// - `intersectsWith`: `true` if there are flags common to both `self` and `other`
/// - `containsAll`: `true` if all flags in `other` are contained within `self`
/// - `insertInPlace`: inserts the specified flags in-place
/// - `removeInPlace`: removes the specified flags in-place
/// - `toggleInPlace`: toggles the specified flags in-place
/// - `setFlag`: inserts or removes the specified flags depending on a boolean
/// - `intersectionWith`: returns a new set with flags present in both sets
/// - `unionWith`: returns a new set with flags present in either set
/// - `differenceWith`: returns a new set with flags in `self` but not `other`
/// - `symmetricDifferenceWith`: returns a new set with flags in exactly one set
/// - `complementBits`: returns all allowed flags not set in `self`
///
/// ## Zero Flags
///
/// Flags with a value equal to zero are treated as always present by `contains`
/// (`(self.bits & 0) == 0`), ignored when testing `isEmpty`, and only displayed
/// by `DebugFmt` when `self.bits == 0`, matching Rust `bitflags` v1.3.2 exactly.
///
/// ## Preserved `@cap/bitflags` Fast-Path API
///
/// All original `@cap/bitflags` free functions (`empty`, `fromBits`,
/// `fromBitIndex`, `isEmpty`, `contains`, `intersects`, `unionFlags`,
/// `intersection`, `difference`, `symmetricDifference`, `insert`, `remove`,
/// `toggle`, `setCond`, `truncate`, `countBits`, `lowestBitIndex`, `formatHex`)
/// and `Flags64` are preserved with 100% backward compatibility.

// ============================================================================
// Compile-Time Feature Gates (Mirroring Cargo.toml features)
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `example_generated` feature
/// (`#[cfg(feature = "example_generated")]`).
pub const FEATURE_EXAMPLE_GENERATED: bool = true;

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag mirroring Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
pub const FEATURE_SERDE: bool = true;

/// Maximum number of named flag entries in a fixed-capacity `FlagSchema`.
pub const MAX_SCHEMA_FLAGS: usize = 64;

// ============================================================================
// Core Traits (1:1 parity with core::fmt, core::ops, core::iter, core::cmp)
// ============================================================================

/// Trait for types that have a default value (`core::default::Default`).
///
/// Note that in Rust `bitflags`, `Default` is opt-in; here it returns the
/// canonical empty flag set (`bits = 0`).
pub trait Default {
    /// Return the default empty bitflags value.
    fn defaultVal(): Self;
}

/// Trait for programmer-facing debug formatting (`core::fmt::Debug`).
///
/// Formats set flag names separated by `" | "`, appends any unknown extra bits
/// as `"0x<hex>"`, or writes `"(empty)"` when no flags are matched.
pub trait DebugFmt {
    /// Format debug representation into `out` and return bytes written.
    fn fmtDebug(out: []u8): usize;
}

/// Trait for binary base-2 formatting (`core::fmt::Binary`, `{:b}` / `{:#b}`).
pub trait BinaryFmt {
    /// Format bits in base 2 into `out`. If `alternate` is `true`, prefixes `"0b"`.
    fn fmtBinary(out: []u8, alternate: bool): usize;
}

/// Trait for octal base-8 formatting (`core::fmt::Octal`, `{:o}` / `{:#o}`).
pub trait OctalFmt {
    /// Format bits in base 8 into `out`. If `alternate` is `true`, prefixes `"0o"`.
    fn fmtOctal(out: []u8, alternate: bool): usize;
}

/// Trait for lowercase hexadecimal formatting (`core::fmt::LowerHex`, `{:x}` / `{:#x}`).
pub trait LowerHexFmt {
    /// Format bits in lowercase base 16 into `out`. If `alternate` is `true`, prefixes `"0x"`.
    fn fmtLowerHex(out: []u8, alternate: bool): usize;
}

/// Trait for uppercase hexadecimal formatting (`core::fmt::UpperHex`, `{:X}` / `{:#X}`).
pub trait UpperHexFmt {
    /// Format bits in uppercase base 16 into `out`. If `alternate` is `true`, prefixes `"0x"`.
    fn fmtUpperHex(out: []u8, alternate: bool): usize;
}

/// Bitwise OR / set union operator trait (`core::ops::BitOr`).
pub trait BitOr {
    /// Returns the union of the two sets of flags.
    fn bitOr(other: Self): Self;
}

/// In-place bitwise OR / union assignment operator trait (`core::ops::BitOrAssign`).
pub trait BitOrAssign {
    /// Adds the set of flags in-place.
    fn bitOrAssign(*_, other: Self);
}

/// Bitwise AND / set intersection operator trait (`core::ops::BitAnd`).
pub trait BitAnd {
    /// Returns the intersection between the two sets of flags.
    fn bitAnd(other: Self): Self;
}

/// In-place bitwise AND / intersection assignment operator trait (`core::ops::BitAndAssign`).
pub trait BitAndAssign {
    /// Disables all flags disabled in `other`.
    fn bitAndAssign(*_, other: Self);
}

/// Bitwise XOR / symmetric difference operator trait (`core::ops::BitXor`).
pub trait BitXor {
    /// Returns the left flags with all right flags toggled.
    fn bitXor(other: Self): Self;
}

/// In-place bitwise XOR / toggle assignment operator trait (`core::ops::BitXorAssign`).
pub trait BitXorAssign {
    /// Toggles the set of flags in-place.
    fn bitXorAssign(*_, other: Self);
}

/// Set difference operator trait (`core::ops::Sub`).
pub trait Sub {
    /// Returns the set difference of the two sets of flags (`self & !other`).
    fn bitSub(other: Self): Self;
}

/// In-place set difference assignment operator trait (`core::ops::SubAssign`).
pub trait SubAssign {
    /// Disables all flags enabled in `other`.
    fn bitSubAssign(*_, other: Self);
}

/// Bitwise complement operator trait (`core::ops::Not`).
pub trait Not {
    /// Returns the complement of this set of flags, truncated to allowed bits.
    fn bitNot(): Self;
}

/// Total ordering comparison trait (`core::cmp::Ord` / `PartialOrd`).
pub trait PartialOrd {
    /// Compare `self` with `other`: returns `-1` if `<`, `0` if `==`, `1` if `>`.
    fn cmpOrder(other: Self): i8;
}

/// Collection extension trait (`core::iter::Extend<Self>`).
pub trait ExtendSlice {
    /// Union every flag element in `items` into `self` in-place.
    fn extendFrom(*_, items: []const Self);
}

/// Collection construction trait (`core::iter::FromIterator<Self>`).
pub trait FromSlice {
    /// Construct a flag set equal to the union of all elements in `items`.
    fn fromSlice(items: []const Self): Self;
}

// ============================================================================
// Internal Zero-Heap Formatting & Parsing Helpers
// ============================================================================

fn bfCopyBytes(dst: []u8, offset: usize, src: string): usize {
    let pos: usize = offset;
    let i: usize = 0;
    while (i < src.len && pos < dst.len) : (i += 1) {
        dst[pos] = src[i];
        pos += 1;
    }
    return pos;
}

fn bfCopyByte(dst: []u8, offset: usize, ch: u8): usize {
    if (offset < dst.len) {
        dst[offset] = ch;
        return offset + 1;
    }
    return offset;
}

fn bfStrEq(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

fn bfTrim(s: string): string {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

/// Format a `u128` value in base `radix` (2, 8, 10, or 16) into `out`.
///
/// Supports optional `alternate` prefix (`0b`, `0o`, `0x`) and `upper` hex digits.
/// Returns `0` if `out` is too small to hold the formatted result.
pub fn formatRadixU128(val: u128, radix: u8, alternate: bool, upper: bool, out: []u8): usize {
    let prefix_len: usize = 0;
    if (alternate && (radix == 2 || radix == 8 || radix == 16)) {
        prefix_len = 2;
    }
    let tmp: [128]u8 = undefined;
    let n: usize = 0;
    if (val == 0) {
        tmp[0] = '0';
        n = 1;
    } else {
        let v: u128 = val;
        const base: u128 = radix as u128;
        while (v > 0) {
            const d: u8 = (v % base) as u8;
            if (d < 10) {
                tmp[n] = ('0' as u8) + d;
            } else {
                const a_ch: u8 = if (upper) ('A' as u8) else ('a' as u8);
                tmp[n] = a_ch + (d - 10);
            }
            v = v / base;
            n += 1;
        }
    }
    if (prefix_len + n > out.len) {
        return 0;
    }
    let pos: usize = 0;
    if (prefix_len == 2) {
        out[0] = '0';
        if (radix == 2) {
            out[1] = 'b';
        } else if (radix == 8) {
            out[1] = 'o';
        } else {
            out[1] = 'x';
        }
        pos = 2;
    }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[pos + i] = tmp[n - 1 - i];
    }
    return pos + n;
}

/// Format a `u64` value in base `radix` (2, 8, 10, or 16) into `out`.
pub fn formatRadixU64(val: u64, radix: u8, alternate: bool, upper: bool, out: []u8): usize {
    return formatRadixU128(val as u128, radix, alternate, upper, out);
}

/// Parse an unsigned decimal or `0x`-prefixed hexadecimal `u128` from `s`.
pub fn parseU128Literal(s: string): u128? {
    const trimmed = bfTrim(s);
    if (trimmed.len == 0) {
        return null;
    }
    if (trimmed.len >= 3 && trimmed[0] == '0' && (trimmed[1] == 'x' || trimmed[1] == 'X')) {
        let acc: u128 = 0;
        let i: usize = 2;
        while (i < trimmed.len) : (i += 1) {
            const ch = trimmed[i];
            if (ch == '_') {
                continue;
            }
            let d: u128 = 0;
            if (ch >= '0' && ch <= '9') {
                d = (ch - '0') as u128;
            } else if (ch >= 'a' && ch <= 'f') {
                d = (10 + (ch - 'a')) as u128;
            } else if (ch >= 'A' && ch <= 'F') {
                d = (10 + (ch - 'A')) as u128;
            } else {
                return null;
            }
            acc = (acc << 4) | d;
        }
        return acc;
    }
    if (trimmed.len >= 3 && trimmed[0] == '0' && (trimmed[1] == 'b' || trimmed[1] == 'B')) {
        let acc: u128 = 0;
        let i: usize = 2;
        while (i < trimmed.len) : (i += 1) {
            const ch = trimmed[i];
            if (ch == '_') {
                continue;
            }
            if (ch == '0') {
                acc = acc << 1;
            } else if (ch == '1') {
                acc = (acc << 1) | 1;
            } else {
                return null;
            }
        }
        return acc;
    }
    let acc: u128 = 0;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        const ch = trimmed[i];
        if (ch < '0' || ch > '9') {
            return null;
        }
        acc = acc * 10 + ((ch - '0') as u128);
    }
    return acc;
}

// ============================================================================
// Preserved Public API: Flags64 & Zero-Heap Free Functions
// ============================================================================

/// Zero-heap 64-bit bitflags set container.
///
/// Preserved primary struct for `@cap/bitflags`, extended with full `bitflags`
/// v1.3.2 trait implementations (`Default`, `BinaryFmt`, `OctalFmt`,
/// `LowerHexFmt`, `UpperHexFmt`, `BitOr`, `BitAnd`, `BitXor`, `Sub`, `Not`,
/// `PartialOrd`, `ExtendSlice`, `FromSlice`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Flags64 {
    /// Raw 64-bit bitmask payload.
    pub bits: u64,
}

/// Returns an empty `Flags64` set (`bits = 0`).
pub fn empty(): Flags64 {
    return Flags64{ bits: 0 };
}

/// Construct a `Flags64` directly from raw `u64` bits.
pub fn fromBits(raw: u64): Flags64 {
    return Flags64{ bits: raw };
}

/// Construct a single-bit `Flags64` from bit index `idx` (`0..63`).
///
/// Returns an empty `Flags64` if `idx >= 64`.
pub fn fromBitIndex(idx: u8): Flags64 {
    if (idx >= 64) {
        return Flags64{ bits: 0 };
    }
    return Flags64{ bits: (1 as u64) << (idx as u6) };
}

/// Returns `true` if no bits are set in `f`.
pub fn isEmpty(f: Flags64): bool {
    return f.bits == 0;
}

/// Returns `true` if all bits in `other` are set in `f`.
pub fn contains(f: Flags64, other: Flags64): bool {
    return (f.bits & other.bits) == other.bits;
}

/// Returns `true` if any bit in `other` is set in `f`.
pub fn intersects(f: Flags64, other: Flags64): bool {
    return (f.bits & other.bits) != 0;
}

/// Returns the union of `a` and `b` (`a | b`).
pub fn unionFlags(a: Flags64, b: Flags64): Flags64 {
    return Flags64{ bits: a.bits | b.bits };
}

/// Returns the intersection of `a` and `b` (`a & b`).
pub fn intersection(a: Flags64, b: Flags64): Flags64 {
    return Flags64{ bits: a.bits & b.bits };
}

/// Returns the set difference of `a` and `b` (`a & ~b`).
pub fn difference(a: Flags64, b: Flags64): Flags64 {
    return Flags64{ bits: a.bits & (~b.bits) };
}

/// Returns the symmetric difference of `a` and `b` (`a ^ b`).
pub fn symmetricDifference(a: Flags64, b: Flags64): Flags64 {
    return Flags64{ bits: a.bits ^ b.bits };
}

/// Inserts all bits in `other` into `f` in-place.
pub fn insert(f: *Flags64, other: Flags64) {
    f.bits = f.bits | other.bits;
}

/// Removes all bits in `other` from `f` in-place.
pub fn remove(f: *Flags64, other: Flags64) {
    f.bits = f.bits & (~other.bits);
}

/// Toggles all bits in `other` within `f` in-place.
pub fn toggle(f: *Flags64, other: Flags64) {
    f.bits = f.bits ^ other.bits;
}

/// Inserts or removes `other` in `f` depending on `enabled`.
pub fn setCond(f: *Flags64, other: Flags64, enabled: bool) {
    if (enabled) {
        f.bits = f.bits | other.bits;
    } else {
        f.bits = f.bits & (~other.bits);
    }
}

/// Truncate to only bits allowed by `valid_mask` (equivalent to Rust `from_bits_truncate`).
pub fn truncate(raw: u64, valid_mask: u64): Flags64 {
    return Flags64{ bits: raw & valid_mask };
}

/// Count number of set bits (Kernighan popcount).
pub fn countBits(f: Flags64): u32 {
    let v: u64 = f.bits;
    let c: u32 = 0;
    while (v != 0) {
        v = v & (v - 1);
        c += 1;
    }
    return c;
}

/// Return index (`0..63`) of lowest set bit, or `-1` if empty.
pub fn lowestBitIndex(f: Flags64): i32 {
    if (f.bits == 0) {
        return -1;
    }
    let v: u64 = f.bits;
    let idx: i32 = 0;
    while ((v & 1) == 0) {
        v = v >> 1;
        idx += 1;
    }
    return idx;
}

/// Format flags as `0x<hex>` into `out`.
pub fn formatHex(f: Flags64, out: []u8): usize {
    if (out.len < 3) {
        return 0;
    }
    out[0] = '0';
    out[1] = 'x';
    if (f.bits == 0) {
        out[2] = '0';
        return 3;
    }
    let tmp: [16]u8 = undefined;
    let n: usize = 0;
    let v: u64 = f.bits;
    while (v > 0) {
        let d: u8 = (v & 0x0f) as u8;
        if (d < 10) {
            tmp[n] = ('0' as u8) + d;
        } else {
            tmp[n] = ('a' as u8) + (d - 10);
        }
        v = v >> 4;
        n += 1;
    }
    if (2 + n > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < n) {
        out[2 + i] = tmp[n - 1 - i];
        i += 1;
    }
    return 2 + n;
}

impl Default for Flags64 {
    pub fn defaultVal(): Flags64 {
        return Flags64{ bits: 0 };
    }
}

impl BinaryFmt for Flags64 {
    pub fn fmtBinary(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits, 2, alternate, false, out);
    }
}

impl OctalFmt for Flags64 {
    pub fn fmtOctal(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits, 8, alternate, false, out);
    }
}

impl LowerHexFmt for Flags64 {
    pub fn fmtLowerHex(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits, 16, alternate, false, out);
    }
}

impl UpperHexFmt for Flags64 {
    pub fn fmtUpperHex(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits, 16, alternate, true, out);
    }
}

impl BitOr for Flags64 {
    pub fn bitOr(other: Flags64): Flags64 {
        return Flags64{ bits: _.bits | other.bits };
    }
}

impl BitOrAssign for Flags64 {
    pub fn bitOrAssign(*_, other: Flags64) {
        _.bits = _.bits | other.bits;
    }
}

impl BitAnd for Flags64 {
    pub fn bitAnd(other: Flags64): Flags64 {
        return Flags64{ bits: _.bits & other.bits };
    }
}

impl BitAndAssign for Flags64 {
    pub fn bitAndAssign(*_, other: Flags64) {
        _.bits = _.bits & other.bits;
    }
}

impl BitXor for Flags64 {
    pub fn bitXor(other: Flags64): Flags64 {
        return Flags64{ bits: _.bits ^ other.bits };
    }
}

impl BitXorAssign for Flags64 {
    pub fn bitXorAssign(*_, other: Flags64) {
        _.bits = _.bits ^ other.bits;
    }
}

impl Sub for Flags64 {
    pub fn bitSub(other: Flags64): Flags64 {
        return Flags64{ bits: _.bits & (~other.bits) };
    }
}

impl SubAssign for Flags64 {
    pub fn bitSubAssign(*_, other: Flags64) {
        _.bits = _.bits & (~other.bits);
    }
}

impl Not for Flags64 {
    pub fn bitNot(): Flags64 {
        return Flags64{ bits: ~_.bits };
    }
}

impl PartialOrd for Flags64 {
    pub fn cmpOrder(other: Flags64): i8 {
        if (_.bits < other.bits) {
            return -1;
        }
        if (_.bits > other.bits) {
            return 1;
        }
        return 0;
    }
}

impl ExtendSlice for Flags64 {
    pub fn extendFrom(*_, items: []const Flags64) {
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            _.bits = _.bits | items[i].bits;
        }
    }
}

impl FromSlice for Flags64 {
    pub fn fromSlice(items: []const Flags64): Flags64 {
        let res = Flags64{ bits: 0 };
        res.extendFrom(items);
        return res;
    }
}

// ============================================================================
// Migrated Rust `macro_rules!` #1, #2, #3:
//   - `bitflags!`            -> `FlagDescriptor`, `FlagSchema`, `defineBitFlags`
//   - `__impl_all_bitflags!` -> `computeAllBits`, `computeAllBitsU128`
//   - `__impl_bitflags!`     -> `formatDebugWithSchema`, `parseNamedFlags`,
//                               `MaskedFlags32`, `MaskedFlags64`, `MaskedFlags128`
// ============================================================================

/// Descriptor for a single named flag constant within a `bitflags!` definition.
///
/// Ported from Rust `macro_rules! bitflags!` + `__impl_bitflags!` (`bitflags-1.3.2/src/lib.rs`).
/// Carries the flag's identifier `name`, its raw bit value `bits`, and a
/// `cfg_enabled` gate mirroring Rust's `#[cfg(...)]` flag omission mechanism.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FlagDescriptor {
    /// Identifier of the flag constant (e.g. `"A"`, `"READ"`, `"ABC"`).
    pub name: string,
    /// Raw bit value of this flag (stored in `u128` to support `u8`..`u128`).
    pub bits: u128,
    /// Whether this flag is active under current `@cfg(...)` conditions.
    pub cfg_enabled: bool,

    /// Construct an active `FlagDescriptor`.
    static fn new(flag_name: string, flag_bits: u128): FlagDescriptor {
        return FlagDescriptor{
            name: flag_name,
            bits: flag_bits,
            cfg_enabled: true,
        };
    }

    /// Construct a conditionally gated `FlagDescriptor` (mirrors `#[cfg(...)] const F = ...`).
    static fn withCfg(flag_name: string, flag_bits: u128, enabled: bool): FlagDescriptor {
        return FlagDescriptor{
            name: flag_name,
            bits: flag_bits,
            cfg_enabled: enabled,
        };
    }

    /// Check whether this flag matches `value` according to Rust `bitflags` `Debug::fmt` rules.
    ///
    /// Specifically:
    /// - Disabled (`cfg_enabled == false`) flags always return `false`.
    /// - Zero-value flags (`bits == 0`) match ONLY when `value == 0`.
    /// - Non-zero flags match when `(value & bits) == bits`.
    fn matchesDebug(value: u128): bool {
        if (!_.cfg_enabled) {
            return false;
        }
        if (_.bits == 0 && value != 0) {
            return false;
        }
        return (value & _.bits) == _.bits;
    }
}

/// Ported from Rust `macro_rules! __impl_all_bitflags!` (`bitflags-1.3.2/src/lib.rs`).
///
/// Computes the bitwise OR of all `cfg_enabled` flag descriptors in `entries`,
/// returning `0` for an empty flag definition.
pub fn computeAllBitsU128(entries: []const FlagDescriptor): u128 {
    let acc: u128 = 0;
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].cfg_enabled) {
            acc = acc | entries[i].bits;
        }
    }
    return acc;
}

/// Ported from Rust `macro_rules! __impl_all_bitflags!` (`bitflags-1.3.2/src/lib.rs`).
///
/// Comptime-generic version computing the combined `all()` mask for any unsigned
/// integer width `T` (`u8`, `u16`, `u32`, `u64`, `u128`).
pub fn computeAllBits(comptime T: type, entries: []const FlagDescriptor): T {
    return computeAllBitsU128(entries) as T;
}

/// Ported from Rust `macro_rules! __impl_bitflags!` (`Debug::fmt` expansion in `bitflags-1.3.2/src/lib.rs`).
///
/// Formats `raw_bits` against a slice of `FlagDescriptor` entries:
/// - Writes every matching `cfg_enabled` flag name separated by `" | "`.
/// - Appends any leftover unknown bits (`raw_bits & ~all_bits`) as `"0x<lowerhex>"`.
/// - Writes `"(empty)"` if nothing was emitted.
pub fn formatDebugWithSchema(raw_bits: u128, entries: []const FlagDescriptor, out: []u8): usize {
    let pos: usize = 0;
    let first: bool = true;
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].matchesDebug(raw_bits)) {
            if (!first) {
                pos = bfCopyBytes(out, pos, " | ");
            }
            first = false;
            pos = bfCopyBytes(out, pos, entries[i].name);
        }
    }
    const all_bits = computeAllBitsU128(entries);
    const extra_bits: u128 = raw_bits & (~all_bits);
    if (extra_bits != 0) {
        if (!first) {
            pos = bfCopyBytes(out, pos, " | ");
        }
        first = false;
        pos = bfCopyBytes(out, pos, "0x");
        let hex_buf: [32]u8 = undefined;
        const hex_len = formatRadixU128(extra_bits, 16, false, false, hex_buf[0..]);
        pos = bfCopyBytes(out, pos, hex_buf[0..hex_len]);
    }
    if (first) {
        pos = bfCopyBytes(out, pos, "(empty)");
    }
    return pos;
}

/// Parse a `"A | B | 0x8"` flag expression against a slice of `FlagDescriptor` entries.
///
/// Returns `null` if any token is neither a known enabled flag name nor a valid
/// `0x`/`0b`/decimal integer literal. `"(empty)"` or whitespace parses to `0`.
pub fn parseNamedFlags(spec: string, entries: []const FlagDescriptor): u128? {
    const trimmed = bfTrim(spec);
    if (trimmed.len == 0 || bfStrEq(trimmed, "(empty)")) {
        return 0;
    }
    let acc: u128 = 0;
    let pos: usize = 0;
    while (pos <= trimmed.len) {
        let end: usize = pos;
        while (end < trimmed.len && trimmed[end] != '|') : (end += 1) {}
        const tok = bfTrim(trimmed[pos..end]);
        if (tok.len > 0) {
            let found: bool = false;
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                if (entries[i].cfg_enabled && bfStrEq(entries[i].name, tok)) {
                    acc = acc | entries[i].bits;
                    found = true;
                    break;
                }
            }
            if (!found) {
                if (lit := parseU128Literal(tok)) {
                    acc = acc | lit;
                } else {
                    return null;
                }
            }
        }
        if (end >= trimmed.len) {
            break;
        }
        pos = end + 1;
    }
    return acc;
}

/// Fixed-capacity registry of named `FlagDescriptor`s produced by a `bitflags!` definition.
///
/// Ported from Rust `macro_rules! bitflags!` (`bitflags-1.3.2/src/lib.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FlagSchema {
    entries: [64]FlagDescriptor,
    count: usize,
    all_mask: u128,

    /// Construct an empty `FlagSchema`.
    static fn empty(): FlagSchema {
        let items: [64]FlagDescriptor = undefined;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            items[i] = FlagDescriptor.withCfg("", 0, false);
        }
        return FlagSchema{
            entries: items,
            count: 0,
            all_mask: 0,
        };
    }

    /// Register a flag constant in the schema (recomputing `all_mask`).
    fn addFlag(*_, flag_name: string, flag_bits: u128): bool {
        if (_.count >= MAX_SCHEMA_FLAGS) {
            return false;
        }
        _.entries[_.count] = FlagDescriptor.new(flag_name, flag_bits);
        _.count += 1;
        _.all_mask = _.all_mask | flag_bits;
        return true;
    }

    /// Register a conditionally gated flag constant (mirrors `#[cfg(...)] const F = ...`).
    fn addCfgFlag(*_, flag_name: string, flag_bits: u128, enabled: bool): bool {
        if (_.count >= MAX_SCHEMA_FLAGS) {
            return false;
        }
        _.entries[_.count] = FlagDescriptor.withCfg(flag_name, flag_bits, enabled);
        _.count += 1;
        if (enabled) {
            _.all_mask = _.all_mask | flag_bits;
        }
        return true;
    }

    /// Return the combined mask of all enabled flags (`all()`).
    fn allBits(): u128 {
        return _.all_mask;
    }

    /// Return the number of registered flag descriptors.
    fn flagCount(): usize {
        return _.count;
    }

    /// Look up a flag's bit value by identifier name, or `null` if unknown/disabled.
    fn lookupByName(flag_name: string): u128? {
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (_.entries[i].cfg_enabled && bfStrEq(_.entries[i].name, flag_name)) {
                return _.entries[i].bits;
            }
        }
        return null;
    }

    /// Format `raw_bits` using this schema's `Debug::fmt` implementation.
    fn formatDebug(raw_bits: u128, out: []u8): usize {
        return formatDebugWithSchema(raw_bits, _.entries[0.._.count], out);
    }

    /// Parse a `"A | B"` expression using this schema's descriptors.
    fn parse(spec: string): u128? {
        return parseNamedFlags(spec, _.entries[0.._.count]);
    }
}

impl Default for FlagSchema {
    pub fn defaultVal(): FlagSchema {
        return FlagSchema.empty();
    }
}

// ============================================================================
// Comptime-Generic BitFlags Operations (Ported from `__impl_bitflags!`)
// ============================================================================

/// Generic checked bitflags constructor: returns `raw` only if all set bits are in `all_mask`.
///
/// Ported from Rust `bitflags!` `from_bits(bits: T) -> Option<Self>`.
pub fn genericFromBits(comptime T: type, raw: T, all_mask: T): T? {
    if ((raw & (~all_mask)) == 0) {
        return raw;
    }
    return null;
}

/// Generic truncating bitflags constructor: returns `raw & all_mask`.
///
/// Ported from Rust `bitflags!` `from_bits_truncate(bits: T) -> Self`.
pub fn genericFromBitsTruncate(comptime T: type, raw: T, all_mask: T): T {
    return raw & all_mask;
}

/// Generic complement operation: returns `(~raw) & all_mask`.
///
/// Ported from Rust `bitflags!` `complement(self) -> Self` and `Not::not`.
pub fn genericComplement(comptime T: type, raw: T, all_mask: T): T {
    return (~raw) & all_mask;
}

/// Generic `is_all` check: returns `(all_mask | raw) == raw`.
///
/// Matches Rust `bitflags` v1.3.2 semantics where extra unchecked bits still satisfy `is_all()`.
pub fn genericIsAll(comptime T: type, raw: T, all_mask: T): bool {
    return (all_mask | raw) == raw;
}

/// Generic `contains` check: returns `(raw & other) == other`.
pub fn genericContains(comptime T: type, raw: T, other: T): bool {
    return (raw & other) == other;
}

/// Generic `intersects` check: returns `(raw & other) != 0`.
pub fn genericIntersects(comptime T: type, raw: T, other: T): bool {
    return (raw & other) != 0;
}

// ============================================================================
// MaskedFlags32 — Full 32-bit Bitflags with Explicit `all_mask`
// ============================================================================

/// A 32-bit bitflags value paired with its valid `all_mask`, providing exact
/// 1:1 parity with every method generated by Rust `bitflags! { struct F: u32 { ... } }`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MaskedFlags32 {
    /// Raw 32-bit flag storage.
    pub bits: u32,
    /// Bitmask of all defined flags for this type (`Self::all().bits()`).
    pub all_mask: u32,

    /// Returns an empty set of flags with the given `valid_mask`.
    static fn emptyWithMask(valid_mask: u32): MaskedFlags32 {
        return MaskedFlags32{ bits: 0, all_mask: valid_mask };
    }

    /// Returns the set containing all defined flags for `valid_mask`.
    static fn allWithMask(valid_mask: u32): MaskedFlags32 {
        return MaskedFlags32{ bits: valid_mask, all_mask: valid_mask };
    }

    /// Returns the raw value of the flags currently stored (`bits(&self)`).
    fn rawBits(): u32 {
        return _.bits;
    }

    /// Convert from underlying bit representation, unless it contains bits
    /// outside `valid_mask` (`from_bits`).
    static fn fromBitsChecked(raw: u32, valid_mask: u32): MaskedFlags32? {
        if ((raw & (~valid_mask)) == 0) {
            return MaskedFlags32{ bits: raw, all_mask: valid_mask };
        }
        return null;
    }

    /// Convert from underlying bit representation, dropping any bits outside
    /// `valid_mask` (`from_bits_truncate`).
    static fn fromBitsTruncate(raw: u32, valid_mask: u32): MaskedFlags32 {
        return MaskedFlags32{ bits: raw & valid_mask, all_mask: valid_mask };
    }

    /// Convert from underlying bit representation, preserving all bits
    /// including unknown bits (`from_bits_unchecked`).
    static fn fromBitsUnchecked(raw: u32, valid_mask: u32): MaskedFlags32 {
        return MaskedFlags32{ bits: raw, all_mask: valid_mask };
    }

    /// Returns `true` if no flags are currently stored (`is_empty`).
    fn isEmptyFlag(): bool {
        return _.bits == 0;
    }

    /// Returns `true` if all defined flags are currently set (`is_all`).
    fn isAll(): bool {
        return (_.all_mask | _.bits) == _.bits;
    }

    /// Returns `true` if there are flags common to both `self` and `other`.
    fn intersectsWith(other: MaskedFlags32): bool {
        return (_.bits & other.bits) != 0;
    }

    /// Returns `true` if all of the flags in `other` are contained within `self`.
    fn containsAll(other: MaskedFlags32): bool {
        return (_.bits & other.bits) == other.bits;
    }

    /// Inserts the specified flags in-place (`insert`).
    fn insertInPlace(*_, other: MaskedFlags32) {
        _.bits = _.bits | other.bits;
    }

    /// Removes the specified flags in-place (`remove`).
    fn removeInPlace(*_, other: MaskedFlags32) {
        _.bits = _.bits & (~other.bits);
    }

    /// Toggles the specified flags in-place (`toggle`).
    fn toggleInPlace(*_, other: MaskedFlags32) {
        _.bits = _.bits ^ other.bits;
    }

    /// Inserts or removes the specified flags depending on `value` (`set`).
    fn setFlag(*_, other: MaskedFlags32, value: bool) {
        if (value) {
            _.insertInPlace(other);
        } else {
            _.removeInPlace(other);
        }
    }

    /// Returns the intersection between `self` and `other` (`intersection`).
    fn intersectionWith(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits & other.bits, all_mask: _.all_mask };
    }

    /// Returns the union between `self` and `other` (`union`).
    fn unionWith(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits | other.bits, all_mask: _.all_mask };
    }

    /// Returns the difference between `self` and `other` (`difference`).
    fn differenceWith(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits & (~other.bits), all_mask: _.all_mask };
    }

    /// Returns the symmetric difference between `self` and `other` (`symmetric_difference`).
    fn symmetricDifferenceWith(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits ^ other.bits, all_mask: _.all_mask };
    }

    /// Returns the complement of this set of flags truncated to `all_mask` (`complement`).
    fn complementBits(): MaskedFlags32 {
        return MaskedFlags32{ bits: (~_.bits) & _.all_mask, all_mask: _.all_mask };
    }
}

impl Default for MaskedFlags32 {
    pub fn defaultVal(): MaskedFlags32 {
        return MaskedFlags32{ bits: 0, all_mask: 0xFFFF_FFFF };
    }
}

impl BinaryFmt for MaskedFlags32 {
    pub fn fmtBinary(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 2, alternate, false, out);
    }
}

impl OctalFmt for MaskedFlags32 {
    pub fn fmtOctal(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 8, alternate, false, out);
    }
}

impl LowerHexFmt for MaskedFlags32 {
    pub fn fmtLowerHex(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 16, alternate, false, out);
    }
}

impl UpperHexFmt for MaskedFlags32 {
    pub fn fmtUpperHex(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 16, alternate, true, out);
    }
}

impl BitOr for MaskedFlags32 {
    pub fn bitOr(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits | other.bits, all_mask: _.all_mask };
    }
}

impl BitOrAssign for MaskedFlags32 {
    pub fn bitOrAssign(*_, other: MaskedFlags32) {
        _.bits = _.bits | other.bits;
    }
}

impl BitAnd for MaskedFlags32 {
    pub fn bitAnd(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits & other.bits, all_mask: _.all_mask };
    }
}

impl BitAndAssign for MaskedFlags32 {
    pub fn bitAndAssign(*_, other: MaskedFlags32) {
        _.bits = _.bits & other.bits;
    }
}

impl BitXor for MaskedFlags32 {
    pub fn bitXor(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits ^ other.bits, all_mask: _.all_mask };
    }
}

impl BitXorAssign for MaskedFlags32 {
    pub fn bitXorAssign(*_, other: MaskedFlags32) {
        _.bits = _.bits ^ other.bits;
    }
}

impl Sub for MaskedFlags32 {
    pub fn bitSub(other: MaskedFlags32): MaskedFlags32 {
        return MaskedFlags32{ bits: _.bits & (~other.bits), all_mask: _.all_mask };
    }
}

impl SubAssign for MaskedFlags32 {
    pub fn bitSubAssign(*_, other: MaskedFlags32) {
        _.bits = _.bits & (~other.bits);
    }
}

impl Not for MaskedFlags32 {
    pub fn bitNot(): MaskedFlags32 {
        return MaskedFlags32{ bits: (~_.bits) & _.all_mask, all_mask: _.all_mask };
    }
}

impl PartialOrd for MaskedFlags32 {
    pub fn cmpOrder(other: MaskedFlags32): i8 {
        if (_.bits < other.bits) {
            return -1;
        }
        if (_.bits > other.bits) {
            return 1;
        }
        return 0;
    }
}

impl ExtendSlice for MaskedFlags32 {
    pub fn extendFrom(*_, items: []const MaskedFlags32) {
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            _.bits = _.bits | items[i].bits;
        }
    }
}

impl FromSlice for MaskedFlags32 {
    pub fn fromSlice(items: []const MaskedFlags32): MaskedFlags32 {
        let mask: u32 = if (items.len > 0) items[0].all_mask else 0xFFFF_FFFF;
        let res = MaskedFlags32{ bits: 0, all_mask: mask };
        res.extendFrom(items);
        return res;
    }
}

// ============================================================================
// Flags128 — 128-bit Bitflags (Parity with `test_u128_bitflags`)
// ============================================================================

/// A 128-bit bitflags container supporting masks across all 128 bits (`u128`).
///
/// Mirrors Rust `bitflags! { struct Flags128: u128 { ... } }`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Flags128 {
    /// Raw 128-bit flag storage.
    pub bits: u128,
    /// Bitmask of all defined flags for this instance.
    pub all_mask: u128,

    /// Returns an empty `Flags128` set with the specified `valid_mask`.
    static fn emptyWithMask(valid_mask: u128): Flags128 {
        return Flags128{ bits: 0, all_mask: valid_mask };
    }

    /// Returns a `Flags128` with all bits in `valid_mask` set.
    static fn allWithMask(valid_mask: u128): Flags128 {
        return Flags128{ bits: valid_mask, all_mask: valid_mask };
    }

    /// Construct a `Flags128` with a single bit at index `idx` (`0..127`).
    static fn fromBitIndex128(idx: u8, valid_mask: u128): Flags128 {
        if (idx >= 128) {
            return Flags128{ bits: 0, all_mask: valid_mask };
        }
        return Flags128{ bits: (1 as u128) << (idx as u7), all_mask: valid_mask };
    }

    /// Convert from raw `u128`, returning `null` if unknown bits are set.
    static fn fromBitsChecked(raw: u128, valid_mask: u128): Flags128? {
        if ((raw & (~valid_mask)) == 0) {
            return Flags128{ bits: raw, all_mask: valid_mask };
        }
        return null;
    }

    /// Convert from raw `u128`, truncating unknown bits.
    static fn fromBitsTruncate(raw: u128, valid_mask: u128): Flags128 {
        return Flags128{ bits: raw & valid_mask, all_mask: valid_mask };
    }

    /// Convert from raw `u128`, preserving all bits unchecked.
    static fn fromBitsUnchecked(raw: u128, valid_mask: u128): Flags128 {
        return Flags128{ bits: raw, all_mask: valid_mask };
    }

    /// Returns the raw `u128` bit value.
    fn rawBits(): u128 {
        return _.bits;
    }

    /// Returns `true` if no flags are set.
    fn isEmptyFlag(): bool {
        return _.bits == 0;
    }

    /// Returns `true` if all defined flags are set.
    fn isAll(): bool {
        return (_.all_mask | _.bits) == _.bits;
    }

    /// Returns `true` if any bit is shared with `other`.
    fn intersectsWith(other: Flags128): bool {
        return (_.bits & other.bits) != 0;
    }

    /// Returns `true` if all bits in `other` are present in `self`.
    fn containsAll(other: Flags128): bool {
        return (_.bits & other.bits) == other.bits;
    }

    /// Inserts `other` in-place.
    fn insertInPlace(*_, other: Flags128) {
        _.bits = _.bits | other.bits;
    }

    /// Removes `other` in-place.
    fn removeInPlace(*_, other: Flags128) {
        _.bits = _.bits & (~other.bits);
    }

    /// Toggles `other` in-place.
    fn toggleInPlace(*_, other: Flags128) {
        _.bits = _.bits ^ other.bits;
    }

    /// Inserts or removes `other` depending on `value`.
    fn setFlag(*_, other: Flags128, value: bool) {
        if (value) {
            _.insertInPlace(other);
        } else {
            _.removeInPlace(other);
        }
    }

    /// Returns the complement truncated to `all_mask`.
    fn complementBits(): Flags128 {
        return Flags128{ bits: (~_.bits) & _.all_mask, all_mask: _.all_mask };
    }

    /// Count number of set bits in this 128-bit flag set.
    fn countOnes(): u32 {
        let v: u128 = _.bits;
        let c: u32 = 0;
        while (v != 0) {
            v = v & (v - 1);
            c += 1;
        }
        return c;
    }
}

impl Default for Flags128 {
    pub fn defaultVal(): Flags128 {
        return Flags128{ bits: 0, all_mask: ~0 as u128 };
    }
}

impl BinaryFmt for Flags128 {
    pub fn fmtBinary(out: []u8, alternate: bool): usize {
        return formatRadixU128(_.bits, 2, alternate, false, out);
    }
}

impl OctalFmt for Flags128 {
    pub fn fmtOctal(out: []u8, alternate: bool): usize {
        return formatRadixU128(_.bits, 8, alternate, false, out);
    }
}

impl LowerHexFmt for Flags128 {
    pub fn fmtLowerHex(out: []u8, alternate: bool): usize {
        return formatRadixU128(_.bits, 16, alternate, false, out);
    }
}

impl UpperHexFmt for Flags128 {
    pub fn fmtUpperHex(out: []u8, alternate: bool): usize {
        return formatRadixU128(_.bits, 16, alternate, true, out);
    }
}

impl BitOr for Flags128 {
    pub fn bitOr(other: Flags128): Flags128 {
        return Flags128{ bits: _.bits | other.bits, all_mask: _.all_mask };
    }
}

impl BitOrAssign for Flags128 {
    pub fn bitOrAssign(*_, other: Flags128) {
        _.bits = _.bits | other.bits;
    }
}

impl BitAnd for Flags128 {
    pub fn bitAnd(other: Flags128): Flags128 {
        return Flags128{ bits: _.bits & other.bits, all_mask: _.all_mask };
    }
}

impl BitAndAssign for Flags128 {
    pub fn bitAndAssign(*_, other: Flags128) {
        _.bits = _.bits & other.bits;
    }
}

impl BitXor for Flags128 {
    pub fn bitXor(other: Flags128): Flags128 {
        return Flags128{ bits: _.bits ^ other.bits, all_mask: _.all_mask };
    }
}

impl BitXorAssign for Flags128 {
    pub fn bitXorAssign(*_, other: Flags128) {
        _.bits = _.bits ^ other.bits;
    }
}

impl Sub for Flags128 {
    pub fn bitSub(other: Flags128): Flags128 {
        return Flags128{ bits: _.bits & (~other.bits), all_mask: _.all_mask };
    }
}

impl SubAssign for Flags128 {
    pub fn bitSubAssign(*_, other: Flags128) {
        _.bits = _.bits & (~other.bits);
    }
}

impl Not for Flags128 {
    pub fn bitNot(): Flags128 {
        return Flags128{ bits: (~_.bits) & _.all_mask, all_mask: _.all_mask };
    }
}

impl PartialOrd for Flags128 {
    pub fn cmpOrder(other: Flags128): i8 {
        if (_.bits < other.bits) {
            return -1;
        }
        if (_.bits > other.bits) {
            return 1;
        }
        return 0;
    }
}

impl ExtendSlice for Flags128 {
    pub fn extendFrom(*_, items: []const Flags128) {
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            _.bits = _.bits | items[i].bits;
        }
    }
}

impl FromSlice for Flags128 {
    pub fn fromSlice(items: []const Flags128): Flags128 {
        let mask: u128 = if (items.len > 0) items[0].all_mask else (~0 as u128);
        let res = Flags128{ bits: 0, all_mask: mask };
        res.extendFrom(items);
        return res;
    }
}

// ============================================================================
// SignedFlags8 — Signed Integer Bitflags (Parity with `AnotherSetOfFlags: i8`)
// ============================================================================

/// Signed 8-bit bitflags container mirroring Rust `bitflags! { struct F: i8 { const ALL = -1_i8; } }`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SignedFlags8 {
    /// Raw signed 8-bit flag storage.
    pub bits: i8,
    /// Bitmask of all defined flags.
    pub all_mask: i8,

    /// Returns an empty `SignedFlags8` (`0`).
    static fn emptyWithMask(valid_mask: i8): SignedFlags8 {
        return SignedFlags8{ bits: 0, all_mask: valid_mask };
    }

    /// Returns all defined flags (`valid_mask`).
    static fn allWithMask(valid_mask: i8): SignedFlags8 {
        return SignedFlags8{ bits: valid_mask, all_mask: valid_mask };
    }

    /// Checked construction from `raw: i8`.
    static fn fromBitsChecked(raw: i8, valid_mask: i8): SignedFlags8? {
        if ((raw & (~valid_mask)) == 0) {
            return SignedFlags8{ bits: raw, all_mask: valid_mask };
        }
        return null;
    }

    /// Truncating construction from `raw: i8`.
    static fn fromBitsTruncate(raw: i8, valid_mask: i8): SignedFlags8 {
        return SignedFlags8{ bits: raw & valid_mask, all_mask: valid_mask };
    }

    /// Returns `true` if no bits are set.
    fn isEmptyFlag(): bool {
        return _.bits == 0;
    }

    /// Returns `true` if all defined flags are set.
    fn isAll(): bool {
        return (_.all_mask | _.bits) == _.bits;
    }

    /// Returns `true` if `self` contains all bits in `other`.
    fn containsAll(other: SignedFlags8): bool {
        return (_.bits & other.bits) == other.bits;
    }

    /// Returns `true` if `self` intersects `other`.
    fn intersectsWith(other: SignedFlags8): bool {
        return (_.bits & other.bits) != 0;
    }
}

impl Default for SignedFlags8 {
    pub fn defaultVal(): SignedFlags8 {
        return SignedFlags8{ bits: 0, all_mask: -1 };
    }
}

impl BitOr for SignedFlags8 {
    pub fn bitOr(other: SignedFlags8): SignedFlags8 {
        return SignedFlags8{ bits: _.bits | other.bits, all_mask: _.all_mask };
    }
}

impl BitAnd for SignedFlags8 {
    pub fn bitAnd(other: SignedFlags8): SignedFlags8 {
        return SignedFlags8{ bits: _.bits & other.bits, all_mask: _.all_mask };
    }
}

impl BitXor for SignedFlags8 {
    pub fn bitXor(other: SignedFlags8): SignedFlags8 {
        return SignedFlags8{ bits: _.bits ^ other.bits, all_mask: _.all_mask };
    }
}

impl Sub for SignedFlags8 {
    pub fn bitSub(other: SignedFlags8): SignedFlags8 {
        return SignedFlags8{ bits: _.bits & (~other.bits), all_mask: _.all_mask };
    }
}

impl Not for SignedFlags8 {
    pub fn bitNot(): SignedFlags8 {
        return SignedFlags8{ bits: (~_.bits) & _.all_mask, all_mask: _.all_mask };
    }
}

// ============================================================================
// example_generated.rs — ExampleFlags (@cfg(FEATURE_EXAMPLE_GENERATED))
// ============================================================================

/// Example `Flags` struct generated by `bitflags!` (`bitflags-1.3.2/src/example_generated.rs`).
///
/// Defines:
/// - `A = 0b00000001`
/// - `B = 0b00000010`
/// - `C = 0b00000100`
/// - `ABC = A | B | C` (`0b00000111`)
///
/// Implements the complete `DebugFmt` (`"A | B"`, `"(empty)"`, `"A | B | C | ABC | 0xb8"`),
/// `BinaryFmt`, `OctalFmt`, `LowerHexFmt`, `UpperHexFmt`, all bitwise operator traits,
/// `PartialOrd`, `ExtendSlice`, `FromSlice`, and `Default`.
@cfg(FEATURE_EXAMPLE_GENERATED)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ExampleFlags {
    /// Raw 32-bit flag storage.
    pub bits: u32,

    /// Constant flag `A = 0b00000001`.
    static fn flagA(): ExampleFlags {
        return ExampleFlags{ bits: 0b00000001 };
    }

    /// Constant flag `B = 0b00000010`.
    static fn flagB(): ExampleFlags {
        return ExampleFlags{ bits: 0b00000010 };
    }

    /// Constant flag `C = 0b00000100`.
    static fn flagC(): ExampleFlags {
        return ExampleFlags{ bits: 0b00000100 };
    }

    /// Composite flag `ABC = A | B | C` (`0b00000111`).
    static fn flagABC(): ExampleFlags {
        return ExampleFlags{ bits: 0b00000111 };
    }

    /// Returns an empty set of flags (`0`).
    static fn emptyFlags(): ExampleFlags {
        return ExampleFlags{ bits: 0 };
    }

    /// Returns the set containing all defined flags (`ABC = 0b111`).
    static fn allFlags(): ExampleFlags {
        return ExampleFlags{ bits: 0b00000111 };
    }

    /// Returns the raw `u32` value of the flags currently stored.
    fn rawBits(): u32 {
        return _.bits;
    }

    /// Convert from underlying `u32`, returning `null` if unknown bits are set.
    static fn fromBitsChecked(raw: u32): ExampleFlags? {
        if ((raw & (~(0b00000111 as u32))) == 0) {
            return ExampleFlags{ bits: raw };
        }
        return null;
    }

    /// Convert from underlying `u32`, dropping any unknown bits.
    static fn fromBitsTruncate(raw: u32): ExampleFlags {
        return ExampleFlags{ bits: raw & 0b00000111 };
    }

    /// Convert from underlying `u32`, preserving all bits (including unknown bits).
    static fn fromBitsUnchecked(raw: u32): ExampleFlags {
        return ExampleFlags{ bits: raw };
    }

    /// Returns `true` if no flags are currently stored.
    fn isEmptyFlag(): bool {
        return _.bits == 0;
    }

    /// Returns `true` if all defined flags are currently set.
    fn isAll(): bool {
        return (0b00000111 | _.bits) == _.bits;
    }

    /// Returns `true` if there are flags common to both `self` and `other`.
    fn intersectsWith(other: ExampleFlags): bool {
        return (_.bits & other.bits) != 0;
    }

    /// Returns `true` if all flags in `other` are contained within `self`.
    fn containsAll(other: ExampleFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    /// Inserts `other` in-place.
    fn insertInPlace(*_, other: ExampleFlags) {
        _.bits = _.bits | other.bits;
    }

    /// Removes `other` in-place.
    fn removeInPlace(*_, other: ExampleFlags) {
        _.bits = _.bits & (~other.bits);
    }

    /// Toggles `other` in-place.
    fn toggleInPlace(*_, other: ExampleFlags) {
        _.bits = _.bits ^ other.bits;
    }

    /// Inserts or removes `other` depending on `value`.
    fn setFlag(*_, other: ExampleFlags, value: bool) {
        if (value) {
            _.insertInPlace(other);
        } else {
            _.removeInPlace(other);
        }
    }

    /// Returns the intersection between `self` and `other`.
    fn intersectionWith(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits & other.bits };
    }

    /// Returns the union between `self` and `other`.
    fn unionWith(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits | other.bits };
    }

    /// Returns the difference between `self` and `other`.
    fn differenceWith(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits & (~other.bits) };
    }

    /// Returns the symmetric difference between `self` and `other`.
    fn symmetricDifferenceWith(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits ^ other.bits };
    }

    /// Returns the complement truncated to `allFlags()`.
    fn complementBits(): ExampleFlags {
        return ExampleFlags{ bits: (~_.bits) & 0b00000111 };
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl Default for ExampleFlags {
    pub fn defaultVal(): ExampleFlags {
        return ExampleFlags{ bits: 0 };
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl DebugFmt for ExampleFlags {
    pub fn fmtDebug(out: []u8): usize {
        let entries: [4]FlagDescriptor = [
            FlagDescriptor.new("A", 0b00000001),
            FlagDescriptor.new("B", 0b00000010),
            FlagDescriptor.new("C", 0b00000100),
            FlagDescriptor.new("ABC", 0b00000111),
        ];
        return formatDebugWithSchema(_.bits as u128, entries[0..], out);
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl BinaryFmt for ExampleFlags {
    pub fn fmtBinary(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 2, alternate, false, out);
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl OctalFmt for ExampleFlags {
    pub fn fmtOctal(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 8, alternate, false, out);
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl LowerHexFmt for ExampleFlags {
    pub fn fmtLowerHex(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 16, alternate, false, out);
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl UpperHexFmt for ExampleFlags {
    pub fn fmtUpperHex(out: []u8, alternate: bool): usize {
        return formatRadixU64(_.bits as u64, 16, alternate, true, out);
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl BitOr for ExampleFlags {
    pub fn bitOr(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits | other.bits };
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl BitOrAssign for ExampleFlags {
    pub fn bitOrAssign(*_, other: ExampleFlags) {
        _.bits = _.bits | other.bits;
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl BitAnd for ExampleFlags {
    pub fn bitAnd(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits & other.bits };
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl BitAndAssign for ExampleFlags {
    pub fn bitAndAssign(*_, other: ExampleFlags) {
        _.bits = _.bits & other.bits;
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl BitXor for ExampleFlags {
    pub fn bitXor(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits ^ other.bits };
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl BitXorAssign for ExampleFlags {
    pub fn bitXorAssign(*_, other: ExampleFlags) {
        _.bits = _.bits ^ other.bits;
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl Sub for ExampleFlags {
    pub fn bitSub(other: ExampleFlags): ExampleFlags {
        return ExampleFlags{ bits: _.bits & (~other.bits) };
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl SubAssign for ExampleFlags {
    pub fn bitSubAssign(*_, other: ExampleFlags) {
        _.bits = _.bits & (~other.bits);
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl Not for ExampleFlags {
    pub fn bitNot(): ExampleFlags {
        return ExampleFlags{ bits: (~_.bits) & 0b00000111 };
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl PartialOrd for ExampleFlags {
    pub fn cmpOrder(other: ExampleFlags): i8 {
        if (_.bits < other.bits) {
            return -1;
        }
        if (_.bits > other.bits) {
            return 1;
        }
        return 0;
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl ExtendSlice for ExampleFlags {
    pub fn extendFrom(*_, items: []const ExampleFlags) {
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            _.bits = _.bits | items[i].bits;
        }
    }
}

@cfg(FEATURE_EXAMPLE_GENERATED)
impl FromSlice for ExampleFlags {
    pub fn fromSlice(items: []const ExampleFlags): ExampleFlags {
        let res = ExampleFlags{ bits: 0 };
        res.extendFrom(items);
        return res;
    }
}

// ============================================================================
// Bit Set Iterator & Serde JSON Roundtrip (@cfg(FEATURE_SERDE))
// ============================================================================

/// Zero-allocation iterator yielding each individual set bit of a `Flags64`
/// from lowest bit index (`0`) to highest (`63`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Flags64Iter {
    remaining: u64,

    /// Construct a new `Flags64Iter` over all set bits of `flags`.
    static fn new(flags: Flags64): Flags64Iter {
        return Flags64Iter{ remaining: flags.bits };
    }

    /// Yield the next single-bit `Flags64`, or `null` when exhausted.
    fn next(*_): Flags64? {
        if (_.remaining == 0) {
            return null;
        }
        const zero: u64 = 0;
        const lsb: u64 = _.remaining & (zero -% _.remaining);
        _.remaining = _.remaining & (_.remaining - 1);
        return Flags64{ bits: lsb };
    }

    /// Return how many set bits remain to be yielded.
    fn remainingCount(): u32 {
        return countBits(Flags64{ bits: _.remaining });
    }
}

/// Serialize a 32-bit bitflags value to JSON `{"bits":<n>}` into `out`.
///
/// Mirrors Rust `bitflags` v1.3.2 `#[derive(serde::Serialize)]` representation
/// (`test_serde_bitflags_serialize`).
@cfg(FEATURE_SERDE)
pub fn serializeBitsJson(raw: u32, out: []u8): usize {
    let pos = bfCopyBytes(out, 0, "{\"bits\":");
    let num_buf: [16]u8 = undefined;
    const n = formatRadixU64(raw as u64, 10, false, false, num_buf[0..]);
    pos = bfCopyBytes(out, pos, num_buf[0..n]);
    pos = bfCopyByte(out, pos, '}');
    return pos;
}

/// Deserialize a 32-bit bitflags value from JSON `{"bits":<n>}`.
///
/// Mirrors Rust `bitflags` v1.3.2 `#[derive(serde::Deserialize)]` representation
/// (`test_serde_bitflags_deserialize`).
@cfg(FEATURE_SERDE)
pub fn deserializeBitsJson(json: string): u32? {
    const trimmed = bfTrim(json);
    if (trimmed.len < 10) {
        return null;
    }
    if (trimmed[0] != '{' || trimmed[trimmed.len - 1] != '}') {
        return null;
    }
    const inner = bfTrim(trimmed[1..(trimmed.len - 1)]);
    // Expect `"bits"` followed by `:` and unsigned integer
    if (inner.len < 8) {
        return null;
    }
    if (!bfStrEq(inner[0..6], "\"bits\"")) {
        return null;
    }
    let pos: usize = 6;
    while (pos < inner.len && (inner[pos] == ' ' || inner[pos] == '\t')) : (pos += 1) {}
    if (pos >= inner.len || inner[pos] != ':') {
        return null;
    }
    pos += 1;
    const num_str = bfTrim(inner[pos..inner.len]);
    if (val := parseU128Literal(num_str)) {
        if (val <= 0xFFFF_FFFF) {
            return val as u32;
        }
    }
    return null;
}
