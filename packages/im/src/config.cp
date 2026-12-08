// packages/im/src/config.cp
// Core branching factors, chunk capacities, bit widths, and error definitions
// for `im` 15.1.0 persistent immutable collections.
// Ported 1:1 from `im/src/config.rs`.
const std = @import("std");

/// The branching factor of RRB-trees (`VectorChunkSize = U64`).
pub const VECTOR_CHUNK_SIZE: usize = 64;

/// Maximum inline capacity of `Vector` before promoting to a single heap chunk.
/// Matches `im::vector::INLINE_CAPACITY` (up to `VECTOR_CHUNK_SIZE`).
pub const VECTOR_INLINE_CAPACITY: usize = 64;

/// The branching factor of B-trees (`OrdChunkSize = U64`, must be an even number).
pub const ORD_CHUNK_SIZE: usize = 64;

/// Half the B-tree node capacity (`MEDIAN = (ORD_CHUNK_SIZE + 1) >> 1` = 32).
pub const ORD_MEDIAN: usize = (ORD_CHUNK_SIZE + 1) >> 1;

/// Maximum number of children in an internal B-tree node (`ORD_CHUNK_SIZE + 1` = 65).
pub const ORD_MAX_CHILDREN: usize = ORD_CHUNK_SIZE + 1;

/// The level size of HAMTs, in bits (`HashLevelSize = U5`).
/// Branching factor is `2 ^ HASH_LEVEL_SIZE = 32`.
pub const HASH_LEVEL_SIZE: usize = 5;

/// Number of slots per HAMT node (`1 << HASH_LEVEL_SIZE = 32`).
pub const HASH_BUCKET_SIZE: usize = 32;

/// Bitmask for extracting a single HAMT level index (`HASH_BUCKET_SIZE - 1 = 0x1f`).
pub const HASH_LEVEL_MASK: u64 = 31;

/// Total width of HAMT hash values in bits (`u64` = 64 bits).
pub const HASH_BITS: usize = 64;

/// Maximum depth of a HAMT tree before falling back to a collision bucket
/// (`ceil(HASH_BITS / HASH_LEVEL_SIZE) = 13`).
pub const HASH_MAX_DEPTH: usize = 13;

/// Maximum depth of an RRB-tree (`ceil(64 / 6) = 11`, capped at 16 for safety).
pub const RRB_MAX_DEPTH: usize = 16;

/// Maximum depth of a B-tree (`log_32(2^64) = 13`, capped at 24 for safety).
pub const BTREE_MAX_DEPTH: usize = 24;

/// The size of per-instance memory pools when pooling is enabled (`POOL_SIZE = 0`).
pub const POOL_SIZE: usize = 0;

/// Bit shift per RRB-tree level (`log2(VECTOR_CHUNK_SIZE) = 6`).
pub const RRB_BRANCH_BITS: usize = 6;

/// Compute the maximum element span covered by a single child at RRB-tree `level`.
/// Level 0 is leaf chunks (`VECTOR_CHUNK_SIZE = 64`), level 1 is `64^2 = 4096`, etc.
pub fn rrbLevelSize(level: usize): usize {
    if (level == 0) return 1;
    const shift_amt = level * RRB_BRANCH_BITS;
    if (shift_amt >= @bitSizeOf(usize)) {
        return std.math.maxInt(usize);
    }
    return @as(usize, 1) << @as(std.math.Log2Int(usize), @intCast(shift_amt));
}

/// Compute the maximum element span of an entire dense RRB-tree node at `level`.
/// Level 0 leaf holds up to 64 items; level 1 holds up to 4096 items, etc.
pub fn rrbNodeMaxSpan(level: usize): usize {
    return rrbLevelSize(level + 1);
}

/// Extract the child slot index within a dense RRB-tree node at `level` for `index`.
pub fn rrbDenseIndex(level: usize, index: usize): usize {
    const shift_amt = level * RRB_BRANCH_BITS;
    if (shift_amt >= @bitSizeOf(usize)) return 0;
    return (index >> @as(std.math.Log2Int(usize), @intCast(shift_amt))) & (VECTOR_CHUNK_SIZE - 1);
}

/// Extract the local offset within the selected child at `level` for `index`.
pub fn rrbDenseOffset(level: usize, index: usize): usize {
    const shift_amt = level * RRB_BRANCH_BITS;
    if (shift_amt >= @bitSizeOf(usize)) return index;
    const mask = (@as(usize, 1) << @as(std.math.Log2Int(usize), @intCast(shift_amt))) - 1;
    return index & mask;
}

/// Extract the 5-bit HAMT bucket index from a 64-bit hash at bit offset `shift`.
pub fn hamtMask(hash: u64, shift: usize): usize {
    if (shift >= HASH_BITS) return 0;
    return @as(usize, @intCast((hash >> @as(u6, @intCast(shift))) & HASH_LEVEL_MASK));
}

/// Error set for fallible operations across `im` collections.
pub error ImError {
    /// Index was outside `[0, len)` (or `[0, len]` for insertion/splitting).
    IndexOutOfBounds,
    /// Supplied range bounds were invalid (`start > end` or `end > len`).
    InvalidRange,
    /// Underlying heap allocator failed to allocate a node or chunk.
    OutOfMemory,
    /// Collection was unexpectedly empty for an operation requiring elements.
    EmptyCollection,
    /// Internal structural invariant violation (should never occur in valid trees).
    InvalidTreeState,
    /// Capacity limit exceeded for a fixed-size chunk or table.
    CapacityExceeded,
}
