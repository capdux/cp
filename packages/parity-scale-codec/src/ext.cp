// packages/parity-scale-codec/src/ext.cp
// 1:1 port of parity-scale-codec@3.7.5 `encode_append.rs`, `max_encoded_len.rs`,
// `const_encoded_len.rs`, `btree_utils.rs`, `joiner.rs`, `keyedvec.rs`, and `encode_like.rs`.

const std = @import("std");
import {
    DecodeBytesResult,
    ScaleError,
} from "./error.cp";
import {
    FixedOutput,
    SliceInput,
    VecOutput,
} from "./io.cp";
import {
    compactEncodeLenTo,
    compactLenU32,
    decodeCompactU32,
    encodeCompactU32Fixed,
} from "./compact.cp";
import {
    encodeU32,
    encodeU64,
} from "./primitives.cp";

// ============================================================================
// EncodeAppend (1:1 port of parity-scale-codec/src/encode_append.rs)
// ============================================================================

/// Appends pre-encoded SCALE items (with item count `items_to_append` and concatenated
/// SCALE payload `encoded_items_payload`) to an existing SCALE-encoded `Vec<T>` buffer
/// without decoding previous elements (`EncodeAppend::append_or_new`).
///
/// `self_encoded` must either be empty, or contain a valid SCALE-encoded `Vec<T>` payload.
pub fn appendOrNewRaw(
    allocator: std.mem.Allocator,
    self_encoded: []const u8,
    items_to_append: usize,
    encoded_items_payload: []const u8,
): DecodeBytesResult {
    if (self_encoded.len == 0) {
        let out = VecOutput.init(allocator);
        if (err := compactEncodeLenTo(&out, items_to_append)) {
            out.deinit();
            return DecodeBytesResult.fail(err);
        }
        out.write(encoded_items_payload) catch {
            out.deinit();
            return DecodeBytesResult.fail(ScaleError.fromStr("Out of memory in appendOrNewRaw"));
        };
        const owned = out.toOwnedSlice() catch {
            out.deinit();
            return DecodeBytesResult.fail(ScaleError.fromStr("Out of memory in appendOrNewRaw"));
        };
        return DecodeBytesResult.ok(owned);
    }

    let input = SliceInput.init(self_encoded);
    const old_res = decodeCompactU32(&input);
    const old_item_count = old_res.value ?? return DecodeBytesResult.fail(
        old_res.err ?? ScaleError.fromStr("Failed to decode existing SCALE vector length"),
    );

    if (items_to_append > std.math.maxInt(u32)) {
        return DecodeBytesResult.fail(
            ScaleError.fromStr("cannot append new items into a SCALE-encoded vector: length overflow due to too many items"),
        );
    }
    const new_item_count = std.math.add(u32, old_item_count, @as(u32, @intCast(items_to_append))) catch {
        return DecodeBytesResult.fail(
            ScaleError.fromStr("cannot append new items into a SCALE-encoded vector: length overflow due to too many items"),
        );
    };

    const old_prefix_len = compactLenU32(old_item_count);
    const new_prefix_len = compactLenU32(new_item_count);
    const body = self_encoded[old_prefix_len..self_encoded.len];

    let prefix_buf = FixedOutput.init();
    encodeCompactU32Fixed(&prefix_buf, new_item_count);

    const total_len = new_prefix_len + body.len + encoded_items_payload.len;
    const result = unsafe { allocator.alloc(u8, total_len) } catch {
        return DecodeBytesResult.fail(
            ScaleError.fromStr("cannot append new items into a SCALE-encoded vector: new vector won't fit in memory"),
        );
    };
    @memcpy(result[0..new_prefix_len], prefix_buf.asSlice());
    @memcpy(result[new_prefix_len .. new_prefix_len + body.len], body);
    @memcpy(result[new_prefix_len + body.len .. total_len], encoded_items_payload);
    return DecodeBytesResult.ok(result);
}

/// Appends a slice of `u32` items to a SCALE-encoded `Vec<u32>` without decoding existing items.
pub fn appendOrNewU32(
    allocator: std.mem.Allocator,
    self_encoded: []const u8,
    items: []const u32,
): DecodeBytesResult {
    let payload = VecOutput.init(allocator);
    defer payload.deinit();
    for (item of items) {
        encodeU32(&payload, item) catch {
            return DecodeBytesResult.fail(ScaleError.fromStr("Out of memory encoding u32 items"));
        };
    }
    return appendOrNewRaw(allocator, self_encoded, items.len, payload.asSlice());
}

/// Appends a slice of `u64` items to a SCALE-encoded `Vec<u64>` without decoding existing items.
pub fn appendOrNewU64(
    allocator: std.mem.Allocator,
    self_encoded: []const u8,
    items: []const u64,
): DecodeBytesResult {
    let payload = VecOutput.init(allocator);
    defer payload.deinit();
    for (item of items) {
        encodeU64(&payload, item) catch {
            return DecodeBytesResult.fail(ScaleError.fromStr("Out of memory encoding u64 items"));
        };
    }
    return appendOrNewRaw(allocator, self_encoded, items.len, payload.asSlice());
}

/// Appends raw bytes to a SCALE-encoded `Vec<u8>` without decoding existing bytes.
pub fn appendOrNewBytes(
    allocator: std.mem.Allocator,
    self_encoded: []const u8,
    items: []const u8,
): DecodeBytesResult {
    return appendOrNewRaw(allocator, self_encoded, items.len, items);
}

// ============================================================================
// MaxEncodedLen & ConstEncodedLen (1:1 port of max_encoded_len.rs & const_encoded_len.rs)
// ============================================================================

/// Exact maximum encoded lengths for primitive and compact SCALE types.
pub const MAX_ENCODED_LEN_UNIT: usize = 0;
pub const MAX_ENCODED_LEN_BOOL: usize = 1;
pub const MAX_ENCODED_LEN_OPTION_BOOL: usize = 1;
pub const MAX_ENCODED_LEN_U8: usize = 1;
pub const MAX_ENCODED_LEN_U16: usize = 2;
pub const MAX_ENCODED_LEN_U32: usize = 4;
pub const MAX_ENCODED_LEN_U64: usize = 8;
pub const MAX_ENCODED_LEN_U128: usize = 16;
pub const MAX_ENCODED_LEN_I8: usize = 1;
pub const MAX_ENCODED_LEN_I16: usize = 2;
pub const MAX_ENCODED_LEN_I32: usize = 4;
pub const MAX_ENCODED_LEN_I64: usize = 8;
pub const MAX_ENCODED_LEN_I128: usize = 16;
pub const MAX_ENCODED_LEN_F32: usize = 4;
pub const MAX_ENCODED_LEN_F64: usize = 8;
pub const MAX_ENCODED_LEN_DURATION: usize = 12;

/// Maximum encoded lengths for `Compact<T>` matching `max_encoded_len.rs`.
pub const MAX_ENCODED_LEN_COMPACT_UNIT: usize = 0;
pub const MAX_ENCODED_LEN_COMPACT_U8: usize = 2;
pub const MAX_ENCODED_LEN_COMPACT_U16: usize = 4;
pub const MAX_ENCODED_LEN_COMPACT_U32: usize = 5;
pub const MAX_ENCODED_LEN_COMPACT_U64: usize = 9;
pub const MAX_ENCODED_LEN_COMPACT_U128: usize = 17;

/// Computes `MaxEncodedLen` for `Option<T>` given `inner_max_len` (`inner + 1`).
pub fn maxEncodedLenOption(inner_max_len: usize): usize {
    return inner_max_len +| 1;
}

/// Computes `MaxEncodedLen` for `Result<T, E>` given `ok_max_len` and `err_max_len` (`max(T, E) + 1`).
pub fn maxEncodedLenResult(ok_max_len: usize, err_max_len: usize): usize {
    const bigger = if (ok_max_len >= err_max_len) ok_max_len else err_max_len;
    return bigger +| 1;
}

/// Computes `MaxEncodedLen` for a fixed-size array `[T; N]` (`elem_max_len * n`).
pub fn maxEncodedLenArray(elem_max_len: usize, count: usize): usize {
    return elem_max_len *| count;
}

/// Computes `MaxEncodedLen` for `Range<T>` or `RangeInclusive<T>` (`bound_max_len * 2`).
pub fn maxEncodedLenRange(bound_max_len: usize): usize {
    return bound_max_len *| 2;
}

/// Computes `MaxEncodedLen` for a bounded vector `BoundedVec<T, S>` (`compactLenU32(S) + S * elem_max_len`).
pub fn maxEncodedLenBoundedVec(elem_max_len: usize, max_count: u32): usize {
    const prefix = compactLenU32(max_count);
    const body = elem_max_len *| @as(usize, @intCast(max_count));
    return prefix +| body;
}

// ============================================================================
// BTree Memory Estimation (1:1 port of parity-scale-codec/src/btree_utils.rs)
// ============================================================================

/// B-tree branching factor constant from Rust's `alloc::collections::btree::node`.
pub const BTREE_B: usize = 6;
/// B-tree node capacity (`2 * B - 1 = 11`).
pub const BTREE_CAPACITY: usize = 2 * BTREE_B - 1;
/// Minimum elements after a B-tree node split (`B - 1 = 5`).
pub const BTREE_MIN_LEN_AFTER_SPLIT: usize = BTREE_B - 1;

/// Estimates the heap memory size in bytes of a B-tree storing `len` elements
/// of size `elem_size` bytes, matching `parity_scale_codec::btree_utils::mem_size_of_btree`.
pub fn memSizeOfBTree(elem_size: usize, len: u32): usize {
    if (len == 0) return 0;
    // LeafNode: (usize, u16, u16, [T; CAPACITY])
    const leaf_overhead: usize = @sizeOf(usize) + 4;
    const leaf_node_size = leaf_overhead +| (elem_size *| BTREE_CAPACITY);
    // InternalNode: LeafNode + [usize; 2 * B]
    const internal_node_size = leaf_node_size +| (@sizeOf(usize) * (2 * BTREE_B));
    const avg_occupancy: usize = ((BTREE_CAPACITY + BTREE_MIN_LEN_AFTER_SPLIT) * 2) / 3;
    const num_nodes: usize = @as(usize, @intCast(len)) / avg_occupancy;
    if (num_nodes == 0) return leaf_node_size;
    return num_nodes *| internal_node_size;
}

// ============================================================================
// Joiner & KeyedVec (1:1 port of joiner.rs & keyedvec.rs)
// ============================================================================

/// Builder matching `parity_scale_codec::Joiner` for chaining SCALE encodings into a single buffer.
pub struct ScaleJoiner {
    pub out: VecOutput,

    pub static fn init(allocator: std.mem.Allocator): ScaleJoiner {
        return ScaleJoiner {
            out: VecOutput.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.out.deinit();
    }

    /// Append raw pre-encoded bytes (`Joiner::and`).
    pub fn andRaw(*_, encoded: []const u8): !void {
        try _.out.write(encoded);
    }

    /// Append a SCALE-encoded `u8`.
    pub fn andU8(*_, v: u8): !void {
        try _.out.pushByte(v);
    }

    /// Append a SCALE-encoded `u32`.
    pub fn andU32(*_, v: u32): !void {
        try encodeU32(&_.out, v);
    }

    /// Append a SCALE-encoded `u64`.
    pub fn andU64(*_, v: u64): !void {
        try encodeU64(&_.out, v);
    }

    /// Returns the accumulated encoded bytes.
    pub fn asSlice(): []const u8 {
        return _.out.asSlice();
    }

    /// Transfers ownership of the accumulated encoded bytes.
    pub fn toOwnedSlice(*_): ![]u8 {
        return _.out.toOwnedSlice();
    }
}

/// Returns an encoding prepended by `prepend_key`, matching `KeyedVec::to_keyed_vec`.
pub fn toKeyedVec(allocator: std.mem.Allocator, prepend_key: []const u8, encoded_value: []const u8): ![]u8 {
    const out = try unsafe { allocator.alloc(u8, prepend_key.len + encoded_value.len) };
    @memcpy(out[0..prepend_key.len], prepend_key);
    @memcpy(out[prepend_key.len .. prepend_key.len + encoded_value.len], encoded_value);
    return out;
}
