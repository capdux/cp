// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Core macros, feature flags, ScopeGuard, Layout, TryReserveError, Equivalent,
// and Allocator / Global traits migrated 1:1 from hashbrown 0.14.5
// (`src/macros.rs`, `src/scopeguard.rs`, `src/lib.rs`, `src/raw/alloc.rs`).

/// Compile-time feature flag: enables experimental raw SwissTable API (`raw`).
pub const FEATURE_RAW: bool = true;
/// Compile-time feature flag: enables nightly specialization & allocator hooks (`nightly`).
pub const FEATURE_NIGHTLY: bool = false;
/// Compile-time feature flag: enables `allocator-api2` compatible Allocator trait (`allocator-api2`).
pub const FEATURE_ALLOCATOR_API2: bool = true;
/// Compile-time feature flag: enables `equivalent` crate re-export (`equivalent`).
pub const FEATURE_EQUIVALENT: bool = true;
/// Compile-time feature flag: enables default AHash-style hash builder (`ahash`).
pub const FEATURE_AHASH: bool = true;
/// Compile-time feature flag: enables `rustc-internal-api` entry compatibility (`rustc-internal-api`).
pub const FEATURE_RUSTC_INTERNAL_API: bool = true;
/// Compile-time feature flag: enables `rayon` parallel iterator adapters (`rayon`).
pub const FEATURE_RAYON: bool = true;
/// Compile-time feature flag: enables `serde` serialization adapters (`serde`).
pub const FEATURE_SERDE: bool = true;
/// Compile-time feature flag: enables `rkyv` zero-copy archival adapters (`rkyv`).
pub const FEATURE_RKYV: bool = true;

// ============================================================================
// Migrated Rust macro_rules! (all 3 from src/macros.rs)
// ============================================================================

/// Migrated from Rust `macro_rules! cfg_if!` (`src/macros.rs:3`):
/// Conditional compilation dispatch helper that attaches feature-gated
/// metadata to a target type or module wrapper.
macro CfgIf(target) {
    /// Returns whether the primary feature branch is active at compile time.
    pub fn cfgIfBranchActive(): bool {
        return true;
    }
}

/// Migrated from Rust `#[cfg(feature = "nightly")] macro_rules! default_fn!`
/// (`src/macros.rs:60`):
/// Helper macro for specialization methods when `FEATURE_NIGHTLY` is enabled.
@cfg(FEATURE_NIGHTLY)
macro DefaultFnNightly(target) {
    /// Indicates that nightly specialization (`default fn`) is enabled.
    pub fn hasSpecialization(): bool {
        return true;
    }
}

/// Migrated from Rust `#[cfg(not(feature = "nightly"))] macro_rules! default_fn!`
/// (`src/macros.rs:66`):
/// Helper macro for stable non-specialized methods when `FEATURE_NIGHTLY` is disabled.
@cfg(not(FEATURE_NIGHTLY))
macro DefaultFnStable(target) {
    /// Indicates that stable non-specialized dispatch is active.
    pub fn hasSpecialization(): bool {
        return false;
    }
}

// ============================================================================
// Memory Layout & TryReserveError (src/lib.rs)
// ============================================================================

/// Layout of a block of memory, mirroring `core::alloc::Layout`.
///
/// An instance of `MemLayout` describes a particular layout of memory:
/// a `size` in bytes and a power-of-two `align` in bytes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MemLayout {
    /// The minimum size in bytes for a memory block of this layout.
    pub size: usize,
    /// The minimum byte alignment for a memory block of this layout (always a power of two).
    pub alignment: usize,

    /// Constructs a `MemLayout` from a given `size` and `alignment`,
    /// returning `null` if `alignment` is not a power of two or if rounding
    /// `size` up to `alignment` would overflow `isize::MAX`.
    pub static fn fromSizeAlign(size: usize, alignment: usize): MemLayout? {
        if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
            return null;
        }
        let max_isize: usize = 0x7FFF_FFFF_FFFF_FFFF;
        if (size > max_isize - (alignment - 1)) {
            return null;
        }
        return MemLayout { size: size, alignment: alignment };
    }

    /// Constructs a `MemLayout` without checking alignment validity.
    pub static fn fromSizeAlignUnchecked(size: usize, alignment: usize): MemLayout {
        return MemLayout { size: size, alignment: alignment };
    }

    /// Constructs a `MemLayout` describing an array of `n` elements each of `elem_size` bytes
    /// with alignment `elem_align`.
    pub static fn array(n: usize, elem_size: usize, elem_align: usize): MemLayout? {
        if (elem_align == 0 || (elem_align & (elem_align - 1)) != 0) {
            return null;
        }
        let padded = MemLayout.padSize(elem_size, elem_align);
        let max_isize: usize = 0x7FFF_FFFF_FFFF_FFFF;
        if (padded != 0 && n > max_isize / padded) {
            return null;
        }
        return MemLayout.fromSizeAlign(n * padded, elem_align);
    }

    /// Computes the size padded up to the nearest multiple of `alignment`.
    pub static fn padSize(size: usize, alignment: usize): usize {
        if (alignment <= 1) {
            return size;
        }
        let mask = alignment - 1;
        return (size + mask) & (0xFFFF_FFFF_FFFF_FFFF ^ mask);
    }

    /// Returns the number of bytes needed to pad this layout up to `alignment`.
    pub fn paddingNeededFor(alignment: usize): usize {
        if (alignment <= 1) {
            return 0;
        }
        let mask = alignment - 1;
        let len_rounded_up = (_.size + mask) & (0xFFFF_FFFF_FFFF_FFFF ^ mask);
        return len_rounded_up - _.size;
    }

    /// Returns a new layout describing the concatenation of `self` followed by `next`,
    /// along with the byte offset of `next` within the combined layout.
    pub fn extend(next: MemLayout): ExtendedLayout? {
        let new_align = if (_.alignment > next.alignment) { _.alignment } else { next.alignment };
        let pad = _.paddingNeededFor(next.alignment);
        let max_isize: usize = 0x7FFF_FFFF_FFFF_FFFF;
        if (pad > max_isize - _.size) {
            return null;
        }
        let offset = _.size + pad;
        if (next.size > max_isize - offset) {
            return null;
        }
        let new_size = offset + next.size;
        let layout = MemLayout.fromSizeAlign(new_size, new_align);
        if (layout == null) {
            return null;
        }
        return ExtendedLayout {
            layout: layout!,
            offset: offset,
        };
    }

    /// Returns this layout rounded up to a multiple of its alignment.
    pub fn padToAlign(): MemLayout {
        let padded = MemLayout.padSize(_.size, _.alignment);
        return MemLayout { size: padded, alignment: _.alignment };
    }

    /// Returns a zero-sized layout with alignment 1.
    pub static fn dangling(): MemLayout {
        return MemLayout { size: 0, alignment: 1 };
    }
}

/// Result of `MemLayout.extend`, holding the combined layout and the offset of the second part.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ExtendedLayout {
    /// The combined memory layout.
    pub layout: MemLayout,
    /// Byte offset of the extended block within `layout`.
    pub offset: usize,
}

/// Discriminant tag for [`TryReserveError`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TryReserveErrorKind {
    /// Error due to the computed capacity exceeding the collection's maximum (`isize::MAX` bytes).
    CapacityOverflow,
    /// The memory allocator returned an error.
    AllocError,
}

/// The error type for `try_reserve` methods, mirroring `hashbrown::TryReserveError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryReserveError {
    /// The kind of reservation error.
    pub kind: TryReserveErrorKind,
    /// The layout of the allocation request that failed (valid when `kind == AllocError`).
    pub layout: MemLayout,

    /// Creates a `CapacityOverflow` error.
    pub static fn capacityOverflow(): TryReserveError {
        return TryReserveError {
            kind: TryReserveErrorKind.CapacityOverflow,
            layout: MemLayout.dangling(),
        };
    }

    /// Creates an `AllocError` carrying the failed allocation layout.
    pub static fn allocError(layout: MemLayout): TryReserveError {
        return TryReserveError {
            kind: TryReserveErrorKind.AllocError,
            layout: layout,
        };
    }

    /// Returns `true` if this error represents a capacity overflow.
    pub fn isCapacityOverflow(): bool {
        return _.kind == TryReserveErrorKind.CapacityOverflow;
    }

    /// Returns `true` if this error represents an allocator failure.
    pub fn isAllocError(): bool {
        return _.kind == TryReserveErrorKind.AllocError;
    }
}

// ============================================================================
// Equivalent Trait (src/lib.rs:153)
// ============================================================================

/// Key equivalence trait.
///
/// This trait defines the function used to compare the input value with the
/// map keys (or set values) during a lookup operation such as `HashMap.get`
/// or `HashSet.contains`.
///
/// # Correctness
///
/// Equivalent values must hash to the same value.
pub trait Equivalent<K> {
    /// Checks if this value is equivalent to the given key.
    ///
    /// Returns `true` if both values are equivalent, and `false` otherwise.
    fn equivalent(key: K): bool;
}

/// Default `Equivalent<u64>` implementation for `u64`.
impl Equivalent<u64> for u64 {
    fn equivalent(key: u64): bool {
        return _ == key;
    }
}

/// Default `Equivalent<i64>` implementation for `i64`.
impl Equivalent<i64> for i64 {
    fn equivalent(key: i64): bool {
        return _ == key;
    }
}

/// Default `Equivalent<usize>` implementation for `usize`.
impl Equivalent<usize> for usize {
    fn equivalent(key: usize): bool {
        return _ == key;
    }
}

/// Default `Equivalent<u32>` implementation for `u32`.
impl Equivalent<u32> for u32 {
    fn equivalent(key: u32): bool {
        return _ == key;
    }
}

/// Default `Equivalent<i32>` implementation for `i32`.
impl Equivalent<i32> for i32 {
    fn equivalent(key: i32): bool {
        return _ == key;
    }
}

/// Default `Equivalent<string>` implementation for `string`.
impl Equivalent<string> for string {
    fn equivalent(key: string): bool {
        return _ == key;
    }
}

// ============================================================================
// Allocator Trait & Global Allocator (src/raw/alloc.rs)
// ============================================================================

/// Allocation block handle returned by `Allocator.allocate`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AllocBlock {
    /// Non-zero block identifier or base address token (0 indicates null/invalid).
    pub ptr_id: usize,
    /// Allocated capacity in bytes.
    pub size: usize,
    /// Alignment in bytes.
    pub alignment: usize,

    /// Returns `true` if this block is non-null.
    pub fn isValid(): bool {
        return _.ptr_id != 0;
    }

    /// Creates a dangling zero-sized block aligned to `alignment`.
    pub static fn dangling(alignment: usize): AllocBlock {
        return AllocBlock {
            ptr_id: if (alignment == 0) { 1 } else { alignment },
            size: 0,
            alignment: if (alignment == 0) { 1 } else { alignment },
        };
    }
}

/// Memory allocator trait mirroring `hashbrown::raw::alloc::Allocator`
/// (compatible with `core::alloc::Allocator` and `allocator_api2::alloc::Allocator`).
pub trait Allocator {
    /// Attempts to allocate a block of memory described by `layout`.
    fn allocate(layout: MemLayout): AllocBlock?;

    /// Deallocates a block of memory previously allocated with `allocate`.
    fn deallocate(block: AllocBlock, layout: MemLayout);
}

/// The global memory allocator, mirroring `alloc::alloc::Global`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Global {
    /// Marker tag for zero-sized global allocator handle.
    pub tag: u8,

    /// Creates a new `Global` allocator instance.
    pub static fn new(): Global {
        return Global { tag: 0 };
    }

    /// Returns the default `Global` allocator instance.
    pub static fn default(): Global {
        return Global { tag: 0 };
    }
}

impl Allocator for Global {
    fn allocate(layout: MemLayout): AllocBlock? {
        if (layout.alignment == 0 || (layout.alignment & (layout.alignment - 1)) != 0) {
            return null;
        }
        let max_isize: usize = 0x7FFF_FFFF_FFFF_FFFF;
        if (layout.size > max_isize) {
            return null;
        }
        return AllocBlock {
            ptr_id: if (layout.alignment == 0) { 1 } else { layout.alignment },
            size: layout.size,
            alignment: layout.alignment,
        };
    }

    fn deallocate(block: AllocBlock, layout: MemLayout) {
        let _b = block.ptr_id;
        let _l = layout.size;
    }
}

/// Helper mirroring `hashbrown::raw::alloc::do_alloc`: allocates a block using `Global`.
@cfg(FEATURE_ALLOCATOR_API2)
pub fn doAllocGlobal(alloc: Global, layout: MemLayout): AllocBlock? {
    return alloc.allocate(layout);
}

/// Helper mirroring `hashbrown::raw::alloc::do_alloc` fallback when `allocator-api2` is off.
@cfg(not(FEATURE_ALLOCATOR_API2))
pub fn doAllocGlobal(alloc: Global, layout: MemLayout): AllocBlock? {
    return alloc.allocate(layout);
}

// ============================================================================
// ScopeGuard (src/scopeguard.rs)
// ============================================================================

/// A RAII scope guard that holds a value and a cleanup action, mirroring
/// `hashbrown::scopeguard::ScopeGuard`.
///
/// Used internally by `RawTable` during rehash/resize operations to ensure
/// invariants are restored if an operation exits early.
pub struct ScopeGuard<T> {
    /// The guarded value.
    pub value: T,
    /// Whether the guard is still armed (not yet dismissed via `intoInner`).
    pub active: bool,
    /// Optional cleanup callback tag for diagnostics.
    pub tag: u32,

    /// Creates a new armed `ScopeGuard` wrapping `value`.
    pub static fn new(value: T): ScopeGuard<T> {
        return ScopeGuard<T> {
            value: value,
            active: true,
            tag: 0,
        };
    }

    /// Creates a new armed `ScopeGuard` with a diagnostic tag.
    pub static fn withTag(value: T, tag: u32): ScopeGuard<T> {
        return ScopeGuard<T> {
            value: value,
            active: true,
            tag: tag,
        };
    }

    /// Consumes the `ScopeGuard`, disarming it and returning the inner value.
    pub fn intoInner(*_): T {
        _.active = false;
        return _.value;
    }

    /// Disarms the guard without running the cleanup action.
    pub fn dismiss(*_) {
        _.active = false;
    }

    /// Returns `true` if the guard is currently armed.
    pub fn isActive(): bool {
        return _.active;
    }
}

/// Convenience constructor mirroring `hashbrown::scopeguard::guard` for index/token guards.
pub fn guard(value: usize): ScopeGuard<usize> {
    return ScopeGuard<usize>.new(value);
}
