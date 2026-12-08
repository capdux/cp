// Source: npm/mnemonist@0.40.8 (https://github.com/yomguithereal/mnemonist, MIT) | Upstream LOC: 15415 -> CP LOC: 13151 (85.3%)
// Unified Public Entrypoint for `mnemonist` — Curated Data Structures Library in Pure CP.
// Re-exports all data structures, typed vector aliases, set algebra, spatial trees,
// text indices, and utility algorithms matching `mnemonist/index.js`, `sort/*`, and `utils/*`.

// 1. Core Utilities, Binary Search, Bitwise, Comparators, Hash, Sort, Merge & String Metrics
export {
    Ordering,
    compareNumbers,
    compareI64,
    compareI32,
    compareUsize,
    compareU32,
    compareU64,
    compareStrings,
    compareStringsIgnoreCase,
    compareI64Desc,
    compareNumbersDesc,
    compareUsizeDesc,
    compareStringsDesc,
    defaultCompare,
    reverseCompare,
    defaultEqual,
    stringEqual,
    stringEqualIgnoreCase,
    clz32,
    ctz32,
    popcount32,
    popcount64,
    isPowerOfTwo,
    nextPowerOfTwo,
    log2Floor,
    log2Ceil,
    msbIndex,
    lsbIndex,
    rotateLeft32,
    rotateRight32,
    reverseBits32,
    bitRank32,
    bitSelect32,
    lowestSetBit,
    clearLowestSetBit,
    DoubleHash,
    murmurHash3,
    murmurHash3Double,
    fnv1a32,
    fnv1a64,
    wyhashStr,
    hashTableCapacity,
    nextPowerOfTwoCapacity,
    hashU64,
    hashU32,
    TypedArrayKind,
    getPointerArrayKind,
    getByteWidth,
    isSignedKind,
    isFloatKind,
    clampUint8,
    clampUint8F64,
    binarySearch,
    binarySearchWith,
    lowerBound,
    lowerBoundWith,
    upperBound,
    upperBoundWith,
    lowerBoundRange,
    gallopingSearch,
    interpolationSearchI64,
    SliceIter,
    ReverseSliceIter,
    RangeIter,
    Entry,
    takeSlice,
    skipSlice,
    isSorted,
    isSortedWith,
    insertionSort,
    insertionSortBy,
    quickSort,
    quickSortBy,
    radixSortU32,
    radixSortU64,
    mergeSortedSlices,
    mergeSortedSlicesBy,
    mergeUniqueSorted,
    intersectSorted,
    differenceSorted,
    kWayMerge,
    mergeSortBy,
    levenshteinDistance,
    boundedLevenshtein,
    damerauLevenshteinDistance,
    hammingDistance,
    levenshteinSimilarity,
    euclideanDistance,
    squaredEuclideanDistance,
    manhattanDistance,
} from "./utils.cp";

// 2. Stacks, Queues, FixedDeque & CircularBuffer
export {
    Stack,
    FixedContainerError,
    FixedStack,
    Queue,
    FixedDeque,
    CircularBuffer,
} from "./stacks_queues.cp";

// 3. LinkedList, HashedArrayTree, StaticDisjointSet & MultiArray
export {
    LinkedListNode,
    LinkedList,
    HashedArrayTree,
    StaticDisjointSet,
    MultiArray,
} from "./lists_dsu.cp";

// 4. Typed Vectors, SparseSet, SparseQueueSet & SparseMap
export {
    VectorOptions,
    Vector,
    Uint8Vector,
    Uint8ClampedVector,
    Int8Vector,
    Uint16Vector,
    Int16Vector,
    Uint32Vector,
    Int32Vector,
    Float32Vector,
    Float64Vector,
    PointerVector,
    SparseSet,
    SparseQueueSet,
    SparseMap,
} from "./sparse_vectors.cp";

// 5. Heaps & FibonacciHeap
export {
    Heap,
    heapifySlice,
    nsmallest,
    nlargest,
    MinHeap,
    MaxHeap,
    FixedReverseHeap,
    FibNode,
    FibonacciHeap,
    createMinFibonacciHeapI64,
    createMaxFibonacciHeapI64,
} from "./heaps.cp";

// 6. StaticIntervalTree
export {
    Interval,
    IntervalTreeNode,
    StaticIntervalTree,
} from "./interval_tree.cp";

// 7. BiMap, DefaultMap, DefaultWeakMap, FuzzyMap & FuzzyMultiMap
export {
    BiEntry,
    BiMap,
    StringBiMap,
    DefaultMapEntry,
    DefaultMap,
    StringDefaultMap,
    DefaultWeakMap,
    FuzzyBuf,
    FuzzyHashFn,
    defaultFuzzyNormalize,
    FuzzyMap,
    FuzzyBucket,
    FuzzyMultiMap,
} from "./maps.cp";

// 8. MultiMap, MultiSet & SetOps
export {
    MultiMapBucket,
    MultiMap,
    StringMultiMap,
    MultiSetEntry,
    MultiSet,
    StringMultiSet,
    StringSet,
    SetOps,
} from "./multisets.cp";

// 9. LRU Caches, LRUStack & BloomFilter
export {
    LruEvicted,
    LRUCache,
    LRUCacheWithDelete,
    LRUMap,
    LRUMapWithDelete,
    LRUStack,
    BloomFilter,
} from "./caches.cp";

// 10. BitSet & BitVector
export {
    BitSet,
    BitVector,
} from "./bits.cp";

// 11. Tries
export {
    TrieEdge,
    TrieNode,
    Trie,
    TrieMapEntry,
    TrieMapNode,
    TrieMap,
    SemiDynamicNode,
    SemiDynamicTrie,
} from "./tries.cp";

// 12. Crit-bit Trees
export {
    CritBitDiff,
    findCriticalBit,
    evalCritBitDirection,
    CritbitEntry,
    CritbitNode,
    CritbitTreeMap,
    FixedCritbitTreeMap,
} from "./critbit.cp";

// 13. SuffixArray & GeneralizedSuffixArray
export {
    buildSuffixArray,
    buildLcpArray,
    SuffixArray,
    GeneralizedSuffixArray,
} from "./suffix_array.cp";

// 14. Spatial & Metric Trees
export {
    DiscreteMetricFn,
    BKChildEdge,
    BKNode,
    BKMatch,
    BKTree,
    KDPoint,
    KDMatch,
    KDNode,
    KDTree,
    VPMatch,
    VPNode,
    VPTree,
} from "./spatial_trees.cp";

// 15. Text & Fuzzy Search Indices
export {
    defaultTokenize,
    InvertedIndex,
    PassjoinMatch,
    PassjoinIndex,
    SymSpellOptions,
    SymSpellMatch,
    SymSpell,
} from "./text_indices.cp";

// 16. Fixed & Specialized Containers
export {
    FixedQueue,
    RingDeque,
    IntLruEvicted,
    IntLRUCache,
    IntLRUCacheWithDelete,
    CountingBloomFilter,
} from "./fixed_containers.cp";

// 17. Advanced Indices (RadixTree, FenwickTree, SegmentTree, SkipList)
export {
    RadixEntry,
    RadixNode,
    RadixTree,
    FenwickTree,
    SegmentTree,
    SkipListEntry,
    SkipNode,
    SkipList,
} from "./advanced_indices.cp";

// 18. Extended Set Algebra & Ordered Collections
export {
    IntSet,
    IntPair,
    IntSetOps,
    OrderedSet,
    OrderedMapEntry,
    OrderedMap,
    MultiSetOps,
} from "./set_algebra.cp";
