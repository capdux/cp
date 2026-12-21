// 32KB chained hash table and 64KB sliding input window buffer for LZ77 matching.
// Ported 1:1 from crates.io/deflate@1.0.0 src/chained_hash_table.rs and src/input_buffer.rs.

const std = @import("std");

pub const WINDOW_SIZE: usize = 32768;
pub const WINDOW_MASK: usize = WINDOW_SIZE - 1;
pub const HASH_BYTES: usize = 3;
pub const HASH_SHIFT: u4 = 5;
pub const HASH_MASK: u16 = 32767;
pub const BUFFER_SIZE: usize = WINDOW_SIZE * 2;

/// Rolling 15-bit hash update (`deflate::chained_hash_table::update_hash`).
pub fn updateHash(current_hash: u16, to_insert: u8): u16 {
    return ((current_hash << HASH_SHIFT) ^ @as(u16, to_insert)) & HASH_MASK;
}

/// Compute 3-byte initial hash at `data[pos .. pos + 3]`.
pub fn hash3Bytes(data: []const u8, pos: usize): u16 {
    if (pos + 2 >= data.len) return 0;
    let h = updateHash(0, data[pos]);
    h = updateHash(h, data[pos + 1]);
    h = updateHash(h, data[pos + 2]);
    return h;
}

/// 32KB chained hash table mapping 3-byte sequences to prior positions in the sliding window.
/// Heap-allocated tables so `ChainedHashTable` has small stack footprint.
pub struct ChainedHashTable {
    pub allocator: std.mem.Allocator,
    pub head: []u16,
    pub prev: []u16,
    pub current_hash: u16,

    pub static fn init(allocator: std.mem.Allocator): !ChainedHashTable {
        let head = try unsafe { allocator.alloc(u16, WINDOW_SIZE) };
        errdefer { unsafe { allocator.free(head); } }
        let prev = try unsafe { allocator.alloc(u16, WINDOW_SIZE) };
        errdefer { unsafe { allocator.free(prev); } }
        let i: usize = 0;
        while (i < WINDOW_SIZE) {
            head[i] = 0;
            prev[i] = @intCast(i);
            i += 1;
        }
        return ChainedHashTable {
            allocator: allocator,
            head: head,
            prev: prev,
            current_hash: 0,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.head); }
        unsafe { _.allocator.free(_.prev); }
    }

    pub fn reset(*_) {
        let i: usize = 0;
        while (i < WINDOW_SIZE) {
            _.head[i] = 0;
            _.prev[i] = @intCast(i);
            i += 1;
        }
        _.current_hash = 0;
    }

    pub fn currentHash(): u16 {
        return _.current_hash;
    }

    pub fn getHead(hash_val: u16): u16 {
        return _.head[@as(usize, hash_val & HASH_MASK)];
    }

    pub fn getPrev(pos: usize): u16 {
        return _.prev[pos & WINDOW_MASK];
    }

    /// Insert byte at `position + 2` into rolling hash and link `position` into the hash chain.
    pub fn addHashValue(*_, position: usize, value: u8): u16 {
        _.current_hash = updateHash(_.current_hash, value);
        const h_idx: usize = @as(usize, _.current_hash);
        const prev_head = _.head[h_idx];
        const masked_pos: u16 = @intCast(position & WINDOW_MASK);
        _.prev[@as(usize, masked_pos)] = prev_head;
        _.head[h_idx] = @intCast(position & 0xffff);
        return prev_head;
    }

    /// Insert an explicit 3-byte hash at `position` into the hash chain and return previous head.
    pub fn insertAt(*_, data: []const u8, position: usize): u16 {
        if (position + 2 >= data.len) return 0;
        const h = hash3Bytes(data, position);
        _.current_hash = h;
        const h_idx: usize = @as(usize, h);
        const prev_head = _.head[h_idx];
        const masked_pos: usize = position & WINDOW_MASK;
        _.prev[masked_pos] = prev_head;
        _.head[h_idx] = @intCast(position & 0xffff);
        return prev_head;
    }

    /// Initialize hash with first 2 bytes of a buffer.
    pub fn addInitialHashValues(*_, first: u8, second: u8) {
        _.current_hash = 0;
        _.current_hash = updateHash(_.current_hash, first);
        _.current_hash = updateHash(_.current_hash, second);
    }

    /// Slide all stored positions back by `distance` (typically `WINDOW_SIZE = 32768`) when shifting the input window.
    pub fn slide(*_, distance: usize) {
        const d: u16 = @intCast(@min(distance, 65535));
        let i: usize = 0;
        while (i < WINDOW_SIZE) {
            _.head[i] = if (_.head[i] >= d) (_.head[i] - d) else 0;
            _.prev[i] = if (_.prev[i] >= d) (_.prev[i] - d) else 0;
            i += 1;
        }
    }
}

/// Construct a hash table pre-populated with all 3-byte positions in `data` (`filled_hash_table`).
pub fn filledHashTable(allocator: std.mem.Allocator, data: []const u8): !ChainedHashTable {
    let ht = try ChainedHashTable.init(allocator);
    errdefer ht.deinit();
    if (data.len >= HASH_BYTES) {
        let pos: usize = 0;
        while (pos + 2 < data.len) {
            * = ht.insertAt(data, pos);
            pos += 1;
        }
    }
    return ht;
}

/// 64KB sliding input buffer retaining up to 32KB of lookback history plus 32KB of lookahead data.
/// Ported from `deflate::input_buffer::InputBuffer`.
pub struct InputBuffer {
    pub allocator: std.mem.Allocator,
    pub buffer: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator): InputBuffer {
        return InputBuffer {
            allocator: allocator,
            buffer: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.buffer.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.buffer.items.len;
    }

    pub fn slice(): []const u8 {
        return _.buffer.items;
    }

    /// Append up to `BUFFER_SIZE - len` bytes from `data`, returning any leftover unconsumed slice.
    pub fn addData(*_, data: []const u8): ![]const u8 {
        if (_.buffer.items.len >= BUFFER_SIZE) return data;
        const avail = BUFFER_SIZE - _.buffer.items.len;
        const take = @min(avail, data.len);
        try _.buffer.appendSlice(_.allocator, data[0..take]);
        return data[take..];
    }

    /// Slide the buffer left by `distance` bytes, preserving lookback history.
    pub fn slide(*_, distance: usize): usize {
        if (distance == 0 or _.buffer.items.len == 0) return 0;
        const actual = @min(distance, _.buffer.items.len);
        const rem = _.buffer.items.len - actual;
        if (rem > 0) {
            std.mem.copyForwards(u8, _.buffer.items[0..rem], _.buffer.items[actual.._.buffer.items.len]);
        }
        _.buffer.items.len = rem;
        return actual;
    }
}
