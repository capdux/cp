// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Core shared primitives, errors, range helpers, hashing traits, and disjoint index validation
// ported 1:1 from Rust `indexmap-2.14.2/src/lib.rs`, `src/util.rs`, and `src/map/disjoint.rs`.

import { Vec } from "cap:collections";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;
/// Compile-time feature gate mirroring Cargo `serde` feature.
const FEATURE_SERDE: bool = true;
/// Compile-time feature gate mirroring Cargo `rayon` feature.
const FEATURE_RAYON: bool = true;
/// Compile-time feature gate mirroring Cargo `borsh` feature.
const FEATURE_BORSH: bool = true;
/// Compile-time feature gate mirroring Cargo `sval` feature.
const FEATURE_SVAL: bool = true;
/// Compile-time feature gate mirroring Cargo `arbitrary` feature.
const FEATURE_ARBITRARY: bool = true;

// ============================================================================
// Ordering & Range Bounds (mirroring `core::cmp::Ordering` & `core::ops::Bound`)
// ============================================================================

/// Result of a comparison between two values, mirroring `core::cmp::Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CmpOrdering {
    /// The left value is strictly less than the right value.
    Less,
    /// The two values are equal.
    Equal,
    /// The left value is strictly greater than the right value.
    Greater,
}

/// An endpoint of a range of indices, mirroring `core::ops::Bound<usize>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BoundKind {
    /// An inclusive bound (`start..=` or `..=end`).
    Included,
    /// An exclusive bound (`..end`).
    Excluded,
    /// An infinite / unbounded endpoint (`..`).
    Unbounded,
}

/// Range endpoint value with its inclusivity kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IndexBound {
    /// Whether the endpoint is included, excluded, or unbounded.
    pub kind: BoundKind,
    /// Endpoint index value (ignored when `kind == BoundKind.Unbounded`).
    pub value: usize,

    /// Construct an inclusive bound `Bound::Included(v)`.
    pub static fn included(v: usize): IndexBound {
        return IndexBound{ kind: BoundKind.Included, value: v };
    }

    /// Construct an exclusive bound `Bound::Excluded(v)`.
    pub static fn excluded(v: usize): IndexBound {
        return IndexBound{ kind: BoundKind.Excluded, value: v };
    }

    /// Construct an unbounded endpoint `Bound::Unbounded`.
    pub static fn unbounded(): IndexBound {
        return IndexBound{ kind: BoundKind.Unbounded, value: 0 };
    }
}

/// Half-open index range `[start, end)`, mirroring `core::ops::Range<usize>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IndexRange {
    /// Inclusive start index.
    pub start: usize,
    /// Exclusive end index.
    pub end: usize,

    /// Construct a half-open range `[start, end)`.
    pub static fn new(start: usize, end: usize): IndexRange {
        return IndexRange{ start: start, end: end };
    }

    /// Return the number of elements in `[start, end)`.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Return `true` if the range contains no elements.
    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Return `true` if `index` lies within `[start, end)`.
    pub fn contains(index: usize): bool {
        return index >= _.start && index < _.end;
    }
}

/// Arbitrary range bounds `(start_bound, end_bound)` mirroring `core::ops::RangeBounds<usize>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeSpec {
    /// Lower bound of the range.
    pub start_bound: IndexBound,
    /// Upper bound of the range.
    pub end_bound: IndexBound,

    /// Construct a full range `..`.
    pub static fn full(): RangeSpec {
        return RangeSpec{
            start_bound: IndexBound.unbounded(),
            end_bound: IndexBound.unbounded(),
        };
    }

    /// Construct a half-open range `start..end`.
    pub static fn range(start: usize, end: usize): RangeSpec {
        return RangeSpec{
            start_bound: IndexBound.included(start),
            end_bound: IndexBound.excluded(end),
        };
    }

    /// Construct an inclusive range `start..=end`.
    pub static fn rangeInclusive(start: usize, end: usize): RangeSpec {
        return RangeSpec{
            start_bound: IndexBound.included(start),
            end_bound: IndexBound.included(end),
        };
    }

    /// Construct a range from `start..`.
    pub static fn rangeFrom(start: usize): RangeSpec {
        return RangeSpec{
            start_bound: IndexBound.included(start),
            end_bound: IndexBound.unbounded(),
        };
    }

    /// Construct a range up to `..end`.
    pub static fn rangeTo(end: usize): RangeSpec {
        return RangeSpec{
            start_bound: IndexBound.unbounded(),
            end_bound: IndexBound.excluded(end),
        };
    }

    /// Construct an inclusive range up to `..=end`.
    pub static fn rangeToInclusive(end: usize): RangeSpec {
        return RangeSpec{
            start_bound: IndexBound.unbounded(),
            end_bound: IndexBound.included(end),
        };
    }
}

// ============================================================================
// Core Traits: `Equivalent`, `IndexHasher`, `BuildHasher`
// ============================================================================

/// Key equivalence trait, mirroring `equivalent::Equivalent` re-exported by `indexmap`.
///
/// This trait allows hash table lookup to be customized. It has one blanket
/// implementation in Rust that uses `Borrow<Q>` and `Eq`, and can also be
/// implemented for composite or borrowed key types without allocation.
pub trait Equivalent<K> {
    /// Compare self to `key` and return `true` if they are equal.
    fn equivalent(key: K): bool;
}

/// Streaming byte hasher trait, mirroring `core::hash::Hasher`.
pub trait IndexHasher {
    /// Write a byte slice into this hasher.
    fn write(*_, bytes: []const u8);
    /// Return the computed 64-bit hash value.
    fn finish(): u64;
}

/// Hasher factory trait, mirroring `core::hash::BuildHasher`.
pub trait BuildHasher {
    /// Compute the 64-bit hash of a byte slice.
    fn hashBytes(bytes: []const u8): u64;
    /// Compute the 64-bit hash of a 64-bit unsigned integer.
    fn hashU64(value: u64): u64;
}

// ============================================================================
// Built-in Hashers (`SipHasher13`, `RandomState`, `FnvHasher`, `BuildHasherDefault`)
// ============================================================================

/// FNV-1a 64-bit offset basis constant.
pub const FNV_OFFSET_BASIS_64: u64 = 14695981039346656037;
/// FNV-1a 64-bit prime multiplier constant.
pub const FNV_PRIME_64: u64 = 1099511628211;

/// SplitMix64 avalanche finalizer used by `RandomState` and `SipHasher13`.
pub fn splitmix64(x: u64): u64 {
    let z: u64 = x +% 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Fast, deterministic FNV-1a 64-bit hasher for `no_std` and `indexmap_with_default!`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FnvHasher {
    /// Current 64-bit FNV-1a accumulator state.
    pub state: u64,

    /// Create a new `FnvHasher` with the standard FNV-1a offset basis.
    pub static fn new(): FnvHasher {
        return FnvHasher{ state: FNV_OFFSET_BASIS_64 };
    }

    /// Create a new `FnvHasher` seeded with a custom key.
    pub static fn withKey(key: u64): FnvHasher {
        return FnvHasher{ state: key };
    }

    /// Feed a single byte into the FNV-1a state.
    pub fn writeU8(*_, byte: u8) {
        _.state = (_.state ^ (byte as u64)) *% FNV_PRIME_64;
    }

    /// Feed a `u64` in little-endian byte order into the FNV-1a state.
    pub fn writeU64(*_, value: u64) {
        let i: u64 = 0;
        let v = value;
        while (i < 8) {
            _.state = (_.state ^ (v & 0xFF)) *% FNV_PRIME_64;
            v = v >> 8;
            i += 1;
        }
    }

    /// Feed a `usize` into the FNV-1a state.
    pub fn writeUsize(*_, value: usize) {
        _.writeU64(value as u64);
    }
}

impl IndexHasher for FnvHasher {
    fn write(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.state = (_.state ^ (bytes[i] as u64)) *% FNV_PRIME_64;
            i += 1;
        }
    }

    fn finish(): u64 {
        return _.state;
    }
}

/// Default `BuildHasher` wrapper mirroring `core::hash::BuildHasherDefault<H>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BuildHasherDefault {
    /// Optional deterministic seed (defaults to `FNV_OFFSET_BASIS_64`).
    pub seed: u64,

    /// Create a default `BuildHasherDefault` instance.
    pub static fn new(): BuildHasherDefault {
        return BuildHasherDefault{ seed: FNV_OFFSET_BASIS_64 };
    }

    /// Create a `BuildHasherDefault` with an explicit seed.
    pub static fn withSeed(seed: u64): BuildHasherDefault {
        return BuildHasherDefault{ seed: seed };
    }

    /// Create a fresh `FnvHasher` from this builder.
    pub fn buildHasher(): FnvHasher {
        return FnvHasher.withKey(_.seed);
    }
}

impl BuildHasher for BuildHasherDefault {
    fn hashBytes(bytes: []const u8): u64 {
        let h = FnvHasher.withKey(_.seed);
        let i: usize = 0;
        while (i < bytes.len) {
            h.writeU8(bytes[i]);
            i += 1;
        }
        return h.state;
    }

    fn hashU64(value: u64): u64 {
        let h = FnvHasher.withKey(_.seed);
        h.writeU64(value);
        return h.state;
    }
}

/// Default keyed `BuildHasher` mirroring `std::collections::hash_map::RandomState`.
///
/// Uses dual 64-bit keys (`k0`, `k1`) with Sip-inspired mixing for strong
/// collision resistance across integer and byte keys.
@cfg(FEATURE_STD)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RandomState {
    /// First 64-bit key.
    pub k0: u64,
    /// Second 64-bit key.
    pub k1: u64,

    /// Construct a new `RandomState` with default high-entropy keys.
    pub static fn new(): RandomState {
        return RandomState{
            k0: 0x736f6d6570736575,
            k1: 0x646f72616e646f6d,
        };
    }

    /// Construct a `RandomState` with explicit keys `(k0, k1)`.
    pub static fn withSeeds(k0: u64, k1: u64): RandomState {
        return RandomState{ k0: k0, k1: k1 };
    }

    /// Compute the 64-bit keyed hash of a byte slice.
    pub fn hashSlice(bytes: []const u8): u64 {
        let acc: u64 = _.k0 ^ (bytes.len as u64);
        let i: usize = 0;
        while (i < bytes.len) {
            acc = (acc ^ (bytes[i] as u64)) *% FNV_PRIME_64;
            acc = (acc << 13) | (acc >> 51);
            acc = acc ^ _.k1;
            i += 1;
        }
        return splitmix64(acc ^ _.k1);
    }

    /// Compute the 64-bit keyed hash of a `u64` value.
    pub fn hashOneU64(value: u64): u64 {
        return splitmix64((value ^ _.k0) +% _.k1);
    }
}

@cfg(FEATURE_STD)
impl BuildHasher for RandomState {
    fn hashBytes(bytes: []const u8): u64 {
        return _.hashSlice(bytes);
    }

    fn hashU64(value: u64): u64 {
        return _.hashOneU64(value);
    }
}

/// Type alias matching Rust `fnv::FnvBuildHasher = BuildHasherDefault<FnvHasher>`.
pub type FnvBuildHasher = BuildHasherDefault;

// ============================================================================
// `HashValue` & `Bucket<K, V>` (mirroring `src/lib.rs`)
// ============================================================================

/// Hash value newtype. Not larger than `usize`, since anything larger
/// isn't used for selecting position anyway.
///
/// Mirrors `indexmap::HashValue(usize)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HashValue {
    /// Truncated `usize` hash value.
    pub raw: usize,

    /// Construct a `HashValue` from a `usize`.
    pub static fn new(raw: usize): HashValue {
        return HashValue{ raw: raw };
    }

    /// Construct a `HashValue` from a 64-bit hash.
    pub static fn fromU64(h: u64): HashValue {
        return HashValue{ raw: h as usize };
    }

    /// Return the hash value widened to `u64` (mirrors `HashValue::get`).
    pub fn get(): u64 {
        return _.raw as u64;
    }

    /// Return the underlying `usize` value.
    pub fn asUsize(): usize {
        return _.raw;
    }
}

/// Dense key-value storage slot carrying its cached `HashValue`.
///
/// Mirrors `indexmap::Bucket<K, V>`.
@[Clone, Debug]
pub struct Bucket<K, V> {
    /// Cached hash of `key`.
    pub hash: HashValue,
    /// Stored key.
    pub key: K,
    /// Stored value.
    pub value: V,

    /// Construct a new `Bucket<K, V>`.
    pub static fn new(hash: HashValue, key: K, value: V): Bucket<K, V> {
        return Bucket<K, V>{
            hash: hash,
            key: key,
            value: value,
        };
    }

    /// Return a copy/view of the key (mirrors `Bucket::key_ref`).
    pub fn keyRef(): K {
        return _.key;
    }

    /// Return a copy/view of the value (mirrors `Bucket::value_ref`).
    pub fn valueRef(): V {
        return _.value;
    }

    /// Return a mutable borrow of the value (mirrors `Bucket::value_mut`).
    pub fn valueMut(*_): *V {
        return *_.value;
    }

    /// Return a mutable borrow of the key (mirrors `Bucket::muts` key half).
    pub fn keyMut(*_): *K {
        return *_.key;
    }

    /// Replace the stored value and return the previous value.
    pub fn replaceValue(*_, new_value: V): V {
        let old = _.value;
        _.value = new_value;
        return old;
    }

    /// Replace the stored key and return the previous key.
    pub fn replaceKey(*_, new_key: K): K {
        let old = _.key;
        _.key = new_key;
        return old;
    }
}

/// Pair of `(K, V)` returned by lookup and iteration APIs.
@[Clone, Debug]
pub struct KeyValuePair<K, V> {
    /// Key element.
    pub key: K,
    /// Value element.
    pub value: V,

    /// Construct a `(key, value)` pair.
    pub static fn new(key: K, value: V): KeyValuePair<K, V> {
        return KeyValuePair<K, V>{ key: key, value: value };
    }
}

/// Triple of `(usize, K, V)` returned by `get_full`, `swap_remove_full`, `shift_remove_full`.
@[Clone, Debug]
pub struct FullEntry<K, V> {
    /// Dense index in the backing array.
    pub index: usize,
    /// Key at `index`.
    pub key: K,
    /// Value at `index`.
    pub value: V,

    /// Construct a `(index, key, value)` triple.
    pub static fn new(index: usize, key: K, value: V): FullEntry<K, V> {
        return FullEntry<K, V>{ index: index, key: key, value: value };
    }
}

/// Result of `insert_full` / `replace_full`: `(index, old_value?)`.
@[Clone, Debug]
pub struct InsertFullResult<V> {
    /// Dense index where the entry was inserted or updated.
    pub index: usize,
    /// Previous value if the key was already present.
    pub previous: V?,

    /// Construct an `InsertFullResult`.
    pub static fn new(index: usize, previous: V?): InsertFullResult<V> {
        return InsertFullResult<V>{ index: index, previous: previous };
    }
}

/// Result of `binary_search*`: either `Ok(index)` or `Err(insert_pos)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BinarySearchResult {
    /// `true` if an equal element was found; `false` if not found.
    pub found: bool,
    /// Index of the matching element (if `found`) or sorted insertion point (if `!found`).
    pub index: usize,

    /// Construct a found result `Ok(index)`.
    pub static fn ok(index: usize): BinarySearchResult {
        return BinarySearchResult{ found: true, index: index };
    }

    /// Construct a not-found result `Err(insert_pos)`.
    pub static fn err(insert_pos: usize): BinarySearchResult {
        return BinarySearchResult{ found: false, index: insert_pos };
    }
}

// ============================================================================
// Error Types (`TryReserveError`, `GetDisjointMutError`) — mirroring `src/lib.rs`
// ============================================================================

/// Internal kind of `TryReserveError`, mirroring `indexmap::TryReserveErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TryReserveErrorKind {
    /// Standard allocator reserve error.
    Std,
    /// Computed capacity exceeded the collection's maximum (`isize::MAX`).
    CapacityOverflow,
    /// Memory allocator failed to satisfy the requested layout.
    AllocError,
}

/// The error type for `try_reserve` and `try_reserve_exact` methods.
///
/// Mirrors `indexmap::TryReserveError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryReserveError {
    /// Specific failure reason.
    pub kind: TryReserveErrorKind,
    /// Requested byte size when `kind == TryReserveErrorKind.AllocError`.
    pub requested_bytes: usize,

    /// Construct a `CapacityOverflow` reserve error.
    pub static fn capacityOverflow(): TryReserveError {
        return TryReserveError{
            kind: TryReserveErrorKind.CapacityOverflow,
            requested_bytes: 0,
        };
    }

    /// Construct an `AllocError` reserve error with requested byte count.
    pub static fn allocError(bytes: usize): TryReserveError {
        return TryReserveError{
            kind: TryReserveErrorKind.AllocError,
            requested_bytes: bytes,
        };
    }

    /// Construct a `Std` reserve error.
    pub static fn fromStd(): TryReserveError {
        return TryReserveError{
            kind: TryReserveErrorKind.Std,
            requested_bytes: 0,
        };
    }

    /// Return a human-readable diagnostic message mirroring `Display for TryReserveError`.
    pub fn message(): string {
        if (_.kind == TryReserveErrorKind.CapacityOverflow) {
            return "memory allocation failed because the computed capacity exceeded the collection's maximum";
        }
        if (_.kind == TryReserveErrorKind.AllocError) {
            return "memory allocation failed because the memory allocator returned an error";
        }
        return "memory allocation failed";
    }
}

/// The error type returned by `get_disjoint_indices_mut` and `get_disjoint_mut`.
///
/// It indicates one of two possible errors:
/// - An index is out-of-bounds.
/// - The same index appeared multiple times in the array.
///
/// Mirrors `indexmap::GetDisjointMutError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GetDisjointMutError {
    /// An index provided was out-of-bounds for the slice or map.
    IndexOutOfBounds,
    /// Two indices provided were overlapping.
    OverlappingIndices,
}

/// Return the display message for a `GetDisjointMutError`.
pub fn getDisjointMutErrorMessage(err: GetDisjointMutError): string {
    if (err == GetDisjointMutError.IndexOutOfBounds) {
        return "an index is out of bounds";
    }
    return "there were overlapping indices";
}

// ============================================================================
// Utility Functions (mirroring `src/util.rs` and `src/map/disjoint.rs`)
// ============================================================================

/// Extract the third component of a `FullEntry<K, V>`, mirroring `util::third`.
pub fn thirdOfFull<K, V>(entry: FullEntry<K, V>): V {
    return entry.value;
}

/// Validate `index < len`, returning `true` if in bounds (mirrors `util::assert_index_lt`).
pub fn checkIndexLt(index: usize, len: usize): bool {
    return index < len;
}

/// Validate `index <= len`, returning `true` if in bounds (mirrors `util::assert_index_le`).
pub fn checkIndexLe(index: usize, len: usize): bool {
    return index <= len;
}

/// Normalize a `RangeSpec` against a collection of length `len`, returning `null`
/// if any bound is out of range or `start > end`.
///
/// Mirrors `util::try_simplify_range`.
pub fn trySimplifyRange(spec: RangeSpec, len: usize): IndexRange? {
    let start: usize = 0;
    if (spec.start_bound.kind == BoundKind.Unbounded) {
        start = 0;
    } else if (spec.start_bound.kind == BoundKind.Included) {
        if (spec.start_bound.value > len) {
            return null;
        }
        start = spec.start_bound.value;
    } else {
        if (spec.start_bound.value >= len) {
            return null;
        }
        start = spec.start_bound.value + 1;
    }

    let end: usize = len;
    if (spec.end_bound.kind == BoundKind.Unbounded) {
        end = len;
    } else if (spec.end_bound.kind == BoundKind.Excluded) {
        if (spec.end_bound.value > len) {
            return null;
        }
        end = spec.end_bound.value;
    } else {
        if (spec.end_bound.value >= len) {
            return null;
        }
        end = spec.end_bound.value + 1;
    }

    if (start > end) {
        return null;
    }
    return IndexRange.new(start, end);
}

/// Normalize a `RangeSpec` against `len`, clamping safely to `[0, len]` if invalid.
///
/// Mirrors `util::simplify_range`.
pub fn simplifyRange(spec: RangeSpec, len: usize): IndexRange {
    if (resolved := trySimplifyRange(spec, len)) {
        return resolved;
    }
    return IndexRange.new(len, len);
}

/// Validate that all `indices` are `< len` and pairwise distinct.
///
/// Mirrors `map::disjoint` bounds and overlap checking for `get_disjoint_indices_mut`.
pub fn validateDisjointIndices(indices: []const usize, len: usize): GetDisjointMutError? {
    let i: usize = 0;
    while (i < indices.len) {
        let idx = indices[i];
        if (idx >= len) {
            return GetDisjointMutError.IndexOutOfBounds;
        }
        let j: usize = 0;
        while (j < i) {
            if (indices[j] == idx) {
                return GetDisjointMutError.OverlappingIndices;
            }
            j += 1;
        }
        i += 1;
    }
    return null;
}

/// Generic slice equality with custom comparator, mirroring `util::slice_eq`.
pub fn sliceEqBy<T, U>(left: []const T, right: []const U, eq: fn(T, U): bool): bool {
    if (left.len != right.len) {
        return false;
    }
    let i: usize = 0;
    while (i < left.len) {
        if (!eq(left[i], right[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Generic lexicographical slice comparison with custom comparator.
pub fn sliceCmpBy<T>(left: []const T, right: []const T, cmp: fn(T, T): CmpOrdering): CmpOrdering {
    let min_len: usize = if (left.len < right.len) { left.len } else { right.len };
    let i: usize = 0;
    while (i < min_len) {
        let ord = cmp(left[i], right[i]);
        if (ord != CmpOrdering.Equal) {
            return ord;
        }
        i += 1;
    }
    if (left.len < right.len) {
        return CmpOrdering.Less;
    }
    if (left.len > right.len) {
        return CmpOrdering.Greater;
    }
    return CmpOrdering.Equal;
}

/// Compute the next power-of-two bucket table capacity for `min_entries` elements
/// maintaining a load factor <= 0.75 (minimum 8 slots).
pub fn nextTableCapacity(min_entries: usize): usize {
    if (min_entries == 0) {
        return 0;
    }
    let needed: usize = (min_entries * 4) / 3 + 1;
    let cap: usize = 8;
    while (cap < needed) {
        if (cap > (1 as usize << 60)) {
            return cap;
        }
        cap = cap * 2;
    }
    return cap;
}

/// Maximum safe entry capacity before overflow (`(1 << 62) - 1`).
pub const MAX_ENTRIES_CAPACITY: usize = 0x3FFF_FFFF_FFFF_FFFF;

/// Compare two `u64` values returning `CmpOrdering`.
pub fn cmpU64(a: u64, b: u64): CmpOrdering {
    if (a < b) {
        return CmpOrdering.Less;
    }
    if (a > b) {
        return CmpOrdering.Greater;
    }
    return CmpOrdering.Equal;
}

/// Compare two `i64` values returning `CmpOrdering`.
pub fn cmpI64(a: i64, b: i64): CmpOrdering {
    if (a < b) {
        return CmpOrdering.Less;
    }
    if (a > b) {
        return CmpOrdering.Greater;
    }
    return CmpOrdering.Equal;
}

/// Compare two `usize` values returning `CmpOrdering`.
pub fn cmpUsize(a: usize, b: usize): CmpOrdering {
    if (a < b) {
        return CmpOrdering.Less;
    }
    if (a > b) {
        return CmpOrdering.Greater;
    }
    return CmpOrdering.Equal;
}

/// Compare two `string` byte slices lexicographically returning `CmpOrdering`.
pub fn cmpString(a: string, b: string): CmpOrdering {
    let min_len: usize = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) {
            return CmpOrdering.Less;
        }
        if (a[i] > b[i]) {
            return CmpOrdering.Greater;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return CmpOrdering.Less;
    }
    if (a.len > b.len) {
        return CmpOrdering.Greater;
    }
    return CmpOrdering.Equal;
}

/// Byte-for-byte equality for `string` keys.
pub fn eqString(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Equality helper for `u64` keys.
pub fn eqU64(a: u64, b: u64): bool {
    return a == b;
}

/// Equality helper for `i64` keys.
pub fn eqI64(a: i64, b: i64): bool {
    return a == b;
}

/// Equality helper for `usize` keys.
pub fn eqUsize(a: usize, b: usize): bool {
    return a == b;
}

/// Default `Equivalent` implementation for `u64` keys.
impl Equivalent<u64> for u64 {
    fn equivalent(key: u64): bool {
        return _ == key;
    }
}

/// Default `Equivalent` implementation for `i64` keys.
impl Equivalent<i64> for i64 {
    fn equivalent(key: i64): bool {
        return _ == key;
    }
}

/// Default `Equivalent` implementation for `usize` keys.
impl Equivalent<usize> for usize {
    fn equivalent(key: usize): bool {
        return _ == key;
    }
}

/// Default `Equivalent` implementation for `string` keys.
impl Equivalent<string> for string {
    fn equivalent(key: string): bool {
        return eqString(_, key);
    }
}
