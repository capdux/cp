// Source: crates.io/im@15.1.0 (https://github.com/bodil/im-rs, MPL-2.0+) | Upstream LOC: 14902 -> CP LOC: 12408 (83.3%)
//
// # Immutable Data Structures for CP (`im` 15.1.0)
//
// Persistent immutable collection datatypes with O(1) structural-sharing clones
// and copy-on-write mutation, ported 1:1 from Rust `im` 15.1.0 to pure CP:
//
// - `Vector<A>`: Persistent sequence backed by a 3-tier RRB-tree (`Inline`/`Single`/`Full`)
//   with O(1) amortized push/pop on both ends, O(log_64 n) random access, split, and append,
//   O(1) cached-chunk `Focus<A>` / `FocusMut<A>`, and 3-way randomized quicksort.
// - `ImHashMap<K, V>` & `ImHashSet<A>`: Persistent hash map and set backed by a 32-way HAMT
//   using `Bitmap` (`bitmaps`) and `SparseChunk` (`sized-chunks`), with Entry API, set algebra,
//   and diff iteration. (Named `ImHashMap`/`ImHashSet` to avoid collision with CP built-in `Map`/`Set`.)
// - `OrdMap<K, V>` & `OrdSet<A>`: Persistent ordered map and set backed by a 64-way B-Tree,
//   supporting min/max, prev/next, split, range iteration, set algebra, and sorted diff iteration.
//
// Re-exports all public modules and types.

export {
    VECTOR_CHUNK_SIZE,
    VECTOR_INLINE_CAPACITY,
    ORD_CHUNK_SIZE,
    ORD_MEDIAN,
    ORD_MAX_CHILDREN,
    HASH_LEVEL_SIZE,
    HASH_BUCKET_SIZE,
    HASH_LEVEL_MASK,
    HASH_BITS,
    HASH_MAX_DEPTH,
    RRB_MAX_DEPTH,
    BTREE_MAX_DEPTH,
    POOL_SIZE,
    RRB_BRANCH_BITS,
    rrbLevelSize,
    rrbNodeMaxSpan,
    rrbDenseIndex,
    rrbDenseOffset,
    hamtMask,
    ImError,
} from "./config.cp";

export {
    Side,
    BoundKind,
    Bound,
    KeyRange,
    toRange,
    RefInner,
    RefBox,
    Pool,
    FnvHasher,
    KeyOps,
    defaultHash,
    defaultEq,
    defaultCmp,
    SearchResult,
    KeyValue,
    KeyValueMut,
    KeyValueRef,
    swapValues,
} from "./util.cp";

export {
    ArcInner,
    ArcBox,
    SyncLock,
    AtomicPool,
} from "./sync.cp";

export {
    UnfoldStep,
    Unfold,
    unfold,
    RangeIter,
    RepeatIter,
} from "./iter.cp";

export {
    SizeTableIndex,
    SizeTable,
    RrbNodeKind,
    RrbPushStatus,
    RrbPushResult,
    RrbPopStatus,
    RrbPopResult,
    RrbSplitResult,
    RrbChunkLookup,
    RrbChunkLookupMut,
    RrbChildren,
    RrbNode,
} from "./nodes/rrb.cp";

export {
    RrbLeafIterFrame,
    RrbLeafIter,
    RrbElemIter,
    RrbNodeOps,
} from "./nodes/rrb_ops.cp";

export {
    maskHash,
    HamtEntryKind,
    CollisionNode,
    HamtEntry,
    HamtNode,
    HamtIterFrame,
    HamtIter,
} from "./nodes/hamt.cp";

export {
    HamtMergeResult,
    HamtMergeOps,
} from "./nodes/hamt_merge.cp";

export {
    BTreeInsertStatus,
    BTreeInsertResult,
    BTreeSplitResult,
    BTreeNode,
    BTreeIterFrame,
    BTreeIter,
    BTreeRangedIter,
} from "./nodes/btree.cp";

export {
    BTreeNodeOps,
} from "./nodes/btree_ops.cp";

export {
    RrbNodeStats,
    RrbVerifier,
    HamtNodeStats,
    HamtVerifier,
    BTreeNodeStats,
    BTreeVerifier,
} from "./nodes/verify.cp";

export {
    VectorReprKind,
    VectorStorage,
    FocusSplitResult,
    FocusMutSplitResult,
    Focus,
    FocusIter,
    FocusMut,
} from "./vector/focus.cp";

export {
    Xoshiro256Plus,
    VectorSorter,
} from "./vector/sort.cp";

export {
    VectorPool,
    Vector,
    VectorIter,
    VectorIterMut,
} from "./vector/mod.cp";

export {
    VectorPair,
    VectorPartition,
    VectorUnzipResult,
    VectorConsumingIter,
    VectorDrain,
    VectorChunks,
    VectorWindows,
    VectorOps,
    VectorMapOps,
} from "./vector/ops.cp";

export {
    VectorCursor,
    VectorCursorMut,
    VectorBuilder,
    VectorHistory,
} from "./vector/cursor.cp";

export {
    HashMapPool,
    HashMapDiffKind,
    HashMapDiffItem,
    HashMapDiffIter,
    HashMapEntry,
    HashMapKeys,
    HashMapValues,
    ImHashMap,
} from "./hash/map.cp";

export {
    HashSetPool,
    HashSetDiffKind,
    HashSetDiffItem,
    HashSetDiffIter,
    HashSetIter,
    ImHashSet,
} from "./hash/set.cp";

export {
    HashMapPartition,
    HashSetPartition,
    HashMapConsumingIter,
    HashSetConsumingIter,
    HashMapOps,
    HashMapMapOps,
    HashSetOps,
    HashSetMapOps,
} from "./hash/ops.cp";

export {
    HashMapBuilder,
    HashSetBuilder,
    HashMapHistory,
    HashSetHistory,
    HashMapMerge3Result,
    HashMapMerger,
} from "./hash/builder.cp";

export {
    OrdMapPool,
    OrdMapDiffKind,
    OrdMapDiffItem,
    OrdMapDiffIter,
    OrdMapSplitResult,
    OrdMapSplitLookupResult,
    OrdMapEntry,
    OrdMapKeys,
    OrdMapValues,
    OrdMap,
} from "./ord/map.cp";

export {
    OrdSetPool,
    OrdSetDiffKind,
    OrdSetDiffItem,
    OrdSetDiffIter,
    OrdSetSplitResult,
    OrdSetIter,
    OrdSetRangedIter,
    OrdSet,
} from "./ord/set.cp";

export {
    OrdMapPartition,
    OrdSetPartition,
    OrdMapConsumingIter,
    OrdSetConsumingIter,
    OrdMapRangedKeys,
    OrdMapRangedValues,
    OrdMapOps,
    OrdMapMapOps,
    OrdSetOps,
    OrdSetMapOps,
} from "./ord/ops.cp";

export {
    OrdMapBuilder,
    OrdSetBuilder,
    OrdMapCursor,
    OrdSetCursor,
    OrdMapHistory,
    OrdSetHistory,
    OrdMapMerge3Result,
    OrdMapMerger,
} from "./ord/builder.cp";

export {
    SerError,
    ByteWriter,
    ByteReader,
    VectorSer,
    HashMapSer,
    HashSetSer,
    OrdMapSer,
    OrdSetSer,
} from "./ser.cp";

export {
    ArbitraryError,
    ImUnstructured,
    ArbitraryVector,
    ArbitraryHashMap,
    ArbitraryHashSet,
    ArbitraryOrdMap,
    ArbitraryOrdSet,
} from "./arbitrary.cp";
