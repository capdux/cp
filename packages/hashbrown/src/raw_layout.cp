// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// SwissTable TableLayout, Fallibility, InsertSlot, capacity/bucket math,
// and allocation layout calculation migrated 1:1 from hashbrown 0.14.5
// (`src/raw/mod.rs`).

import { MemLayout, TryReserveError } from "./macros.cp";
import { GROUP_WIDTH, ProbeSeq, h1 } from "./raw_bitmask.cp";

/// Compile-time feature flag: enables raw layout calculation APIs.
pub const FEATURE_RAW: bool = true;

// ============================================================================
// Capacity & Bucket Math (src/raw/mod.rs)
// ============================================================================

/// Returns the maximum effective capacity for the given bucket mask, taking
/// the maximum load factor into account (7/8 = 87.5% for tables >= 8 buckets,
/// and `bucket_mask` for tiny tables < 8 buckets).
///
/// Mirrors `hashbrown::raw::bucket_mask_to_capacity`.
pub fn bucketMaskToCapacity(bucket_mask: usize): usize {
    if (bucket_mask < 8) {
        // For tables with 1/2/4/8 buckets, we always reserve one empty slot.
        // Keep in mind that the bucket mask is one less than the bucket count.
        return bucket_mask;
    } else {
        // For larger tables we reserve 12.5% of the slots as empty.
        return ((bucket_mask + 1) / 8) * 7;
    }
}

/// Rounds `n` up to the next power of two, returning `null` on overflow.
pub fn checkedNextPowerOfTwo(n: usize): usize? {
    if (n <= 1) {
        return 1;
    }
    let max_pow2: usize = 0x8000_0000_0000_0000;
    if (n > max_pow2) {
        return null;
    }
    let p: usize = 1;
    while (p < n) {
        p = p << 1;
    }
    return p;
}

/// Returns the number of buckets needed to hold `cap` items while respecting
/// the SwissTable maximum load factor (7/8) and minimum group invariants.
///
/// Returns `null` if the required bucket count would overflow `usize`.
/// Mirrors `hashbrown::raw::capacity_to_buckets`.
pub fn capacityToBuckets(cap: usize): usize? {
    if (cap == 0) {
        return 0;
    }
    // For small tables we require at least 1 empty bucket so that lookups are
    // guaranteed to terminate if an element doesn't exist in the table.
    if (cap < 8) {
        // We don't bother with a table size of 2 buckets since that can only
        // hold a single element. Instead we skip directly to a 4 bucket table
        // which can hold 3 elements.
        return if (cap < 4) { 4 } else { 8 };
    }

    // Otherwise require 1/8 buckets to be empty (87.5% load).
    // Be careful to avoid overflow in `cap * 8 / 7`.
    let max_usize: usize = 0xFFFF_FFFF_FFFF_FFFF;
    if (cap > max_usize / 8) {
        return null;
    }
    let adjusted_cap = (cap * 8) / 7;
    return checkedNextPowerOfTwo(adjusted_cap);
}

/// Checks whether `bucket_index` is in the same SwissTable group as `hash`'s
/// initial probe position (within `Group::WIDTH` slots).
///
/// Mirrors `hashbrown::raw::is_in_same_group`.
pub fn isInSameGroup(hash: u64, new_index: usize, old_index: usize, bucket_mask: usize): bool {
    let probe_pos = ProbeSeq.start(hash, bucket_mask).pos;
    let new_dist = (new_index -% probe_pos) & bucket_mask;
    let old_dist = (old_index -% probe_pos) & bucket_mask;
    return (new_dist / GROUP_WIDTH) == (old_dist / GROUP_WIDTH);
}

// ============================================================================
// Fallibility (src/raw/mod.rs)
// ============================================================================

/// Whether memory allocation errors should return an error or abort/panic.
///
/// Mirrors `hashbrown::raw::Fallibility`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Fallibility {
    /// Return a `TryReserveError` on capacity overflow or allocation failure.
    Fallible,
    /// Treat capacity overflow or allocation failure as an unrecoverable error.
    Infallible,

    /// Converts a capacity overflow into `TryReserveError` (for `Fallible`).
    pub fn capacityOverflow(): TryReserveError {
        return TryReserveError.capacityOverflow();
    }

    /// Converts an allocation error into `TryReserveError` (for `Fallible`).
    pub fn allocErr(layout: MemLayout): TryReserveError {
        return TryReserveError.allocError(layout);
    }

    /// Returns `true` if this policy returns errors rather than panicking.
    pub fn isFallible(): bool {
        return _ == Fallibility.Fallible;
    }
}

// ============================================================================
// InsertSlot (src/raw/mod.rs)
// ============================================================================

/// A reference to an empty bucket into which an entry can be inserted.
///
/// Mirrors `hashbrown::raw::InsertSlot`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InsertSlot {
    /// Bucket index in `0..=bucket_mask`.
    pub index: usize,

    /// Constructs an `InsertSlot` at `index`.
    pub static fn new(index: usize): InsertSlot {
        return InsertSlot { index: index };
    }
}

/// Result of `find_or_find_insert_slot_inner`: either an existing bucket index
/// or an `InsertSlot` where a new entry can be placed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FindOrInsertResult {
    /// `true` if an existing matching bucket was found.
    pub found: bool,
    /// Existing bucket index (if `found`) or target `InsertSlot.index` (if `!found`).
    pub index: usize,

    /// Creates a `found` result pointing at `bucket_index`.
    pub static fn ok(bucket_index: usize): FindOrInsertResult {
        return FindOrInsertResult { found: true, index: bucket_index };
    }

    /// Creates a `not found` result pointing at `slot`.
    pub static fn err(slot: InsertSlot): FindOrInsertResult {
        return FindOrInsertResult { found: false, index: slot.index };
    }

    /// Extracts the `InsertSlot` when `!found`.
    pub fn intoInsertSlot(): InsertSlot {
        return InsertSlot { index: _.index };
    }
}

// ============================================================================
// TableLayout (src/raw/mod.rs)
// ============================================================================

/// Result of `TableLayout.calculateLayoutFor`, containing the total allocation
/// `MemLayout` and the byte offset of the control array within it.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CalculatedTableLayout {
    /// Total allocation layout for `[buckets * T | padding | buckets + Group::WIDTH control bytes]`.
    pub layout: MemLayout,
    /// Byte offset where the control byte array begins (`ctrl_offset`).
    pub ctrl_offset: usize,
}

/// Primary layout descriptor for a `RawTable`, storing the element size and
/// alignment (at least `Group::WIDTH`) so `RawTableInner` can compute layouts
/// without being generic over `T`.
///
/// Mirrors `hashbrown::raw::TableLayout`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TableLayout {
    /// Size of a single element `T` in bytes.
    pub size: usize,
    /// Alignment of the control array, `max(align_of::<T>(), Group::WIDTH)`.
    pub ctrl_align: usize,

    /// Constructs a `TableLayout` from element `size` and `align`.
    pub static fn new(elem_size: usize, elem_align: usize): TableLayout {
        let align = if (elem_align > GROUP_WIDTH) { elem_align } else { GROUP_WIDTH };
        return TableLayout {
            size: elem_size,
            ctrl_align: align,
        };
    }

    /// Constructs a `TableLayout` for a zero-sized element type (`ZST`).
    pub static fn zst(): TableLayout {
        return TableLayout {
            size: 0,
            ctrl_align: GROUP_WIDTH,
        };
    }

    /// Calculates the combined allocation layout for `buckets` elements plus
    /// `buckets + Group::WIDTH` control bytes (including the mirrored trailing
    /// group of `Group::WIDTH` bytes).
    ///
    /// Returns `null` on arithmetic overflow.
    /// Mirrors `hashbrown::raw::TableLayout::calculate_layout_for`.
    pub fn calculateLayoutFor(buckets: usize): CalculatedTableLayout? {
        if (buckets == 0 || (buckets & (buckets - 1)) != 0) {
            return null;
        }
        let max_isize: usize = 0x7FFF_FFFF_FFFF_FFFF;

        // Manual layout calculation since T's size might not be a multiple of ctrl_align:
        // buckets * size rounded up to ctrl_align gives ctrl_offset.
        if (_.size != 0 && buckets > max_isize / _.size) {
            return null;
        }
        let raw_data_size = _.size * buckets;
        let mask = _.ctrl_align - 1;
        if (raw_data_size > max_isize - mask) {
            return null;
        }
        let ctrl_offset = (raw_data_size + mask) & (0xFFFF_FFFF_FFFF_FFFF ^ mask);

        // Total control bytes = buckets + GROUP_WIDTH (mirrored trailing group).
        let num_ctrl = buckets + GROUP_WIDTH;
        if (ctrl_offset > max_isize - num_ctrl) {
            return null;
        }
        let total_size = ctrl_offset + num_ctrl;
        let layout = MemLayout.fromSizeAlign(total_size, _.ctrl_align);
        if (l := layout) {
            return CalculatedTableLayout {
                layout: l,
                ctrl_offset: ctrl_offset,
            };
        }
        return null;
    }

    /// Returns the number of control bytes allocated for `buckets` buckets
    /// (`buckets + Group::WIDTH`).
    pub static fn numCtrlBytes(buckets: usize): usize {
        return buckets + GROUP_WIDTH;
    }
}

/// Information describing a `RawTableInner` allocation (`allocation_info`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AllocationInfo {
    /// Total allocated size in bytes (0 for empty singleton).
    pub size: usize,
    /// Alignment of the allocation.
    pub alignment: usize,
    /// Byte offset of the control bytes.
    pub ctrl_offset: usize,
    /// Number of data buckets.
    pub buckets: usize,
}
