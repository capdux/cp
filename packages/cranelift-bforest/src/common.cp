// Core constants, node references, packed node handles, comparators, range bounds,
// and slice shifting utilities for `cranelift-bforest`.
// Ported 1:1 from `cranelift-bforest@0.138.1/src/lib.rs`.

const std = @import("std");

/// The maximum branching factor of an inner node in a B+-tree.
/// The minimum number of outgoing edges is `INNER_SIZE / 2` (= 4).
pub const INNER_SIZE: usize = 8;

/// Maximum number of keys in an inner node (`INNER_SIZE - 1` = 7).
pub const INNER_KEYS: usize = INNER_SIZE - 1;

/// Maximum number of key-value pairs in a `Map` leaf node (`INNER_SIZE - 1` = 7).
pub const MAP_LEAF_SIZE: usize = INNER_SIZE - 1;

/// Maximum number of keys in a `Set` leaf node (`2 * INNER_SIZE - 1` = 15).
pub const SET_LEAF_SIZE: usize = 2 * INNER_SIZE - 1;

/// Worst-case path length from root to leaf in a tree with up to `2^32` entries
/// given minimum branching factor `INNER_SIZE / 2` (= 4).
pub const MAX_PATH: usize = 16;

/// Reserved sentinel bit pattern (`u32::MAX`) representing `None` in `PackedNode`.
pub const NODE_RESERVED_BITS: u32 = 0xFFFF_FFFF;

/// A 32-bit reference to a B+-tree node inside a `NodePool`.
/// Mirrors Rust `cranelift_bforest::Node`.
pub struct Node {
    /// Underlying 32-bit node index (or `NODE_RESERVED_BITS` sentinel).
    pub raw: u32,

    /// Construct a `Node` from a `usize` index.
    pub static fn new(idx: usize): Node {
        std.debug.assert(idx < @as(usize, @intCast(NODE_RESERVED_BITS)));
        return Node { raw: @as(u32, @intCast(idx)) };
    }

    /// Construct a `Node` from a `u32` index.
    pub static fn fromU32(x: u32): Node {
        std.debug.assert(x < NODE_RESERVED_BITS);
        return Node { raw: x };
    }

    /// Construct the reserved sentinel `Node`.
    pub static fn reservedValue(): Node {
        return Node { raw: NODE_RESERVED_BITS };
    }

    /// Return `true` if this `Node` is the reserved sentinel.
    pub fn isReservedValue(): bool {
        return _.raw == NODE_RESERVED_BITS;
    }

    /// Return the `usize` index of this node.
    pub fn index(): usize {
        return @as(usize, @intCast(_.raw));
    }

    /// Return the `u32` index of this node.
    pub fn asU32(): u32 {
        return _.raw;
    }

    /// Equality comparison between two `Node` handles.
    pub fn eql(other: Node): bool {
        return _.raw == other.raw;
    }
}

/// Compact 32-bit optional `Node` using `NODE_RESERVED_BITS` to represent `None`.
/// Keeps empty `Map` and `Set` handles at a 4-byte footprint.
pub struct PackedNode {
    pub inner: Node,

    /// Construct an empty (`None`) `PackedNode`.
    pub static fn none(): PackedNode {
        return PackedNode { inner: Node.reservedValue() };
    }

    /// Construct a populated (`Some(n)`) `PackedNode`.
    pub static fn some(n: Node): PackedNode {
        std.debug.assert(!n.isReservedValue());
        return PackedNode { inner: n };
    }

    /// Convert an optional `Node?` into a `PackedNode`.
    pub static fn fromOption(opt: Node?): PackedNode {
        if (n := opt) {
            return PackedNode.some(n);
        }
        return PackedNode.none();
    }

    /// Return `true` if this `PackedNode` is `None`.
    pub fn isNone(): bool {
        return _.inner.isReservedValue();
    }

    /// Return `true` if this `PackedNode` is `Some`.
    pub fn isSome(): bool {
        return !_.inner.isReservedValue();
    }

    /// Expand into a normal optional `Node?`.
    pub fn expand(): Node? {
        if (_.isNone()) {
            return null;
        }
        return _.inner;
    }

    /// Take the contained `Node?`, leaving `None` in its place.
    pub fn take(*_): Node? {
        const prev = _.expand();
        _.inner = Node.reservedValue();
        return prev;
    }
}

/// Empty marker type used as the value payload in B+-trees representing `Set`s.
/// Mirrors Rust `cranelift_bforest::SetValue`.
pub struct SetValue {
    pub unit: u8,

    /// Construct a `SetValue`.
    pub static fn new(): SetValue {
        return SetValue { unit: 0 };
    }
}

/// Result of binary-searching a sorted key slice with a comparator.
/// Mirrors Rust `Result<usize, usize>` from `Comparator::search`.
pub struct SearchResult {
    /// `true` if an exact key match was found at `idx`; `false` if `idx` is the insertion index.
    pub found: bool,
    /// Index of the matching key or sorted insertion point.
    pub idx: usize,
}

/// A `(key, value)` pair yielded by `Map` iterators and cursors.
pub fn KeyValue(comptime K: type, comptime V: type): type {
    return struct {
        pub key: K,
        pub value: V,
    };
}

/// Discriminant for range endpoints (`Bound`).
pub enum BoundKind: u8 {
    /// Unbounded endpoint (`..`).
    Unbounded = 0,
    /// Inclusive endpoint (`Included(k)`).
    Included = 1,
    /// Exclusive endpoint (`Excluded(k)`).
    Excluded = 2,
}

/// A range endpoint for `Map.range`, mirroring Rust `core::ops::Bound<K>`.
pub fn Bound(comptime K: type): type {
    return struct {
        const Self = @This();

        pub kind: BoundKind,
        pub key: K,

        /// Construct an unbounded endpoint.
        pub static fn unbounded(): Self {
            return Self {
                kind: BoundKind.Unbounded,
                key: undefined,
            };
        }

        /// Construct an inclusive endpoint `Included(k)`.
        pub static fn included(k: K): Self {
            return Self {
                kind: BoundKind.Included,
                key: k,
            };
        }

        /// Construct an exclusive endpoint `Excluded(k)`.
        pub static fn excluded(k: K): Self {
            return Self {
                kind: BoundKind.Excluded,
                key: k,
            };
        }
    };
}

/// Default context-free comparator for any primitive ordered key type `K` (e.g. `u32`, `i64`, `usize`).
///
/// Mirrors Rust `impl<K: Copy + Ord> Comparator<K> for ()`.
/// Custom comparators only need to provide `pub fn cmp(a: K, b: K): std.math.Order`
/// (and optionally `pub fn search(k: K, s: []const K): SearchResult`).
pub fn DefaultComparator(comptime K: type): type {
    return struct {
        const Self = @This();

        /// Construct a `DefaultComparator(K)`.
        pub static fn new(): Self {
            return Self {};
        }

        /// Compare keys `a` and `b` using standard total ordering.
        pub fn cmp(a: K, b: K): std.math.Order {
            return std.math.order(a, b);
        }

        /// Binary search for `k` in a sorted slice `s`.
        pub fn search(k: K, s: []const K): SearchResult {
            return binarySearchWith(K, Self, _, k, s);
        }
    };
}

/// Generic binary search helper for any comparator `C` exposing `cmp(a: K, b: K): std.math.Order`.
pub fn binarySearchWith(
    comptime K: type,
    comptime C: type,
    comp: *const C,
    k: K,
    s: []const K,
): SearchResult {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = comp.cmp(s[mid], k);
        if (ord == std.math.Order.lt) {
            lo = mid + 1;
        } else if (ord == std.math.Order.gt) {
            hi = mid;
        } else {
            return SearchResult { found: true, idx: mid };
        }
    }
    return SearchResult { found: false, idx: lo };
}

/// Insert `x` into `s` at position `pos`, shifting elements right and dropping the last element.
/// Mirrors `cranelift_bforest::slice_insert`.
pub fn sliceInsert(comptime T: type, s: []T, pos: usize, x: T) {
    let j: usize = s.len;
    while (j > pos + 1) {
        j -= 1;
        s[j] = s[j - 1];
    }
    s[pos] = x;
}

/// Shift elements in `s` to the left by `n` positions.
/// Mirrors `cranelift_bforest::slice_shift`.
pub fn sliceShift(comptime T: type, s: []T, n: usize) {
    let j: usize = 0;
    while (j + n < s.len) {
        s[j] = s[j + n];
        j += 1;
    }
}
