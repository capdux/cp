// Source: crates.io/prost (https://github.com/tokio-rs/prost)
// Protobuf map<K, V> codecs for HashMap and BTreeMap (migrated from prost `map!`
// and `map_tests!` macro_rules! in prost/src/encoding.rs).

import {
    FEATURE_STD,
    DecodeError,
    DecodeStatus,
    str_eql,
} from "./error.cp";
import {
    Bytes,
    ByteVec,
    SliceBuf,
    SliceBufMut,
    StringBuf,
    encode_varint,
    encoded_len_varint,
    decode_varint,
} from "./encoding_varint.cp";
import {
    WireType,
    DecodeContext,
    MIN_TAG,
    MAX_TAG,
    check_wire_type,
    encode_key,
    decode_key,
    key_len,
    skip_field,
    string_codec,
} from "./encoding_wire.cp";

// ===========================================================================
// Generic Key/Value Map Containers (ProstHashMap & ProstBTreeMap)
// ===========================================================================

/// A single `(key, value)` entry inside a Protobuf `map<K, V>` container.
pub struct MapEntry<K, V> {
    pub key: K;
    pub value: V;
}

/// Unordered map container mirroring `std::collections::HashMap<K, V>` for Protobuf maps.
@cfg(FEATURE_STD)
pub struct ProstHashMap<K, V> {
    /// Stored `(key, value)` entries.
    pub entries: std.ArrayListUnmanaged(MapEntry<K, V>) = .empty;
    /// Allocator used for entry storage.
    pub allocator: std.mem.Allocator = std.heap.page_allocator;

    /// Creates an empty `ProstHashMap`.
    pub static fn new(): ProstHashMap<K, V> {
        return ProstHashMap<K, V>{ entries: .empty, allocator: std.heap.page_allocator };
    }

    /// Creates an empty `ProstHashMap` with a custom allocator.
    pub static fn init(allocator: std.mem.Allocator): ProstHashMap<K, V> {
        return ProstHashMap<K, V>{ entries: .empty, allocator: allocator };
    }

    /// Frees underlying storage.
    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    /// Returns the number of entries in the map.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns true if the map has no entries.
    pub fn is_empty(): bool {
        return _.entries.items.len == 0;
    }

    /// Clears all entries while retaining capacity.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Inserts or replaces `(key, value)` using `key_eq` to detect duplicate keys.
    pub fn insert_with(*_, key: K, value: V, key_eq: fn(K, K) bool) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (key_eq(_.entries.items[i].key, key)) {
                _.entries.items[i].value = value;
                return;
            }
            i += 1;
        }
        _.entries.append(_.allocator, MapEntry<K, V>{ key: key, value: value }) catch {};
    }

    /// Looks up a value by `key` using `key_eq`.
    pub fn get_with(key: K, key_eq: fn(K, K) bool): V? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (key_eq(_.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }
}

/// Ordered map container mirroring `alloc::collections::BTreeMap<K, V>` for Protobuf maps.
pub struct ProstBTreeMap<K, V> {
    /// Stored `(key, value)` entries maintained in ascending key order.
    pub entries: std.ArrayListUnmanaged(MapEntry<K, V>) = .empty;
    /// Allocator used for entry storage.
    pub allocator: std.mem.Allocator = std.heap.page_allocator;

    /// Creates an empty `ProstBTreeMap`.
    pub static fn new(): ProstBTreeMap<K, V> {
        return ProstBTreeMap<K, V>{ entries: .empty, allocator: std.heap.page_allocator };
    }

    /// Creates an empty `ProstBTreeMap` with a custom allocator.
    pub static fn init(allocator: std.mem.Allocator): ProstBTreeMap<K, V> {
        return ProstBTreeMap<K, V>{ entries: .empty, allocator: allocator };
    }

    /// Frees underlying storage.
    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    /// Returns the number of entries in the map.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns true if the map has no entries.
    pub fn is_empty(): bool {
        return _.entries.items.len == 0;
    }

    /// Clears all entries while retaining capacity.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Inserts or replaces `(key, value)` maintaining sorted key order via `key_cmp` (`-1`/`0`/`1`).
    pub fn insert_with(*_, key: K, value: V, key_cmp: fn(K, K) i32) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            let c: i32 = key_cmp(_.entries.items[i].key, key);
            if (c == 0) {
                _.entries.items[i].value = value;
                return;
            }
            if (c > 0) {
                _.entries.insert(_.allocator, i, MapEntry<K, V>{ key: key, value: value }) catch {};
                return;
            }
            i += 1;
        }
        _.entries.append(_.allocator, MapEntry<K, V>{ key: key, value: value }) catch {};
    }

    /// Looks up a value by `key` using binary search with `key_cmp`.
    pub fn get_with(key: K, key_cmp: fn(K, K) i32): V? {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            let mid: usize = lo + ((hi - lo) / 2);
            let c: i32 = key_cmp(_.entries.items[mid].key, key);
            if (c == 0) {
                return _.entries.items[mid].value;
            }
            if (c < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }
}

// ===========================================================================
// Standard Scalar Key Comparators / Equality Helpers
// ===========================================================================

/// Equality comparator for `i32` map keys.
pub fn eq_i32(a: i32, b: i32): bool { return a == b; }
/// Ordering comparator for `i32` map keys.
pub fn cmp_i32(a: i32, b: i32): i32 { return if (a < b) -1 else if (a > b) 1 else 0; }

/// Equality comparator for `i64` map keys.
pub fn eq_i64(a: i64, b: i64): bool { return a == b; }
/// Ordering comparator for `i64` map keys.
pub fn cmp_i64(a: i64, b: i64): i32 { return if (a < b) -1 else if (a > b) 1 else 0; }

/// Equality comparator for `u32` map keys.
pub fn eq_u32(a: u32, b: u32): bool { return a == b; }
/// Ordering comparator for `u32` map keys.
pub fn cmp_u32(a: u32, b: u32): i32 { return if (a < b) -1 else if (a > b) 1 else 0; }

/// Equality comparator for `u64` map keys.
pub fn eq_u64(a: u64, b: u64): bool { return a == b; }
/// Ordering comparator for `u64` map keys.
pub fn cmp_u64(a: u64, b: u64): i32 { return if (a < b) -1 else if (a > b) 1 else 0; }

/// Equality comparator for `bool` map keys.
pub fn eq_bool(a: bool, b: bool): bool { return a == b; }
/// Ordering comparator for `bool` map keys.
pub fn cmp_bool(a: bool, b: bool): i32 {
    let ai: i32 = if (a) 1 else 0;
    let bi: i32 = if (b) 1 else 0;
    return if (ai < bi) -1 else if (ai > bi) 1 else 0;
}

/// Equality comparator for `string` map keys.
pub fn eq_string(a: string, b: string): bool { return str_eql(a, b); }

/// Lexicographical ordering comparator for `string` map keys.
pub fn cmp_string(a: string, b: string): i32 {
    let min_len: usize = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) { return -1; }
        if (a[i] > b[i]) { return 1; }
        i += 1;
    }
    if (a.len < b.len) { return -1; }
    if (a.len > b.len) { return 1; }
    return 0;
}

// ===========================================================================
// hash_map Codec Module (Migrated from `#[cfg(feature = "std")] pub mod hash_map { map!(HashMap); }`)
// ===========================================================================

/// Generic Protobuf map codec for `ProstHashMap<K, V>` (1:1 port of `prost::encoding::hash_map`).
@cfg(FEATURE_STD)
pub static struct hash_map_codec {
    /// Generic Protobuf map encode function using zero-initialized default values.
    pub fn encode(
        comptime K: type,
        comptime V: type,
        key_encode: fn(u32, K, *SliceBufMut) void,
        key_encoded_len: fn(u32, K) usize,
        key_eq: fn(K, K) bool,
        val_encode: fn(u32, V, *SliceBufMut) void,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        tag: u32,
        values: *const ProstHashMap<K, V>,
        buf: *SliceBufMut,
    ) {
        let default_v: V = std.mem.zeroes(V);
        hash_map_codec.encode_with_default(
            K,
            V,
            key_encode,
            key_encoded_len,
            key_eq,
            val_encode,
            val_encoded_len,
            val_eq,
            default_v,
            tag,
            values,
            buf,
        );
    }

    /// Generic Protobuf map encode function with an overridden value default
    /// (needed for proto2 enumerations whose default value is non-zero).
    pub fn encode_with_default(
        comptime K: type,
        comptime V: type,
        key_encode: fn(u32, K, *SliceBufMut) void,
        key_encoded_len: fn(u32, K) usize,
        key_eq: fn(K, K) bool,
        val_encode: fn(u32, V, *SliceBufMut) void,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        val_default: V,
        tag: u32,
        values: *const ProstHashMap<K, V>,
        buf: *SliceBufMut,
    ) {
        let default_k: K = std.mem.zeroes(K);
        let i: usize = 0;
        while (i < values.entries.items.len) {
            let entry = values.entries.items[i];
            let skip_key: bool = key_eq(entry.key, default_k);
            let skip_val: bool = val_eq(entry.value, val_default);

            let key_size: usize = if (skip_key) 0 else key_encoded_len(1, entry.key);
            let val_size: usize = if (skip_val) 0 else val_encoded_len(2, entry.value);
            let entry_len: usize = key_size + val_size;

            encode_key(tag, .LengthDelimited, buf);
            encode_varint(entry_len as u64, buf);
            if (!skip_key) {
                key_encode(1, entry.key, buf);
            }
            if (!skip_val) {
                val_encode(2, entry.value, buf);
            }
            i += 1;
        }
    }

    /// Generic Protobuf map merge function using zero-initialized default values.
    pub fn merge(
        comptime K: type,
        comptime V: type,
        key_merge: fn(WireType, *K, *SliceBuf, DecodeContext) DecodeStatus,
        val_merge: fn(WireType, *V, *SliceBuf, DecodeContext) DecodeStatus,
        key_eq: fn(K, K) bool,
        values: *ProstHashMap<K, V>,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let default_v: V = std.mem.zeroes(V);
        return hash_map_codec.merge_with_default(
            K,
            V,
            key_merge,
            val_merge,
            key_eq,
            default_v,
            values,
            buf,
            ctx,
        );
    }

    /// Generic Protobuf map merge function with an overridden value default.
    pub fn merge_with_default(
        comptime K: type,
        comptime V: type,
        key_merge: fn(WireType, *K, *SliceBuf, DecodeContext) DecodeStatus,
        val_merge: fn(WireType, *V, *SliceBuf, DecodeContext) DecodeStatus,
        key_eq: fn(K, K) bool,
        move init_val: V,
        values: *ProstHashMap<K, V>,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let lim = ctx.limit_reached();
        if (!lim.is_ok) { return lim; }

        let len_res = decode_varint(buf);
        if (!len_res.is_ok) { return DecodeStatus.fail(len_res.err); }
        let len: u64 = len_res.value;
        let remaining: usize = buf.remaining();
        if (len > (remaining as u64)) {
            return DecodeStatus.fail_msg("buffer underflow");
        }

        let key: K = std.mem.zeroes(K);
        let val: V = move init_val;
        let inner_ctx = ctx.enter_recursion();
        let limit: usize = remaining - (len as usize);

        while (buf.remaining() > limit) {
            let k_res = decode_key(buf);
            if (!k_res.is_ok) { return DecodeStatus.fail(k_res.err); }
            let field_tag: u32 = k_res.value.tag;
            let field_wt: WireType = k_res.value.wire_type;
            if (field_tag == 1) {
                let st = key_merge(field_wt, *key, buf, inner_ctx);
                if (!st.is_ok) { return st; }
            } else if (field_tag == 2) {
                let st = val_merge(field_wt, *val, buf, inner_ctx);
                if (!st.is_ok) { return st; }
            } else {
                let st = skip_field(field_wt, field_tag, buf, inner_ctx);
                if (!st.is_ok) { return st; }
            }
        }

        if (buf.remaining() != limit) {
            return DecodeStatus.fail_msg("delimited length exceeded");
        }

        values.insert_with(key, val, key_eq);
        return DecodeStatus.ok();
    }

    /// Computes the encoded byte length of a `ProstHashMap<K, V>` using zero defaults.
    pub fn encoded_len(
        comptime K: type,
        comptime V: type,
        key_encoded_len: fn(u32, K) usize,
        key_eq: fn(K, K) bool,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        tag: u32,
        values: *const ProstHashMap<K, V>,
    ): usize {
        let default_v: V = std.mem.zeroes(V);
        return hash_map_codec.encoded_len_with_default(
            K,
            V,
            key_encoded_len,
            key_eq,
            val_encoded_len,
            val_eq,
            default_v,
            tag,
            values,
        );
    }

    /// Computes the encoded byte length of a `ProstHashMap<K, V>` with an overridden value default.
    pub fn encoded_len_with_default(
        comptime K: type,
        comptime V: type,
        key_encoded_len: fn(u32, K) usize,
        key_eq: fn(K, K) bool,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        val_default: V,
        tag: u32,
        values: *const ProstHashMap<K, V>,
    ): usize {
        let default_k: K = std.mem.zeroes(K);
        let total: usize = key_len(tag) * values.entries.items.len;
        let i: usize = 0;
        while (i < values.entries.items.len) {
            let entry = values.entries.items[i];
            let k_len: usize = if (key_eq(entry.key, default_k)) 0 else key_encoded_len(1, entry.key);
            let v_len: usize = if (val_eq(entry.value, val_default)) 0 else val_encoded_len(2, entry.value);
            let entry_len: usize = k_len + v_len;
            total += encoded_len_varint(entry_len as u64) + entry_len;
            i += 1;
        }
        return total;
    }
}

// ===========================================================================
// btree_map Codec Module (Migrated from `pub mod btree_map { map!(BTreeMap); }`)
// ===========================================================================

/// Generic Protobuf map codec for `ProstBTreeMap<K, V>` (1:1 port of `prost::encoding::btree_map`).
pub static struct btree_map_codec {
    /// Generic Protobuf map encode function using zero-initialized default values.
    pub fn encode(
        comptime K: type,
        comptime V: type,
        key_encode: fn(u32, K, *SliceBufMut) void,
        key_encoded_len: fn(u32, K) usize,
        key_cmp: fn(K, K) i32,
        val_encode: fn(u32, V, *SliceBufMut) void,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        tag: u32,
        values: *const ProstBTreeMap<K, V>,
        buf: *SliceBufMut,
    ) {
        let default_v: V = std.mem.zeroes(V);
        btree_map_codec.encode_with_default(
            K,
            V,
            key_encode,
            key_encoded_len,
            key_cmp,
            val_encode,
            val_encoded_len,
            val_eq,
            default_v,
            tag,
            values,
            buf,
        );
    }

    /// Generic Protobuf map encode function with an overridden value default.
    pub fn encode_with_default(
        comptime K: type,
        comptime V: type,
        key_encode: fn(u32, K, *SliceBufMut) void,
        key_encoded_len: fn(u32, K) usize,
        key_cmp: fn(K, K) i32,
        val_encode: fn(u32, V, *SliceBufMut) void,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        val_default: V,
        tag: u32,
        values: *const ProstBTreeMap<K, V>,
        buf: *SliceBufMut,
    ) {
        let default_k: K = std.mem.zeroes(K);
        let i: usize = 0;
        while (i < values.entries.items.len) {
            let entry = values.entries.items[i];
            let skip_key: bool = key_cmp(entry.key, default_k) == 0;
            let skip_val: bool = val_eq(entry.value, val_default);

            let key_size: usize = if (skip_key) 0 else key_encoded_len(1, entry.key);
            let val_size: usize = if (skip_val) 0 else val_encoded_len(2, entry.value);
            let entry_len: usize = key_size + val_size;

            encode_key(tag, .LengthDelimited, buf);
            encode_varint(entry_len as u64, buf);
            if (!skip_key) {
                key_encode(1, entry.key, buf);
            }
            if (!skip_val) {
                val_encode(2, entry.value, buf);
            }
            i += 1;
        }
    }

    /// Generic Protobuf map merge function using zero-initialized default values.
    pub fn merge(
        comptime K: type,
        comptime V: type,
        key_merge: fn(WireType, *K, *SliceBuf, DecodeContext) DecodeStatus,
        val_merge: fn(WireType, *V, *SliceBuf, DecodeContext) DecodeStatus,
        key_cmp: fn(K, K) i32,
        values: *ProstBTreeMap<K, V>,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let default_v: V = std.mem.zeroes(V);
        return btree_map_codec.merge_with_default(
            K,
            V,
            key_merge,
            val_merge,
            key_cmp,
            default_v,
            values,
            buf,
            ctx,
        );
    }

    /// Generic Protobuf map merge function with an overridden value default.
    pub fn merge_with_default(
        comptime K: type,
        comptime V: type,
        key_merge: fn(WireType, *K, *SliceBuf, DecodeContext) DecodeStatus,
        val_merge: fn(WireType, *V, *SliceBuf, DecodeContext) DecodeStatus,
        key_cmp: fn(K, K) i32,
        move init_val_bt: V,
        values: *ProstBTreeMap<K, V>,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let lim = ctx.limit_reached();
        if (!lim.is_ok) { return lim; }

        let len_res = decode_varint(buf);
        if (!len_res.is_ok) { return DecodeStatus.fail(len_res.err); }
        let len: u64 = len_res.value;
        let remaining: usize = buf.remaining();
        if (len > (remaining as u64)) {
            return DecodeStatus.fail_msg("buffer underflow");
        }

        let key: K = std.mem.zeroes(K);
        let val: V = move init_val_bt;
        let inner_ctx = ctx.enter_recursion();
        let limit: usize = remaining - (len as usize);

        while (buf.remaining() > limit) {
            let k_res = decode_key(buf);
            if (!k_res.is_ok) { return DecodeStatus.fail(k_res.err); }
            let field_tag: u32 = k_res.value.tag;
            let field_wt: WireType = k_res.value.wire_type;
            if (field_tag == 1) {
                let st = key_merge(field_wt, *key, buf, inner_ctx);
                if (!st.is_ok) { return st; }
            } else if (field_tag == 2) {
                let st = val_merge(field_wt, *val, buf, inner_ctx);
                if (!st.is_ok) { return st; }
            } else {
                let st = skip_field(field_wt, field_tag, buf, inner_ctx);
                if (!st.is_ok) { return st; }
            }
        }

        if (buf.remaining() != limit) {
            return DecodeStatus.fail_msg("delimited length exceeded");
        }

        values.insert_with(key, val, key_cmp);
        return DecodeStatus.ok();
    }

    /// Computes the encoded byte length of a `ProstBTreeMap<K, V>` using zero defaults.
    pub fn encoded_len(
        comptime K: type,
        comptime V: type,
        key_encoded_len: fn(u32, K) usize,
        key_cmp: fn(K, K) i32,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        tag: u32,
        values: *const ProstBTreeMap<K, V>,
    ): usize {
        let default_v: V = std.mem.zeroes(V);
        return btree_map_codec.encoded_len_with_default(
            K,
            V,
            key_encoded_len,
            key_cmp,
            val_encoded_len,
            val_eq,
            default_v,
            tag,
            values,
        );
    }

    /// Computes the encoded byte length of a `ProstBTreeMap<K, V>` with an overridden value default.
    pub fn encoded_len_with_default(
        comptime K: type,
        comptime V: type,
        key_encoded_len: fn(u32, K) usize,
        key_cmp: fn(K, K) i32,
        val_encoded_len: fn(u32, V) usize,
        val_eq: fn(V, V) bool,
        val_default: V,
        tag: u32,
        values: *const ProstBTreeMap<K, V>,
    ): usize {
        let default_k: K = std.mem.zeroes(K);
        let total: usize = key_len(tag) * values.entries.items.len;
        let i: usize = 0;
        while (i < values.entries.items.len) {
            let entry = values.entries.items[i];
            let k_len: usize = if (key_cmp(entry.key, default_k) == 0) 0 else key_encoded_len(1, entry.key);
            let v_len: usize = if (val_eq(entry.value, val_default)) 0 else val_encoded_len(2, entry.value);
            let entry_len: usize = k_len + v_len;
            total += encoded_len_varint(entry_len as u64) + entry_len;
            i += 1;
        }
        return total;
    }
}

// ===========================================================================
// Roundtrip Verification Harness (Migrated from prost `check_type`,
// `check_collection_type`, and `map_tests!` macro_rules!)
// ===========================================================================

/// Verifies encode -> decode_key -> merge roundtrip consistency for a single scalar/field type
/// (1:1 port of `prost::encoding::test::check_type`).
pub fn check_type_roundtrip(
    comptime T: type,
    value: T,
    tag: u32,
    wire_type: WireType,
    encode_fn: fn(u32, T, *SliceBufMut) void,
    merge_fn: fn(WireType, *T, *SliceBuf, DecodeContext) DecodeStatus,
    encoded_len_fn: fn(u32, T) usize,
    eq_fn: fn(T, T) bool,
    scratch: []u8,
): DecodeStatus {
    if (tag < MIN_TAG || tag > MAX_TAG) {
        return DecodeStatus.fail_msg("tag out of valid range");
    }
    let expected_len: usize = encoded_len_fn(tag, value);
    if (expected_len > scratch.len) {
        return DecodeStatus.fail_msg("scratch buffer too small");
    }

    let wbuf = SliceBufMut.new(scratch);
    encode_fn(tag, value, *wbuf);
    if (wbuf.written() != expected_len) {
        return DecodeStatus.fail_msg("encoded_len mismatch");
    }
    if (expected_len == 0) {
        return DecodeStatus.ok();
    }

    let rbuf = SliceBuf.new(wbuf.as_written());
    let key_res = decode_key(*rbuf);
    if (!key_res.is_ok) {
        return DecodeStatus.fail(key_res.err);
    }
    if (key_res.value.tag != tag) {
        return DecodeStatus.fail_msg("decoded tag mismatch");
    }
    if (key_res.value.wire_type != wire_type) {
        return DecodeStatus.fail_msg("decoded wire type mismatch");
    }
    if (wire_type == .SixtyFourBit && rbuf.remaining() != 8) {
        return DecodeStatus.fail_msg("64bit wire type illegal remaining");
    }
    if (wire_type == .ThirtyTwoBit && rbuf.remaining() != 4) {
        return DecodeStatus.fail_msg("32bit wire type illegal remaining");
    }

    let roundtrip: T = std.mem.zeroes(T);
    let m_res = merge_fn(wire_type, *roundtrip, *rbuf, DecodeContext.default());
    if (!m_res.is_ok) {
        return m_res;
    }
    if (rbuf.has_remaining()) {
        return DecodeStatus.fail_msg("expected buffer to be empty after merge");
    }
    if (!eq_fn(value, roundtrip)) {
        return DecodeStatus.fail_msg("roundtrip value mismatch");
    }
    return DecodeStatus.ok();
}

/// Verifies invalid UTF-8 string decoding fails and clears the target `StringBuf`
/// (1:1 port of `prost::encoding::test::string_merge_invalid_utf8`).
pub fn check_string_merge_invalid_utf8(): bool {
    let s = StringBuf.from_str("initial");
    defer s.deinit();
    let bad: [3]u8 = [0x02, 0x80, 0x80];
    let rbuf = SliceBuf.new(bad[0..3]);
    let st = string_codec.merge(.LengthDelimited, *s, *rbuf, DecodeContext.default());
    return !st.is_ok && s.is_empty();
}
