// Source: crates.io/flagset@0.4.7 (https://github.com/enarx/flagset, Apache-2.0) | Upstream LOC: 1350 -> CP LOC: 1184 (87.7%)
//
// # Welcome to FlagSet!
//
// FlagSet is a zero-cost, ergonomic bit-flag set library ported 1:1 from
// Rust `flagset` v0.4.7 (`src/lib.rs`).
//
// Features:
// - Overlapping / implied flags (e.g. `Qux = 0b1010` implying `Bar = 0b0010`)
// - Checked (`tryNew`), truncating (`newTruncated`), and unchecked (`newUnchecked`) construction
// - Full set algebra:
//   - Union (`|`, `unionWith`, `unionAssign`)
//   - Intersection (`&`, `intersection`, `intersectAssign`)
//   - Toggle (`^`, `toggle`, `toggleAssign`)
//   - Difference (`-`, `difference`, `diffAssign`)
//   - Symmetric difference (`%`, `symmetricDifference`, `symDiffAssign`)
//   - Complement (`!`, `complement`)
// - Membership & predicates: `isEmpty`, `isFull`, `isDisjoint`, `contains`, `containsAny`
// - Mutators: `insert`, `remove`, `set`, `clear`, `drain`, `retain`, `extend`
// - Iteration: `FlagSetIter` (over schema `FlagDef`s) and `BitIter` (over individual set bits)
// - Fixed-width variants: `FlagSet8` (`u8`), `FlagSet16` (`u16`), `FlagSet32` (`u32`), `FlagSet64` (`u64`)

import { CpVec } from "cap:col";

// ============================================================================
// Error Type (mirrors `flagset::InvalidBits`)
// ============================================================================

/// Error type returned when creating a new `FlagSet` from raw bits encounters
/// invalid or undefined bits (including partially-set overlapping/implied flags).
///
/// Mirrors `flagset::InvalidBits`.
pub struct InvalidBits {
    pub raw_bits: u64 = 0;
    pub message: string = "invalid bits";

    /// Constructs a new `InvalidBits` error for the offending bit pattern.
    pub static fn init(raw_bits: u64): InvalidBits {
        return InvalidBits {
            raw_bits: raw_bits,
            message: "invalid bits",
        };
    }

    /// Returns the human-readable diagnostic string (mirrors `Display for InvalidBits`).
    pub fn description(): string {
        return _.message;
    }

    /// Returns `true` if `self` and `other` represent `InvalidBits`.
    pub fn equals(other: InvalidBits): bool {
        return _.raw_bits == other.raw_bits;
    }
}

// ============================================================================
// Flags Trait & Schema Definitions (mirrors `flagset::Flags` & `flags!` macro)
// ============================================================================

/// Trait representing a flag type convertible to a bitmask (mirrors `flagset::Flags`).
pub trait Flags {
    /// Returns the bitmask for this flag value.
    fn toBits(): u64;
}

/// Metadata for a single named flag constant (supports single-bit and overlapping/implied flags).
pub struct FlagDef {
    /// Human-readable variant name (used by `formatDebug`).
    pub name: string = "";
    /// Bitmask value of this flag (may set multiple bits to imply other flags).
    pub bits: u64 = 0;

    /// Creates a new `FlagDef` with explicit name and bitmask.
    pub static fn init(name: string, bits: u64): FlagDef {
        return FlagDef { name: name, bits: bits };
    }

    /// Returns the bitmask of this flag definition.
    pub fn toBits(): u64 {
        return _.bits;
    }
}

impl Flags for FlagDef {
    fn toBits(): u64 {
        return _.bits;
    }
}

/// Describes the universe of valid flags for a `FlagSet` (mirrors `Flags::LIST`).
///
/// Supports arbitrary bit patterns including overlapping/implied flags such as:
/// - `Foo = 0b0001`
/// - `Bar = 0b0010`
/// - `Baz = 0b0100`
/// - `Qux = 0b1010` (implies `Bar`)
pub struct FlagSchema {
    /// Slice of all valid flag definitions in this flag type.
    pub list: []const FlagDef = [];

    /// Constructs a `FlagSchema` from a slice of `FlagDef` entries.
    pub static fn init(defs: []const FlagDef): FlagSchema {
        return FlagSchema { list: defs };
    }

    /// Constructs an empty `FlagSchema` (no valid flags).
    pub static fn empty(): FlagSchema {
        return FlagSchema { list: [] };
    }

    /// Computes the union of all flag bitmasks in `list` (mirrors `FlagSet::full().bits()`).
    pub fn allBits(): u64 {
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < _.list.len) {
            acc |= _.list[i].bits;
            i += 1;
        }
        return acc;
    }

    /// Returns the number of defined flag entries in this schema.
    pub fn len(): usize {
        return _.list.len;
    }

    /// Truncates `raw_bits` to the union of all `FlagDef`s in `list` that are
    /// completely contained in `raw_bits` (exact semantics of `FlagSet::new_truncated`).
    pub fn truncateBits(raw_bits: u64): u64 {
        let valid: u64 = 0;
        let i: usize = 0;
        while (i < _.list.len) {
            const fb = _.list[i].bits;
            if ((raw_bits & fb) == fb) {
                valid |= fb;
            }
            i += 1;
        }
        return valid;
    }

    /// Returns `true` if `raw_bits` contains no unknown or partially-implied bits.
    pub fn isValidBits(raw_bits: u64): bool {
        return _.truncateBits(raw_bits) == raw_bits;
    }
}

// ============================================================================
// Bit Counting & Low-Level Helpers
// ============================================================================

/// Counts the number of 1-bits (popcount) in a `u64`.
pub fn popcountU64(v: u64): u32 {
    let x = v;
    let c: u32 = 0;
    while (x != 0) {
        x = x & (x - 1);
        c += 1;
    }
    return c;
}

/// Counts the number of 1-bits (popcount) in a `u32`.
pub fn popcountU32(v: u32): u32 {
    let x = v;
    let c: u32 = 0;
    while (x != 0) {
        x = x & (x - 1);
        c += 1;
    }
    return c;
}

/// Counts the number of 1-bits (popcount) in a `u16`.
pub fn popcountU16(v: u16): u32 {
    let x = v;
    let c: u32 = 0;
    while (x != 0) {
        x = x & (x - 1);
        c += 1;
    }
    return c;
}

/// Counts the number of 1-bits (popcount) in a `u8`.
pub fn popcountU8(v: u8): u32 {
    let x = v;
    let c: u32 = 0;
    while (x != 0) {
        x = x & (x - 1);
        c += 1;
    }
    return c;
}

/// Extracts the lowest set bit of `v` (`v & -v` in two's complement), or `0` if `v == 0`.
pub fn lowestBitU64(v: u64): u64 {
    if (v == 0) {
        return 0;
    }
    return v & (0 -% v);
}

// ============================================================================
// Iterators (mirrors `flagset::Iter<F>`)
// ============================================================================

/// Iterator over the `FlagDef` entries contained in a `FlagSet` according to its `FlagSchema`.
///
/// Mirrors `flagset::Iter<F>`.
pub struct FlagSetIter {
    pub mask: u64 = 0;
    pub schema: FlagSchema = FlagSchema.empty();
    pub cursor: usize = 0;

    /// Constructs a `FlagSetIter` for `mask` over `schema`.
    pub static fn init(mask: u64, schema: FlagSchema): FlagSetIter {
        return FlagSetIter { mask: mask, schema: schema, cursor: 0 };
    }

    /// Returns the next `FlagDef` present in `mask`, or `null` when exhausted.
    pub fn next(*_): FlagDef? {
        while (_.cursor < _.schema.list.len) {
            const def = _.schema.list[_.cursor];
            _.cursor += 1;
            if ((_.mask & def.bits) == def.bits) {
                return def;
            }
        }
        return null;
    }

    /// Collects all remaining matching `FlagDef` values into a `Vec<FlagDef>`.
    pub fn collect(*_): CpVec<FlagDef> {
        let out = CpVec<FlagDef>.new();
        while (_.cursor < _.schema.list.len) {
            const def = _.schema.list[_.cursor];
            _.cursor += 1;
            if ((_.mask & def.bits) == def.bits) {
                out.push(def);
            }
        }
        return out;
    }
}

/// Fast schema-free iterator yielding each individual set single-bit mask (`1 << k`)
/// from least-significant bit to most-significant bit.
pub struct BitIter {
    pub remaining: u64 = 0;

    /// Constructs a `BitIter` over all 1-bits in `mask`.
    pub static fn init(mask: u64): BitIter {
        return BitIter { remaining: mask };
    }

    /// Returns the next lowest set single-bit mask, or `null` when `remaining == 0`.
    pub fn next(*_): u64? {
        if (_.remaining == 0) {
            return null;
        }
        const bit = lowestBitU64(_.remaining);
        _.remaining = _.remaining & (_.remaining - 1);
        return bit;
    }

    /// Returns the number of remaining set bits.
    pub fn len(): usize {
        return popcountU64(_.remaining) as usize;
    }

    /// Returns `true` if no bits remain.
    pub fn isEmpty(): bool {
        return _.remaining == 0;
    }

    /// Collects all remaining set single-bit masks into a `Vec<u64>`.
    pub fn collect(*_): CpVec<u64> {
        let out = CpVec<u64>.new();
        while (_.remaining != 0) {
            const bit = lowestBitU64(_.remaining);
            _.remaining = _.remaining & (_.remaining - 1);
            out.push(bit);
        }
        return out;
    }
}

// ============================================================================
// Result Containers
// ============================================================================

/// Result of fallible `FlagSet.tryNew` construction.
pub struct FlagSetResult {
    pub ok: bool = false;
    pub value: FlagSet = FlagSet.empty();
    pub err: InvalidBits = InvalidBits.init(0);
}

/// Result of fallible `FlagSet8.tryNew` construction.
pub struct FlagSet8Result {
    pub ok: bool = false;
    pub value: FlagSet8 = FlagSet8.empty();
    pub err: InvalidBits = InvalidBits.init(0);
}

/// Result of fallible `FlagSet16.tryNew` construction.
pub struct FlagSet16Result {
    pub ok: bool = false;
    pub value: FlagSet16 = FlagSet16.empty();
    pub err: InvalidBits = InvalidBits.init(0);
}

/// Result of fallible `FlagSet32.tryNew` construction.
pub struct FlagSet32Result {
    pub ok: bool = false;
    pub value: FlagSet32 = FlagSet32.empty();
    pub err: InvalidBits = InvalidBits.init(0);
}

/// Result of fallible `FlagSet64.tryNew` construction.
pub struct FlagSet64Result {
    pub ok: bool = false;
    pub value: FlagSet64 = FlagSet64.empty();
    pub err: InvalidBits = InvalidBits.init(0);
}

// ============================================================================
// FlagSet — Primary 64-bit Flag Set (mirrors `flagset::FlagSet<F>`)
// ============================================================================

/// A collection of bit flags backed by a `u64` bitmask with full set algebra
/// and optional `FlagSchema` validation.
///
/// Mirrors `flagset::FlagSet<F>`.
pub struct FlagSet {
    pub raw: u64 = 0;

    /// Creates a new, empty `FlagSet` (mirrors `FlagSet::empty`).
    pub static fn empty(): FlagSet {
        return FlagSet { raw: 0 };
    }

    /// Creates a new, empty `FlagSet` (mirrors `Default for FlagSet`).
    pub static fn default(): FlagSet {
        return FlagSet { raw: 0 };
    }

    /// Creates a new `FlagSet` containing all flags defined in `schema`
    /// (mirrors `FlagSet::full`).
    pub static fn full(schema: FlagSchema): FlagSet {
        return FlagSet { raw: schema.allBits() };
    }

    /// Creates a new `FlagSet` from a single `FlagDef` (mirrors `From<F> for FlagSet<F>`).
    pub static fn fromFlag(flag: FlagDef): FlagSet {
        return FlagSet { raw: flag.bits };
    }

    /// Creates a new `FlagSet` from raw bits without validation
    /// (mirrors `FlagSet::new_unchecked`).
    pub static fn newUnchecked(raw_bits: u64): FlagSet {
        return FlagSet { raw: raw_bits };
    }

    /// Creates a new `FlagSet` from raw bits, truncating any invalid or unknown bits
    /// according to `schema` (mirrors `FlagSet::new_truncated`).
    pub static fn newTruncated(raw_bits: u64, schema: FlagSchema): FlagSet {
        return FlagSet { raw: schema.truncateBits(raw_bits) };
    }

    /// Creates a new `FlagSet` from raw bits, returning `InvalidBits` if any bit is
    /// unknown or violates implied-flag constraints in `schema` (mirrors `FlagSet::new`).
    pub static fn tryNew(raw_bits: u64, schema: FlagSchema): FlagSetResult {
        const truncated = schema.truncateBits(raw_bits);
        if (truncated == raw_bits) {
            return FlagSetResult {
                ok: true,
                value: FlagSet { raw: raw_bits },
                err: InvalidBits.init(0),
            };
        }
        return FlagSetResult {
            ok: false,
            value: FlagSet.empty(),
            err: InvalidBits.init(raw_bits),
        };
    }

    /// Converts an optional `FlagSet?` into a `FlagSet` (`null` becomes `empty()`)
    /// (mirrors `From<Option<FlagSet<F>>> for FlagSet<F>`).
    pub static fn fromOption(opt: FlagSet?): FlagSet {
        if (opt == null) {
            return FlagSet.empty();
        }
        return opt!;
    }

    /// Returns the raw underlying bits of the set (mirrors `FlagSet::bits`).
    pub fn bits(): u64 {
        return _.raw;
    }

    /// Returns `true` if `self` and `other` have the exact same bit pattern.
    pub fn equals(other: FlagSet): bool {
        return _.raw == other.raw;
    }

    /// Returns `true` if `self` equals the raw bitmask `other_bits`.
    pub fn equalsBits(other_bits: u64): bool {
        return _.raw == other_bits;
    }

    /// Returns `true` if the `FlagSet` contains no flags (mirrors `FlagSet::is_empty`).
    pub fn isEmpty(): bool {
        return _.raw == 0;
    }

    /// Returns `true` if the `FlagSet` contains all possible flags in `schema`
    /// (mirrors `FlagSet::is_full`).
    pub fn isFull(schema: FlagSchema): bool {
        return _.raw == schema.allBits();
    }

    /// Returns `true` if `self` and `rhs` do not share any flags (mirrors `FlagSet::is_disjoint`).
    pub fn isDisjoint(rhs: FlagSet): bool {
        return (_.raw & rhs.raw) == 0;
    }

    /// Returns `true` if `self` and `rhs_bits` do not share any bits.
    pub fn isDisjointBits(rhs_bits: u64): bool {
        return (_.raw & rhs_bits) == 0;
    }

    /// Returns `true` if `self` is a superset of `rhs` (mirrors `FlagSet::contains`).
    pub fn contains(rhs: FlagSet): bool {
        return (_.raw & rhs.raw) == rhs.raw;
    }

    /// Returns `true` if `self` contains all bits of `rhs_bits`.
    pub fn containsBits(rhs_bits: u64): bool {
        return (_.raw & rhs_bits) == rhs_bits;
    }

    /// Returns `true` if `self` contains the flag `flag`.
    pub fn containsFlag(flag: FlagDef): bool {
        return (_.raw & flag.bits) == flag.bits;
    }

    /// Returns `true` if `self` shares at least one bit with `rhs`.
    pub fn containsAny(rhs: FlagSet): bool {
        return (_.raw & rhs.raw) != 0;
    }

    /// Calculates the complement of the current set (`!self`) (mirrors `Not for FlagSet`).
    pub fn complement(): FlagSet {
        return FlagSet { raw: ~_.raw };
    }

    /// Calculates the complement masked to the valid flags in `schema`.
    pub fn complementIn(schema: FlagSchema): FlagSet {
        return FlagSet { raw: (~_.raw) & schema.allBits() };
    }

    /// Calculates the union (`self | rhs`) (mirrors `BitOr for FlagSet`).
    pub fn unionWith(rhs: FlagSet): FlagSet {
        return FlagSet { raw: _.raw | rhs.raw };
    }

    /// Assigns the union in-place (`self |= rhs`) (mirrors `BitOrAssign for FlagSet`).
    pub fn unionAssign(*_, rhs: FlagSet) {
        _.raw |= rhs.raw;
    }

    /// Calculates the intersection (`self & rhs`) (mirrors `BitAnd for FlagSet`).
    pub fn intersection(rhs: FlagSet): FlagSet {
        return FlagSet { raw: _.raw & rhs.raw };
    }

    /// Assigns the intersection in-place (`self &= rhs`) (mirrors `BitAndAssign for FlagSet`).
    pub fn intersectAssign(*_, rhs: FlagSet) {
        _.raw &= rhs.raw;
    }

    /// Calculates the current set with `rhs` toggled (`self ^ rhs`) (mirrors `BitXor for FlagSet`).
    pub fn toggle(rhs: FlagSet): FlagSet {
        return FlagSet { raw: _.raw ^ rhs.raw };
    }

    /// Toggles `rhs` in-place (`self ^= rhs`) (mirrors `BitXorAssign for FlagSet`).
    pub fn toggleAssign(*_, rhs: FlagSet) {
        _.raw ^= rhs.raw;
    }

    /// Calculates set difference (`self - rhs = self & !rhs`) (mirrors `Sub for FlagSet`).
    pub fn difference(rhs: FlagSet): FlagSet {
        return FlagSet { raw: _.raw & (~rhs.raw) };
    }

    /// Assigns set difference in-place (`self -= rhs`) (mirrors `SubAssign for FlagSet`).
    pub fn diffAssign(*_, rhs: FlagSet) {
        _.raw &= (~rhs.raw);
    }

    /// Calculates the symmetric difference (`self % rhs = (self - rhs) | (rhs - self)`)
    /// (mirrors `Rem for FlagSet`).
    pub fn symmetricDifference(rhs: FlagSet): FlagSet {
        return FlagSet { raw: (_.raw & (~rhs.raw)) | (rhs.raw & (~_.raw)) };
    }

    /// Assigns the symmetric difference in-place (`self %= rhs`) (mirrors `RemAssign for FlagSet`).
    pub fn symDiffAssign(*_, rhs: FlagSet) {
        _.raw = (_.raw & (~rhs.raw)) | (rhs.raw & (~_.raw));
    }

    /// Inserts the bits of `rhs` into `self`.
    pub fn insert(*_, rhs: FlagSet) {
        _.raw |= rhs.raw;
    }

    /// Inserts raw bitmask `flag_bits` into `self`.
    pub fn insertBits(*_, flag_bits: u64) {
        _.raw |= flag_bits;
    }

    /// Removes the bits of `rhs` from `self`.
    pub fn remove(*_, rhs: FlagSet) {
        _.raw &= (~rhs.raw);
    }

    /// Removes raw bitmask `flag_bits` from `self`.
    pub fn removeBits(*_, flag_bits: u64) {
        _.raw &= (~flag_bits);
    }

    /// Sets or clears `rhs` depending on `enabled`.
    pub fn set(*_, rhs: FlagSet, enabled: bool) {
        if (enabled) {
            _.raw |= rhs.raw;
        } else {
            _.raw &= (~rhs.raw);
        }
    }

    /// Removes all flags from the `FlagSet` (mirrors `FlagSet::clear`).
    pub fn clear(*_) {
        _.raw = 0;
    }

    /// Clears `self` and returns a `FlagSetIter` over all removed flags in `schema`
    /// (mirrors `FlagSet::drain`).
    pub fn drain(*_, schema: FlagSchema): FlagSetIter {
        const snapshot = _.raw;
        _.raw = 0;
        return FlagSetIter.init(snapshot, schema);
    }

    /// Clears `self` and returns a `BitIter` over all removed individual bits.
    pub fn drainBits(*_): BitIter {
        const snapshot = _.raw;
        _.raw = 0;
        return BitIter.init(snapshot);
    }

    /// Extends `self` with all flags from a slice of `FlagSet`s (mirrors `Extend for FlagSet`).
    pub fn extend(*_, items: []const FlagSet) {
        let i: usize = 0;
        while (i < items.len) {
            _.raw |= items[i].raw;
            i += 1;
        }
    }

    /// Extends `self` with all flags from a slice of `FlagDef`s.
    pub fn extendDefs(*_, defs: []const FlagDef) {
        let i: usize = 0;
        while (i < defs.len) {
            _.raw |= defs[i].bits;
            i += 1;
        }
    }

    /// Retains only the flags in `schema` whose bitmask is present in `keep_mask`
    /// (mirrors `FlagSet::retain` with a bitmask predicate).
    pub fn retainMask(*_, keep_mask: u64) {
        _.raw &= keep_mask;
    }

    /// Returns the number of individual 1-bits currently set.
    pub fn countBits(): u32 {
        return popcountU64(_.raw);
    }

    /// Returns an iterator over all `FlagDef` entries in `schema` contained in `self`
    /// (mirrors `IntoIterator for FlagSet`).
    pub fn iter(schema: FlagSchema): FlagSetIter {
        return FlagSetIter.init(_.raw, schema);
    }

    /// Returns a fast schema-free iterator over each individual set bit (`1 << k`).
    pub fn iterBits(): BitIter {
        return BitIter.init(_.raw);
    }

    /// Formats a debug representation `"FlagSet(Foo | Bar)"` into a `Vec<u8>`
    /// (mirrors `Debug for FlagSet`).
    pub fn formatDebug(schema: FlagSchema): CpVec<u8> {
        let out = CpVec<u8>.new();
        appendStr(&out, "FlagSet(");
        let first = true;
        let i: usize = 0;
        while (i < schema.list.len) {
            const def = schema.list[i];
            if ((_.raw & def.bits) == def.bits) {
                if (!first) {
                    appendStr(&out, " | ");
                }
                appendStr(&out, def.name);
                first = false;
            }
            i += 1;
        }
        appendStr(&out, ")");
        return out;
    }
}

/// Internal helper appending a string slice's bytes to a `Vec<u8>`.
fn appendStr(out: *CpVec<u8>, s: string) {
    let i: usize = 0;
    while (i < s.len) {
        out.push(s[i]);
        i += 1;
    }
}

// ============================================================================
// Fixed-Width FlagSet Specializations: FlagSet8, FlagSet16, FlagSet32, FlagSet64
// (mirrors `flags! { enum Flag8: u8 { ... } }` .. `enum Flag64: u64 { ... }`)
// ============================================================================

/// 8-bit `FlagSet` backed by `u8`.
pub struct FlagSet8 {
    pub raw: u8 = 0;

    /// Creates an empty `FlagSet8`.
    pub static fn empty(): FlagSet8 {
        return FlagSet8 { raw: 0 };
    }

    /// Creates a `FlagSet8` with all bits in `all_mask` set.
    pub static fn full(all_mask: u8): FlagSet8 {
        return FlagSet8 { raw: all_mask };
    }

    /// Creates a `FlagSet8` from raw bits without validation.
    pub static fn newUnchecked(raw_bits: u8): FlagSet8 {
        return FlagSet8 { raw: raw_bits };
    }

    /// Creates a `FlagSet8` from raw bits, truncating unknown bits outside `all_mask`.
    pub static fn newTruncated(raw_bits: u8, all_mask: u8): FlagSet8 {
        return FlagSet8 { raw: raw_bits & all_mask };
    }

    /// Creates a `FlagSet8` from raw bits, failing with `InvalidBits` if bits outside `all_mask` are set.
    pub static fn tryNew(raw_bits: u8, all_mask: u8): FlagSet8Result {
        if ((raw_bits & all_mask) == raw_bits) {
            return FlagSet8Result {
                ok: true,
                value: FlagSet8 { raw: raw_bits },
                err: InvalidBits.init(0),
            };
        }
        return FlagSet8Result {
            ok: false,
            value: FlagSet8.empty(),
            err: InvalidBits.init(raw_bits as u64),
        };
    }

    /// Returns the underlying `u8` bits.
    pub fn bits(): u8 {
        return _.raw;
    }

    /// Returns `true` if `self == other`.
    pub fn equals(other: FlagSet8): bool {
        return _.raw == other.raw;
    }

    /// Returns `true` if no bits are set.
    pub fn isEmpty(): bool {
        return _.raw == 0;
    }

    /// Returns `true` if all bits in `all_mask` are set.
    pub fn isFull(all_mask: u8): bool {
        return _.raw == all_mask;
    }

    /// Returns `true` if `self` and `rhs` share no bits.
    pub fn isDisjoint(rhs: FlagSet8): bool {
        return (_.raw & rhs.raw) == 0;
    }

    /// Returns `true` if `self` is a superset of `rhs`.
    pub fn contains(rhs: FlagSet8): bool {
        return (_.raw & rhs.raw) == rhs.raw;
    }

    /// Union (`self | rhs`).
    pub fn unionWith(rhs: FlagSet8): FlagSet8 {
        return FlagSet8 { raw: _.raw | rhs.raw };
    }

    /// Union assign (`self |= rhs`).
    pub fn unionAssign(*_, rhs: FlagSet8) {
        _.raw |= rhs.raw;
    }

    /// Intersection (`self & rhs`).
    pub fn intersection(rhs: FlagSet8): FlagSet8 {
        return FlagSet8 { raw: _.raw & rhs.raw };
    }

    /// Intersection assign (`self &= rhs`).
    pub fn intersectAssign(*_, rhs: FlagSet8) {
        _.raw &= rhs.raw;
    }

    /// Toggle (`self ^ rhs`).
    pub fn toggle(rhs: FlagSet8): FlagSet8 {
        return FlagSet8 { raw: _.raw ^ rhs.raw };
    }

    /// Toggle assign (`self ^= rhs`).
    pub fn toggleAssign(*_, rhs: FlagSet8) {
        _.raw ^= rhs.raw;
    }

    /// Difference (`self - rhs`).
    pub fn difference(rhs: FlagSet8): FlagSet8 {
        return FlagSet8 { raw: _.raw & (~rhs.raw) };
    }

    /// Difference assign (`self -= rhs`).
    pub fn diffAssign(*_, rhs: FlagSet8) {
        _.raw &= (~rhs.raw);
    }

    /// Symmetric difference (`self % rhs`).
    pub fn symmetricDifference(rhs: FlagSet8): FlagSet8 {
        return FlagSet8 { raw: _.raw ^ rhs.raw };
    }

    /// Complement (`!self`).
    pub fn complement(): FlagSet8 {
        return FlagSet8 { raw: ~_.raw };
    }

    /// Clears all bits.
    pub fn clear(*_) {
        _.raw = 0;
    }

    /// Returns the number of set bits.
    pub fn countBits(): u32 {
        return popcountU8(_.raw);
    }

    /// Iterates over each individual set bit.
    pub fn iterBits(): BitIter {
        return BitIter.init(_.raw as u64);
    }
}

/// 16-bit `FlagSet` backed by `u16`.
pub struct FlagSet16 {
    pub raw: u16 = 0;

    /// Creates an empty `FlagSet16`.
    pub static fn empty(): FlagSet16 {
        return FlagSet16 { raw: 0 };
    }

    /// Creates a `FlagSet16` with all bits in `all_mask` set.
    pub static fn full(all_mask: u16): FlagSet16 {
        return FlagSet16 { raw: all_mask };
    }

    /// Creates a `FlagSet16` from raw bits without validation.
    pub static fn newUnchecked(raw_bits: u16): FlagSet16 {
        return FlagSet16 { raw: raw_bits };
    }

    /// Creates a `FlagSet16` from raw bits, truncating unknown bits outside `all_mask`.
    pub static fn newTruncated(raw_bits: u16, all_mask: u16): FlagSet16 {
        return FlagSet16 { raw: raw_bits & all_mask };
    }

    /// Creates a `FlagSet16` from raw bits, failing with `InvalidBits` if bits outside `all_mask` are set.
    pub static fn tryNew(raw_bits: u16, all_mask: u16): FlagSet16Result {
        if ((raw_bits & all_mask) == raw_bits) {
            return FlagSet16Result {
                ok: true,
                value: FlagSet16 { raw: raw_bits },
                err: InvalidBits.init(0),
            };
        }
        return FlagSet16Result {
            ok: false,
            value: FlagSet16.empty(),
            err: InvalidBits.init(raw_bits as u64),
        };
    }

    /// Returns the underlying `u16` bits.
    pub fn bits(): u16 {
        return _.raw;
    }

    /// Returns `true` if `self == other`.
    pub fn equals(other: FlagSet16): bool {
        return _.raw == other.raw;
    }

    /// Returns `true` if no bits are set.
    pub fn isEmpty(): bool {
        return _.raw == 0;
    }

    /// Returns `true` if all bits in `all_mask` are set.
    pub fn isFull(all_mask: u16): bool {
        return _.raw == all_mask;
    }

    /// Returns `true` if `self` and `rhs` share no bits.
    pub fn isDisjoint(rhs: FlagSet16): bool {
        return (_.raw & rhs.raw) == 0;
    }

    /// Returns `true` if `self` is a superset of `rhs`.
    pub fn contains(rhs: FlagSet16): bool {
        return (_.raw & rhs.raw) == rhs.raw;
    }

    /// Union (`self | rhs`).
    pub fn unionWith(rhs: FlagSet16): FlagSet16 {
        return FlagSet16 { raw: _.raw | rhs.raw };
    }

    /// Union assign (`self |= rhs`).
    pub fn unionAssign(*_, rhs: FlagSet16) {
        _.raw |= rhs.raw;
    }

    /// Intersection (`self & rhs`).
    pub fn intersection(rhs: FlagSet16): FlagSet16 {
        return FlagSet16 { raw: _.raw & rhs.raw };
    }

    /// Intersection assign (`self &= rhs`).
    pub fn intersectAssign(*_, rhs: FlagSet16) {
        _.raw &= rhs.raw;
    }

    /// Toggle (`self ^ rhs`).
    pub fn toggle(rhs: FlagSet16): FlagSet16 {
        return FlagSet16 { raw: _.raw ^ rhs.raw };
    }

    /// Toggle assign (`self ^= rhs`).
    pub fn toggleAssign(*_, rhs: FlagSet16) {
        _.raw ^= rhs.raw;
    }

    /// Difference (`self - rhs`).
    pub fn difference(rhs: FlagSet16): FlagSet16 {
        return FlagSet16 { raw: _.raw & (~rhs.raw) };
    }

    /// Difference assign (`self -= rhs`).
    pub fn diffAssign(*_, rhs: FlagSet16) {
        _.raw &= (~rhs.raw);
    }

    /// Symmetric difference (`self % rhs`).
    pub fn symmetricDifference(rhs: FlagSet16): FlagSet16 {
        return FlagSet16 { raw: _.raw ^ rhs.raw };
    }

    /// Complement (`!self`).
    pub fn complement(): FlagSet16 {
        return FlagSet16 { raw: ~_.raw };
    }

    /// Clears all bits.
    pub fn clear(*_) {
        _.raw = 0;
    }

    /// Returns the number of set bits.
    pub fn countBits(): u32 {
        return popcountU16(_.raw);
    }

    /// Iterates over each individual set bit.
    pub fn iterBits(): BitIter {
        return BitIter.init(_.raw as u64);
    }
}

/// 32-bit `FlagSet` backed by `u32`.
pub struct FlagSet32 {
    pub raw: u32 = 0;

    /// Creates an empty `FlagSet32`.
    pub static fn empty(): FlagSet32 {
        return FlagSet32 { raw: 0 };
    }

    /// Creates a `FlagSet32` with all bits in `all_mask` set.
    pub static fn full(all_mask: u32): FlagSet32 {
        return FlagSet32 { raw: all_mask };
    }

    /// Creates a `FlagSet32` from raw bits without validation.
    pub static fn newUnchecked(raw_bits: u32): FlagSet32 {
        return FlagSet32 { raw: raw_bits };
    }

    /// Creates a `FlagSet32` from raw bits, truncating unknown bits outside `all_mask`.
    pub static fn newTruncated(raw_bits: u32, all_mask: u32): FlagSet32 {
        return FlagSet32 { raw: raw_bits & all_mask };
    }

    /// Creates a `FlagSet32` from raw bits, failing with `InvalidBits` if bits outside `all_mask` are set.
    pub static fn tryNew(raw_bits: u32, all_mask: u32): FlagSet32Result {
        if ((raw_bits & all_mask) == raw_bits) {
            return FlagSet32Result {
                ok: true,
                value: FlagSet32 { raw: raw_bits },
                err: InvalidBits.init(0),
            };
        }
        return FlagSet32Result {
            ok: false,
            value: FlagSet32.empty(),
            err: InvalidBits.init(raw_bits as u64),
        };
    }

    /// Returns the underlying `u32` bits.
    pub fn bits(): u32 {
        return _.raw;
    }

    /// Returns `true` if `self == other`.
    pub fn equals(other: FlagSet32): bool {
        return _.raw == other.raw;
    }

    /// Returns `true` if no bits are set.
    pub fn isEmpty(): bool {
        return _.raw == 0;
    }

    /// Returns `true` if all bits in `all_mask` are set.
    pub fn isFull(all_mask: u32): bool {
        return _.raw == all_mask;
    }

    /// Returns `true` if `self` and `rhs` share no bits.
    pub fn isDisjoint(rhs: FlagSet32): bool {
        return (_.raw & rhs.raw) == 0;
    }

    /// Returns `true` if `self` is a superset of `rhs`.
    pub fn contains(rhs: FlagSet32): bool {
        return (_.raw & rhs.raw) == rhs.raw;
    }

    /// Union (`self | rhs`).
    pub fn unionWith(rhs: FlagSet32): FlagSet32 {
        return FlagSet32 { raw: _.raw | rhs.raw };
    }

    /// Union assign (`self |= rhs`).
    pub fn unionAssign(*_, rhs: FlagSet32) {
        _.raw |= rhs.raw;
    }

    /// Intersection (`self & rhs`).
    pub fn intersection(rhs: FlagSet32): FlagSet32 {
        return FlagSet32 { raw: _.raw & rhs.raw };
    }

    /// Intersection assign (`self &= rhs`).
    pub fn intersectAssign(*_, rhs: FlagSet32) {
        _.raw &= rhs.raw;
    }

    /// Toggle (`self ^ rhs`).
    pub fn toggle(rhs: FlagSet32): FlagSet32 {
        return FlagSet32 { raw: _.raw ^ rhs.raw };
    }

    /// Toggle assign (`self ^= rhs`).
    pub fn toggleAssign(*_, rhs: FlagSet32) {
        _.raw ^= rhs.raw;
    }

    /// Difference (`self - rhs`).
    pub fn difference(rhs: FlagSet32): FlagSet32 {
        return FlagSet32 { raw: _.raw & (~rhs.raw) };
    }

    /// Difference assign (`self -= rhs`).
    pub fn diffAssign(*_, rhs: FlagSet32) {
        _.raw &= (~rhs.raw);
    }

    /// Symmetric difference (`self % rhs`).
    pub fn symmetricDifference(rhs: FlagSet32): FlagSet32 {
        return FlagSet32 { raw: _.raw ^ rhs.raw };
    }

    /// Complement (`!self`).
    pub fn complement(): FlagSet32 {
        return FlagSet32 { raw: ~_.raw };
    }

    /// Clears all bits.
    pub fn clear(*_) {
        _.raw = 0;
    }

    /// Returns the number of set bits.
    pub fn countBits(): u32 {
        return popcountU32(_.raw);
    }

    /// Iterates over each individual set bit.
    pub fn iterBits(): BitIter {
        return BitIter.init(_.raw as u64);
    }
}

/// 64-bit `FlagSet` backed by `u64` (type-distinct fixed-width alias companion).
pub struct FlagSet64 {
    pub raw: u64 = 0;

    /// Creates an empty `FlagSet64`.
    pub static fn empty(): FlagSet64 {
        return FlagSet64 { raw: 0 };
    }

    /// Creates a `FlagSet64` with all bits in `all_mask` set.
    pub static fn full(all_mask: u64): FlagSet64 {
        return FlagSet64 { raw: all_mask };
    }

    /// Creates a `FlagSet64` from raw bits without validation.
    pub static fn newUnchecked(raw_bits: u64): FlagSet64 {
        return FlagSet64 { raw: raw_bits };
    }

    /// Creates a `FlagSet64` from raw bits, truncating unknown bits outside `all_mask`.
    pub static fn newTruncated(raw_bits: u64, all_mask: u64): FlagSet64 {
        return FlagSet64 { raw: raw_bits & all_mask };
    }

    /// Creates a `FlagSet64` from raw bits, failing with `InvalidBits` if bits outside `all_mask` are set.
    pub static fn tryNew(raw_bits: u64, all_mask: u64): FlagSet64Result {
        if ((raw_bits & all_mask) == raw_bits) {
            return FlagSet64Result {
                ok: true,
                value: FlagSet64 { raw: raw_bits },
                err: InvalidBits.init(0),
            };
        }
        return FlagSet64Result {
            ok: false,
            value: FlagSet64.empty(),
            err: InvalidBits.init(raw_bits),
        };
    }

    /// Returns the underlying `u64` bits.
    pub fn bits(): u64 {
        return _.raw;
    }

    /// Returns `true` if `self == other`.
    pub fn equals(other: FlagSet64): bool {
        return _.raw == other.raw;
    }

    /// Returns `true` if no bits are set.
    pub fn isEmpty(): bool {
        return _.raw == 0;
    }

    /// Returns `true` if all bits in `all_mask` are set.
    pub fn isFull(all_mask: u64): bool {
        return _.raw == all_mask;
    }

    /// Returns `true` if `self` and `rhs` share no bits.
    pub fn isDisjoint(rhs: FlagSet64): bool {
        return (_.raw & rhs.raw) == 0;
    }

    /// Returns `true` if `self` is a superset of `rhs`.
    pub fn contains(rhs: FlagSet64): bool {
        return (_.raw & rhs.raw) == rhs.raw;
    }

    /// Union (`self | rhs`).
    pub fn unionWith(rhs: FlagSet64): FlagSet64 {
        return FlagSet64 { raw: _.raw | rhs.raw };
    }

    /// Union assign (`self |= rhs`).
    pub fn unionAssign(*_, rhs: FlagSet64) {
        _.raw |= rhs.raw;
    }

    /// Intersection (`self & rhs`).
    pub fn intersection(rhs: FlagSet64): FlagSet64 {
        return FlagSet64 { raw: _.raw & rhs.raw };
    }

    /// Intersection assign (`self &= rhs`).
    pub fn intersectAssign(*_, rhs: FlagSet64) {
        _.raw &= rhs.raw;
    }

    /// Toggle (`self ^ rhs`).
    pub fn toggle(rhs: FlagSet64): FlagSet64 {
        return FlagSet64 { raw: _.raw ^ rhs.raw };
    }

    /// Toggle assign (`self ^= rhs`).
    pub fn toggleAssign(*_, rhs: FlagSet64) {
        _.raw ^= rhs.raw;
    }

    /// Difference (`self - rhs`).
    pub fn difference(rhs: FlagSet64): FlagSet64 {
        return FlagSet64 { raw: _.raw & (~rhs.raw) };
    }

    /// Difference assign (`self -= rhs`).
    pub fn diffAssign(*_, rhs: FlagSet64) {
        _.raw &= (~rhs.raw);
    }

    /// Symmetric difference (`self % rhs`).
    pub fn symmetricDifference(rhs: FlagSet64): FlagSet64 {
        return FlagSet64 { raw: _.raw ^ rhs.raw };
    }

    /// Complement (`!self`).
    pub fn complement(): FlagSet64 {
        return FlagSet64 { raw: ~_.raw };
    }

    /// Clears all bits.
    pub fn clear(*_) {
        _.raw = 0;
    }

    /// Returns the number of set bits.
    pub fn countBits(): u32 {
        return popcountU64(_.raw);
    }

    /// Iterates over each individual set bit.
    pub fn iterBits(): BitIter {
        return BitIter.init(_.raw);
    }
}
