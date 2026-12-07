// Source: crates.io/clru@0.6.3 (https://github.com/marmeladema/clru-rs, MIT) | Upstream LOC: 1631 -> CP LOC: 1611 (98.8%)
//
// An LRU cache implementation with constant time operations and weighted semantic.
//
// Ported 1:1 from Rust `clru` 0.6.3 to pure CP.

export {
    WeightScale,
    zeroWeightFn,
    ZeroWeightScale,
    FnWeightScale,
} from "./weight.cp";

export {
    NonZeroUsize,
    CLruCacheConfig,
} from "./config.cp";

export {
    SENTINEL,
    SizeHint,
    IdxDataRef,
    IdxDataMut,
    FixedSizeListNode,
    FixedSizeList,
    FixedSizeListIter,
    FixedSizeListIterMut,
} from "./list.cp";

export {
    CLruNode,
    EntryRef,
    EntryMut,
    KeyValue,
    PutWeightResult,
    defaultHashKey,
    defaultEqlKey,
    BucketState,
    HashBucket,
    IndexHashTable,
    CLruCache,
    CLruCacheIter,
    CLruCacheIterMut,
    CLruCacheIntoIter,
} from "./cache.cp";
