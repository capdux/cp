// Source: crates.io/litemap@0.8.2 (src/lib.rs)
/// # `litemap`
///
/// `litemap` provides `LiteMap`, a highly simplistic "flat" key-value map
/// based off of a single sorted vector.
///
/// The main goal of this package is to provide a map that is good enough for small
/// sizes, and does not carry the binary size impact of `HashMap` or `BTreeMap`.
///
/// ## Performance characteristics
///
/// - `LiteMap` iteration is generally faster than `BTreeMap` because of flat contiguous storage.
/// - `LiteMap` can be pre-allocated whereas `BTreeMap` cannot.
/// - `LiteMap` has a smaller memory footprint than `BTreeMap` for small collections (< 20 items).
/// - Lookup is `O(log(n))` like `BTreeMap`.
/// - Insertion is generally `O(n)`, optimized to `O(1)` when appending keys strictly greater than the current maximum.
/// - Deletion is `O(n)`.
/// - Bulk operations (`fromSliceWith`, `extendWith`, deserialization) use an optimized `O(n)` sorted fast-path
///   and `O((n + m) log(n + m))` stable sort + deduplication fallback.
///
/// ## Pluggable Backends
///
/// By default, `LiteMap` is backed by `VecStore`; however, it supports pluggable backends
/// via the 10 `Store*` traits exported from `./store.cp`.

export {
    FEATURE_ALLOC,
    FEATURE_SERDE,
    FEATURE_DATABAKE,
    FEATURE_TESTING,
    FEATURE_YOKE,
    VEC_STORE_CAP,
    Ordering,
    StoreRange,
    BinarySearchResult,
    KeyValuePair,
    PartitionDedupResult,
    cmpBytes,
    cmpString,
    cmpU8,
    cmpU16,
    cmpU32,
    cmpU64,
    cmpU128,
    cmpUsize,
    cmpI8,
    cmpI16,
    cmpI32,
    cmpI64,
    cmpI128,
    cmpIsize,
    StoreConstEmpty,
    Store,
    StoreFromIterable,
    StoreSlice,
    StoreMut,
    StoreBulkMut,
    StoreIterable,
    StoreIterableMut,
    StoreIntoIterator,
    StoreFromIterator,
    SliceStoreIter,
    SliceStore,
    partitionDedupBy,
    stableSortPairs,
    countSortedRun,
    VecStore,
    VecStoreU32U64,
    SliceStoreU32U64,
} from "./store.cp";

export {
    LITEMAP_CAP,
    SearchResult,
    StrEntry,
    StrInsertResult,
    U64Entry,
    U64InsertResult,
    LiteMapStr,
    LiteMapU64,
    LiteMapKeysIter,
    LiteMapValuesIter,
    IndexedValue,
    EntryKind,
    OccupiedEntry,
    VacantEntry,
    Entry,
    LiteMapSlice,
    LiteMap,
    constCmpBytes,
    constLen,
    constIsEmpty,
    constGetIndexed,
    constGetWithIndexStr,
    constGetWithIndexBytes,
    constGetWithIndexU8,
    constGetWithIndexU16,
    constGetWithIndexU32,
    constGetWithIndexU64,
    constGetWithIndexU128,
    constGetWithIndexUsize,
    constGetWithIndexI8,
    constGetWithIndexI16,
    constGetWithIndexI32,
    constGetWithIndexI64,
    constGetWithIndexI128,
    constGetWithIndexIsize,
    Default,
    IndexKey,
    ExtendPairs,
    LiteMapU32U64,
    LiteMapU32Str,
    LiteMapStrMap,
} from "./map.cp";

export {
    SerdeKeyKind,
    MapKeySerializerDryRun,
    isNumOrString,
    SerdeFormat,
    SerdeError,
    serializeLiteMapStr,
    serializeLiteMapU32Str,
    LiteMapVisitorU32U64,
    CrateEnv,
    Bake,
    SORTED_DATA,
    RANDOM_DATA,
    CheckReport,
    checkEquivalence,
    populateLitemap,
    checkStoreFull,
} from "./serde.cp";
