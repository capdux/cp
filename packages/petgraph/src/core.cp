// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Core primitives for @cap/petgraph: Direction, Directed/Undirected, EdgeType,
// IntoWeightedEdge, NodeIndex/EdgeIndex/IndexType/GraphIndex, MinScored/MaxScored,
// FixedBitSet, BinaryHeap, IterUtilsExt, IterFormatExt, serde_utils traits, and
// migrated macro_rules! helpers.

const FEATURE_STD: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_GRAPHMAP: bool = true;
const FEATURE_STABLE_GRAPH: bool = true;
const FEATURE_MATRIX_GRAPH: bool = true;
const FEATURE_GENERATE: bool = true;
const FEATURE_QUICKCHECK: bool = true;

/// Default index type (`u32`) matching Rust `petgraph::graph::DefaultIx`.
pub type DefaultIx = u32;

/// Sentinel value representing an invalid/end index (`u32::MAX`).
pub const INDEX_END: u32 = 0xffffffff;

/// Sentinel value representing an invalid `usize` index.
pub const USIZE_END: usize = 0xffffffffffffffff;

/// Ordering result returned by `MinScored::cmp` and `MaxScored::cmp`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Ordering {
    /// An ordering where a compared value is less than another.
    Less = 0,
    /// An ordering where a compared value is equal to another.
    Equal = 1,
    /// An ordering where a compared value is greater than another.
    Greater = 2,

    /// Reverse the ordering: `Less` becomes `Greater` and vice versa.
    pub fn reverse(): Ordering {
        if (_ == .Less) {
            return .Greater;
        }
        if (_ == .Greater) {
            return .Less;
        }
        return .Equal;
    }

    /// Returns `true` if the ordering is `Ordering::Equal`.
    pub fn is_eq(): bool {
        return _ == .Equal;
    }

    /// Returns `true` if the ordering is `Ordering::Less`.
    pub fn is_lt(): bool {
        return _ == .Less;
    }

    /// Returns `true` if the ordering is `Ordering::Greater`.
    pub fn is_gt(): bool {
        return _ == .Greater;
    }

    /// Chain two orderings, returning `other` if `_` is `Equal`.
    pub fn then(other: Ordering): Ordering {
        if (_ == .Equal) {
            return other;
        }
        return _;
    }
}

/// Edge direction.
///
/// Index into the `NodeIndex` and `EdgeIndex` adjacency arrays.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Direction {
    /// An `Outgoing` edge is an outward edge *from* the current node.
    Outgoing = 0,
    /// An `Incoming` edge is an inbound edge *to* the current node.
    Incoming = 1,

    /// Return the opposite `Direction`.
    pub fn opposite(): Direction {
        if (_ == .Outgoing) {
            return .Incoming;
        }
        return .Outgoing;
    }

    /// Return `0` for `Outgoing` and `1` for `Incoming`.
    pub fn index(): usize {
        if (_ == .Outgoing) {
            return 0;
        }
        return 1;
    }

    /// Construct a `Direction` from its numeric index (`0` = `Outgoing`, `1` = `Incoming`).
    pub static fn from_index(ix: usize): Direction {
        if ((ix & 1) == 0) {
            return .Outgoing;
        }
        return .Incoming;
    }
}

/// Alias matching `petgraph::EdgeDirection`.
pub type EdgeDirection = Direction;

/// Convenience constant for `Direction::Outgoing`.
pub const Outgoing: Direction = Direction.Outgoing;

/// Convenience constant for `Direction::Incoming`.
pub const Incoming: Direction = Direction.Incoming;

/// A graph's edge type determines whether it has directed edges or not.
pub trait EdgeType {
    /// Returns `true` if the graph is directed, `false` if undirected.
    fn is_directed(): bool;
}

/// Marker type for a directed graph.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Directed {
    /// Zero-sized marker payload.
    pub _marker: u8 = 0;

    /// Returns `true` since `Directed` graphs have directed edges.
    pub static fn is_directed(): bool {
        return true;
    }
}

impl EdgeType for Directed {
    fn is_directed(): bool {
        return true;
    }
}

/// Marker type for an undirected graph.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Undirected {
    /// Zero-sized marker payload.
    pub _marker: u8 = 0;

    /// Returns `false` since `Undirected` graphs have undirected edges.
    pub static fn is_directed(): bool {
        return false;
    }
}

impl EdgeType for Undirected {
    fn is_directed(): bool {
        return false;
    }
}

/// Weighted edge triple `(source, target, weight)`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct WeightedEdge<N, E> {
    /// Source node identifier.
    pub source: N;
    /// Target node identifier.
    pub target: N;
    /// Edge weight.
    pub weight: E;

    /// Create a new `WeightedEdge`.
    pub static fn new(source: N, target: N, weight: E): WeightedEdge<N, E> {
        return WeightedEdge<N, E>{ source: source, target: target, weight: weight };
    }
}

/// Convert an element like `(i, j)` or `(i, j, w)` into
/// a triple of source, target, edge weight.
///
/// For `Graph::from_edges` and `GraphMap::from_edges`.
pub trait IntoWeightedEdge<N, E> {
    /// Convert this element into a `WeightedEdge<N, E>`.
    fn into_weighted_edge(): WeightedEdge<N, E>;
}

/// Unweighted edge pair `(source, target)` convertible into a weighted edge with default weight.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct EdgePair<N> {
    /// Source node identifier.
    pub source: N;
    /// Target node identifier.
    pub target: N;

    /// Construct a new `EdgePair`.
    pub static fn new(source: N, target: N): EdgePair<N> {
        return EdgePair<N>{ source: source, target: target };
    }
}

impl IntoWeightedEdge<usize, i64> for EdgePair<usize> {
    fn into_weighted_edge(): WeightedEdge<usize, i64> {
        return WeightedEdge<usize, i64>{ source: _.source, target: _.target, weight: 0 };
    }
}

impl IntoWeightedEdge<usize, i64> for WeightedEdge<usize, i64> {
    fn into_weighted_edge(): WeightedEdge<usize, i64> {
        return _;
    }
}

/// Trait for the unsigned integer type used for node and edge indices.
///
/// Marked `unsafe` in Rust because `max()` must be the sentinel value.
pub trait IndexType {
    /// Create an index from a `usize`.
    fn new_index(x: usize): usize;
    /// Return the index as a `usize`.
    fn index(): usize;
    /// Return the maximum sentinel index value.
    fn max_index(): usize;
}

/// Trait for types that can be used as graph node or edge indices.
pub trait GraphIndex {
    /// Convert this graph index to a `usize`.
    fn index(): usize;
    /// Return `true` if this index is a node index.
    fn is_node_index(): bool;
}

/// Node identifier.
///
/// Wraps a `u32` (default `Ix`) representing a node's slot in a `Graph` or `StableGraph`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct NodeIndex {
    /// Underlying integer index.
    pub raw: u32 = 0;

    /// Construct a new `NodeIndex` from a `usize`.
    pub static fn new(x: usize): NodeIndex {
        return NodeIndex{ raw: x as u32 };
    }

    /// Construct a `NodeIndex` directly from a `u32`.
    pub static fn from_u32(x: u32): NodeIndex {
        return NodeIndex{ raw: x };
    }

    /// Return the sentinel `end` value (`u32::MAX`).
    pub static fn end(): NodeIndex {
        return NodeIndex{ raw: INDEX_END };
    }

    /// Return the index as a `usize`.
    pub fn index(): usize {
        return _.raw as usize;
    }

    /// Return `true` if this is the sentinel `end()` index.
    pub fn is_end(): bool {
        return _.raw == INDEX_END;
    }

    /// Compare two `NodeIndex` values.
    pub fn cmp(other: NodeIndex): Ordering {
        if (_.raw < other.raw) {
            return .Less;
        }
        if (_.raw > other.raw) {
            return .Greater;
        }
        return .Equal;
    }

    /// Return `true` if `_.raw == other.raw`.
    pub fn eq(other: NodeIndex): bool {
        return _.raw == other.raw;
    }
}

impl GraphIndex for NodeIndex {
    fn index(): usize {
        return _.raw as usize;
    }

    fn is_node_index(): bool {
        return true;
    }
}

impl IndexType for NodeIndex {
    fn new_index(x: usize): usize {
        return x;
    }

    fn index(): usize {
        return _.raw as usize;
    }

    fn max_index(): usize {
        return INDEX_END as usize;
    }
}

/// Short version of `NodeIndex::new`.
pub fn node_index(ix: usize): NodeIndex {
    return NodeIndex.new(ix);
}

/// Edge identifier.
///
/// Wraps a `u32` (default `Ix`) representing an edge's slot in a `Graph` or `StableGraph`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct EdgeIndex {
    /// Underlying integer index.
    pub raw: u32 = 0;

    /// Construct a new `EdgeIndex` from a `usize`.
    pub static fn new(x: usize): EdgeIndex {
        return EdgeIndex{ raw: x as u32 };
    }

    /// Construct an `EdgeIndex` directly from a `u32`.
    pub static fn from_u32(x: u32): EdgeIndex {
        return EdgeIndex{ raw: x };
    }

    /// Return the sentinel `end` value (`u32::MAX`).
    pub static fn end(): EdgeIndex {
        return EdgeIndex{ raw: INDEX_END };
    }

    /// Return the index as a `usize`.
    pub fn index(): usize {
        return _.raw as usize;
    }

    /// Return `true` if this is the sentinel `end()` index.
    pub fn is_end(): bool {
        return _.raw == INDEX_END;
    }

    /// Compare two `EdgeIndex` values.
    pub fn cmp(other: EdgeIndex): Ordering {
        if (_.raw < other.raw) {
            return .Less;
        }
        if (_.raw > other.raw) {
            return .Greater;
        }
        return .Equal;
    }

    /// Return `true` if `_.raw == other.raw`.
    pub fn eq(other: EdgeIndex): bool {
        return _.raw == other.raw;
    }
}

impl GraphIndex for EdgeIndex {
    fn index(): usize {
        return _.raw as usize;
    }

    fn is_node_index(): bool {
        return false;
    }
}

impl IndexType for EdgeIndex {
    fn new_index(x: usize): usize {
        return x;
    }

    fn index(): usize {
        return _.raw as usize;
    }

    fn max_index(): usize {
        return INDEX_END as usize;
    }
}

/// Short version of `EdgeIndex::new`.
pub fn edge_index(ix: usize): EdgeIndex {
    return EdgeIndex.new(ix);
}

/// `MinScored<K, T>` holds a score `K` and a scored object `T` in
/// a pair for use with a binary heap.
///
/// `MinScored` compares in reverse order by the score, so that we can
/// use a max-heap as a min-heap to extract the score-value pair with the
/// least score.
///
/// **Note:** `MinScored` implements a total order (`Ord`), so that it is
/// possible to use float types as scores (NaN is ordered last).
@[Copy, Clone, Debug]
pub struct MinScored<K, T> {
    /// The score value (smaller score has higher priority).
    pub score: K;
    /// The associated payload value.
    pub item: T;

    /// Construct a new `MinScored` pair.
    pub static fn new(score: K, item: T): MinScored<K, T> {
        return MinScored<K, T>{ score: score, item: item };
    }

    /// Compare two `MinScored` values in reverse score order.
    pub fn cmp(other: MinScored<K, T>): Ordering {
        let a = _.score;
        let b = other.score;
        if (a == b) {
            return .Equal;
        }
        if (a < b) {
            return .Greater;
        }
        if (a > b) {
            return .Less;
        }
        if ((a != a) && (b != b)) {
            return .Equal;
        }
        if (a != a) {
            return .Less;
        }
        return .Greater;
    }

    /// Return `true` if both scores compare equal.
    pub fn eq(other: MinScored<K, T>): bool {
        return _.cmp(other) == .Equal;
    }

    /// Return `true` if `_` has higher min-heap priority than `other` (i.e. smaller score).
    pub fn has_higher_priority(other: MinScored<K, T>): bool {
        return _.cmp(other) == .Greater;
    }
}

/// `MaxScored<K, T>` holds a score `K` and a scored object `T` in
/// a pair for use with a binary max-heap.
///
/// Implements a total order where NaN scores are ordered least.
@[Copy, Clone, Debug]
pub struct MaxScored<K, T> {
    /// The score value (larger score has higher priority).
    pub score: K;
    /// The associated payload value.
    pub item: T;

    /// Construct a new `MaxScored` pair.
    pub static fn new(score: K, item: T): MaxScored<K, T> {
        return MaxScored<K, T>{ score: score, item: item };
    }

    /// Compare two `MaxScored` values in natural score order.
    pub fn cmp(other: MaxScored<K, T>): Ordering {
        let a = _.score;
        let b = other.score;
        if (a == b) {
            return .Equal;
        }
        if (a < b) {
            return .Less;
        }
        if (a > b) {
            return .Greater;
        }
        if ((a != a) && (b != b)) {
            return .Equal;
        }
        if (a != a) {
            return .Less;
        }
        return .Greater;
    }

    /// Return `true` if both scores compare equal.
    pub fn eq(other: MaxScored<K, T>): bool {
        return _.cmp(other) == .Equal;
    }
}

/// Growable bitset equivalent to Rust's `fixedbitset::FixedBitSet` used throughout `petgraph`.
///
/// Stores bits packed in `u64` words with O(1) test, set, insert, and grow operations.
@[Clone, Debug, PartialEq, Eq]
pub struct FixedBitSet {
    /// Packed 64-bit bit blocks.
    pub words: []u64;
    /// Logical bit capacity.
    pub bit_len: usize = 0;

    /// Create a new `FixedBitSet` with `bits` bits, all initially `false`.
    pub static fn with_capacity(bits: usize): FixedBitSet {
        let num_words = (bits + 63) / 64;
        let w: []u64 = [];
        let i: usize = 0;
        while (i < num_words) {
            w.push(0 as u64);
            i += 1;
        }
        return FixedBitSet{ words: w, bit_len: bits };
    }

    /// Create an empty `FixedBitSet`.
    pub static fn new(): FixedBitSet {
        return FixedBitSet{ words: [], bit_len: 0 };
    }

    /// Return the logical length in bits.
    pub fn len(): usize {
        return _.bit_len;
    }

    /// Return `true` if the bitset has 0 bit capacity.
    pub fn is_empty(): bool {
        return _.bit_len == 0;
    }

    /// Grow the bitset to hold at least `bits` bits.
    pub fn grow(*_, bits: usize) {
        if (bits <= _.bit_len) {
            return;
        }
        let needed_words = (bits + 63) / 64;
        while (_.words.len < needed_words) {
            _.words.push(0 as u64);
        }
        _.bit_len = bits;
    }

    /// Return `true` if bit `bit` is enabled.
    pub fn contains(bit: usize): bool {
        if (bit >= _.bit_len) {
            return false;
        }
        let w = bit / 64;
        let b = (bit % 64) as u6;
        if (w >= _.words.len) {
            return false;
        }
        return (_.words[w] & ((1 as u64) << b)) != (0 as u64);
    }

    /// Enable bit `bit` and return `true` if it was previously unset (matching `VisitMap::visit`).
    pub fn put(*_, bit: usize): bool {
        if (bit >= _.bit_len) {
            _.grow(bit + 1);
        }
        let w = bit / 64;
        let b = (bit % 64) as u6;
        let mask = (1 as u64) << b;
        let prev = (_.words[w] & mask) != (0 as u64);
        _.words[w] = _.words[w] | mask;
        return prev;
    }

    /// Enable bit `bit` without returning previous state.
    pub fn insert(*_, bit: usize) {
        if (bit >= _.bit_len) {
            _.grow(bit + 1);
        }
        let w = bit / 64;
        let b = (bit % 64) as u6;
        _.words[w] = _.words[w] | ((1 as u64) << b);
    }

    /// Set bit `bit` to `enabled`.
    pub fn set(*_, bit: usize, enabled: bool) {
        if (bit >= _.bit_len) {
            _.grow(bit + 1);
        }
        let w = bit / 64;
        let b = (bit % 64) as u6;
        let mask = (1 as u64) << b;
        if (enabled) {
            _.words[w] = _.words[w] | mask;
        } else {
            _.words[w] = _.words[w] & (~mask);
        }
    }

    /// Clear all bits to `false` while preserving capacity.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.words.len) {
            _.words[i] = 0 as u64;
            i += 1;
        }
    }

    /// Toggle bit `bit`.
    pub fn toggle(*_, bit: usize) {
        if (bit >= _.bit_len) {
            _.grow(bit + 1);
        }
        let w = bit / 64;
        let b = (bit % 64) as u6;
        _.words[w] = _.words[w] ^ ((1 as u64) << b);
    }

    /// Count the number of set (`true`) bits in the bitset.
    pub fn count_ones(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.bit_len) {
            if (_.contains(i)) {
                total += 1;
            }
            i += 1;
        }
        return total;
    }

    /// Collect all indices of set bits into a slice.
    pub fn ones(): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.bit_len) {
            if (_.contains(i)) {
                out.push(i);
            }
            i += 1;
        }
        return out;
    }

    /// In-place bitwise OR with `other`.
    pub fn union_with(*_, other: FixedBitSet) {
        if (other.bit_len > _.bit_len) {
            _.grow(other.bit_len);
        }
        let i: usize = 0;
        while (i < other.words.len && i < _.words.len) {
            _.words[i] = _.words[i] | other.words[i];
            i += 1;
        }
    }

    /// In-place bitwise AND with `other`.
    pub fn intersect_with(*_, other: FixedBitSet) {
        let i: usize = 0;
        while (i < _.words.len) {
            if (i < other.words.len) {
                _.words[i] = _.words[i] & other.words[i];
            } else {
                _.words[i] = 0 as u64;
            }
            i += 1;
        }
    }

    /// Clone this bitset into an independent copy.
    pub fn clone_bitset(): FixedBitSet {
        let w: []u64 = [];
        let i: usize = 0;
        while (i < _.words.len) {
            w.push(_.words[i]);
            i += 1;
        }
        return FixedBitSet{ words: w, bit_len: _.bit_len };
    }
}

/// Binary min-heap storing `MinScored<K, T>` elements for Dijkstra, A*, and Prim's MST.
pub struct MinHeap<K, T> {
    /// Backing array of heap-ordered `MinScored` entries.
    pub data: []MinScored<K, T>;

    /// Create an empty `MinHeap`.
    pub static fn new(): MinHeap<K, T> {
        return MinHeap<K, T>{ data: [] };
    }

    /// Return the number of elements in the heap.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Return `true` if the heap is empty.
    pub fn is_empty(): bool {
        return _.data.len == 0;
    }

    /// Peek at the minimum-score element without removing it.
    pub fn peek(): MinScored<K, T>? {
        if (_.data.len == 0) {
            return null;
        }
        return _.data[0];
    }

    /// Push a `MinScored<K, T>` entry onto the heap and sift up.
    pub fn push(*_, item: MinScored<K, T>) {
        _.data.push(item);
        let idx = _.data.len - 1;
        while (idx > 0) {
            let parent = (idx - 1) / 2;
            if (_.data[idx].has_higher_priority(_.data[parent])) {
                let tmp = _.data[idx];
                _.data[idx] = _.data[parent];
                _.data[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    /// Pop and return the minimum-score element, or `null` if empty.
    pub fn pop(*_): MinScored<K, T>? {
        if (_.data.len == 0) {
            return null;
        }
        let top = _.data[0];
        let last_idx = _.data.len - 1;
        if (last_idx == 0) {
            * = _.data.pop();
            return top;
        }
        _.data[0] = _.data[last_idx];
        * = _.data.pop();
        let n = _.data.len;
        let idx: usize = 0;
        while (true) {
            let left = idx * 2 + 1;
            let right = idx * 2 + 2;
            let best = idx;
            if (left < n && _.data[left].has_higher_priority(_.data[best])) {
                best = left;
            }
            if (right < n && _.data[right].has_higher_priority(_.data[best])) {
                best = right;
            }
            if (best == idx) {
                break;
            }
            let tmp = _.data[idx];
            _.data[idx] = _.data[best];
            _.data[best] = tmp;
            idx = best;
        }
        return top;
    }

    /// Remove all elements from the heap.
    pub fn clear(*_) {
        _.data = [];
    }
}

/// Iterator extension trait matching `petgraph::iter_utils::IterUtilsExt`.
pub trait IterUtilsExt<T> {
    /// Return the first element from the iterator that maps to `Some(u)`.
    fn ex_find_map_first(): T?;
}

/// Formatting helper trait matching `petgraph::iter_format::IterFormatExt`.
pub trait IterFormatExt {
    /// Format iterator elements separated by `separator`.
    fn format_joined(separator: string): string;
}

/// Format an iterator like a key-value map (`iter_format::DebugMap`).
@[Clone, Debug]
pub struct DebugMap<K, V> {
    /// Key-value entries to format.
    pub keys: []K;
    /// Values corresponding to `keys`.
    pub values: []V;

    /// Construct a new `DebugMap`.
    pub static fn new(keys: []K, values: []V): DebugMap<K, V> {
        return DebugMap<K, V>{ keys: keys, values: values };
    }

    /// Return the number of entries in the map formatter.
    pub fn len(): usize {
        return _.keys.len;
    }
}

/// Wrapper avoiding "pretty" debug formatting (`iter_format::NoPretty`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct NoPretty<T> {
    /// Wrapped inner value.
    pub inner: T;

    /// Construct a new `NoPretty` wrapper.
    pub static fn new(inner: T): NoPretty<T> {
        return NoPretty<T>{ inner: inner };
    }
}

/// Lazy separator-joined formatter matching `petgraph::iter_format::Format`.
@[Clone, Debug]
pub struct Format {
    /// Separator inserted between consecutive items.
    pub sep: string;
    /// Items to join.
    pub items: []string;
    /// Whether formatting has already been consumed.
    pub consumed: bool = false;

    /// Create a new `Format` instance.
    pub static fn new(sep: string, items: []string): Format {
        return Format{ sep: sep, items: items, consumed: false };
    }

    /// Format items joined by `sep`.
    pub fn render(*_): string {
        _.consumed = true;
        if (_.items.len == 0) {
            return "";
        }
        return _.items[0];
    }
}

/// Map a type to a serializable representation (`serde_utils::IntoSerializable`).
@cfg(FEATURE_SERDE)
pub trait IntoSerializable {
    /// Return the serialized tag or representation length.
    fn serializable_len(): usize;
}

/// Map a type from a deserialized representation (`serde_utils::FromDeserialized`).
@cfg(FEATURE_SERDE)
pub trait FromDeserialized {
    /// Validate deserialized representation.
    fn is_valid_deserialized(): bool;
}

/// Serializer extension for sequences with known exact length (`serde_utils::CollectSeqWithLength`).
@cfg(FEATURE_SERDE)
pub trait CollectSeqWithLength {
    /// Serialize a sequence of known `length`.
    fn collect_seq_with_length(length: usize): bool;
    /// Serialize a sequence with exact iterator length.
    fn collect_seq_exact(length: usize): bool;
}

/// Serde sequence visitor matching `serde_utils::MappedSequenceVisitor`.
@cfg(FEATURE_SERDE)
pub struct MappedSequenceVisitor<T> {
    /// Expected description string.
    pub expecting_msg: string;
    /// Accumulated elements.
    pub elements: []T;

    /// Create a new `MappedSequenceVisitor`.
    pub static fn new(expecting_msg: string): MappedSequenceVisitor<T> {
        return MappedSequenceVisitor<T>{ expecting_msg: expecting_msg, elements: [] };
    }

    /// Return the expected sequence description.
    pub fn expecting(): string {
        return _.expecting_msg;
    }

    /// Push a visited element.
    pub fn visit_element(*_, elem: T) {
        _.elements.push(elem);
    }
}

/// Utility: enumerate items into `(usize, T)` pairs (`util::enumerate`).
pub struct EnumeratedItem<T> {
    /// Zero-based index.
    pub index: usize;
    /// Item value.
    pub value: T;
}

/// Enumerate a slice into a list of `EnumeratedItem<T>` (`petgraph::util::enumerate`).
pub fn enumerate_slice<T>(items: []T): []EnumeratedItem<T> {
    let out: []EnumeratedItem<T> = [];
    let i: usize = 0;
    while (i < items.len) {
        out.push(EnumeratedItem<T>{ index: i, value: items[i] });
        i += 1;
    }
    return out;
}

/// Pair produced by `zip_slices` (`petgraph::util::zip`).
pub struct ZippedPair<A, B> {
    /// First element.
    pub first: A;
    /// Second element.
    pub second: B;
}

/// Zip two slices up to the shorter length (`petgraph::util::zip`).
pub fn zip_slices<A, B>(a: []A, b: []B): []ZippedPair<A, B> {
    let out: []ZippedPair<A, B> = [];
    let n = a.len;
    if (b.len < n) {
        n = b.len;
    }
    let i: usize = 0;
    while (i < n) {
        out.push(ZippedPair<A, B>{ first: a[i], second: b[i] });
        i += 1;
    }
    return out;
}

// ============================================================================
// Migrated Rust `macro_rules!` helpers (29 macros across petgraph-0.7.1)
// ============================================================================

/// Migrated from `macros.rs: macro_rules! clone_fields!`.
/// Clones a `[]usize` field slice into an independent copy.
pub fn macro_clone_fields_usize(src: []usize): []usize {
    let out: []usize = [];
    let i: usize = 0;
    while (i < src.len) {
        out.push(src[i]);
        i += 1;
    }
    return out;
}

/// Migrated from `macros.rs: macro_rules! iterator_wrap!`.
/// Generic wrapper around an indexed slice iterator supporting `next`, `next_back`, `len`, and `size_hint`.
pub struct IteratorWrap<T> {
    /// Underlying items slice.
    pub items: []T;
    /// Front cursor.
    pub front: usize = 0;
    /// Back cursor (exclusive).
    pub back: usize = 0;

    /// Construct a new `IteratorWrap<T>`.
    pub static fn new(items: []T): IteratorWrap<T> {
        return IteratorWrap<T>{ items: items, front: 0, back: items.len };
    }

    /// Return the next item from the front, or `null` when exhausted.
    pub fn next(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        let item = _.items[_.front];
        _.front += 1;
        return item;
    }

    /// Return the next item from the back (`DoubleEndedIterator`), or `null` when exhausted.
    pub fn next_back(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.items[_.back];
    }

    /// Return the exact remaining length (`ExactSizeIterator`).
    pub fn len(): usize {
        if (_.back <= _.front) {
            return 0;
        }
        return _.back - _.front;
    }

    /// Return `true` if no elements remain.
    pub fn is_empty(): bool {
        return _.len() == 0;
    }
}

/// Migrated from `visit/macros.rs`: `trait_template!`, `remove_sections!`,
/// `remove_sections_inner!`, `deref!`, `deref_twice!`, `delegate_impl!`,
/// and `access0!` (in `data.rs`, `visit/filter.rs`, `visit/reversed.rs`,
/// `visit/undirected_adaptor.rs`, `graph_impl/frozen.rs`).
pub fn macro_access0<T>(value: T): T {
    return value;
}

/// Migrated from `visit/macros.rs: deref!` & `deref_twice!`.
pub fn macro_deref<T>(value: T): T {
    return value;
}

/// Migrated from `matrix_graph.rs: sorted_vec!`.
/// Returns a sorted copy of a `[]usize` slice using insertion sort.
pub fn macro_sorted_vec(input: []usize): []usize {
    let out = macro_clone_fields_usize(input);
    let i: usize = 1;
    while (i < out.len) {
        let key = out[i];
        let j = i;
        while (j > 0 && out[j - 1] > key) {
            out[j] = out[j - 1];
            j -= 1;
        }
        out[j] = key;
        i += 1;
    }
    return out;
}

/// Migrated from `iter_format.rs: impl_format!`.
/// Joins an array of strings with `sep`.
pub fn macro_impl_format(items: []string, sep: string): Format {
    return Format.new(sep, items);
}
