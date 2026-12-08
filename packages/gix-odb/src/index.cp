// Source: crates.io/gix-odb@0.88.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 5673 -> CP LOC: 6661 (117.4%)
//
// Pure CP port of Gitoxide's Git object database (`gix-odb`):
// - `types.cp`: Core types, errors, headers, locations, options, metrics, replacements
// - `alternate.cp`: Git `objects/info/alternates` parser, ANSI-C quoting, cycle detection
// - `loose.cp`: Loose object store with sharded `xx/yyyy...` layout, zlib codec, iteration, verification
// - `memory.cp`: In-memory `MemoryStorage`, `MemoryStore`, and overlay `Proxy`
// - `sink.cp`: Null/hashing `Sink` object writer with optional zlib compression
// - `cache.cp`: Byte-budgeted LRU `ObjectCache`, `PackCache`, and `Cache` wrapper
// - `pack_slot.cp`: `.idx` v2 & `MIDX` parsers, `.pack` delta decoder, `PackSlot`, prefix disambiguation
// - `store_dynamic.cp`: Dynamic `Store` and `Handle` with multi-slot management, alternates, and verification

export {
    HashKind,
    ObjectId,
    Prefix,
    Ordering,
    ObjectKind,
    DecodeObjectIdResult,
    PrefixResult,
    Hasher,
    hasher,
    LooseHeaderBuf,
    DecodedLooseHeader,
    encodeLooseHeader,
    decodeLooseHeader,
    computeObjectId,
    LOOSE_HEADER_MAX_SIZE,
    MAX_PACK_INDICES,
    MAX_PACKS_IN_MULTI_INDEX,
    DEFAULT_MAX_RECURSION_DEPTH,
    DEFAULT_MIN_SLOTS,
    DEFAULT_SLOT_MULTIPLIER,
    OdbList,
    dupBytes,
    freeBytes,
    freeStringList,
    mkdirRecursive,
    listDirEntries,
    currentWorkingDir,
    removeTree,
    OdbErrorKind,
    OdbError,
    CompressionLevel,
    SharedPermissions,
    HeaderSource,
    PackedHeaderOutcome,
    Header,
    Data,
    Location,
    RefreshMode,
    SlotsKind,
    Slots,
    InitOptions,
    LooseOptions,
    PackId,
    SlotIndexMarker,
    OnDiskFileState,
    IndexState,
    StructureRecordKind,
    StructureRecord,
    Metrics,
    StoreMetrics,
    Replacement,
    sortReplacements,
    resolveReplacement,
    LooseIntegrityStats,
    PackTraverseStats,
    IndexIntegrityStats,
    IntegrityOutcome,
    FindResult,
    HeaderResult,
    WriteResult,
} from "./types.cp";

export {
    MAX_ALTERNATE_DEPTH,
    AlternateCycle,
    UnquoteResult,
    unquoteAnsiC,
    needsAlternateQuoting,
    quoteAnsiC,
    ParseAlternatesResult,
    parseAlternates,
    joinAlternatePath,
    canonicalizeAlternatePath,
    alternatesFilePath,
    ResolveAlternatesResult,
    resolveAlternates,
} from "./alternate.cp";

export {
    DEFAULT_LOOSE_DECOMPRESS_LIMIT,
    hashPath,
    fanoutDirPath,
    isFanoutDirName,
    encodeLooseObjectHeader,
    decodeLooseObjectHeader,
    compressLooseBytes,
    decompressLooseBytes,
    LoosePrefixStatus,
    LoosePrefixOutcome,
    LooseIter,
    LooseVerifyResult,
    LooseStore,
} from "./loose.cp";

export {
    MemoryEntry,
    MemoryStorage,
    MemoryIter,
    MemoryStore,
    Proxy,
} from "./memory.cp";

export {
    SinkStats,
    Sink,
    sink,
} from "./sink.cp";

export {
    DEFAULT_CACHE_MAX_ENTRIES,
    CacheStats,
    ObjectCacheEntry,
    ObjectCache,
    PackCacheEntry,
    PackCacheGetResult,
    PackCache,
    Cache,
} from "./cache.cp";

export {
    readBeU32,
    readBeU64,
    pushBeU32,
    pushBeU64,
    DisambiguationStatus,
    DisambiguationResult,
    PrefixCandidate,
    pushUniqueOid,
    IndexEntry,
    IndexFile,
    MultiIndexEntry,
    MultiIndexFile,
    applyGitDelta,
    PackEntryHeader,
    PackDataFile,
    PackSlotKind,
    PackSlot,
    idxPathToPackPath,
} from "./pack_slot.cp";

export {
    DynamicIter,
    StructureResult,
    AlternatePathsResult,
    StoreInitResult,
    Store,
    Handle,
    at,
    atOpts,
} from "./store_dynamic.cp";
