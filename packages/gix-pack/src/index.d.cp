// Type definitions for CP

export class PackList {
    items: std.ArrayListUnmanaged(T),
    fn init(): PackList<T>;
    fn initCapacity(cap: usize): PackList<T>;
    fn deinit(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn reserve(_: auto, additional: usize);
    fn push(_: auto, item: T);
    fn pushSlice(_: auto, slice: &[]T);
    fn pop(_: auto): T?;
    fn resize(_: auto, new_len: usize, fill: T);
    fn asSlice(): &[]T;
    fn asMutSlice(_: auto): []T;
    fn get(idx: usize): T?;
    fn getPtr(_: auto, idx: usize): (&mut T)?;
    fn last(): T?;
    fn lastPtr(_: auto): (&mut T)?;
    fn set(_: auto, idx: usize, item: T);
    fn swapRemove(_: auto, idx: usize): T?;
    fn orderedRemove(_: auto, idx: usize): T?;
    fn toOwnedSlice(_: auto): []T;
}

export fn dupBytes(src: &[]u8): []u8;
export fn allocZeroBytes(n: usize): []u8;
export fn freeBytes(buf: &[]u8);
export fn freeByteSlices(list: &mut PackList<[]u8>);
export fn readBeU16(buf: &[]u8, off: usize): u16;
export fn readBeU32(buf: &[]u8, off: usize): u32;
export fn readBeU64(buf: &[]u8, off: usize): u64;
export fn writeBeU32(dst: []u8, off: usize, v: u32);
export fn writeBeU64(dst: []u8, off: usize, v: u64);
export fn pushBeU32(out: &mut PackList<u8>, v: u32);
export fn pushBeU64(out: &mut PackList<u8>, v: u64);
export fn sourceName(path: &[]u8): &[]u8;
export fn metadataAllocLimit(alloc_limit_bytes: usize?): usize?;
export fn fanIsMonotonicallyIncreasing(fan: &[]u32): bool;
export fn verifyFan(fan: &[]u32): usize?;
export class EntryRange {
    start: Offset,
    end: Offset,
    fn new(start: Offset, end: Offset): EntryRange;
    fn len(): u64;
    fn isEmpty(): bool;
    fn contains(off: Offset): bool;
    fn eql(other: EntryRange): bool;
}

export enum PackVersion {
    V2,
    V3
}

export enum IndexVersion {
    V1,
    V2
}

export enum MultiIndexVersion {
    V1
}

export enum PackErrorKind {
    None,
    Io,
    NotFound,
    CorruptHeader,
    UnsupportedVersion,
    CorruptEntry,
    CorruptDelta,
    CorruptZlib,
    CorruptIndex,
    CorruptMultiIndex,
    CorruptFanout,
    ChecksumMismatch,
    Crc32Mismatch,
    OidMismatch,
    SizeMismatch,
    OutOfBounds,
    DeltaBaseNotFound,
    DeltaDepthExceeded,
    AllocationLimit,
    AmbiguousPrefix,
    InvalidPath,
    Interrupted,
    Unsupported,
    WrongObjectKind,
    DuplicateEntry,
    UnsortedInput
}

export class PackError {
    kind: PackErrorKind,
    message: &[]u8,
    offset: Offset,
    expected_u64: u64,
    actual_u64: u64,
    fn ok(): PackError;
    fn fail(kind: PackErrorKind, msg: &[]u8): PackError;
    fn atOffset(kind: PackErrorKind, msg: &[]u8, off: Offset): PackError;
    fn mismatch(kind: PackErrorKind, msg: &[]u8, expected: u64, actual: u64): PackError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isCorruption(): bool;
}

export class InterruptFlag {
    cancelled: bool,
    fn new(): InterruptFlag;
    fn cancel(_: auto);
    fn reset(_: auto);
    fn isCancelled(): bool;
}

export class ProgressCounter {
    name: &[]u8,
    done: u64,
    total: u64?,
    fn init(name: &[]u8, total: u64?): ProgressCounter;
    fn discard(): ProgressCounter;
    fn inc(_: auto);
    fn incBy(_: auto, n: u64);
    fn set(_: auto, n: u64);
    fn setTotal(_: auto, total: u64?);
    fn fraction(): f64;
}

export class Location {
    pack_id: PackId,
    entry_range: EntryRange,
    fn new(pack_id: PackId, start: Offset, end: Offset): Location;
    fn entrySize(): usize;
    fn byteOffset(): Offset;
    fn endOffset(): Offset;
    fn eql(other: Location): bool;
}

export class FindEntry {
    data: []u8,
    version: PackVersion,
    fn fromSlice(raw: &[]u8, version: PackVersion): FindEntry;
    fn deinit(_: auto);
}

export class PackedObjectData {
    kind: ObjectKind,
    hash_kind: HashKind,
    data: []u8,
    fn fromSlice(kind: ObjectKind, hash_kind: HashKind, payload: &[]u8): PackedObjectData;
    fn empty(kind: ObjectKind, hash_kind: HashKind): PackedObjectData;
    fn deinit(_: auto);
    fn computeId(): ObjectId;
}

export class BundleFindResult {
    found: bool,
    kind: ObjectKind,
    location: Location?,
    num_deltas: u32,
    decompressed_size: u64,
    compressed_size: usize,
    err: PackError,
    fn notFound(): BundleFindResult;
    fn hit(kind: ObjectKind, loc: Location?, num_deltas: u32, decompressed_size: u64, compressed_size: usize): BundleFindResult;
    fn failure(e: PackError): BundleFindResult;
    fn isOk(): bool;
}

export enum PrefixLookupStatus {
    NotFound,
    Unique,
    Ambiguous
}

export class PrefixLookupOutcome {
    status: PrefixLookupStatus,
    entry_index: EntryIndex,
    fn notFound(): PrefixLookupOutcome;
    fn unique(idx: EntryIndex): PrefixLookupOutcome;
    fn ambiguous(): PrefixLookupOutcome;
    fn isUnique(): bool;
    fn isAmbiguous(): bool;
}

export enum VerificationMode {
    HashCrc32Decode,
    HashCrc32DecodeEncode,
    Less
}

export enum TraversalAlgorithm {
    DeltaTreeLookup,
    Lookup
}

export enum InputMode {
    AsIs,
    Verify,
    Restore
}

export enum InputCompressionMode {
    KeepCompressed,
    DiscardCompressed
}

export enum OutputEntryMode {
    Raw,
    Recompress
}

export enum ObjectExpansion {
    None,
    TreeContents,
    TreeAdditionsComparedToAncestor
}

export class ChecksumVerifyResult {
    ok: bool,
    actual: ObjectId,
    expected: ObjectId,
    err: PackError,
    fn matched(id: ObjectId): ChecksumVerifyResult;
    fn mismatch(actual: ObjectId, expected: ObjectId, msg: &[]u8): ChecksumVerifyResult;
    fn failure(hash_kind: HashKind, err: PackError): ChecksumVerifyResult;
}

export fn verifyChecksumOnDiskOrMem(data_path: &[]u8, data: &[]u8, expected: ObjectId, object_hash: HashKind, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): ChecksumVerifyResult;
export fn readAllFileBytes(path: &[]u8): ([]u8)?;
export fn hashBytes(kind: HashKind, bytes: &[]u8): ObjectId;
export fn compareObjectIds(a: ObjectId, b: ObjectId): Ordering;
export fn oidMatchesPrefix(oid: ObjectId, prefix: Prefix): bool;
export class TraverseStatistics {
    average_chain_length: f32,
    objects_per_chain_length: [64]u32,
    overflow_chain_count: u32,
    total_compressed_entries_size: u64,
    total_decompressed_entries_size: u64,
    total_object_size: u64,
    pack_size: u64,
    num_commits: u32,
    num_trees: u32,
    num_tags: u32,
    num_blobs: u32,
    total_chain_length: u64,
    fn zero(pack_size: u64): TraverseStatistics;
    fn totalObjects(): u32;
    fn record(_: auto, kind: ObjectKind, chain_len: u32, compressed_size: u64, decompressed_size: u64, object_size: u64);
    fn merge(_: auto, other: TraverseStatistics);
}

export fn pathParent(path: &[]u8): &[]u8;
export fn joinPath(dir: &[]u8, name: &[]u8): []u8;
export fn withExtension(path: &[]u8, new_ext: &[]u8): []u8;
export fn endsWith(s: &[]u8, suffix: &[]u8): bool;
export fn startsWith(s: &[]u8, prefix: &[]u8): bool;
export class CacheStats {
    hits: u64,
    misses: u64,
    puts: u64,
    evictions: u64,
    mem_used: usize,
    mem_limit: usize,
    entry_count: usize,
    fn zero(mem_limit: usize): CacheStats;
    fn hitRate(): f64;
}

export class DecodeCacheHit {
    kind: ObjectKind,
    compressed_size: usize,
}

export class NeverCache {
    dummy: u8,
    fn new(): NeverCache;
    fn put(_: auto, pack_id: PackId, offset: Offset, data: &[]u8, kind: ObjectKind, compressed_size: usize);
    fn get(_: auto, pack_id: PackId, offset: Offset, out: &mut PackList<u8>): DecodeCacheHit?;
    fn deinit(_: auto);
}

export class StaticLinkedListCache {
    entries: PackList<DecodeEntrySlot>,
    max_entries: usize,
    mem_used: usize,
    mem_limit: usize,
    tick: u64,
    stats: CacheStats,
    fn new(max_entries: usize, mem_limit: usize): StaticLinkedListCache;
    fn defaultCache(): StaticLinkedListCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn memoryUsed(): usize;
    fn memoryLimit(): usize;
    fn evictLru(_: auto): bool;
    fn put(_: auto, pack_id: PackId, offset: Offset, data: &[]u8, kind: ObjectKind, compressed_size: usize);
    fn get(_: auto, pack_id: PackId, offset: Offset, out: &mut PackList<u8>): DecodeCacheHit?;
}

export class MemoryCappedDecodeCache {
    slots: PackList<DecodeEntrySlot>,
    mem_used: usize,
    mem_limit: usize,
    tick: u64,
    stats: CacheStats,
    fn new(memory_cap_in_bytes: usize): MemoryCappedDecodeCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn capacity(): usize;
    fn memoryUsed(): usize;
    fn len(): usize;
    fn evictOldest(_: auto): bool;
    fn put(_: auto, pack_id: PackId, offset: Offset, data: &[]u8, kind: ObjectKind, compressed_size: usize);
    fn get(_: auto, pack_id: PackId, offset: Offset, out: &mut PackList<u8>): DecodeCacheHit?;
}

export enum DecodeCacheMode {
    Never,
    StaticLinkedList,
    MemoryCapped
}

export class DecodeCache {
    mode: DecodeCacheMode,
    static_cache: StaticLinkedListCache,
    dynamic_cache: MemoryCappedDecodeCache,
    fn never(): DecodeCache;
    fn staticLru(max_entries: usize, mem_limit: usize): DecodeCache;
    fn memoryCapped(mem_limit_bytes: usize): DecodeCache;
    fn deinit(_: auto);
    fn put(_: auto, pack_id: PackId, offset: Offset, data: &[]u8, kind: ObjectKind, compressed_size: usize);
    fn get(_: auto, pack_id: PackId, offset: Offset, out: &mut PackList<u8>): DecodeCacheHit?;
    fn stats(): CacheStats;
}

export class NeverObjectCache {
    dummy: u8,
    fn new(): NeverObjectCache;
    fn put(_: auto, id: ObjectId, kind: ObjectKind, data: &[]u8);
    fn get(_: auto, id: ObjectId, out: &mut PackList<u8>): ObjectKind?;
    fn deinit(_: auto);
}

export class MemoryCappedObjectCache {
    slots: PackList<ObjectCacheSlot>,
    mem_used: usize,
    mem_limit: usize,
    tick: u64,
    stats: CacheStats,
    fn new(memory_cap_in_bytes: usize): MemoryCappedObjectCache;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn memoryUsed(): usize;
    fn len(): usize;
    fn evictOldest(_: auto): bool;
    fn put(_: auto, id: ObjectId, kind: ObjectKind, data: &[]u8);
    fn get(_: auto, id: ObjectId, out: &mut PackList<u8>): ObjectKind?;
}

export enum DeltaTreeNodeKind {
    None,
    Root,
    Child
}

export class DeltaTreeItem {
    offset: Offset,
    next_offset: Offset,
    index_entry_id: u32,
    expected_crc32: u32,
    children: PackList<u32>,
    fn init(offset: Offset, index_entry_id: u32, expected_crc32: u32): DeltaTreeItem;
    fn deinit(_: auto);
    fn entrySize(): u64;
}

export class FutureChildOffset {
    parent_offset: Offset,
    child_index: u32,
}

export class RefDeltaBucket {
    base_id: ObjectId,
    child_indices: PackList<u32>,
    fn init(base_id: ObjectId): RefDeltaBucket;
    fn deinit(_: auto);
}

export class DeltaTraversalStep {
    is_root: bool,
    item_index: u32,
    depth: u32,
    parent_step: u32,
}

export class DeltaTree {
    root_items: PackList<DeltaTreeItem>,
    child_items: PackList<DeltaTreeItem>,
    last_seen: DeltaTreeNodeKind,
    future_child_offsets: PackList<FutureChildOffset>,
    ref_child_buckets: PackList<RefDeltaBucket>,
    item_alloc_limit_bytes: usize?,
    fn withCapacity(num_objects: usize, alloc_limit_bytes: usize?): DeltaTree;
    fn deinit(_: auto);
    fn numItems(): usize;
    fn numRoots(): usize;
    fn numChildren(): usize;
    fn updatePreviousNextOffset(_: auto, offset: Offset): PackError;
    fn findRootByOffset(offset: Offset): usize?;
    fn findChildByOffset(offset: Offset): usize?;
    fn addRoot(_: auto, offset: Offset, index_entry_id: u32, expected_crc32: u32): PackError;
    fn addChildByOffset(_: auto, offset: Offset, base_offset: Offset, index_entry_id: u32, expected_crc32: u32): PackError;
    fn addChildByRef(_: auto, offset: Offset, base_id: ObjectId, index_entry_id: u32, expected_crc32: u32): PackError;
    fn finish(_: auto, pack_entries_end: Offset): PackError;
    fn buildTraversalSchedule(out: &mut PackList<DeltaTraversalStep>): PackError;
}

export class DecodedPackHeader {
    ok: bool,
    version: PackVersion,
    num_objects: u32,
    err: PackError,
    fn success(version: PackVersion, num_objects: u32): DecodedPackHeader;
    fn failure(err: PackError): DecodedPackHeader;
}

export fn decodePackHeader(data: &[]u8): DecodedPackHeader;
export fn encodePackHeader(version: PackVersion, num_objects: u32): [12]u8;
export fn leb64Encode(n_in: u64, buf: &mut [10]u8): &[]u8;
export class Leb64DecodeResult {
    ok: bool,
    value: u64,
    consumed: usize,
    err: PackError,
}

export fn leb64Decode(data: &[]u8): Leb64DecodeResult;
export enum EntryHeaderKind {
    Commit,
    Tree,
    Blob,
    Tag,
    RefDelta,
    OfsDelta
}

export class EntryHeader {
    kind: EntryHeaderKind,
    base_id: ObjectId,
    base_distance: u64,
    fn commit(): EntryHeader;
    fn tree(): EntryHeader;
    fn blob(): EntryHeader;
    fn tag(): EntryHeader;
    fn fromObjectKind(obj_kind: ObjectKind): EntryHeader;
    fn refDelta(base_id: ObjectId): EntryHeader;
    fn ofsDelta(base_distance: u64): EntryHeader;
    fn verifiedBasePackOffset(pack_offset: Offset, distance: u64): Offset?;
    fn asKind(): ObjectKind?;
    fn asTypeId(): u8;
    fn isDelta(): bool;
    fn isBase(): bool;
    fn writeTo(decompressed_size: u64, out: &mut PackList<u8>): usize;
    fn canonicalSize(decompressed_size: u64): usize;
    fn eql(other: EntryHeader): bool;
}

export class PackEntry {
    header: EntryHeader,
    decompressed_size: u64,
    data_offset: Offset,
    encoded_header_size: u16,
    fn headerSize(): usize;
    fn packOffset(): Offset;
    fn basePackOffset(): Offset?;
}

export class DecodePackEntryResult {
    ok: bool,
    entry: PackEntry,
    err: PackError,
    fn success(entry: PackEntry): DecodePackEntryResult;
    fn failure(err: PackError): DecodePackEntryResult;
}

export fn decodePackEntryFromBytes(slice: &[]u8, pack_offset: Offset, hash_kind: HashKind): DecodePackEntryResult;
export class DeltaHeaderSizeResult {
    ok: bool,
    size: u64,
    consumed: usize,
    err: PackError,
}

export fn decodeDeltaHeaderSize(d: &[]u8): DeltaHeaderSizeResult;
export fn encodeDeltaHeaderSize(size_in: u64, out: &mut PackList<u8>);
export class DecodedDeltaHeader {
    ok: bool,
    base_size: u64,
    target_size: u64,
    header_len: usize,
    err: PackError,
}

export fn decodeDeltaHeader(delta: &[]u8): DecodedDeltaHeader;
export enum DeltaInstructionKind {
    Copy,
    Insert
}

export class DeltaInstruction {
    kind: DeltaInstructionKind,
    offset: usize,
    len: usize,
}

export fn applyDeltaInstructions(base: &[]u8, target: []u8, instructions: &[]u8): PackError;
export fn applyDelta(base: &[]u8, delta: &[]u8, out: &mut PackList<u8>, alloc_limit: usize?): PackError;
export fn encodeDeltaCopy(offset_in: usize, len_in: usize, out: &mut PackList<u8>);
export fn encodeDeltaInsert(literal: &[]u8, out: &mut PackList<u8>);
export fn createDelta(base: &[]u8, target: &[]u8): []u8;
export class InflateZlibResult {
    ok: bool,
    data: []u8,
    bytes_consumed: usize,
    err: PackError,
    fn failure(err: PackError): InflateZlibResult;
    fn deinit(_: auto);
}

export fn inflateZlibPrefix(zlib_bytes: &[]u8, max_out_bytes: usize?): InflateZlibResult;
export fn deflateZlibAlloc(input: &[]u8): ([]u8)?;
export fn computeCrc32(data: &[]u8): u32;
export enum ResolvedBaseKind {
    NotFound,
    InPackOffset,
    OutOfPackData
}

export class ResolvedBase {
    kind: ResolvedBaseKind,
    pack_offset: Offset,
    obj_kind: ObjectKind,
    data: []u8,
    fn notFound(): ResolvedBase;
    fn inPack(offset: Offset): ResolvedBase;
    fn outOfPack(obj_kind: ObjectKind, data: &[]u8): ResolvedBase;
    fn deinit(_: auto);
}

export class RefBaseMap {
    in_pack_oids: PackList<ObjectId>,
    in_pack_offsets: PackList<Offset>,
    ext_oids: PackList<ObjectId>,
    ext_kinds: PackList<ObjectKind>,
    ext_data: PackList<[]u8>,
    fn init(): RefBaseMap;
    fn deinit(_: auto);
    fn addInPack(_: auto, oid: ObjectId, offset: Offset);
    fn addExternal(_: auto, oid: ObjectId, kind: ObjectKind, data: &[]u8);
    fn resolve(oid: ObjectId): ResolvedBase;
}

export class DecodeEntryOutcome {
    ok: bool,
    kind: ObjectKind,
    num_deltas: u32,
    decompressed_size: u64,
    compressed_size: usize,
    object_size: u64,
    err: PackError,
    fn success(kind: ObjectKind, num_deltas: u32, decompressed_size: u64, compressed_size: usize, object_size: u64): DecodeEntryOutcome;
    fn failure(err: PackError): DecodeEntryOutcome;
}

export class DecodeHeaderOutcome {
    ok: bool,
    kind: ObjectKind,
    object_size: u64,
    num_deltas: u32,
    err: PackError,
    fn success(kind: ObjectKind, object_size: u64, num_deltas: u32): DecodeHeaderOutcome;
    fn failure(err: PackError): DecodeHeaderOutcome;
}

export class OpenDataFileResult {
    ok: bool,
    file: DataFile,
    err: PackError,
    fn success(f: DataFile): OpenDataFileResult;
    fn failure(err: PackError): OpenDataFileResult;
}

export class DecompressEntryResult {
    ok: bool,
    compressed_size: usize,
    err: PackError,
}

export class BuildDeltaTreeResult {
    ok: bool,
    tree: DeltaTree,
    err: PackError,
}

export class DataFile {
    data: []u8,
    path: []u8,
    id: PackId,
    version: PackVersion,
    num_objects: u32,
    object_hash: HashKind,
    alloc_limit_bytes: usize?,
    fn empty(): DataFile;
    fn at(path: &[]u8, object_hash: HashKind, id: PackId): OpenDataFileResult;
    fn fromBytes(bytes: &[]u8, path: &[]u8, object_hash: HashKind, id: PackId): OpenDataFileResult;
    fn fromOwnedBytes(raw: []u8, path: &[]u8, object_hash: HashKind, id: PackId): OpenDataFileResult;
    fn deinit(_: auto);
    fn setAllocLimit(_: auto, limit: usize?);
    fn getVersion(): PackVersion;
    fn numObjects(): u32;
    fn dataLen(): usize;
    fn rawBytes(): &[]u8;
    fn objectHash(): HashKind;
    fn packEnd(): usize;
    fn getPath(): &[]u8;
    fn checksum(): ObjectId;
    fn entrySlice(range: EntryRange): (&[]u8)?;
    fn entryCrc32(pack_offset: Offset, size: usize): u32?;
    fn entry(pack_offset: Offset): PackEntry?;
    fn tryEntry(pack_offset: Offset): PackError;
    fn decompressEntry(pack_entry: PackEntry, out: &mut PackList<u8>): DecompressEntryResult;
    fn decodeHeader(pack_entry: PackEntry, ref_map: (&RefBaseMap)?): DecodeHeaderOutcome;
    fn decodeEntry(pack_entry: PackEntry, out: &mut PackList<u8>, cache: &mut DecodeCache, ref_map: (&RefBaseMap)?): DecodeEntryOutcome;
    fn decodeAtOffset(pack_offset: Offset, out: &mut PackList<u8>, cache: &mut DecodeCache, ref_map: (&RefBaseMap)?): DecodeEntryOutcome;
    fn verifyChecksum(progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): ChecksumVerifyResult;
    fn buildDeltaTreeFromOffsets(sorted_offsets: &[]Offset, index_entry_ids: &[]u32, expected_crc32s: &[]u32, ref_map: (&RefBaseMap)?, interrupt: &mut InterruptFlag): BuildDeltaTreeResult;
}

export class InputEntry {
    header: EntryHeader,
    header_size: u16,
    decompressed_size: u64,
    compressed: ([]u8)?,
    compressed_size: usize,
    crc32: u32,
    pack_offset: Offset,
    trailer: ObjectId?,
    fn deinit(_: auto);
    fn totalEncodedSize(): usize;
    fn clone(): InputEntry;
}

export class NextInputEntryResult {
    has_entry: bool,
    entry: InputEntry,
    err: PackError,
    fn done(): NextInputEntryResult;
    fn item(e: InputEntry): NextInputEntryResult;
    fn failure(err: PackError): NextInputEntryResult;
}

export class InitBytesToEntriesResult {
    ok: bool,
    iter: BytesToEntriesIter,
    err: PackError,
}

export class EncodePackResult {
    ok: bool,
    pack_bytes: []u8,
    checksum: ObjectId,
    err: PackError,
    fn deinit(_: auto);
}

export class ThinPackResolveResult {
    ok: bool,
    appended_bases: u32,
    err: PackError,
}

export class BytesToEntriesIter {
    src: &[]u8,
    pos: usize,
    version: PackVersion,
    num_objects: u32,
    objects_read: u32,
    object_hash: HashKind,
    mode: InputMode,
    compression_mode: InputCompressionMode,
    alloc_limit_bytes: usize?,
    hasher_state: Hasher,
    trailer_verified: bool,
    pack_checksum: ObjectId?,
    fn init(pack_bytes: &[]u8, mode: InputMode, compression_mode: InputCompressionMode, object_hash: HashKind): InitBytesToEntriesResult;
    fn remainingObjects(): u32;
    fn currentOffset(): Offset;
    fn next(_: auto): NextInputEntryResult;
    fn verifyTrailer(_: auto): PackError;
}

export fn encodeInputEntriesToPack(entries: &[]InputEntry, version: PackVersion, object_hash: HashKind): EncodePackResult;
export fn resolveThinPackRefDeltas(entries: &mut PackList<InputEntry>, ref_map: &RefBaseMap): ThinPackResolveResult;
export class CountObject {
    id: ObjectId,
    location: Location?,
    fn loose(id: ObjectId): CountObject;
    fn fromPacked(id: ObjectId, loc: Location): CountObject;
}

export class CountStatistics {
    input_objects: usize,
    expanded_objects: usize,
    decoded_objects: usize,
    total_objects: usize,
    fn zero(): CountStatistics;
}

export class CountOptions {
    expansion: ObjectExpansion,
    deduplicate: bool,
    fn defaultOptions(): CountOptions;
}

export class ObjectCounter {
    objects: PackList<CountObject>,
    stats: CountStatistics,
    options: CountOptions,
    fn init(options: CountOptions): ObjectCounter;
    fn deinit(_: auto);
    fn contains(id: ObjectId): bool;
    fn add(_: auto, obj: CountObject): bool;
    fn sortForPackLocality(_: auto);
}

export enum OutputEntryKind {
    Base,
    DeltaRef,
    DeltaOfs
}

export class OutputEntry {
    id: ObjectId,
    kind: OutputEntryKind,
    obj_kind: ObjectKind,
    base_id: ObjectId,
    base_index: usize,
    decompressed_size: u64,
    compressed_data: []u8,
    fn baseObject(id: ObjectId, obj_kind: ObjectKind, raw_payload: &[]u8): OutputEntry?;
    fn ofsDeltaObject(id: ObjectId, base_index: usize, base_payload: &[]u8, target_payload: &[]u8): OutputEntry?;
    fn refDeltaObject(id: ObjectId, base_id: ObjectId, base_payload: &[]u8, target_payload: &[]u8): OutputEntry?;
    fn deinit(_: auto);
}

export class OutputStatistics {
    objects_copied_from_pack: usize,
    objects_compressed: usize,
    objects_delta_encoded: usize,
    total_written_bytes: usize,
    fn zero(): OutputStatistics;
}

export class WrittenEntryMeta {
    id: ObjectId,
    pack_offset: Offset,
    crc32: u32,
    encoded_size: usize,
}

export class BuiltPackResult {
    ok: bool,
    pack_bytes: []u8,
    checksum: ObjectId,
    entries: PackList<WrittenEntryMeta>,
    stats: OutputStatistics,
    err: PackError,
    fn deinit(_: auto);
}

export class PackBytesBuilder {
    version: PackVersion,
    object_hash: HashKind,
    entries: PackList<OutputEntry>,
    stats: OutputStatistics,
    fn init(version: PackVersion, object_hash: HashKind): PackBytesBuilder;
    fn deinit(_: auto);
    fn addObject(_: auto, kind: ObjectKind, payload: &[]u8): usize?;
    fn addOfsDelta(_: auto, kind: ObjectKind, base_index: usize, base_payload: &[]u8, target_payload: &[]u8): usize?;
    fn addRefDelta(_: auto, kind: ObjectKind, base_id: ObjectId, base_payload: &[]u8, target_payload: &[]u8): usize?;
    fn addOutputEntry(_: auto, entry: OutputEntry): usize;
    fn build(_: auto): BuiltPackResult;
}

export class IndexEntry {
    oid: ObjectId,
    pack_offset: Offset,
    crc32: u32?,
    fn new(oid: ObjectId, pack_offset: Offset, crc32_val: u32?): IndexEntry;
    fn eql(other: IndexEntry): bool;
}

export class PackOffsetEntry {
    pack_offset: Offset,
    oid: ObjectId,
    entry_index: EntryIndex,
    crc32: u32,
}

export class OpenIndexFileResult {
    ok: bool,
    file: IndexFile,
    err: PackError,
    fn success(f: IndexFile): OpenIndexFileResult;
    fn failure(err: PackError): OpenIndexFileResult;
}

export class EncodeIndexResult {
    ok: bool,
    index_bytes: []u8,
    index_checksum: ObjectId,
    num_objects: u32,
    err: PackError,
    fn deinit(_: auto);
}

export class WriteIndexFromPackResult {
    ok: bool,
    index_bytes: []u8,
    index_checksum: ObjectId,
    pack_checksum: ObjectId,
    num_objects: u32,
    err: PackError,
    fn deinit(_: auto);
}

export class IndexFile {
    data: []u8,
    path: []u8,
    version: IndexVersion,
    num_objects: u32,
    fan: [256]u32,
    hash_len: usize,
    object_hash: HashKind,
    fn empty(): IndexFile;
    fn at(path: &[]u8, object_hash: HashKind): OpenIndexFileResult;
    fn fromBytes(bytes: &[]u8, path: &[]u8, object_hash: HashKind): OpenIndexFileResult;
    fn fromOwnedBytes(raw: []u8, path: &[]u8, object_hash: HashKind): OpenIndexFileResult;
    fn deinit(_: auto);
    fn getVersion(): IndexVersion;
    fn getPath(): &[]u8;
    fn rawBytes(): &[]u8;
    fn numObjects(): EntryIndex;
    fn objectHash(): HashKind;
    fn fanout(): [256]u32;
    fn packChecksum(): ObjectId;
    fn indexChecksum(): ObjectId;
    fn v2OidsStart(): usize;
    fn v2CrcStart(): usize;
    fn v2Offsets32Start(): usize;
    fn v2Offsets64Start(): usize;
    fn v2NumLargeOffsets(): usize;
    fn oidSliceAtIndex(index: EntryIndex): (&[]u8)?;
    fn oidAtIndex(index: EntryIndex): ObjectId?;
    fn packOffsetAtIndex(index: EntryIndex): Offset?;
    fn crc32AtIndex(index: EntryIndex): u32?;
    fn entryAtIndex(index: EntryIndex): IndexEntry?;
    fn lookupIndex(oid: ObjectId): EntryIndex?;
    fn lookup(oid: ObjectId): Offset?;
    fn lookupPrefix(prefix: Prefix): PrefixLookupOutcome;
    fn disambiguatePrefix(oid: ObjectId, min_hex_len: usize): usize?;
    fn collectEntries(out: &mut PackList<IndexEntry>);
    fn collectSortedByPackOffset(out: &mut PackList<PackOffsetEntry>);
    fn buildRefBaseMap(): RefBaseMap;
}

export fn commonHexPrefixLen(a: &[]u8, b: &[]u8): usize;
export fn sortPackOffsetEntries(items: []PackOffsetEntry);
export fn sortIndexEntriesByOid(items: []IndexEntry);
export fn encodeIndex(entries_in: &[]IndexEntry, pack_checksum: ObjectId, version: IndexVersion, object_hash: HashKind): EncodeIndexResult;
export fn writeIndexFromPackBytes(pack_bytes: &[]u8, version: IndexVersion, object_hash: HashKind, external_bases: (&RefBaseMap)?, interrupt: &mut InterruptFlag): WriteIndexFromPackResult;
export class TraverseOptions {
    traversal: TraversalAlgorithm,
    verification: VerificationMode,
    check_pack_checksum: bool,
    fn defaultOptions(): TraverseOptions;
}

export class TraverseOutcome {
    ok: bool,
    actual_index_checksum: ObjectId,
    statistics: TraverseStatistics,
    err: PackError,
    fn success(idx_checksum: ObjectId, stats: TraverseStatistics): TraverseOutcome;
    fn failure(hash_kind: HashKind, err: PackError): TraverseOutcome;
}

export class VerifyIntegrityOptions {
    verify_mode: VerificationMode,
    traversal: TraversalAlgorithm,
    fn defaultOptions(): VerifyIntegrityOptions;
}

export class VerifyIntegrityOutcome {
    ok: bool,
    actual_index_checksum: ObjectId,
    pack_traverse_statistics: TraverseStatistics?,
    err: PackError,
    fn success(idx_checksum: ObjectId, stats: TraverseStatistics?): VerifyIntegrityOutcome;
    fn failure(hash_kind: HashKind, err: PackError): VerifyIntegrityOutcome;
}

export fn verifyIndexChecksum(index: &IndexFile, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): ChecksumVerifyResult;
export fn verifyIndexStructure(index: &IndexFile): PackError;
export fn traverseWithLookup(index: &IndexFile, pack: &DataFile, cache: &mut DecodeCache, options: TraverseOptions, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): TraverseOutcome;
export fn traverseWithIndex(index: &IndexFile, pack: &DataFile, options: TraverseOptions, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): TraverseOutcome;
export fn traverseIndex(index: &IndexFile, pack: &DataFile, cache: &mut DecodeCache, options: TraverseOptions, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): TraverseOutcome;
export fn verifyIndexIntegrity(index: &IndexFile, pack_opt: (&DataFile)?, cache: &mut DecodeCache, options: VerifyIntegrityOptions, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): VerifyIntegrityOutcome;
export class MultiIndexEntry {
    oid: ObjectId,
    pack_offset: Offset,
    pack_index: PackIndex,
    fn new(oid: ObjectId, pack_offset: Offset, pack_index: PackIndex): MultiIndexEntry;
    fn eql(other: MultiIndexEntry): bool;
}

export class MultiIndexPackLocation {
    pack_index: PackIndex,
    pack_offset: Offset,
}

export class ChunkByteRange {
    start: usize,
    end: usize,
    fn len(): usize;
}

export class ParseIndexNamesResult {
    ok: bool,
    names: PackList<[]u8>,
    err: PackError,
    fn deinit(_: auto);
}

export fn parseIndexNamesChunk(chunk: &[]u8, num_packs: u32, alloc_limit_bytes: usize?): ParseIndexNamesResult;
export fn indexNamesStorageSize(names: &[]&[]u8): u64;
export fn encodeIndexNamesChunk(names: &[]&[]u8, out: &mut PackList<u8>);
export class ParseFanoutResult {
    ok: bool,
    fan: [256]u32,
    err: PackError,
}

export fn parseFanoutChunk(chunk: &[]u8): ParseFanoutResult;
export class OpenMultiIndexResult {
    ok: bool,
    file: MultiIndexFile,
    err: PackError,
    fn success(f: MultiIndexFile): OpenMultiIndexResult;
    fn failure(err: PackError): OpenMultiIndexResult;
}

export class MultiIndexFile {
    data: []u8,
    path: []u8,
    version: MultiIndexVersion,
    hash_len: usize,
    object_hash: HashKind,
    num_indices: u32,
    num_objects: u32,
    alloc_limit_bytes: usize?,
    fan: [256]u32,
    index_names: PackList<[]u8>,
    lookup_ofs: usize,
    offsets_ofs: usize,
    large_offsets: ChunkByteRange?,
    fn empty(): MultiIndexFile;
    fn at(path: &[]u8): OpenMultiIndexResult;
    fn fromBytes(bytes: &[]u8, path: &[]u8): OpenMultiIndexResult;
    fn fromBytesWithLimit(bytes: &[]u8, path: &[]u8, alloc_limit: usize?): OpenMultiIndexResult;
    fn fromOwnedBytes(raw: []u8, path: &[]u8, alloc_limit: usize?): OpenMultiIndexResult;
    fn deinit(_: auto);
    fn getVersion(): MultiIndexVersion;
    fn getPath(): &[]u8;
    fn rawBytes(): &[]u8;
    fn objectHash(): HashKind;
    fn numIndices(): u32;
    fn numObjects(): EntryIndex;
    fn fanout(): [256]u32;
    fn indexNameAt(pack_idx: PackIndex): (&[]u8)?;
    fn checksum(): ObjectId;
    fn oidSliceAtIndex(index: EntryIndex): (&[]u8)?;
    fn oidAtIndex(index: EntryIndex): ObjectId?;
    fn packIdAndPackOffsetAtIndex(index: EntryIndex): MultiIndexPackLocation?;
    fn entryAtIndex(index: EntryIndex): MultiIndexEntry?;
    fn lookupIndex(oid: ObjectId): EntryIndex?;
    fn lookup(oid: ObjectId): MultiIndexPackLocation?;
    fn lookupPrefix(prefix: Prefix): PrefixLookupOutcome;
    fn disambiguatePrefix(oid: ObjectId, min_hex_len: usize): usize?;
    fn collectEntries(out: &mut PackList<MultiIndexEntry>);
}

export class MultiIndexInput {
    name: &[]u8,
    index: &IndexFile,
}

export class WriteMultiIndexResult {
    ok: bool,
    midx_bytes: []u8,
    checksum: ObjectId,
    num_objects: u32,
    num_indices: u32,
    err: PackError,
    fn deinit(_: auto);
}

export fn writeMultiIndex(inputs: &[]MultiIndexInput, object_hash: HashKind): WriteMultiIndexResult;
export fn verifyMultiIndexChecksum(midx: &MultiIndexFile, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): ChecksumVerifyResult;
export fn verifyMultiIndexIntegrity(midx: &MultiIndexFile, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): ChecksumVerifyResult;
export class OpenBundleResult {
    ok: bool,
    bundle: Bundle,
    err: PackError,
    fn success(b: Bundle): OpenBundleResult;
    fn failure(err: PackError): OpenBundleResult;
}

export class OffsetAndOid {
    offset: Offset,
    oid: ObjectId,
}

export class BundleVerifyOutcome {
    ok: bool,
    actual_index_checksum: ObjectId,
    pack_traverse_outcome: TraverseStatistics,
    err: PackError,
}

export class Bundle {
    pack: DataFile,
    index: IndexFile,
    fn empty(): Bundle;
    fn at(path: &[]u8, object_hash: HashKind): OpenBundleResult;
    fn atWithId(path: &[]u8, object_hash: HashKind, pack_id: PackId): OpenBundleResult;
    fn fromBytes(pack_bytes: &[]u8, index_bytes: &[]u8, object_hash: HashKind, pack_id: PackId): OpenBundleResult;
    fn deinit(_: auto);
    fn packId(): PackId;
    fn objectHash(): HashKind;
    fn numObjects(): EntryIndex;
    fn contains(oid: ObjectId): bool;
    fn entryRangeForOffset(pack_offset: Offset): EntryRange;
    fn locationByOid(oid: ObjectId): Location?;
    fn entryByLocation(loc: Location): FindEntry?;
    fn packOffsetsAndOid(out: &mut PackList<OffsetAndOid>);
    fn findCached(oid: ObjectId, out_buf: &mut PackList<u8>, cache: &mut DecodeCache): BundleFindResult;
    fn find(oid: ObjectId, out_buf: &mut PackList<u8>): BundleFindResult;
    fn findHeader(oid: ObjectId): DecodeHeaderOutcome;
    fn lookupPrefix(prefix: Prefix): PrefixLookupOutcome;
    fn disambiguatePrefix(oid: ObjectId, min_hex_len: usize): usize?;
    fn verifyChecksum(progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): ChecksumVerifyResult;
    fn verifyIntegrity(cache: &mut DecodeCache, options: VerifyIntegrityOptions, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): BundleVerifyOutcome;
}

export class BundleWriteOptions {
    index_version: IndexVersion,
    object_hash: HashKind,
    fn defaultOptions(object_hash: HashKind): BundleWriteOptions;
}

export class BundleWriteOutcome {
    ok: bool,
    pack_checksum: ObjectId,
    index_checksum: ObjectId,
    num_objects: u32,
    pack_path: []u8,
    index_path: []u8,
    err: PackError,
    fn deinit(_: auto);
    fn toBundle(object_hash: HashKind): OpenBundleResult;
}

export fn writeBundleToDirectory(pack_bytes: &[]u8, directory: &[]u8, options: BundleWriteOptions, external_bases: (&RefBaseMap)?, interrupt: &mut InterruptFlag): BundleWriteOutcome;
export class TypedObjectResult {
    ok: bool,
    kind: ObjectKind,
    location: Location?,
    err: PackError,
    fn success(kind: ObjectKind, loc: Location?): TypedObjectResult;
    fn failure(err: PackError): TypedObjectResult;
}

export class StorePrefixLookupResult {
    status: PrefixLookupStatus,
    oid: ObjectId,
    pack_id: PackId,
    fn notFound(hash_kind: HashKind): StorePrefixLookupResult;
    fn unique(oid: ObjectId, pack_id: PackId): StorePrefixLookupResult;
    fn ambiguous(hash_kind: HashKind): StorePrefixLookupResult;
}

export class StoreVerifySummary {
    ok: bool,
    bundles_verified: u32,
    midx_verified: bool,
    aggregate_stats: TraverseStatistics,
    err: PackError,
}

export class MultiPackBundle {
    midx: MultiIndexFile,
    packs: PackList<DataFile>,
    base_pack_id: PackId,
    fn init(midx: MultiIndexFile, base_pack_id: PackId): MultiPackBundle;
    fn deinit(_: auto);
    fn addPack(_: auto, pack: DataFile): PackIndex;
    fn numPacks(): usize;
    fn numObjects(): EntryIndex;
    fn objectHash(): HashKind;
    fn contains(oid: ObjectId): bool;
    fn buildRefMapForPack(pack_index: PackIndex): RefBaseMap;
    fn findCached(oid: ObjectId, out_buf: &mut PackList<u8>, cache: &mut DecodeCache): BundleFindResult;
    fn find(oid: ObjectId, out_buf: &mut PackList<u8>): BundleFindResult;
    fn findHeader(oid: ObjectId): DecodeHeaderOutcome;
    fn entryByLocation(loc: Location): FindEntry?;
    fn lookupPrefix(prefix: Prefix): StorePrefixLookupResult;
    fn verifyIntegrity(progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): StoreVerifySummary;
}

export class PackStore {
    object_hash: HashKind,
    bundles: PackList<Bundle>,
    multi_bundles: PackList<MultiPackBundle>,
    decode_cache: DecodeCache,
    object_cache: MemoryCappedObjectCache,
    use_object_cache: bool,
    next_pack_id: PackId,
    fn init(object_hash: HashKind): PackStore;
    fn withCaches(object_hash: HashKind, decode_cache_bytes: usize, object_cache_bytes: usize): PackStore;
    fn deinit(_: auto);
    fn addBundle(_: auto, bundle_in: Bundle): PackId;
    fn addMultiPackBundle(_: auto, mb_in: MultiPackBundle): PackId;
    fn numBundles(): usize;
    fn numMultiBundles(): usize;
    fn contains(oid: ObjectId): bool;
    fn tryFindCached(_: auto, oid: ObjectId, out_buf: &mut PackList<u8>, cache: &mut DecodeCache): BundleFindResult;
    fn tryFind(_: auto, oid: ObjectId, out_buf: &mut PackList<u8>): BundleFindResult;
    fn findHeader(oid: ObjectId): DecodeHeaderOutcome;
    fn locationByOid(oid: ObjectId): Location?;
    fn entryByLocation(loc: Location): FindEntry?;
    fn packOffsetsAndOid(pack_id: PackId, out: &mut PackList<OffsetAndOid>): bool;
    fn findObject(_: auto, oid: ObjectId, out_buf: &mut PackList<u8>): TypedObjectResult;
    fn findWithExpectedKind(_: auto, oid: ObjectId, expected: ObjectKind, out_buf: &mut PackList<u8>): TypedObjectResult;
    fn findBlob(_: auto, oid: ObjectId, out_buf: &mut PackList<u8>): TypedObjectResult;
    fn findTree(_: auto, oid: ObjectId, out_buf: &mut PackList<u8>): TypedObjectResult;
    fn findCommit(_: auto, oid: ObjectId, out_buf: &mut PackList<u8>): TypedObjectResult;
    fn findTag(_: auto, oid: ObjectId, out_buf: &mut PackList<u8>): TypedObjectResult;
    fn lookupPrefix(prefix: Prefix): StorePrefixLookupResult;
    fn disambiguatePrefix(oid: ObjectId, min_hex_len: usize): usize?;
    fn buildPackFromOids(_: auto, oids: &[]ObjectId, version: PackVersion): BuiltPackResult;
    fn verifyAll(_: auto, options: VerifyIntegrityOptions, progress: &mut ProgressCounter, interrupt: &mut InterruptFlag): StoreVerifySummary;
    fn decodeCacheStats(): CacheStats;
    fn objectCacheStats(): CacheStats;
}

