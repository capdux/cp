// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// Hash table implementations for LZ4 block compression (1:1 port of Rust `lz4_flex::block::hashtable`).
///
/// Provides `HashTable` trait and three fixed-size hash table implementations:
/// - `HashTable4KU16`: 4,096 entries of `u16` (8 KB, ideal for inputs < 64 KiB)
/// - `HashTable4K`: 4,096 entries of `u32` (16 KB, supports repositioning for streaming frames)
/// - `HashTable8K`: 8,192 entries of `u32` (32 KB, lower collision rate)

/// Number of entries in 4K hash tables.
pub const HASHTABLE_SIZE_4K: usize = 4 * 1024;

/// Right-shift applied to 16-bit hash to index into 4K hash tables (`16 - 12 = 4`).
pub const HASHTABLE_BIT_SHIFT_4K: usize = 4;

/// Number of entries in 8K hash tables.
pub const HASHTABLE_SIZE_8K: usize = 8 * 1024;

/// Right-shift applied to 16-bit hash to index into 8K hash tables (`16 - 13 = 3`).
pub const HASH_TABLE_BIT_SHIFT_8K: usize = 3;

/// Reads a native-endian 4-byte batch from `input` starting at offset `n`.
///
/// Mirrors `lz4_flex::block::compress::get_batch`.
pub fn getBatch(input: []const u8, n: usize): u32 {
    return @as(u32, input[n]) |
        (@as(u32, input[n + 1]) << 8) |
        (@as(u32, input[n + 2]) << 16) |
        (@as(u32, input[n + 3]) << 24);
}

/// Reads an architecture-sized (`usize`, 8 bytes on 64-bit) batch from `input` starting at `n`.
///
/// Mirrors `lz4_flex::block::compress::get_batch_arch`.
pub fn getBatchArch(input: []const u8, n: usize): usize {
    const lo: u64 = @as(u64, getBatch(input, n));
    const hi: u64 = @as(u64, getBatch(input, n + 4));
    return @as(usize, lo | (hi << 32));
}

/// Multiplicative 4-byte hash right-shifted to a 16-bit value (`0..65535`).
///
/// Mirrors `lz4_flex::block::hashtable::hash`.
pub fn hash4(sequence: u32): u32 {
    return (sequence *% 2654435761) >> 16;
}

/// Multiplicative 5-byte hash on 64-bit platforms right-shifted to a 16-bit value (`0..65535`).
///
/// Mirrors `lz4_flex::block::hashtable::hash5`.
pub fn hash5(sequence: usize): u32 {
    const primebytes: u64 = 889523592379;
    const seq64: u64 = @as(u64, sequence);
    const shifted: u64 = seq64 << 24;
    const prod: u64 = shifted *% primebytes;
    return @as(u32, @truncate(prod >> 48));
}

/// The `HashTable` trait used by LZ4 compression to map hashed byte sequences to input positions.
///
/// Mirrors `lz4_flex::block::hashtable::HashTable`.
pub trait HashTable {
    /// Looks up the stored position for the given 16-bit `hash_val`.
    fn getAt(hash_val: usize): usize;

    /// Stores position `val` at the bucket for the given 16-bit `hash_val`.
    fn putAt(*_, hash_val: usize, val: usize);

    /// Resets all entries in the hash table to zero.
    fn clear(*_);

    /// Computes the 16-bit hash at `input[pos..]`.
    fn getHashAt(input: []const u8, pos: usize): usize;
}

/// A 4K-entry hash table storing 16-bit positions (8 KB total).
///
/// Suitable for inputs whose total length (including external dictionary) is `< 65535` bytes.
/// Mirrors `lz4_flex::block::hashtable::HashTable4KU16`.
@[Debug]
pub struct HashTable4KU16 {
    /// Fixed 4096-entry 16-bit offset dictionary.
    pub dict: [HASHTABLE_SIZE_4K]u16,

    /// Creates a new zero-initialized 4K u16 hash table.
    pub static fn init(): HashTable4KU16 {
        return HashTable4KU16{
            dict: [0; HASHTABLE_SIZE_4K],
        };
    }

    /// Returns the number of slots in this hash table (4096).
    pub static fn len(): usize {
        return HASHTABLE_SIZE_4K;
    }
}

impl HashTable for HashTable4KU16 {
    fn getAt(hash_val: usize): usize {
        return @as(usize, _.dict[hash_val >> HASHTABLE_BIT_SHIFT_4K]);
    }

    fn putAt(*_, hash_val: usize, val: usize) {
        _.dict[hash_val >> HASHTABLE_BIT_SHIFT_4K] = @as(u16, @truncate(val));
    }

    fn clear(*_) {
        @memset(_.dict[0..HASHTABLE_SIZE_4K], 0);
    }

    fn getHashAt(input: []const u8, pos: usize): usize {
        return @as(usize, hash4(getBatch(input, pos)));
    }
}

/// A 4K-entry hash table storing 32-bit positions (16 KB total).
///
/// Supports arbitrarily large inputs and streaming `reposition()` for LZ4 frame encoding.
/// Mirrors `lz4_flex::block::hashtable::HashTable4K`.
@[Debug]
pub struct HashTable4K {
    /// Fixed 4096-entry 32-bit offset dictionary.
    pub dict: [HASHTABLE_SIZE_4K]u32,

    /// Creates a new zero-initialized 4K u32 hash table.
    pub static fn init(): HashTable4K {
        return HashTable4K{
            dict: [0; HASHTABLE_SIZE_4K],
        };
    }

    /// Returns the number of slots in this hash table (4096).
    pub static fn len(): usize {
        return HASHTABLE_SIZE_4K;
    }

    /// Shifts all entries down by `offset`, saturating at zero.
    ///
    /// Used by `FrameEncoder` when `src_stream_offset` approaches `u32::MAX / 2`.
    pub fn reposition(*_, offset: u32) {
        let i: usize = 0;
        while (i < HASHTABLE_SIZE_4K) {
            const v = _.dict[i];
            if (v > offset) {
                _.dict[i] = v - offset;
            } else {
                _.dict[i] = 0;
            }
            i += 1;
        }
    }
}

impl HashTable for HashTable4K {
    fn getAt(hash_val: usize): usize {
        return @as(usize, _.dict[hash_val >> HASHTABLE_BIT_SHIFT_4K]);
    }

    fn putAt(*_, hash_val: usize, val: usize) {
        _.dict[hash_val >> HASHTABLE_BIT_SHIFT_4K] = @as(u32, @truncate(val));
    }

    fn clear(*_) {
        @memset(_.dict[0..HASHTABLE_SIZE_4K], 0);
    }

    fn getHashAt(input: []const u8, pos: usize): usize {
        if (pos + 8 <= input.len) {
            return @as(usize, hash5(getBatchArch(input, pos)));
        }
        return @as(usize, hash4(getBatch(input, pos)));
    }
}

/// An 8K-entry hash table storing 32-bit positions (32 KB total).
///
/// Provides lower collision rates at the expense of twice the cache footprint of `HashTable4K`.
/// Mirrors `lz4_flex::block::hashtable::HashTable8K`.
@[Debug]
pub struct HashTable8K {
    /// Fixed 8192-entry 32-bit offset dictionary.
    pub dict: [HASHTABLE_SIZE_8K]u32,

    /// Creates a new zero-initialized 8K u32 hash table.
    pub static fn init(): HashTable8K {
        return HashTable8K{
            dict: [0; HASHTABLE_SIZE_8K],
        };
    }

    /// Returns the number of slots in this hash table (8192).
    pub static fn len(): usize {
        return HASHTABLE_SIZE_8K;
    }

    /// Shifts all entries down by `offset`, saturating at zero.
    pub fn reposition(*_, offset: u32) {
        let i: usize = 0;
        while (i < HASHTABLE_SIZE_8K) {
            const v = _.dict[i];
            if (v > offset) {
                _.dict[i] = v - offset;
            } else {
                _.dict[i] = 0;
            }
            i += 1;
        }
    }
}

impl HashTable for HashTable8K {
    fn getAt(hash_val: usize): usize {
        return @as(usize, _.dict[hash_val >> HASH_TABLE_BIT_SHIFT_8K]);
    }

    fn putAt(*_, hash_val: usize, val: usize) {
        _.dict[hash_val >> HASH_TABLE_BIT_SHIFT_8K] = @as(u32, @truncate(val));
    }

    fn clear(*_) {
        @memset(_.dict[0..HASHTABLE_SIZE_8K], 0);
    }

    fn getHashAt(input: []const u8, pos: usize): usize {
        if (pos + 8 <= input.len) {
            return @as(usize, hash5(getBatchArch(input, pos)));
        }
        return @as(usize, hash4(getBatch(input, pos)));
    }
}
