// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export enum HashKind {
    Sha1,
    Sha256
}

export class DecodeObjectIdResult {
    ok: bool,
    value: ObjectId,
    fn success(v: ObjectId): DecodeObjectIdResult;
    fn failure(): DecodeObjectIdResult;
}

export class ObjectId {
    kind_val: HashKind,
    buf: [32]u8,
    fn nullSha1(): ObjectId;
    fn nullSha256(): ObjectId;
    fn nullId(hash_kind: HashKind): ObjectId;
    fn tryFromBytes(raw: &[]u8): ObjectId?;
    fn fromHex(hex: &[]u8): DecodeObjectIdResult;
    fn kind(): HashKind;
    fn asSlice(): &[]u8;
    fn firstByte(): u8;
    fn hexToBuf(dst: []u8): []u8;
    fn eql(other: ObjectId): bool;
    fn cmp(other: ObjectId): Ordering;
}

export class PrefixResult {
    ok: bool,
    value: Prefix,
    fn success(v: Prefix): PrefixResult;
    fn failure(): PrefixResult;
}

export class Prefix {
    id_bytes: ObjectId,
    hex_len: usize,
    fn new(id: ObjectId, hex_len: usize): PrefixResult;
    fn fromObjectId(id: ObjectId): Prefix;
    fn fromHex(hex: &[]u8): PrefixResult;
    fn asObjectId(): ObjectId;
    fn hexLen(): usize;
    fn hexToBuf(dst: []u8): []u8;
    fn cmpObjectId(candidate: ObjectId): Ordering;
}

export class Hasher {
    kind_val: HashKind,
    sha1: std.crypto.hash.Sha1,
    sha256: std.crypto.hash.sha2.Sha256,
    fn init(kind_val: HashKind): Hasher;
    fn update(_: auto, data: &[]u8);
    fn tryFinalize(_: auto): ObjectId;
}

export fn hasher(kind_val: HashKind): Hasher;
export enum ObjectKind {
    Tree,
    Blob,
    Commit,
    Tag
}

export class LooseHeaderBuf {
    buf: [32]u8,
    len: usize,
    fn empty(): LooseHeaderBuf;
    fn asSlice(): &[]u8;
}

export class DecodedLooseHeader {
    ok: bool,
    kind: ObjectKind,
    size: u64,
    header_len: usize,
    fn success(kind: ObjectKind, size: u64, header_len: usize): DecodedLooseHeader;
    fn failure(): DecodedLooseHeader;
}

export fn encodeLooseHeader(kind: ObjectKind, size: u64): LooseHeaderBuf;
export fn decodeLooseHeader(raw: &[]u8): DecodedLooseHeader;
export fn computeObjectId(hash_kind: HashKind, kind: ObjectKind, payload: &[]u8): ObjectId;
export class OdbList {
    ptr: []T,
    len: usize,
    cap: usize,
    fn new(): OdbList<T>;
    fn withCapacity(initial_cap: usize): OdbList<T>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn asSlice(): &[]T;
    fn asMutSlice(_: auto): []T;
    fn reserve(_: auto, additional: usize): bool;
    fn push(_: auto, item: T);
    fn pushSlice(_: auto, items: &[]T);
    fn pop(_: auto): T?;
    fn swapRemove(_: auto, index: usize): T?;
    fn orderedRemove(_: auto, index: usize): T?;
    fn reverse(_: auto);
}

export fn dupBytes(src: &[]u8): []u8;
export fn freeBytes(buf: &[]u8);
export fn freeStringList(list: &mut OdbList<[]u8>);
export fn mkdirRecursive(dir_path: &[]u8);
export fn listDirEntries(dir_path: &[]u8): OdbList<[]u8>?;
export fn currentWorkingDir(): []u8;
export fn removeTree(root_path: &[]u8);
export enum OdbErrorKind {
    None,
    NotFound,
    Io,
    InvalidPath,
    NotADirectory,
    AlternateParse,
    AlternateCycle,
    CorruptObject,
    CorruptHeader,
    CorruptZlib,
    SizeMismatch,
    HashMismatch,
    AllocationLimit,
    OutOfMemory,
    TooManySlots,
    CorruptPackIndex,
    CorruptPackData,
    DeltaDepthExceeded,
    AmbiguousPrefix,
    InvalidPrefix,
    Retryable,
    Cancelled
}

export class OdbError {
    kind: OdbErrorKind,
    message: &[]u8,
    path: &[]u8,
    expected: u64,
    actual: u64,
    retryable: bool,
    corrupted: bool,
    fn ok(): OdbError;
    fn fail(kind: OdbErrorKind, message: &[]u8): OdbError;
    fn failWithPath(kind: OdbErrorKind, message: &[]u8, path: &[]u8): OdbError;
    fn sizeMismatch(actual: u64, expected: u64): OdbError;
    fn allocationLimit(requested: u64, limit: usize): OdbError;
    fn retryableErr(message: &[]u8): OdbError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isNotFound(): bool;
    fn isCorrupted(): bool;
    fn isRetryable(): bool;
}

export enum CompressionLevel {
    None,
    Fast,
    Default,
    Best
}

export enum SharedPermissions {
    Umask,
    Group,
    World,
    All
}

export enum HeaderSource {
    Loose,
    Packed
}

export class PackedHeaderOutcome {
    kind: ObjectKind,
    object_size: u64,
    num_deltas: u32,
    pack_offset: u64,
    compressed_size: u64,
    fn new(kind: ObjectKind, object_size: u64, num_deltas: u32, pack_offset: u64, compressed_size: u64): PackedHeaderOutcome;
    fn eql(other: PackedHeaderOutcome): bool;
}

export class Header {
    source: HeaderSource,
    object_kind: ObjectKind,
    object_size: u64,
    packed_deltas: u32,
    has_deltas: bool,
    pack_offset: u64,
    compressed_size: u64,
    fn fromLoose(obj_kind: ObjectKind, obj_size: u64): Header;
    fn fromPacked(outcome: PackedHeaderOutcome): Header;
    fn kind(): ObjectKind;
    fn size(): u64;
    fn numDeltas(): u32?;
    fn isLoose(): bool;
    fn isPacked(): bool;
    fn eql(other: Header): bool;
}

export class Data {
    kind: ObjectKind,
    object_hash: HashKind,
    data: &[]u8,
    fn new(kind: ObjectKind, object_hash: HashKind, data: &[]u8): Data;
    fn len(): usize;
    fn isEmpty(): bool;
    fn computeId(): ObjectId;
    fn eqlBytes(expected: &[]u8): bool;
}

export class Location {
    pack_id: u32,
    pack_offset: u64,
    entry_size: usize,
    fn new(pack_id: u32, pack_offset: u64, entry_size: usize): Location;
    fn empty(): Location;
    fn endOffset(): u64;
    fn eql(other: Location): bool;
}

export enum RefreshMode {
    AfterAllIndicesLoaded,
    Never
}

export enum SlotsKind {
    Given,
    AsNeededByDiskState
}

export class Slots {
    kind: SlotsKind,
    given_count: u16,
    multiplier: f32,
    minimum: usize,
    fn given(count: u16): Slots;
    fn asNeeded(multiplier: f32, minimum: usize): Slots;
    fn defaultSlots(): Slots;
    fn computeSlotCount(disk_indices: usize): usize;
}

export class InitOptions {
    slots: Slots,
    use_multi_pack_index: bool,
    alloc_limit_bytes: usize?,
    current_dir: (&[]u8)?,
    loose_compression: CompressionLevel,
    shared_repository_permissions: SharedPermissions,
    fn defaultOptions(): InitOptions;
    fn withSlots(slots: Slots): InitOptions;
    fn withMultiPackIndex(enabled: bool): InitOptions;
    fn withAllocLimit(limit: usize?): InitOptions;
    fn withCurrentDir(dir: &[]u8): InitOptions;
    fn withCompression(level: CompressionLevel): InitOptions;
}

export class LooseOptions {
    alloc_limit_bytes: usize?,
    compression: CompressionLevel,
    shared_repository_permissions: SharedPermissions,
    fn defaultOptions(): LooseOptions;
}

export class PackId {
    index: usize,
    multipack_index: u32?,
    fn single(index: usize): PackId;
    fn multi(index: usize, midx_pack_index: u32): PackId;
    fn maxIndices(): usize;
    fn maxPacksInMultiIndex(): u32;
    fn toIntrinsicPackId(): u32;
    fn fromIntrinsicPackId(pack_id: u32): PackId;
    fn eql(other: PackId): bool;
}

export class SlotIndexMarker {
    generation: u32,
    state_id: u32,
    fn initial(): SlotIndexMarker;
    fn eql(other: SlotIndexMarker): bool;
}

export enum OnDiskFileState {
    Unloaded,
    Loaded,
    Garbage,
    Missing
}

export enum IndexState {
    Loaded,
    Disposable,
    Unloaded
}

export enum StructureRecordKind {
    LooseObjectDatabase,
    Index,
    MultiIndex,
    Empty
}

export class StructureRecord {
    kind: StructureRecordKind,
    path: &[]u8,
    num_objects: usize,
    state: IndexState,
    fn looseDb(objects_directory: &[]u8, num_objects: usize): StructureRecord;
    fn packIndex(path: &[]u8, state: IndexState): StructureRecord;
    fn multiIndex(path: &[]u8, state: IndexState): StructureRecord;
    fn emptySlot(): StructureRecord;
}

export class Metrics {
    num_handles: usize,
    num_refreshes: usize,
    open_reachable_packs: usize,
    open_reachable_indices: usize,
    known_reachable_indices: usize,
    known_packs: usize,
    unused_slots: usize,
    loose_dbs: usize,
    unreachable_indices: usize,
    unreachable_packs: usize,
    fn zero(): Metrics;
    fn totalSlots(): usize;
    fn hasUnreachable(): bool;
}

export class Replacement {
    old_id: ObjectId,
    new_id: ObjectId,
    fn new(old_id: ObjectId, new_id: ObjectId): Replacement;
}

export fn sortReplacements(items: []Replacement);
export fn resolveReplacement(replacements: &[]Replacement, id: ObjectId): ObjectId;
export class LooseIntegrityStats {
    path: &[]u8,
    num_objects: usize,
    fn new(path: &[]u8, num_objects: usize): LooseIntegrityStats;
}

export class PackTraverseStats {
    num_objects: usize,
    num_blobs: usize,
    num_trees: usize,
    num_commits: usize,
    num_tags: usize,
    total_decompressed_bytes: u64,
    total_compressed_bytes: u64,
    fn zero(): PackTraverseStats;
    fn recordObject(_: auto, kind: ObjectKind, decompressed: u64, compressed: u64);
}

export class IndexIntegrityStats {
    path: &[]u8,
    is_multi: bool,
    stats: PackTraverseStats,
    fn new(path: &[]u8, is_multi: bool, stats: PackTraverseStats): IndexIntegrityStats;
}

export class IntegrityOutcome {
    ok: bool,
    loose_stores: OdbList<LooseIntegrityStats>,
    index_stats: OdbList<IndexIntegrityStats>,
    err: OdbError,
    fn success(loose_stores: OdbList<LooseIntegrityStats>, index_stats: OdbList<IndexIntegrityStats>): IntegrityOutcome;
    fn failure(err: OdbError): IntegrityOutcome;
    fn deinit(_: auto);
    fn totalLooseObjects(): usize;
    fn totalPackedObjects(): usize;
}

export class FindResult {
    ok: bool,
    found: bool,
    data: Data,
    location: Location?,
    err: OdbError,
    fn hit(data: Data, location: Location?): FindResult;
    fn miss(): FindResult;
    fn failure(err: OdbError): FindResult;
}

export class HeaderResult {
    ok: bool,
    found: bool,
    header: Header,
    err: OdbError,
    fn hit(header: Header): HeaderResult;
    fn miss(): HeaderResult;
    fn failure(err: OdbError): HeaderResult;
}

export class WriteResult {
    ok: bool,
    id: ObjectId,
    err: OdbError,
    fn success(id: ObjectId): WriteResult;
    fn failure(err: OdbError): WriteResult;
}

export class AlternateCycle {
    paths: OdbList<[]u8>,
    fn empty(): AlternateCycle;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn formatDisplay(out: &mut OdbList<u8>);
}

export class UnquoteResult {
    ok: bool,
    bytes: OdbList<u8>,
    consumed: usize,
    fn failure(): UnquoteResult;
    fn deinit(_: auto);
}

export fn unquoteAnsiC(input: &[]u8): UnquoteResult;
export fn needsAlternateQuoting(path: &[]u8): bool;
export fn quoteAnsiC(path: &[]u8): OdbList<u8>;
export class ParseAlternatesResult {
    ok: bool,
    paths: OdbList<[]u8>,
    err: OdbError,
    fn success(paths: OdbList<[]u8>): ParseAlternatesResult;
    fn failure(err: OdbError): ParseAlternatesResult;
    fn deinit(_: auto);
}

export fn parseAlternates(input: &[]u8): ParseAlternatesResult;
export fn joinAlternatePath(base: &[]u8, rel: &[]u8): []u8;
export fn canonicalizeAlternatePath(dir: &[]u8, current_dir: &[]u8): []u8;
export fn alternatesFilePath(objects_dir: &[]u8): []u8;
export class ResolveAlternatesResult {
    ok: bool,
    paths: OdbList<[]u8>,
    cycle: AlternateCycle,
    err: OdbError,
    fn success(paths: OdbList<[]u8>): ResolveAlternatesResult;
    fn cycleErr(cycle: AlternateCycle): ResolveAlternatesResult;
    fn failure(err: OdbError): ResolveAlternatesResult;
    fn deinit(_: auto);
}

export fn resolveAlternates(objects_directory: &[]u8, current_dir: &[]u8): ResolveAlternatesResult;
export fn hashPath(id: ObjectId, root: &[]u8): []u8;
export fn fanoutDirPath(root: &[]u8, fanout_hex: &[]u8): []u8;
export fn isFanoutDirName(name: &[]u8): bool;
export fn encodeLooseObjectHeader(kind: ObjectKind, size: u64): LooseHeaderBuf;
export fn decodeLooseObjectHeader(raw: &[]u8): DecodedLooseHeader;
export fn compressLooseBytes(raw: &[]u8, level: CompressionLevel): ([]u8)?;
export fn decompressLooseBytes(compressed: &[]u8, max_bytes: usize): ([]u8)?;
export enum LoosePrefixStatus {
    NotFound,
    Unique,
    Ambiguous,
    Error
}

export class LoosePrefixOutcome {
    status: LoosePrefixStatus,
    id: ObjectId,
    err: OdbError,
    fn notFound(): LoosePrefixOutcome;
    fn unique(id: ObjectId): LoosePrefixOutcome;
    fn ambiguous(): LoosePrefixOutcome;
    fn failure(err: OdbError): LoosePrefixOutcome;
}

export class LooseIter {
    ids: OdbList<ObjectId>,
    pos: usize,
    fn empty(): LooseIter;
    fn deinit(_: auto);
    fn next(_: auto): ObjectId?;
    fn count(): usize;
    fn remaining(): usize;
    fn reset(_: auto);
}

export class LooseVerifyResult {
    ok: bool,
    stats: LooseIntegrityStats,
    err: OdbError,
    fn success(path: &[]u8, num_objects: usize): LooseVerifyResult;
    fn failure(err: OdbError): LooseVerifyResult;
}

export class LooseStore {
    path: []u8,
    object_hash: HashKind,
    alloc_limit_bytes: usize?,
    compression: CompressionLevel,
    shared_repository_permissions: SharedPermissions,
    tmp_seq: u64,
    fn at(objects_directory: &[]u8, object_hash: HashKind): LooseStore;
    fn atOpts(objects_directory: &[]u8, object_hash: HashKind, options: LooseOptions): LooseStore;
    fn deinit(_: auto);
    fn clone(): LooseStore;
    fn getPath(): &[]u8;
    fn objectHash(): HashKind;
    fn objectPath(id: ObjectId): []u8;
    fn contains(id: ObjectId): bool;
    fn ensureInAllocLimit(size: u64): OdbError;
    fn readLooseFileBytes(obj_path: &[]u8, err_out: &mut OdbError): ([]u8)?;
    fn tryHeader(id: ObjectId): HeaderResult;
    fn header(id: ObjectId): HeaderResult;
    fn tryFind(id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn find(id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn locate(id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn writeBuf(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn write(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn writeBufWithKnownId(_: auto, kind: ObjectKind, payload: &[]u8, id: ObjectId): WriteResult;
    fn writeStream(_: auto, kind: ObjectKind, size: u64, payload: &[]u8): WriteResult;
    fn iter(): LooseIter;
    fn lookupPrefix(prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?): LoosePrefixOutcome;
    fn verifyIntegrity(): LooseVerifyResult;
}

export class MemoryEntry {
    id: ObjectId,
    kind: ObjectKind,
    data: []u8,
    fn create(id: ObjectId, kind: ObjectKind, payload: &[]u8): MemoryEntry;
    fn clone(): MemoryEntry;
    fn deinit(_: auto);
}

export class MemoryStorage {
    entries: OdbList<MemoryEntry>,
    total_bytes: usize,
    fn new(): MemoryStorage;
    fn deinit(_: auto);
    fn clone(): MemoryStorage;
    fn len(): usize;
    fn isEmpty(): bool;
    fn totalBytes(): usize;
    fn findIndex(id: ObjectId): usize?;
    fn contains(id: ObjectId): bool;
    fn get(id: ObjectId): MemoryEntry?;
    fn insertIfAbsent(_: auto, id: ObjectId, kind: ObjectKind, payload: &[]u8): bool;
    fn remove(_: auto, id: ObjectId): bool;
    fn clear(_: auto);
    fn iter(): MemoryIter;
    fn lookupPrefix(prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?): LoosePrefixOutcome;
}

export class MemoryIter {
    ids: OdbList<ObjectId>,
    pos: usize,
    fn empty(): MemoryIter;
    fn deinit(_: auto);
    fn next(_: auto): ObjectId?;
    fn count(): usize;
    fn remaining(): usize;
    fn reset(_: auto);
}

export class MemoryStore {
    object_hash: HashKind,
    storage: MemoryStorage,
    fn new(object_hash: HashKind): MemoryStore;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn totalBytes(): usize;
    fn clear(_: auto);
    fn contains(id: ObjectId): bool;
    fn exists(id: ObjectId): bool;
    fn writeBuf(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn write(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn writeBufWithKnownId(_: auto, kind: ObjectKind, payload: &[]u8, id: ObjectId): WriteResult;
    fn tryFind(id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn find(id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn tryHeader(id: ObjectId): HeaderResult;
    fn header(id: ObjectId): HeaderResult;
    fn iter(): MemoryIter;
    fn lookupPrefix(prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?): LoosePrefixOutcome;
    fn takeSnapshot(): MemoryStorage;
    fn persistToLoose(dest: &mut LooseStore): OdbError;
}

export class Proxy {
    inner: LooseStore?,
    object_hash: HashKind,
    memory_enabled: bool,
    storage: MemoryStorage,
    fn new(inner: LooseStore?, object_hash: HashKind): Proxy;
    fn standalone(object_hash: HashKind): Proxy;
    fn deinit(_: auto);
    fn withWritePassthrough(_: auto);
    fn enableObjectMemory(_: auto);
    fn takeObjectMemory(_: auto): MemoryStorage?;
    fn setObjectMemory(_: auto, new_storage: MemoryStorage): MemoryStorage?;
    fn resetObjectMemory(_: auto): MemoryStorage?;
    fn takeSnapshot(): MemoryStorage;
    fn numObjectsInMemory(): usize;
    fn contains(id: ObjectId): bool;
    fn exists(id: ObjectId): bool;
    fn existsWithoutRefresh(id: ObjectId): bool;
    fn tryFind(id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn find(id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn tryHeader(id: ObjectId): HeaderResult;
    fn header(id: ObjectId): HeaderResult;
    fn writeBuf(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn write(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn writeBufWithKnownId(_: auto, kind: ObjectKind, payload: &[]u8, id: ObjectId): WriteResult;
    fn iter(): MemoryIter;
    fn persistMemoryToInner(_: auto): OdbError;
}

export class SinkStats {
    objects_written: u64,
    raw_bytes_hashed: u64,
    compressed_bytes_discarded: u64,
    fn zero(): SinkStats;
}

export class Sink {
    object_hash: HashKind,
    compression: CompressionLevel?,
    stats: SinkStats,
    fn new(object_hash: HashKind): Sink;
    fn compress(level: CompressionLevel?): Sink;
    fn setCompression(_: auto, level: CompressionLevel?);
    fn isCompressing(): bool;
    fn objectHash(): HashKind;
    fn getStats(): SinkStats;
    fn resetStats(_: auto);
    fn possiblyCompress(_: auto, hdr: &[]u8, payload: &[]u8): OdbError;
    fn writeBuf(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn write(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn writeBufWithKnownId(_: auto, kind: ObjectKind, payload: &[]u8, id: ObjectId): WriteResult;
    fn writeStream(_: auto, kind: ObjectKind, size: u64, payload: &[]u8): WriteResult;
    fn writeStreamWithKnownId(_: auto, kind: ObjectKind, size: u64, payload: &[]u8, id: ObjectId): WriteResult;
    fn writeChunks(_: auto, kind: ObjectKind, chunks: &[]&[]u8): WriteResult;
}

export fn sink(object_hash: HashKind): Sink;
export class CacheStats {
    hits: u64,
    misses: u64,
    inserts: u64,
    evictions: u64,
    current_bytes: usize,
    max_bytes: usize,
    current_entries: usize,
    max_entries: usize,
    fn zero(max_bytes: usize, max_entries: usize): CacheStats;
    fn totalLookups(): u64;
    fn hitRate(): f64;
}

export class ObjectCacheEntry {
    id: ObjectId,
    kind: ObjectKind,
    data: []u8,
    last_used_tick: u64,
    fn create(id: ObjectId, kind: ObjectKind, payload: &[]u8, tick: u64): ObjectCacheEntry;
    fn deinit(_: auto);
}

export class ObjectCache {
    entries: OdbList<ObjectCacheEntry>,
    max_bytes: usize,
    max_entries: usize,
    current_bytes: usize,
    tick: u64,
    hits: u64,
    misses: u64,
    inserts: u64,
    evictions: u64,
    fn new(max_bytes: usize, max_entries: usize): ObjectCache;
    fn withMemoryLimit(max_bytes: usize): ObjectCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn currentBytes(): usize;
    fn maxBytes(): usize;
    fn stats(): CacheStats;
    fn findSlot(id: ObjectId): usize?;
    fn contains(id: ObjectId): bool;
    fn get(_: auto, id: ObjectId, out_buf: &mut OdbList<u8>): ObjectKind?;
    fn evictOneLru(_: auto): bool;
    fn put(_: auto, id: ObjectId, kind: ObjectKind, payload: &[]u8);
    fn remove(_: auto, id: ObjectId): bool;
}

export class PackCacheEntry {
    pack_id: u32,
    pack_offset: u64,
    kind: ObjectKind,
    compressed_size: usize,
    data: []u8,
    last_used_tick: u64,
    fn create(pack_id: u32, pack_offset: u64, kind: ObjectKind, compressed_size: usize, payload: &[]u8, tick: u64): PackCacheEntry;
    fn deinit(_: auto);
}

export class PackCacheGetResult {
    hit: bool,
    kind: ObjectKind,
    compressed_size: usize,
    fn found(kind: ObjectKind, compressed_size: usize): PackCacheGetResult;
    fn miss(): PackCacheGetResult;
}

export class PackCache {
    entries: OdbList<PackCacheEntry>,
    max_bytes: usize,
    max_entries: usize,
    current_bytes: usize,
    tick: u64,
    hits: u64,
    misses: u64,
    inserts: u64,
    evictions: u64,
    fn new(max_bytes: usize, max_entries: usize): PackCache;
    fn withMemoryLimit(max_bytes: usize): PackCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn currentBytes(): usize;
    fn maxBytes(): usize;
    fn stats(): CacheStats;
    fn findSlot(pack_id: u32, pack_offset: u64): usize?;
    fn get(_: auto, pack_id: u32, pack_offset: u64, out_buf: &mut OdbList<u8>): PackCacheGetResult;
    fn evictOneLru(_: auto): bool;
    fn put(_: auto, pack_id: u32, pack_offset: u64, kind: ObjectKind, compressed_size: usize, payload: &[]u8);
    fn removePack(_: auto, pack_id: u32): usize;
}

export class Cache {
    inner: LooseStore,
    object_cache_enabled: bool,
    pack_cache_enabled: bool,
    object_cache: ObjectCache,
    pack_cache: PackCache,
    fn fromLoose(store: LooseStore): Cache;
    fn deinit(_: auto);
    fn setObjectCache(_: auto, max_bytes: usize, max_entries: usize);
    fn setPackCache(_: auto, max_bytes: usize, max_entries: usize);
    fn unsetObjectCache(_: auto);
    fn unsetPackCache(_: auto);
    fn hasObjectCache(): bool;
    fn hasPackCache(): bool;
    fn objectCacheStats(): CacheStats;
    fn packCacheStats(): CacheStats;
    fn clearCaches(_: auto);
    fn contains(id: ObjectId): bool;
    fn tryFind(_: auto, id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn find(_: auto, id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn tryHeader(id: ObjectId): HeaderResult;
    fn header(id: ObjectId): HeaderResult;
    fn writeBuf(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn write(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn writeBufWithKnownId(_: auto, kind: ObjectKind, payload: &[]u8, id: ObjectId): WriteResult;
}

export fn readBeU32(buf: &[]u8, off: usize): u32;
export fn readBeU64(buf: &[]u8, off: usize): u64;
export fn pushBeU32(out: &mut OdbList<u8>, v: u32);
export fn pushBeU64(out: &mut OdbList<u8>, v: u64);
export enum DisambiguationStatus {
    NotFound,
    Unique,
    Ambiguous,
    Error
}

export class DisambiguationResult {
    status: DisambiguationStatus,
    id: ObjectId,
    prefix: Prefix,
    err: OdbError,
    fn notFound(): DisambiguationResult;
    fn unique(id: ObjectId): DisambiguationResult;
    fn uniquePrefix(id: ObjectId, prefix: Prefix): DisambiguationResult;
    fn ambiguous(): DisambiguationResult;
    fn failure(err: OdbError): DisambiguationResult;
    fn isUnique(): bool;
    fn isAmbiguous(): bool;
    fn isNotFound(): bool;
    fn isError(): bool;
}

export class PrefixCandidate {
    id: ObjectId,
    hex_len: usize,
    fn new(id: ObjectId, hex_len: usize): PrefixCandidate?;
    fn toPrefix(): Prefix;
    fn incHexLen(_: auto): bool;
    fn hexLen(): usize;
}

export fn pushUniqueOid(candidates: &mut OdbList<ObjectId>, oid: ObjectId);
export class IndexEntry {
    oid: ObjectId,
    pack_offset: u64,
    crc32_val: u32,
    has_crc32: bool,
    fn new(oid: ObjectId, pack_offset: u64, crc32_val: u32): IndexEntry;
}

export class IndexFile {
    path: []u8,
    object_hash: HashKind,
    version: u32,
    fanout: [256]u32,
    entries: OdbList<IndexEntry>,
    pack_checksum: ObjectId,
    idx_checksum: ObjectId,
    fn empty(path: &[]u8, object_hash: HashKind): IndexFile;
    fn deinit(_: auto);
    fn fromEntries(path: &[]u8, object_hash: HashKind, raw_entries: &[]IndexEntry): IndexFile;
    fn rebuildFanout(_: auto);
    fn fromBytes(path: &[]u8, bytes: &[]u8, object_hash: HashKind): IndexFile?;
    fn fromFile(path: &[]u8, object_hash: HashKind): IndexFile?;
    fn encodeV2(): OdbList<u8>;
    fn numObjects(): u32;
    fn oidAtIndex(entry_index: u32): ObjectId;
    fn packOffsetAtIndex(entry_index: u32): u64;
    fn lookup(id: ObjectId): u32?;
    fn lookupPrefix(prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?): DisambiguationResult;
}

export class MultiIndexEntry {
    oid: ObjectId,
    pack_index: u32,
    pack_offset: u64,
    fn new(oid: ObjectId, pack_index: u32, pack_offset: u64): MultiIndexEntry;
}

export class MultiIndexFile {
    path: []u8,
    object_hash: HashKind,
    pack_names: OdbList<[]u8>,
    fanout: [256]u32,
    entries: OdbList<MultiIndexEntry>,
    fn empty(path: &[]u8, object_hash: HashKind): MultiIndexFile;
    fn deinit(_: auto);
    fn fromEntries(path: &[]u8, object_hash: HashKind, names: &[]&[]u8, raw_entries: &[]MultiIndexEntry): MultiIndexFile;
    fn rebuildFanout(_: auto);
    fn fromBytes(path: &[]u8, bytes: &[]u8, object_hash: HashKind): MultiIndexFile?;
    fn fromFile(path: &[]u8, object_hash: HashKind): MultiIndexFile?;
    fn numObjects(): u32;
    fn numPacks(): u32;
    fn oidAtIndex(entry_index: u32): ObjectId;
    fn lookup(id: ObjectId): u32?;
    fn lookupPrefix(prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?): DisambiguationResult;
}

export fn applyGitDelta(base: &[]u8, delta: &[]u8, out: &mut OdbList<u8>): OdbError;
export class PackEntryHeader {
    type_code: u8,
    size: u64,
    data_offset: usize,
    ofs_delta_base: u64,
    ref_delta_base: ObjectId,
    ok: bool,
}

export class PackDataFile {
    path: []u8,
    object_hash: HashKind,
    version: u32,
    num_objects: u32,
    raw: []u8,
    fn fromBytes(path: &[]u8, bytes: &[]u8, object_hash: HashKind): PackDataFile?;
    fn fromFile(path: &[]u8, object_hash: HashKind): PackDataFile?;
    fn deinit(_: auto);
    fn decodeEntryHeader(offset: u64): PackEntryHeader;
    fn typeCodeToKind(type_code: u8): ObjectKind?;
    fn tryHeaderAt(offset: u64, idx_file: (&mut IndexFile)?): HeaderResult;
    fn decodeObjectAt(offset: u64, out_buf: &mut OdbList<u8>, idx_file: (&mut IndexFile)?, pack_id: u32, max_depth: usize): FindResult;
}

export enum PackSlotKind {
    Empty,
    SingleIndex,
    MultiIndex
}

export class PackSlot {
    slot_id: usize,
    generation: u32,
    kind: PackSlotKind,
    object_hash: HashKind,
    index_path: []u8,
    pack_path: []u8,
    mtime_ns: i128,
    index_state: OnDiskFileState,
    pack_state: OnDiskFileState,
    single_index: IndexFile?,
    multi_index: MultiIndexFile?,
    pack_data: PackDataFile?,
    fn empty(slot_id: usize, object_hash: HashKind): PackSlot;
    fn fromIndexPath(slot_id: usize, idx_path: &[]u8, pack_path: &[]u8, object_hash: HashKind, mtime_ns: i128): PackSlot;
    fn fromMultiIndexPath(slot_id: usize, midx_path: &[]u8, object_hash: HashKind, mtime_ns: i128): PackSlot;
    fn fromLoadedIndex(slot_id: usize, idx: IndexFile, pack: PackDataFile?): PackSlot;
    fn deinit(_: auto);
    fn isEmpty(): bool;
    fn isIndexLoaded(): bool;
    fn isPackLoaded(): bool;
    fn isDisposable(): bool;
    fn trash(_: auto);
    fn putBack(_: auto);
    fn ensureIndexLoaded(_: auto): bool;
    fn ensurePackLoaded(_: auto): bool;
    fn numObjects(): u32;
    fn contains(id: ObjectId): bool;
    fn lookupPrefix(prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?): DisambiguationResult;
}

export fn idxPathToPackPath(idx_path: &[]u8): []u8;
export class DynamicIter {
    ids: OdbList<ObjectId>,
    pos: usize,
    fn empty(): DynamicIter;
    fn deinit(_: auto);
    fn next(_: auto): ObjectId?;
    fn count(): usize;
    fn remaining(): usize;
    fn reset(_: auto);
}

export class StructureResult {
    ok: bool,
    records: OdbList<StructureRecord>,
    err: OdbError,
    fn success(records: OdbList<StructureRecord>): StructureResult;
    fn failure(err: OdbError): StructureResult;
    fn deinit(_: auto);
}

export class AlternatePathsResult {
    ok: bool,
    paths: OdbList<[]u8>,
    err: OdbError,
    fn success(paths: OdbList<[]u8>): AlternatePathsResult;
    fn failure(err: OdbError): AlternatePathsResult;
    fn deinit(_: auto);
}

export class StoreInitResult {
    ok: bool,
    store: Store,
    err: OdbError,
    fn success(store: Store): StoreInitResult;
    fn failure(err: OdbError): StoreInitResult;
}

export class Store {
    path: []u8,
    current_dir: []u8,
    object_hash: HashKind,
    slots_config: Slots,
    use_multi_pack_index: bool,
    alloc_limit_bytes: usize?,
    loose_compression: CompressionLevel,
    shared_repository_permissions: SharedPermissions,
    replacements: OdbList<Replacement>,
    slots: OdbList<PackSlot>,
    active_slot_indices: OdbList<usize>,
    loose_dbs: OdbList<LooseStore>,
    generation: u32,
    state_id: u32,
    initialized: bool,
    next_index_to_load: usize,
    loaded_indices: usize,
    num_handles_stable: usize,
    num_handles_unstable: usize,
    num_disk_state_consolidation: usize,
    fn emptyPlaceholder(): Store;
    fn at(objects_dir: &[]u8, object_hash: HashKind): StoreInitResult;
    fn atOpts(objects_dir: &[]u8, object_hash: HashKind, replacements_in: &[]Replacement, options: InitOptions): StoreInitResult;
    fn deinit(_: auto);
    fn getPath(): &[]u8;
    fn objectHash(): HashKind;
    fn marker(): SlotIndexMarker;
    fn applyReplacement(id: ObjectId, ignore_replacements: bool): ObjectId;
    fn consolidateWithDiskState(_: auto, load_one_new_index: bool): OdbError;
    fn registerPackSlot(_: auto, idx: IndexFile, pack: PackDataFile?): usize;
    fn loadOneIndex(_: auto): bool;
    fn loadAllIndices(_: auto): OdbError;
    fn toHandle(_: auto): Handle;
    fn toHandleWithMode(_: auto, refresh: RefreshMode): Handle;
    fn findInLoadedPacks(_: auto, id: ObjectId, out_buf: &mut OdbList<u8>, max_depth: usize): FindResult;
    fn headerInLoadedPacks(_: auto, id: ObjectId): HeaderResult;
    fn containsWithOpts(_: auto, id: ObjectId, refresh: RefreshMode, ignore_replacements: bool): bool;
    fn tryFindWithOpts(_: auto, id: ObjectId, out_buf: &mut OdbList<u8>, refresh: RefreshMode, ignore_replacements: bool, max_depth: usize): FindResult;
    fn tryHeaderWithOpts(_: auto, id: ObjectId, refresh: RefreshMode, ignore_replacements: bool): HeaderResult;
    fn writeBuf(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn write(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn writeBufWithKnownId(_: auto, kind: ObjectKind, payload: &[]u8, id: ObjectId): WriteResult;
    fn iter(_: auto): DynamicIter;
    fn packedObjectCount(_: auto): u64;
    fn lookupPrefix(_: auto, prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?, refresh: RefreshMode): DisambiguationResult;
    fn disambiguatePrefix(_: auto, candidate_in: PrefixCandidate, refresh: RefreshMode): DisambiguationResult;
    fn metrics(): Metrics;
    fn structure(_: auto): StructureResult;
    fn alternateDbPaths(_: auto): AlternatePathsResult;
    fn verifyIntegrity(_: auto): IntegrityOutcome;
}

export class Handle {
    store: &mut Store,
    refresh: RefreshMode,
    max_recursion_depth: usize,
    ignore_replacements: bool,
    loose_compression: CompressionLevel,
    shared_repository_permissions: SharedPermissions,
    object_cache_enabled: bool,
    pack_cache_enabled: bool,
    object_cache: ObjectCache,
    pack_cache: PackCache,
    cached_packed_object_count: u64?,
    fn deinit(_: auto);
    fn refreshMode(): RefreshMode;
    fn setRefreshMode(_: auto, mode: RefreshMode);
    fn refreshNever(_: auto);
    fn setObjectCache(_: auto, max_bytes: usize, max_entries: usize);
    fn setPackCache(_: auto, max_bytes: usize, max_entries: usize);
    fn unsetObjectCache(_: auto);
    fn unsetPackCache(_: auto);
    fn hasObjectCache(): bool;
    fn hasPackCache(): bool;
    fn objectCacheStats(): CacheStats;
    fn packCacheStats(): CacheStats;
    fn contains(_: auto, id: ObjectId): bool;
    fn exists(_: auto, id: ObjectId): bool;
    fn existsWithoutRefresh(_: auto, id: ObjectId): bool;
    fn tryFind(_: auto, id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn find(_: auto, id: ObjectId, out_buf: &mut OdbList<u8>): FindResult;
    fn tryHeader(_: auto, id: ObjectId): HeaderResult;
    fn header(_: auto, id: ObjectId): HeaderResult;
    fn writeBuf(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn write(_: auto, kind: ObjectKind, payload: &[]u8): WriteResult;
    fn writeBufWithKnownId(_: auto, kind: ObjectKind, payload: &[]u8, id: ObjectId): WriteResult;
    fn iter(_: auto): DynamicIter;
    fn lookupPrefix(_: auto, prefix: Prefix, candidates: (&mut OdbList<ObjectId>)?): DisambiguationResult;
    fn disambiguatePrefix(_: auto, candidate: PrefixCandidate): DisambiguationResult;
    fn packedObjectCount(_: auto): u64;
    fn metrics(): Metrics;
    fn structure(_: auto): StructureResult;
    fn verifyIntegrity(_: auto): IntegrityOutcome;
}

export fn at(objects_dir: &[]u8, object_hash: HashKind): StoreInitResult;
export fn atOpts(objects_dir: &[]u8, object_hash: HashKind, replacements: &[]Replacement, options: InitOptions): StoreInitResult;
