// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// Const & non-const `ZeroTrie` builders, `BranchMeta`, `ByteSliceWithIndices`,
// `LiteMap` adapter, and 2D dense-sparse ASCII trie builder/reader.
// Mirrors Rust `zerotrie-0.2.4/src/builder/{mod.rs, branch_meta.rs, slice_indices.rs,
// konst/store.rs, konst/builder.rs, nonconst/store.rs, nonconst/builder.rs,
// litemap.rs, dense.rs}` and `zerotrie-0.2.4/src/dense.rs`.

const FEATURE_ALLOC: bool = true;
const FEATURE_DENSE: bool = true;
const FEATURE_LITEMAP: bool = true;
import {
    AsciiMode,
    CapacityMode,
    CaseSensitivity,
    PhfMode,
    ZeroTrieBuildError,
    ZeroTrieBuilderOptions,
    bytesEqual,
    cmpBytesIgnoreAsciiCase,
    cmpBytesLex,
    computeOffsetWidth,
    isAllAsciiBytes,
    isAsciiAlphabetic,
    toAsciiLowercase,
} from "./error.cp";
import { PerfectByteHashMapCacheOwned, PerfectByteHashMapFixed } from "./byte_phf.cp";
import { getSimpleAscii } from "./reader.cp";
import { ZeroTrieSimpleAsciiCursor } from "./cursor.cp";
import {
    VARINT_META3_EXTENDER_BIT,
    VARINT_META3_LATENT,
    VARINT_META3_VALUE_MASK,
    VARINT_TRAIL_EXTENDER_BIT,
    VARINT_TRAIL_VALUE_MASK,
    writeVarintMeta2,
    writeVarintMeta3,
} from "./varint.cp";

// ============================================================================
// BranchMeta (builder/branch_meta.rs)
// ============================================================================

/// Intermediate metadata for a branch node under construction.
///
/// Mirrors Rust `zerotrie::builder::branch_meta::BranchMeta`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BranchMeta {
    /// The lead byte for this branch edge.
    pub ascii: u8,
    /// The size in bytes of the trie data reachable from this branch.
    pub local_length: usize,
    /// The size in bytes of this and all later sibling branches.
    pub cumulative_length: usize,
    /// The number of later sibling branches, including this one.
    pub count: usize,

    /// Creates a new zero-initialized `BranchMeta`.
    pub static fn default(): BranchMeta {
        return BranchMeta {
            ascii: 0,
            local_length: 0,
            cumulative_length: 0,
            count: 0,
        };
    }

    /// Creates a `BranchMeta` with explicit field values.
    pub static fn new(ascii: u8, local_length: usize, cumulative_length: usize, count: usize): BranchMeta {
        return BranchMeta {
            ascii: ascii,
            local_length: local_length,
            cumulative_length: cumulative_length,
            count: count,
        };
    }
}

// ============================================================================
// Slice Indices & Key-Value Pairs (builder/slice_indices.rs)
// ============================================================================

/// A borrowed `(key, value)` pair with a byte-slice key.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct KeyValuePair {
    /// Key byte sequence.
    pub key: []const u8,
    /// Associated unsigned integer value.
    pub value: usize,

    /// Constructs a `KeyValuePair`.
    pub static fn new(key: []const u8, value: usize): KeyValuePair {
        return KeyValuePair { key: key, value: value };
    }
}

/// Evaluates `a < b` lexicographically over byte slices.
/// Mirrors Rust `zerotrie::builder::slice_indices::is_less_than`.
pub fn isLessThanBytes(a: []const u8, b: []const u8): bool {
    let i: usize = 0;
    while (i < a.len && i < b.len) {
        if (a[i] < b[i]) {
            return true;
        }
        if (a[i] > b[i]) {
            return false;
        }
        i = i + 1;
    }
    return a.len < b.len;
}

/// Evaluates `a[0..prefix_len] == b[0..prefix_len]`.
/// Mirrors Rust `zerotrie::builder::slice_indices::prefix_eq_or_panic`.
pub fn prefixEqOrPanic(a: []const u8, b: []const u8, prefix_len: usize): bool {
    if (prefix_len > a.len || prefix_len > b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix_len) {
        if (a[i] != b[i]) {
            return false;
        }
        i = i + 1;
    }
    return true;
}

/// An abstraction over a slice of `(key, value)` pairs used by both the const
/// and non-const builders.
///
/// Mirrors Rust `zerotrie::builder::slice_indices::ByteSliceWithIndices<'a>`.
@[Copy, Clone, Debug]
pub struct ByteSliceWithIndices {
    /// Underlying key/value tuple slice.
    pub items: []const KeyValuePair,

    /// Creates a `ByteSliceWithIndices` from a slice of `KeyValuePair`.
    pub static fn fromByteSlice(slice: []const KeyValuePair): ByteSliceWithIndices {
        return ByteSliceWithIndices { items: slice };
    }

    /// Returns the number of entries in the slice.
    pub fn len(): usize {
        return _.items.len;
    }

    /// Returns `true` if there are no entries.
    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    /// Gets the `(key, value)` entry at `index`.
    pub fn getOrPanic(index: usize): KeyValuePair {
        return _.items[index];
    }

    /// Returns the last entry, or `null` if empty.
    pub fn last(): KeyValuePair? {
        if (_.items.len == 0) {
            return null;
        }
        return _.items[_.items.len - 1];
    }

    /// Returns `true` if keys are strictly sorted in ascending lexicographical byte order.
    pub fn isSorted(): bool {
        let i: usize = 0;
        while (i + 1 < _.items.len) {
            if (!isLessThanBytes(_.items[i].key, _.items[i + 1].key)) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Returns `true` if every byte of every key is 7-bit ASCII.
    pub fn isAllAscii(): bool {
        let i: usize = 0;
        while (i < _.items.len) {
            if (!isAllAsciiBytes(_.items[i].key)) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }
}

// ============================================================================
// Const Builder Collections (builder/konst/store.rs)
// ============================================================================

/// Default maximum byte capacity for the stack-allocated const builder.
pub const CONST_BUILDER_CAPACITY: usize = 4096;

/// Default maximum stack depth for `ConstLengthsStack` (mirrors `K = 100` in Rust).
pub const CONST_LENGTHS_STACK_CAPACITY: usize = 100;

/// A const-friendly byte subslice backed by a full slice plus `[start..limit]` bounds.
///
/// Mirrors Rust `zerotrie::builder::konst::store::ConstSlice<'a, u8>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ConstByteSlice {
    /// Backing full slice.
    pub full_slice: []const u8,
    /// Inclusive start offset.
    pub start: usize,
    /// Exclusive end offset.
    pub limit: usize,

    /// Creates a `ConstByteSlice` spanning the entire slice.
    pub static fn fromSlice(other: []const u8): ConstByteSlice {
        return ConstByteSlice {
            full_slice: other,
            start: 0,
            limit: other.len,
        };
    }

    /// Creates a `ConstByteSlice` over `[start..limit]`.
    pub static fn fromManualSlice(full: []const u8, start: usize, limit: usize): ConstByteSlice {
        return ConstByteSlice {
            full_slice: full,
            start: start,
            limit: limit,
        };
    }

    /// Returns the length of this subslice.
    pub fn len(): usize {
        return _.limit - _.start;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.limit == _.start;
    }

    /// Gets the byte at relative `index`.
    pub fn getOrPanic(index: usize): u8 {
        return _.full_slice[_.start + index];
    }

    /// Gets the first byte, or `null` if empty.
    pub fn first(): u8? {
        if (_.len() == 0) {
            return null;
        }
        return _.getOrPanic(0);
    }

    /// Returns a subslice over relative range `[new_start..new_limit]`.
    pub fn getSubsliceOrPanic(new_start: usize, new_limit: usize): ConstByteSlice {
        return ConstByteSlice {
            full_slice: _.full_slice,
            start: _.start + new_start,
            limit: _.start + new_limit,
        };
    }

    /// Returns the active subslice as a standard `[]const u8`.
    pub fn asSlice(): []const u8 {
        return _.full_slice[_.start.._.limit];
    }
}

/// Fixed-capacity array builder holding up to 256 `BranchMeta` entries.
///
/// Mirrors Rust `ConstArrayBuilder<256, BranchMeta>`.
@[Copy, Clone, Debug]
pub struct ConstBranchMetaArray {
    /// Backing array of 256 `BranchMeta` slots.
    pub full_array: [256]BranchMeta,
    /// Inclusive start index of active items.
    pub start: usize,
    /// Exclusive end index of active items.
    pub limit: usize,

    /// Creates an empty builder with cursor initialized at `cursor`.
    pub static fn newEmpty(cursor: usize): ConstBranchMetaArray {
        let c: usize = if (cursor <= 256) { cursor } else { 256 };
        return ConstBranchMetaArray {
            full_array: [BranchMeta.default(); 256],
            start: c,
            limit: c,
        };
    }

    /// Returns the number of initialized elements.
    pub fn len(): usize {
        return _.limit - _.start;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.limit == _.start;
    }

    /// Gets the element at relative `index`.
    pub fn getOrPanic(index: usize): BranchMeta {
        return _.full_array[_.start + index];
    }

    /// Prepends `value` to the front of the active range.
    pub fn pushFront(*_, value: BranchMeta): bool {
        if (_.start == 0) {
            return false;
        }
        _.start = _.start - 1;
        _.full_array[_.start] = value;
        return true;
    }

    /// Swaps the elements at relative positions `i` and `j`.
    pub fn swap(*_, i: usize, j: usize) {
        let idx_i: usize = _.start + i;
        let idx_j: usize = _.start + j;
        if (idx_i < 256 && idx_j < 256) {
            let tmp: BranchMeta = _.full_array[idx_i];
            _.full_array[idx_i] = _.full_array[idx_j];
            _.full_array[idx_j] = tmp;
        }
    }

    /// Converts this builder-array of `BranchMeta` into a reversed byte buffer of `ascii` fields.
    ///
    /// Mirrors Rust `ConstArrayBuilder<K, BranchMeta>::map_to_ascii_bytes`
    /// (migrating `macro_rules! const_for_each!` from `builder/konst/store.rs:218`).
    pub fn mapToAsciiBytes(): ConstByteArray256 {
        let res = ConstByteArray256.newEmpty(256);
        let n: usize = _.len();
        let i: usize = 0;
        while (i < n) {
            let item: BranchMeta = _.getOrPanic(i);
            let _ok = res.pushFront(item.ascii);
            i = i + 1;
        }
        return res;
    }
}

/// Fixed-capacity 256-byte prepend buffer (used for branch edge key lists).
/// Mirrors Rust `ConstArrayBuilder<256, u8>`.
@[Copy, Clone, Debug]
pub struct ConstByteArray256 {
    /// Backing 256-byte array.
    pub full_array: [256]u8,
    /// Inclusive start index.
    pub start: usize,
    /// Exclusive end index.
    pub limit: usize,

    /// Creates an empty 256-byte builder with cursor at `cursor`.
    pub static fn newEmpty(cursor: usize): ConstByteArray256 {
        let c: usize = if (cursor <= 256) { cursor } else { 256 };
        return ConstByteArray256 {
            full_array: [0; 256],
            start: c,
            limit: c,
        };
    }

    /// Returns the number of initialized bytes.
    pub fn len(): usize {
        return _.limit - _.start;
    }

    /// Prepends a byte to the front.
    pub fn pushFront(*_, value: u8): bool {
        if (_.start == 0) {
            return false;
        }
        _.start = _.start - 1;
        _.full_array[_.start] = value;
        return true;
    }

    /// Returns the active bytes as a slice.
    pub fn asSlice(): []const u8 {
        return _.full_array[_.start.._.limit];
    }

    /// Returns the active bytes as a `ConstByteSlice`.
    pub fn asConstSlice(): ConstByteSlice {
        return ConstByteSlice.fromManualSlice(_.full_array[0..256], _.start, _.limit);
    }
}

/// Fixed-capacity prepend byte builder (4096 bytes) backing `ZeroTrieBuilderConst`.
///
/// Mirrors Rust `ConstArrayBuilder<N, u8>`.
@[Copy, Clone, Debug]
pub struct ConstByteArrayBuilder {
    /// Backing fixed array.
    pub full_array: [CONST_BUILDER_CAPACITY]u8,
    /// Inclusive start offset of initialized bytes.
    pub start: usize,
    /// Exclusive end offset of initialized bytes.
    pub limit: usize,

    /// Creates an empty builder with cursor at `cursor`.
    pub static fn newEmpty(cursor: usize): ConstByteArrayBuilder {
        let c: usize = if (cursor <= CONST_BUILDER_CAPACITY) { cursor } else { CONST_BUILDER_CAPACITY };
        return ConstByteArrayBuilder {
            full_array: [0; CONST_BUILDER_CAPACITY],
            start: c,
            limit: c,
        };
    }

    /// Returns the number of initialized bytes.
    pub fn len(): usize {
        return _.limit - _.start;
    }

    /// Returns `true` if no bytes have been written.
    pub fn isEmpty(): bool {
        return _.limit == _.start;
    }

    /// Returns the active bytes as a slice.
    pub fn asSlice(): []const u8 {
        return _.full_array[_.start.._.limit];
    }

    /// Prepends a single byte to the front, returning `false` on overflow.
    pub fn constPushFront(*_, value: u8): bool {
        if (_.start == 0) {
            return false;
        }
        _.start = _.start - 1;
        _.full_array[_.start] = value;
        return true;
    }

    /// Prepends a `ConstByteSlice` to the front in order, returning `false` on overflow.
    ///
    /// Migrates Rust `macro_rules! const_for_each!` (`builder/konst/store.rs:190`).
    pub fn constExtendFront(*_, other: ConstByteSlice): bool {
        let other_len: usize = other.len();
        if (_.start < other_len) {
            return false;
        }
        _.start = _.start - other_len;
        let dst: usize = _.start;
        let i: usize = 0;
        while (i < other_len) {
            _.full_array[dst] = other.getOrPanic(i);
            dst = dst + 1;
            i = i + 1;
        }
        return true;
    }

    /// Prepends a standard byte slice to the front, returning `false` on overflow.
    pub fn constExtendFrontSlice(*_, other: []const u8): bool {
        return _.constExtendFront(ConstByteSlice.fromSlice(other));
    }

    /// Performs `self[index] |= bits`.
    pub fn constBitorAssign(*_, index: usize, bits: u8) {
        if (_.start + index < _.limit) {
            _.full_array[_.start + index] = _.full_array[_.start + index] | bits;
        }
    }
}

/// Migrated from Rust `macro_rules! const_for_each!` (`builder/konst/store.rs:218-228`).
/// Computes the sum of all bytes in a `ConstByteSlice` via const-friendly iteration.
pub fn constForEachSum(slice: ConstByteSlice): usize {
    let acc: usize = 0;
    let i: usize = 0;
    while (i < slice.len()) {
        acc = acc + (slice.getOrPanic(i) as usize);
        i = i + 1;
    }
    return acc;
}

/// Fixed-capacity stack holding up to `CONST_LENGTHS_STACK_CAPACITY` `BranchMeta` items.
///
/// Mirrors Rust `zerotrie::builder::konst::store::ConstLengthsStack<K>`.
@[Copy, Clone, Debug]
pub struct ConstLengthsStack {
    /// Backing array of optional `BranchMeta` entries.
    pub data: [CONST_LENGTHS_STACK_CAPACITY]BranchMeta?,
    /// Current stack pointer (number of active elements).
    pub idx: usize,

    /// Creates a new empty `ConstLengthsStack`.
    pub static fn new(): ConstLengthsStack {
        return ConstLengthsStack {
            data: [null; CONST_LENGTHS_STACK_CAPACITY],
            idx: 0,
        };
    }

    /// Returns `true` if the stack is empty.
    pub fn isEmpty(): bool {
        return _.idx == 0;
    }

    /// Pushes `meta` onto the stack, returning `false` if full.
    pub fn push(*_, meta: BranchMeta): bool {
        if (_.idx >= CONST_LENGTHS_STACK_CAPACITY) {
            return false;
        }
        _.data[_.idx] = meta;
        _.idx = _.idx + 1;
        return true;
    }

    /// Returns a copy of the top `BranchMeta`, or `BranchMeta.default()` if empty.
    pub fn peekOrDefault(): BranchMeta {
        if (_.idx == 0) {
            return BranchMeta.default();
        }
        if (top := _.data[_.idx - 1]) {
            return top;
        }
        return BranchMeta.default();
    }

    /// Pops `count` items from the top of the stack into a `ConstBranchMetaArray`.
    pub fn popMany(*_, count: usize): ConstBranchMetaArray {
        let result = ConstBranchMetaArray.newEmpty(256);
        let ix: usize = 0;
        while (ix < count && ix < _.idx) {
            let pos: usize = _.idx - ix - 1;
            if (item := _.data[pos]) {
                let _ok = result.pushFront(item);
            }
            ix = ix + 1;
        }
        if (count <= _.idx) {
            _.idx = _.idx - count;
        } else {
            _.idx = 0;
        }
        return result;
    }
}

// ============================================================================
// Const Builder (builder/konst/builder.rs)
// ============================================================================

/// Result of building a `ZeroTrieSimpleAscii` with `ZeroTrieBuilderConst`.
@[Copy, Clone, Debug]
pub struct ConstBuildResult {
    /// Completed builder containing the encoded trie bytes.
    pub builder: ZeroTrieBuilderConst,
    /// Build error, or `null` on success.
    pub err: ZeroTrieBuildError?,
    /// `true` if construction succeeded.
    pub ok: bool,
}

/// A stack-allocated low-level builder for `ZeroTrieSimpleAscii`.
///
/// Mirrors Rust `zerotrie::builder::konst::builder::ZeroTrieBuilderConst<N>`.
@[Copy, Clone, Debug]
pub struct ZeroTrieBuilderConst {
    /// Fixed-capacity prepend byte buffer.
    pub data: ConstByteArrayBuilder,

    /// Creates a new empty const builder.
    pub static fn new(): ZeroTrieBuilderConst {
        return ZeroTrieBuilderConst {
            data: ConstByteArrayBuilder.newEmpty(CONST_BUILDER_CAPACITY),
        };
    }

    /// Returns the built trie bytes as a slice.
    pub fn asBytes(): []const u8 {
        return _.data.asSlice();
    }

    /// Returns the current byte length of the built trie.
    pub fn len(): usize {
        return _.data.len();
    }

    /// Prepends an ASCII literal node. Returns `1` on success, or `null` if non-ASCII/overflow.
    pub fn prependAscii(*_, ascii: u8): usize? {
        if (ascii >= 128) {
            return null;
        }
        if (!_.data.constPushFront(ascii)) {
            return null;
        }
        return 1;
    }

    /// Prepends a value node (`100xxxxx` + varint). Returns bytes added, or `null` on overflow.
    pub fn prependValue(*_, value: usize): usize? {
        let varint_buf = writeVarintMeta3(value);
        if (!_.data.constExtendFrontSlice(varint_buf.asSlice())) {
            return null;
        }
        _.data.constBitorAssign(0, 0b10000000);
        return varint_buf.len();
    }

    /// Prepends a branch head node (`11xxxxxx` + varint). Returns bytes added, or `null` on overflow.
    pub fn prependBranch(*_, value: usize): usize? {
        let varint_buf = writeVarintMeta2(value);
        if (!_.data.constExtendFrontSlice(varint_buf.asSlice())) {
            return null;
        }
        _.data.constBitorAssign(0, 0b11000000);
        return varint_buf.len();
    }

    /// Prepends a byte slice in order. Returns `s.len` or `null` on overflow.
    pub fn prependSlice(*_, s: []const u8): usize? {
        let i: usize = s.len;
        while (i > 0) {
            i = i - 1;
            if (!_.data.constPushFront(s[i])) {
                return null;
            }
        }
        return s.len;
    }

    /// Prepends `n` zero bytes to the front of the buffer.
    pub fn prependNZeros(*_, n: usize): bool {
        let i: usize = 0;
        while (i < n) {
            if (!_.data.constPushFront(0)) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Performs `self[index] |= bits`.
    pub fn bitorAssignAt(*_, index: usize, bits: u8) {
        _.data.constBitorAssign(index, bits);
    }

    /// Builds a `ZeroTrieSimpleAscii` from a strictly sorted `ByteSliceWithIndices`.
    ///
    /// Mirrors Rust `ZeroTrieBuilderConst::from_tuple_slice` & `create_or_panic`.
    pub static fn fromTupleSlice(all_items: ByteSliceWithIndices): ConstBuildResult {
        let builder = ZeroTrieBuilderConst.new();
        if (!all_items.isSorted()) {
            return ConstBuildResult {
                builder: builder,
                err: ZeroTrieBuildError.CapacityExceeded,
                ok: false,
            };
        }
        let err_opt: ZeroTrieBuildError? = builder.create(all_items);
        if (err := err_opt) {
            return ConstBuildResult {
                builder: builder,
                err: err,
                ok: false,
            };
        }
        return ConstBuildResult {
            builder: builder,
            err: null,
            ok: true,
        };
    }

    /// Executes the backwards trie construction algorithm for `ZeroTrieSimpleAscii`.
    pub fn create(*_, all_items: ByteSliceWithIndices): ZeroTrieBuildError? {
        let last_opt = all_items.last();
        let prefix_len: usize = 0;
        if (last_item := last_opt) {
            prefix_len = last_item.key.len;
        } else {
            return null;
        }

        let lengths_stack = ConstLengthsStack.new();
        let i: usize = all_items.len() - 1;
        let j: usize = all_items.len();
        let current_len: usize = 0;

        while (true) {
            let item_i: KeyValuePair = all_items.getOrPanic(i);
            let item_j: KeyValuePair = all_items.getOrPanic(j - 1);

            if (item_i.key.len == prefix_len) {
                if (added := _.prependValue(item_i.value)) {
                    current_len = current_len + added;
                } else {
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            }
            if (prefix_len == 0) {
                break;
            }

            prefix_len = prefix_len - 1;
            let new_i: usize = i;
            let new_j: usize = j;
            let ascii_i: u8 = item_i.key[prefix_len];
            let ascii_j: u8 = item_j.key[prefix_len];
            let key_ascii: u8 = ascii_i;

            while (new_i > 0) {
                let candidate: []const u8 = all_items.getOrPanic(new_i - 1).key;
                if (candidate.len < prefix_len) {
                    break;
                }
                if (prefixEqOrPanic(item_i.key, candidate, prefix_len)) {
                    new_i = new_i - 1;
                } else {
                    break;
                }
                if (candidate.len == prefix_len) {
                    break;
                }
                let cand_b: u8 = candidate[prefix_len];
                if (cand_b != ascii_i) {
                    ascii_i = cand_b;
                }
            }

            while (new_j < all_items.len()) {
                let candidate: []const u8 = all_items.getOrPanic(new_j).key;
                if (candidate.len < prefix_len) {
                    break;
                }
                if (prefixEqOrPanic(item_j.key, candidate, prefix_len)) {
                    new_j = new_j + 1;
                } else {
                    break;
                }
                if (candidate.len == prefix_len) {
                    break;
                }
                let cand_b: u8 = candidate[prefix_len];
                if (cand_b != ascii_j) {
                    ascii_j = cand_b;
                }
            }

            if (ascii_i == key_ascii && ascii_j == key_ascii) {
                if (key_ascii >= 128) {
                    return ZeroTrieBuildError.NonAsciiError;
                }
                if (added := _.prependAscii(ascii_i)) {
                    current_len = current_len + added;
                } else {
                    return ZeroTrieBuildError.CapacityExceeded;
                }
                i = new_i;
                continue;
            }

            if (ascii_j == key_ascii) {
                if (!lengths_stack.push(BranchMeta.new(key_ascii, current_len, current_len, 1))) {
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            } else {
                let top: BranchMeta = lengths_stack.peekOrDefault();
                if (!lengths_stack.push(BranchMeta.new(
                    key_ascii,
                    current_len,
                    top.cumulative_length + current_len,
                    top.count + 1,
                ))) {
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            }

            if (ascii_i != key_ascii) {
                j = i;
                i = i - 1;
                prefix_len = all_items.getOrPanic(i).key.len;
                current_len = 0;
                continue;
            }

            let top_meta: BranchMeta = lengths_stack.peekOrDefault();
            let total_length: usize = top_meta.cumulative_length;
            let total_count: usize = top_meta.count;
            let branch_metas = lengths_stack.popMany(total_count);
            let original_keys = branch_metas.mapToAsciiBytes();

            current_len = total_length;
            let w: usize = computeOffsetWidth(total_length);
            if (w > 3) {
                return ZeroTrieBuildError.CapacityExceeded;
            }

            let k: usize = 0;
            while (k <= w) {
                if (!_.prependNZeros(total_count - 1)) {
                    return ZeroTrieBuildError.CapacityExceeded;
                }
                current_len = current_len + (total_count - 1);
                let l: usize = 0;
                let length_to_write: usize = 0;
                while (l < total_count) {
                    let meta_l: BranchMeta = branch_metas.getOrPanic(total_count - l - 1);
                    let adjusted_length: usize = length_to_write;
                    let m: usize = 0;
                    while (m < k) {
                        adjusted_length = adjusted_length >> 8;
                        m = m + 1;
                    }
                    if (l > 0) {
                        _.bitorAssignAt(l - 1, (adjusted_length & 0xFF) as u8);
                    }
                    l = l + 1;
                    length_to_write = length_to_write + meta_l.local_length;
                }
                k = k + 1;
            }

            let branch_value: usize = (w << 8) + (total_count & 0xFF);
            if (added_keys := _.prependSlice(original_keys.asSlice())) {
                current_len = current_len + added_keys;
            } else {
                return ZeroTrieBuildError.CapacityExceeded;
            }
            if (added_branch := _.prependBranch(branch_value)) {
                current_len = current_len + added_branch;
            } else {
                return ZeroTrieBuildError.CapacityExceeded;
            }
            i = new_i;
            j = new_j;
        }

        return null;
    }
}

// ============================================================================
// Non-Const Builder Store & Ring Deque (builder/nonconst/store.rs)
// ============================================================================

/// Trait applied to a dynamic byte store for building a `ZeroTrie`.
///
/// Mirrors Rust `zerotrie::builder::nonconst::store::TrieBuilderStore`.
@cfg(FEATURE_ALLOC)
pub trait TrieBuilderStore {
    /// Returns the current byte length of the store.
    fn atbsLen(): usize;

    /// Pushes a single byte to the front of the store.
    fn atbsPushFront(*_, alloc: std.mem.Allocator, byte: u8): bool;

    /// Prepends `other` bytes to the front of the store (maintaining slice order).
    fn atbsExtendFront(*_, alloc: std.mem.Allocator, other: []const u8): bool;

    /// Performs `self[index] |= bits`.
    fn atbsBitorAssign(*_, index: usize, bits: u8);

    /// Swaps adjacent ranges `self[start..mid]` and `self[mid..limit]` in-place.
    fn atbsSwapRanges(*_, start: usize, mid: usize, limit: usize);

    /// Pops and returns the front byte, or `null` if empty.
    fn atbsPopFront(*_): u8?;

    /// Prepends `n` zero bytes to the front of the store.
    fn atbsPrependNZeros(*_, alloc: std.mem.Allocator, n: usize): bool;
}

/// Heap-backed ring buffer (`VecDeque<u8>` equivalent) implementing `TrieBuilderStore`
/// with O(1) amortized `pushFront` / `popFront` and in-place block swap `atbsSwapRanges`.
///
/// Mirrors Rust `impl TrieBuilderStore for VecDeque<u8>`.
@cfg(FEATURE_ALLOC)
pub struct ByteRingDeque implements TrieBuilderStore {
    /// Backing circular buffer.
    buf: std.ArrayListUnmanaged(u8),
    /// Index of logical element 0 inside `buf`.
    head: usize,
    /// Number of active bytes stored.
    count: usize,

    /// Creates a new empty `ByteRingDeque`.
    pub static fn newEmpty(): ByteRingDeque {
        return ByteRingDeque {
            buf: std.ArrayListUnmanaged(u8).empty,
            head: 0,
            count: 0,
        };
    }

    /// Frees the underlying heap buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
        _.head = 0;
        _.count = 0;
    }

    /// Returns the number of bytes stored.
    pub fn atbsLen(): usize {
        return _.count;
    }

    /// Ensures the circular buffer can hold at least `needed` bytes.
    fn ensureCapacity(*_, alloc: std.mem.Allocator, needed: usize): bool {
        let cap: usize = _.buf.items.len;
        if (needed <= cap) {
            return true;
        }
        let new_cap: usize = if (cap == 0) { 64 } else { cap * 2 };
        while (new_cap < needed) {
            new_cap = new_cap * 2;
        }
        let new_buf = std.ArrayListUnmanaged(u8).empty;
        new_buf.resize(alloc, new_cap) catch {
            return false;
        };
        let i: usize = 0;
        while (i < _.count) {
            new_buf.items[i] = _.buf.items[(_.head + i) % cap];
            i = i + 1;
        }
        _.buf.deinit(alloc);
        _.buf = new_buf;
        _.head = 0;
        return true;
    }

    /// Pushes a single byte to the front of the deque in O(1) amortized time.
    pub fn atbsPushFront(*_, alloc: std.mem.Allocator, byte: u8): bool {
        if (!_.ensureCapacity(alloc, _.count + 1)) {
            return false;
        }
        let cap: usize = _.buf.items.len;
        _.head = if (_.head == 0) { cap - 1 } else { _.head - 1 };
        _.buf.items[_.head] = byte;
        _.count = _.count + 1;
        return true;
    }

    /// Prepends all bytes of `other` to the front of the deque in order.
    pub fn atbsExtendFront(*_, alloc: std.mem.Allocator, other: []const u8): bool {
        if (other.len == 0) {
            return true;
        }
        if (!_.ensureCapacity(alloc, _.count + other.len)) {
            return false;
        }
        let i: usize = other.len;
        while (i > 0) {
            i = i - 1;
            if (!_.atbsPushFront(alloc, other[i])) {
                return false;
            }
        }
        return true;
    }

    /// Performs `self[index] |= bits`.
    pub fn atbsBitorAssign(*_, index: usize, bits: u8) {
        if (index < _.count && _.buf.items.len > 0) {
            let phys: usize = (_.head + index) % _.buf.items.len;
            _.buf.items[phys] = _.buf.items[phys] | bits;
        }
    }

    /// Swaps elements at logical indices `i` and `j`.
    fn swapLogical(*_, i: usize, j: usize) {
        let cap: usize = _.buf.items.len;
        if (cap == 0 || i >= _.count || j >= _.count) {
            return;
        }
        let pi: usize = (_.head + i) % cap;
        let pj: usize = (_.head + j) % cap;
        let tmp: u8 = _.buf.items[pi];
        _.buf.items[pi] = _.buf.items[pj];
        _.buf.items[pj] = tmp;
    }

    /// In-place swap of two adjacent ranges `self[start..mid]` and `self[mid..limit]`.
    ///
    /// Mirrors Rust `VecDeque::<u8>::atbs_swap_ranges`.
    pub fn atbsSwapRanges(*_, start_in: usize, mid_in: usize, limit_in: usize) {
        let start: usize = start_in;
        let mid: usize = mid_in;
        let limit: usize = limit_in;
        if (start > mid || mid > limit || limit > _.count) {
            return;
        }
        while (true) {
            if (start == mid || mid == limit) {
                return;
            }
            let len0: usize = mid - start;
            let len1: usize = limit - mid;
            let min_len: usize = if (len0 < len1) { len0 } else { len1 };
            let i: usize = start;
            let j: usize = limit - min_len;
            while (j < limit) {
                _.swapLogical(i, j);
                i = i + 1;
                j = j + 1;
            }
            if (len0 < len1) {
                mid = start + len0;
                limit = limit - len0;
            } else {
                start = start + len1;
                mid = limit - len1;
            }
        }
    }

    /// Pops and returns the front byte, or `null` if empty.
    pub fn atbsPopFront(*_): u8? {
        if (_.count == 0 || _.buf.items.len == 0) {
            return null;
        }
        let byte: u8 = _.buf.items[_.head];
        _.head = (_.head + 1) % _.buf.items.len;
        _.count = _.count - 1;
        return byte;
    }

    /// Prepends `n` zero bytes to the front of the deque.
    pub fn atbsPrependNZeros(*_, alloc: std.mem.Allocator, n: usize): bool {
        let i: usize = 0;
        while (i < n) {
            if (!_.atbsPushFront(alloc, 0)) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Copies the logical contents of the deque into a contiguous `std.ArrayListUnmanaged(u8)`.
    ///
    /// Mirrors Rust `VecDeque::<u8>::atbs_to_bytes`.
    pub fn toBytes(alloc: std.mem.Allocator): std.ArrayListUnmanaged(u8)? {
        let out = std.ArrayListUnmanaged(u8).empty;
        if (_.count == 0) {
            return out;
        }
        out.resize(alloc, _.count) catch {
            return null;
        };
        let cap: usize = _.buf.items.len;
        let i: usize = 0;
        while (i < _.count) {
            out.items[i] = _.buf.items[(_.head + i) % cap];
            i = i + 1;
        }
        return out;
    }

    /// Reads and removes a 3-bit metadata varint from the front of the deque.
    ///
    /// Mirrors Rust `varint::try_read_varint_meta3_from_tstore`.
    pub fn tryReadVarintMeta3(*_, start: u8): usize? {
        let value: usize = (start & VARINT_META3_VALUE_MASK) as usize;
        if ((start & VARINT_META3_EXTENDER_BIT) != 0) {
            while (true) {
                if (next := _.atbsPopFront()) {
                    value = (value << 7) + ((next & VARINT_TRAIL_VALUE_MASK) as usize) + VARINT_META3_LATENT;
                    if ((next & VARINT_TRAIL_EXTENDER_BIT) == 0) {
                        break;
                    }
                } else {
                    return null;
                }
            }
        }
        return value;
    }
}

/// Heap-backed stack holding any number of `BranchMeta` items.
///
/// Mirrors Rust `zerotrie::builder::nonconst::store::NonConstLengthsStack`.
@cfg(FEATURE_ALLOC)
pub struct NonConstLengthsStack {
    /// Backing dynamic list of `BranchMeta`.
    data: std.ArrayListUnmanaged(BranchMeta),

    /// Creates an empty stack.
    pub static fn new(): NonConstLengthsStack {
        return NonConstLengthsStack {
            data: std.ArrayListUnmanaged(BranchMeta).empty,
        };
    }

    /// Releases heap memory owned by the stack.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
    }

    /// Returns `true` if the stack is empty.
    pub fn isEmpty(): bool {
        return _.data.items.len == 0;
    }

    /// Pushes `meta` onto the stack.
    pub fn push(*_, alloc: std.mem.Allocator, meta: BranchMeta): bool {
        _.data.append(alloc, meta) catch {
            return false;
        };
        return true;
    }

    /// Returns the top `BranchMeta`, or `BranchMeta.default()` if empty.
    pub fn peekOrDefault(): BranchMeta {
        if (_.data.items.len == 0) {
            return BranchMeta.default();
        }
        return _.data.items[_.data.items.len - 1];
    }

    /// Pops `count` items from the stack into a `ConstBranchMetaArray`.
    pub fn popMany(*_, count: usize): ConstBranchMetaArray {
        let result = ConstBranchMetaArray.newEmpty(256);
        let n: usize = _.data.items.len;
        let ix: usize = 0;
        while (ix < count && ix < n) {
            let pos: usize = n - ix - 1;
            let _ok = result.pushFront(_.data.items[pos]);
            ix = ix + 1;
        }
        if (count <= n) {
            _.data.shrinkRetainingCapacity(n - count);
        } else {
            _.data.shrinkRetainingCapacity(0);
        }
        return result;
    }
}

// ============================================================================
// Non-Const ZeroTrieBuilder (builder/nonconst/builder.rs)
// ============================================================================

/// Compares two `KeyValuePair` entries according to `options.case_sensitivity`
/// (tie-breaking on `value`).
///
/// Mirrors Rust `zerotrie::builder::nonconst::builder::cmp_keys_values`.
pub fn cmpKeysValues(options: ZeroTrieBuilderOptions, a: KeyValuePair, b: KeyValuePair): i8 {
    let key_cmp: i8 = if (options.case_sensitivity == CaseSensitivity.Sensitive) {
        cmpBytesLex(a.key, b.key)
    } else {
        cmpBytesIgnoreAsciiCase(a.key, b.key)
    };
    if (key_cmp != 0) {
        return key_cmp;
    }
    if (a.value < b.value) {
        return -1;
    }
    if (a.value > b.value) {
        return 1;
    }
    return 0;
}

/// Sorts a mutable slice of `KeyValuePair` in-place using `cmpKeysValues` (insertion/shell sort).
pub fn sortKeyValuePairs(options: ZeroTrieBuilderOptions, items: []KeyValuePair) {
    let n: usize = items.len;
    if (n <= 1) {
        return;
    }
    let gap: usize = n / 2;
    while (gap > 0) {
        let i: usize = gap;
        while (i < n) {
            let temp: KeyValuePair = items[i];
            let j: usize = i;
            while (j >= gap && cmpKeysValues(options, items[j - gap], temp) > 0) {
                items[j] = items[j - gap];
                j = j - gap;
            }
            items[j] = temp;
            i = i + 1;
        }
        gap = gap / 2;
    }
}

/// Outcome of a `ZeroTrieBuilder` build operation.
@cfg(FEATURE_ALLOC)
pub struct NonConstBuildResult {
    /// Resulting trie bytes (owned; caller must `deinit` if `ok == true`).
    pub bytes: std.ArrayListUnmanaged(u8),
    /// Build error if `ok == false`.
    pub err: ZeroTrieBuildError?,
    /// `true` if construction succeeded.
    pub ok: bool,
}

/// A full-featured heap-backed builder for all `ZeroTrie` variants.
///
/// Supports ASCII-only, binary spans, binary-search branches, PHF branches
/// (`N >= 16`) with in-place subtree reordering, extended capacity (`w > 3`),
/// and case-insensitive mixed-case validation.
///
/// Mirrors Rust `zerotrie::builder::nonconst::builder::ZeroTrieBuilder<VecDeque<u8>>`.
@cfg(FEATURE_ALLOC)
pub struct ZeroTrieBuilder {
    /// Front-prependable circular byte buffer.
    pub data: ByteRingDeque,
    /// Cache of solved perfect hash maps across branch nodes.
    pub phf_cache: PerfectByteHashMapCacheOwned,
    /// Builder configuration options.
    pub options: ZeroTrieBuilderOptions,

    /// Creates a new empty `ZeroTrieBuilder` with `options`.
    pub static fn new(options: ZeroTrieBuilderOptions): ZeroTrieBuilder {
        return ZeroTrieBuilder {
            data: ByteRingDeque.newEmpty(),
            phf_cache: PerfectByteHashMapCacheOwned.newEmpty(),
            options: options,
        };
    }

    /// Releases all heap memory owned by this builder.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        _.phf_cache.deinit(alloc);
    }

    /// Exports the built trie data as a contiguous `std.ArrayListUnmanaged(u8)`.
    pub fn toBytes(alloc: std.mem.Allocator): std.ArrayListUnmanaged(u8)? {
        return _.data.toBytes(alloc);
    }

    /// Prepends an ASCII byte or extends/creates a binary span node (`101xxxxx`).
    fn prependAscii(*_, alloc: std.mem.Allocator, ascii: u8): usize? {
        if (ascii <= 127) {
            if (!_.data.atbsPushFront(alloc, ascii)) {
                return null;
            }
            return 1;
        }
        if (_.options.ascii_mode == AsciiMode.BinarySpans) {
            if (old_front := _.data.atbsPopFront()) {
                let old_byte_len: usize = _.data.atbsLen() + 1;
                if ((old_front & 0b11100000) == 0b10100000) {
                    // Extend existing span node
                    if (old_span_size := _.data.tryReadVarintMeta3(old_front)) {
                        if (!_.data.atbsPushFront(alloc, ascii)) {
                            return null;
                        }
                        let varint_buf = writeVarintMeta3(old_span_size + 1);
                        if (!_.data.atbsExtendFront(alloc, varint_buf.asSlice())) {
                            return null;
                        }
                        _.data.atbsBitorAssign(0, 0b10100000);
                        let new_byte_len: usize = _.data.atbsLen();
                        return new_byte_len - old_byte_len;
                    }
                    return null;
                } else {
                    if (!_.data.atbsPushFront(alloc, old_front)) {
                        return null;
                    }
                }
            }
            // Create new 1-byte span node
            if (!_.data.atbsPushFront(alloc, ascii)) {
                return null;
            }
            if (!_.data.atbsPushFront(alloc, 0b10100001)) {
                return null;
            }
            return 2;
        }
        return null;
    }

    /// Prepends a value node (`100xxxxx` + 3-bit varint).
    fn prependValue(*_, alloc: std.mem.Allocator, value: usize): usize? {
        let varint_buf = writeVarintMeta3(value);
        if (!_.data.atbsExtendFront(alloc, varint_buf.asSlice())) {
            return null;
        }
        _.data.atbsBitorAssign(0, 0b10000000);
        return varint_buf.len();
    }

    /// Prepends a branch head node (`11xxxxxx` + 2-bit varint).
    fn prependBranch(*_, alloc: std.mem.Allocator, value: usize): usize? {
        let varint_buf = writeVarintMeta2(value);
        if (!_.data.atbsExtendFront(alloc, varint_buf.asSlice())) {
            return null;
        }
        _.data.atbsBitorAssign(0, 0b11000000);
        return varint_buf.len();
    }

    /// Prepends an arbitrary byte slice to the front of the trie buffer.
    fn prependSlice(*_, alloc: std.mem.Allocator, s: []const u8): usize? {
        if (!_.data.atbsExtendFront(alloc, s)) {
            return null;
        }
        return s.len;
    }

    /// Builds a trie from an unsorted slice of `KeyValuePair` by copying and sorting first.
    ///
    /// Mirrors Rust `ZeroTrieBuilder::from_bytes_iter`.
    pub static fn buildFromUnsorted(
        alloc: std.mem.Allocator,
        entries: []const KeyValuePair,
        options: ZeroTrieBuilderOptions,
    ): NonConstBuildResult {
        let sorted = std.ArrayListUnmanaged(KeyValuePair).empty;
        sorted.appendSlice(alloc, entries) catch {
            return NonConstBuildResult {
                bytes: std.ArrayListUnmanaged(u8).empty,
                err: ZeroTrieBuildError.CapacityExceeded,
                ok: false,
            };
        };
        sortKeyValuePairs(options, sorted.items);
        let res = ZeroTrieBuilder.buildFromSortedImpl(
            alloc,
            ByteSliceWithIndices.fromByteSlice(sorted.items),
            options,
        );
        sorted.deinit(alloc);
        return res;
    }

    /// Builds a trie from a sorted `ByteSliceWithIndices` (re-sorting if `IgnoreCase`).
    ///
    /// Mirrors Rust `ZeroTrieBuilder::from_sorted_tuple_slice`.
    pub static fn buildFromSorted(
        alloc: std.mem.Allocator,
        items: ByteSliceWithIndices,
        options: ZeroTrieBuilderOptions,
    ): NonConstBuildResult {
        if (options.case_sensitivity == CaseSensitivity.IgnoreCase) {
            return ZeroTrieBuilder.buildFromUnsorted(alloc, items.items, options);
        }
        return ZeroTrieBuilder.buildFromSortedImpl(alloc, items, options);
    }

    /// Internal builder driver assuming `items` are already sorted per `options`.
    static fn buildFromSortedImpl(
        alloc: std.mem.Allocator,
        items: ByteSliceWithIndices,
        options: ZeroTrieBuilderOptions,
    ): NonConstBuildResult {
        let builder = ZeroTrieBuilder.new(options);
        let err_opt: ZeroTrieBuildError? = builder.create(alloc, items);
        if (err := err_opt) {
            builder.deinit(alloc);
            return NonConstBuildResult {
                bytes: std.ArrayListUnmanaged(u8).empty,
                err: err,
                ok: false,
            };
        }
        let bytes_opt = builder.toBytes(alloc);
        builder.deinit(alloc);
        if (out := bytes_opt) {
            return NonConstBuildResult {
                bytes: out,
                err: null,
                ok: true,
            };
        }
        return NonConstBuildResult {
            bytes: std.ArrayListUnmanaged(u8).empty,
            err: ZeroTrieBuildError.CapacityExceeded,
            ok: false,
        };
    }

    /// Executes the full non-const backwards trie construction algorithm.
    ///
    /// Mirrors Rust `ZeroTrieBuilder::create`.
    pub fn create(*_, alloc: std.mem.Allocator, all_items: ByteSliceWithIndices): ZeroTrieBuildError? {
        let last_opt = all_items.last();
        let prefix_len: usize = 0;
        if (last_item := last_opt) {
            prefix_len = last_item.key.len;
        } else {
            return null;
        }

        let lengths_stack = NonConstLengthsStack.new();
        let i: usize = all_items.len() - 1;
        let j: usize = all_items.len();
        let current_len: usize = 0;

        while (true) {
            let item_i: KeyValuePair = all_items.getOrPanic(i);
            let item_j: KeyValuePair = all_items.getOrPanic(j - 1);

            if (item_i.key.len == prefix_len) {
                if (added := _.prependValue(alloc, item_i.value)) {
                    current_len = current_len + added;
                } else {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            }
            if (prefix_len == 0) {
                break;
            }

            prefix_len = prefix_len - 1;
            let new_i: usize = i;
            let new_j: usize = j;
            let ascii_i: u8 = item_i.key[prefix_len];
            let ascii_j: u8 = item_j.key[prefix_len];
            let key_ascii: u8 = ascii_i;

            while (new_i > 0) {
                let candidate: []const u8 = all_items.getOrPanic(new_i - 1).key;
                if (candidate.len < prefix_len) {
                    break;
                }
                if (prefixEqOrPanic(item_i.key, candidate, prefix_len)) {
                    new_i = new_i - 1;
                } else {
                    break;
                }
                if (candidate.len == prefix_len) {
                    break;
                }
                let cand_b: u8 = candidate[prefix_len];
                if (cand_b != ascii_i) {
                    ascii_i = cand_b;
                }
            }

            while (new_j < all_items.len()) {
                let candidate: []const u8 = all_items.getOrPanic(new_j).key;
                if (candidate.len < prefix_len) {
                    break;
                }
                if (prefixEqOrPanic(item_j.key, candidate, prefix_len)) {
                    new_j = new_j + 1;
                } else {
                    break;
                }
                if (candidate.len == prefix_len) {
                    break;
                }
                let cand_b: u8 = candidate[prefix_len];
                if (cand_b != ascii_j) {
                    ascii_j = cand_b;
                }
            }

            if (ascii_i == key_ascii && ascii_j == key_ascii) {
                if (key_ascii >= 128 && _.options.ascii_mode == AsciiMode.AsciiOnly) {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.NonAsciiError;
                }
                if (added := _.prependAscii(alloc, key_ascii)) {
                    current_len = current_len + added;
                } else {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
                if (_.options.case_sensitivity == CaseSensitivity.IgnoreCase && i == new_i + 2) {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.MixedCase;
                }
                i = new_i;
                continue;
            }

            if (ascii_j == key_ascii) {
                if (!lengths_stack.push(alloc, BranchMeta.new(key_ascii, current_len, current_len, 1))) {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            } else {
                let top: BranchMeta = lengths_stack.peekOrDefault();
                if (!lengths_stack.push(alloc, BranchMeta.new(
                    key_ascii,
                    current_len,
                    top.cumulative_length + current_len,
                    top.count + 1,
                ))) {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            }

            if (ascii_i != key_ascii) {
                j = i;
                i = i - 1;
                prefix_len = all_items.getOrPanic(i).key.len;
                current_len = 0;
                continue;
            }

            // Branch (first target reached): assemble branch metadata & table
            let top_meta: BranchMeta = lengths_stack.peekOrDefault();
            let total_length: usize = top_meta.cumulative_length;
            let total_count: usize = top_meta.count;
            let branch_metas = lengths_stack.popMany(total_count);
            let original_keys = branch_metas.mapToAsciiBytes();

            if (_.options.case_sensitivity == CaseSensitivity.IgnoreCase) {
                let seen_alpha: [26]bool = [false; 26];
                let keys_sl: []const u8 = original_keys.asSlice();
                let c_idx: usize = 0;
                while (c_idx < keys_sl.len) {
                    let ch: u8 = keys_sl[c_idx];
                    if (isAsciiAlphabetic(ch)) {
                        let alpha_i: usize = (toAsciiLowercase(ch) - 97) as usize;
                        if (seen_alpha[alpha_i]) {
                            lengths_stack.deinit(alloc);
                            return ZeroTrieBuildError.MixedCase;
                        }
                        seen_alpha[alpha_i] = true;
                    }
                    c_idx = c_idx + 1;
                }
            }

            let use_phf: bool = _.options.phf_mode == PhfMode.UsePhf;
            let opt_phf: PerfectByteHashMapFixed? = null;
            if (total_count > 15 && use_phf) {
                let phf_res = _.phf_cache.tryGetOrInsert(alloc, original_keys.asSlice());
                if (phf_fixed := phf_res) {
                    let phf_view = phf_fixed.asBorrowed();
                    // Reorder sub-tries in-place via bubble sort to match PHF key order
                    while (true) {
                        let l: usize = total_count - 1;
                        let changes: usize = 0;
                        let start: usize = 0;
                        while (l > 0) {
                            let a: BranchMeta = branch_metas.getOrPanic(l);
                            let b: BranchMeta = branch_metas.getOrPanic(l - 1);
                            let a_idx: usize = phf_view.findKeyPosition(a.ascii) orelse 0;
                            let b_idx: usize = phf_view.findKeyPosition(b.ascii) orelse 0;
                            if (a_idx > b_idx) {
                                _.data.atbsSwapRanges(
                                    start,
                                    start + a.local_length,
                                    start + a.local_length + b.local_length,
                                );
                                branch_metas.swap(l - 1, l);
                                start = start + b.local_length;
                                changes = changes + 1;
                            } else {
                                start = start + a.local_length;
                            }
                            l = l - 1;
                        }
                        if (changes == 0) {
                            break;
                        }
                    }
                    opt_phf = phf_fixed;
                } else {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CouldNotSolvePerfectHash;
                }
            }

            // Write out the offset table
            current_len = total_length;
            let w: usize = computeOffsetWidth(total_length);
            if (w > 3 && _.options.capacity_mode == CapacityMode.Normal) {
                lengths_stack.deinit(alloc);
                return ZeroTrieBuildError.CapacityExceeded;
            }

            let k: usize = 0;
            while (k <= w) {
                if (!_.data.atbsPrependNZeros(alloc, total_count - 1)) {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
                current_len = current_len + (total_count - 1);
                let l: usize = 0;
                let length_to_write: usize = 0;
                while (l < total_count) {
                    let meta_l: BranchMeta = branch_metas.getOrPanic(total_count - l - 1);
                    let adjusted_length: usize = length_to_write;
                    let m: usize = 0;
                    while (m < k) {
                        adjusted_length = adjusted_length >> 8;
                        m = m + 1;
                    }
                    if (l > 0) {
                        _.data.atbsBitorAssign(l - 1, (adjusted_length & 0xFF) as u8);
                    }
                    l = l + 1;
                    length_to_write = length_to_write + meta_l.local_length;
                }
                k = k + 1;
            }

            // Write out the lookup table and branch head node
            let branch_value: usize = (w << 8) + (total_count & 0xFF);
            if (phf_fixed := opt_phf) {
                let phf_bytes: []const u8 = phf_fixed.asBytes();
                if (!_.data.atbsExtendFront(alloc, phf_bytes)) {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
                if (branch_len := _.prependBranch(alloc, branch_value)) {
                    current_len = current_len + phf_bytes.len + branch_len;
                } else {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            } else {
                if (search_len := _.prependSlice(alloc, original_keys.asSlice())) {
                    if (branch_len := _.prependBranch(alloc, branch_value)) {
                        current_len = current_len + search_len + branch_len;
                    } else {
                        lengths_stack.deinit(alloc);
                        return ZeroTrieBuildError.CapacityExceeded;
                    }
                } else {
                    lengths_stack.deinit(alloc);
                    return ZeroTrieBuildError.CapacityExceeded;
                }
            }

            i = new_i;
            j = new_j;
        }

        lengths_stack.deinit(alloc);
        return null;
    }
}

// ============================================================================
// LiteMap Adapter (builder/litemap.rs)
// ============================================================================

/// Lightweight sorted-slice map of `(key: []const u8, value: usize)` mirroring
/// ICU4X `litemap::LiteMap<&[u8], usize>` for zero-dependency interoperability.
@cfg(FEATURE_LITEMAP)
pub struct LiteMap {
    /// Sorted list of `(key, value)` entries.
    entries: std.ArrayListUnmanaged(KeyValuePair),

    /// Creates a new empty `LiteMap`.
    pub static fn newVec(): LiteMap {
        return LiteMap {
            entries: std.ArrayListUnmanaged(KeyValuePair).empty,
        };
    }

    /// Releases heap memory owned by this `LiteMap`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    /// Returns the number of entries in the map.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if the map is empty.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Returns the underlying sorted slice of `KeyValuePair`.
    pub fn asSlice(): []const KeyValuePair {
        return _.entries.items;
    }

    /// Converts the map to a `ByteSliceWithIndices` for trie construction.
    pub fn asByteSliceWithIndices(): ByteSliceWithIndices {
        return ByteSliceWithIndices.fromByteSlice(_.entries.items);
    }

    /// Looks up `key` via binary search, returning its value or `null`.
    pub fn get(key: []const u8): usize? {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            let mid: usize = lo + ((hi - lo) >> 1);
            let cmp: i8 = cmpBytesLex(_.entries.items[mid].key, key);
            if (cmp == 0) {
                return _.entries.items[mid].value;
            }
            if (cmp < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Inserts `(key, value)` maintaining sorted key order; returns the previous value if overwritten.
    pub fn insert(*_, alloc: std.mem.Allocator, key: []const u8, value: usize): usize? {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            let mid: usize = lo + ((hi - lo) >> 1);
            let cmp: i8 = cmpBytesLex(_.entries.items[mid].key, key);
            if (cmp == 0) {
                let prev: usize = _.entries.items[mid].value;
                _.entries.items[mid].value = value;
                return prev;
            }
            if (cmp < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        _.entries.insert(alloc, lo, KeyValuePair.new(key, value)) catch {
            return null;
        };
        return null;
    }
}

// ============================================================================
// 2D Dense-Sparse ASCII Trie (dense.rs & builder/dense.rs)
// ============================================================================

/// Element type for the dense offset matrix (`u16::MAX = 65535` is the absent sentinel).
/// Mirrors Rust `zerotrie::dense::DenseType`.
@cfg(FEATURE_DENSE)
pub const DENSE_SENTINEL: u16 = 65535;

/// Borrowed 2-dimensional ASCII dense-sparse trie.
///
/// Mirrors Rust `zerotrie::dense::ZeroAsciiDenseSparse2dTrieBorrowed<'a>`.
@cfg(FEATURE_DENSE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroAsciiDenseSparse2dTrieBorrowed {
    /// Primary `ZeroTrieSimpleAscii` bytes storing sparse entries + dense row metadata.
    pub primary: []const u8,
    /// Secondary `ZeroTrieSimpleAscii` bytes mapping suffixes to column indices.
    pub suffixes: []const u8,
    /// Flattened `row_count * suffix_count` dense offset matrix (`DENSE_SENTINEL` = absent).
    pub dense: []const u16,
    /// Number of columns in the dense matrix.
    pub suffix_count: u16,
    /// Delimiter byte separating prefix and suffix in `primary`.
    pub delimiter: u8,

    /// Queries the 2D data structure for `(prefix, suffix)`.
    ///
    /// Mirrors Rust `ZeroAsciiDenseSparse2dTrieBorrowed::get`.
    pub fn get(prefix: []const u8, suffix: []const u8): usize? {
        let cursor = ZeroTrieSimpleAsciiCursor.fromBytes(_.primary);
        let i: usize = 0;
        while (i < prefix.len) {
            if (cursor.isEmpty()) {
                return null;
            }
            cursor.step(prefix[i]);
            i = i + 1;
        }
        let row_index_opt: usize? = cursor.takeValue();
        cursor.step(_.delimiter);
        let row_value_offset_opt: usize? = cursor.takeValue();

        // Check for a sparse entry first
        let j: usize = 0;
        while (j < suffix.len) {
            if (cursor.isEmpty()) {
                break;
            }
            cursor.step(suffix[j]);
            j = j + 1;
        }
        if (sparse_val := cursor.takeValue()) {
            return sparse_val;
        }

        let row_index: usize = row_index_opt orelse return null;
        let row_value_offset: usize = row_value_offset_opt orelse return null;
        let col_index: usize = getSimpleAscii(_.suffixes, suffix) orelse return null;
        let cols: usize = _.suffix_count as usize;
        let matrix_idx: usize = row_index * cols + col_index;
        if (matrix_idx >= _.dense.len) {
            return null;
        }
        let offset: u16 = _.dense[matrix_idx];
        if (offset == DENSE_SENTINEL) {
            return null;
        }
        return (offset as usize) + row_value_offset;
    }
}

/// Owned 2-dimensional ASCII dense-sparse trie.
///
/// Mirrors Rust `zerotrie::dense::ZeroAsciiDenseSparse2dTrieOwned`.
@cfg(FEATURE_DENSE)
pub struct ZeroAsciiDenseSparse2dTrieOwned {
    /// Primary `ZeroTrieSimpleAscii` byte storage.
    pub primary: std.ArrayListUnmanaged(u8),
    /// Suffixes `ZeroTrieSimpleAscii` byte storage.
    pub suffixes: std.ArrayListUnmanaged(u8),
    /// Flattened dense offset matrix.
    pub dense: std.ArrayListUnmanaged(u16),
    /// Number of columns in the dense matrix.
    pub suffix_count: u16,
    /// Delimiter byte.
    pub delimiter: u8,

    /// Releases all heap memory owned by this 2D trie.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.primary.deinit(alloc);
        _.suffixes.deinit(alloc);
        _.dense.deinit(alloc);
    }

    /// Borrows the structure for querying.
    /// Mirrors Rust `ZeroAsciiDenseSparse2dTrieOwned::as_borrowed`.
    pub fn asBorrowed(): ZeroAsciiDenseSparse2dTrieBorrowed {
        return ZeroAsciiDenseSparse2dTrieBorrowed {
            primary: _.primary.items,
            suffixes: _.suffixes.items,
            dense: _.dense.items,
            suffix_count: _.suffix_count,
            delimiter: _.delimiter,
        };
    }

    /// Queries `(prefix, suffix)` directly on the owned 2D trie.
    pub fn get(prefix: []const u8, suffix: []const u8): usize? {
        return _.asBorrowed().get(prefix, suffix);
    }
}

/// A 2D `(prefix, suffix, value)` input entry for `DenseSparse2dBuilder`.
@cfg(FEATURE_DENSE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Dense2dEntry {
    /// First-level prefix key (must not contain `delimiter`).
    pub prefix: []const u8,
    /// Second-level suffix key (must not contain `delimiter`).
    pub suffix: []const u8,
    /// Associated unsigned integer value.
    pub value: usize,
}

/// Finds the optimal sliding window base offset of width `DENSE_SENTINEL` (65535)
/// maximizing the number of values fitting inside a dense row.
///
/// Mirrors Rust `DenseSparse2dAsciiWithFixedDelimiterBuilder::find_window`.
@cfg(FEATURE_DENSE)
pub fn findDenseRowWindow(alloc: std.mem.Allocator, values: []const usize): usize {
    if (values.len == 0) {
        return 0;
    }
    let sorted = std.ArrayListUnmanaged(usize).empty;
    sorted.appendSlice(alloc, values) catch {
        return values[0];
    };
    // Shell sort ascending
    let n: usize = sorted.items.len;
    let gap: usize = n / 2;
    while (gap > 0) {
        let i: usize = gap;
        while (i < n) {
            let tmp: usize = sorted.items[i];
            let j: usize = i;
            while (j >= gap && sorted.items[j - gap] > tmp) {
                sorted.items[j] = sorted.items[j - gap];
                j = j - gap;
            }
            sorted.items[j] = tmp;
            i = i + 1;
        }
        gap = gap / 2;
    }

    let row_width: usize = DENSE_SENTINEL as usize;
    let bot: usize = 0;
    let best: usize = 0;
    let best_index: usize = 0;
    let top: usize = 0;
    while (top < n) {
        while (bot < top) {
            if (sorted.items[top] - sorted.items[bot] >= row_width) {
                bot = bot + 1;
            } else {
                break;
            }
        }
        if (top - bot + 1 > best) {
            best = top - bot + 1;
            best_index = bot;
        }
        top = top + 1;
    }
    let result: usize = sorted.items[best_index];
    sorted.deinit(alloc);
    return result;
}

/// Checks whether a byte slice contains `delimiter`.
@cfg(FEATURE_DENSE)
pub fn containsDelimiter(s: []const u8, delimiter: u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == delimiter) {
            return true;
        }
        i = i + 1;
    }
    return false;
}
