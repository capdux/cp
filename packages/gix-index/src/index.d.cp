// Type definitions for CP

export enum Version {
    V2,
    V3,
    V4
}

export enum IndexErrorKind {
    None,
    CorruptHeader,
    UnsupportedVersion,
    CorruptEntry,
    CorruptExtension,
    UnsupportedMandatoryExtension,
    InvalidTrailer,
    ChecksumMismatch,
    EntryOrderViolation,
    TreeVerificationFailed,
    HashKindMismatch,
    InvalidPath,
    AllocationLimitExceeded,
    OutOfMemory,
    IoError,
    NotFound,
    IndexTooLarge
}

export class IndexError {
    kind: IndexErrorKind,
    detail: &[]u8,
    fn ok(): IndexError;
    fn fail(kind: IndexErrorKind, detail: &[]u8): IndexError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class FileTime {
    secs: i64,
    nsecs: u32,
    fn zero(): FileTime;
    fn fromUnixSecs(secs: i64): FileTime;
    fn fromUnixSecsNanos(secs: i64, nsecs: u32): FileTime;
    fn now(): FileTime;
    fn unixSeconds(): i64;
    fn nanoseconds(): u32;
    fn eql(other: FileTime): bool;
    fn cmp(other: FileTime): Ordering;
}

export class ByteRange {
    start: usize,
    end: usize,
    fn empty(): ByteRange;
    fn new(start: usize, end: usize): ByteRange;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(backing: &[]u8): &[]u8;
    fn eql(other: ByteRange): bool;
}

export class DecodedVarInt {
    value: u64,
    rest: &[]u8,
}

export fn decodeVarInt(data: &[]u8): DecodedVarInt?;
export fn encodeVarInt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), value_in: u64): !void;
export class ReadU16Result {
    value: u16,
    rest: &[]u8,
}

export fn readBeU16(data: &[]u8): ReadU16Result?;
export class ReadU32Result {
    value: u32,
    rest: &[]u8,
}

export fn readBeU32(data: &[]u8): ReadU32Result?;
export class ReadU64Result {
    value: u64,
    rest: &[]u8,
}

export fn readBeU64(data: &[]u8): ReadU64Result?;
export fn fromBeU32(data: &[]u8): u32;
export fn appendBeU16(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), v: u16): !void;
export fn appendBeU32(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), v: u32): !void;
export fn appendBeU64(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), v: u64): !void;
export class ByteSplit {
    head: &[]u8,
    tail: &[]u8,
}

export fn splitAtByteExclusive(data: &[]u8, delim: u8): ByteSplit?;
export fn parseSignedI32(s: &[]u8): i32?;
export fn parseUnsignedUsize(s: &[]u8): usize?;
export fn parseOctalU32(s: &[]u8): u32?;
export fn appendDecimalUsize(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), v_in: usize): !void;
export fn appendDecimalI32(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), v: i32): !void;
export fn appendOctalU32(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), v_in: u32): !void;
export fn eqlIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;
export fn rfindByte(haystack: &[]u8, needle: u8): usize?;
export fn sliceEql(a: &[]u8, b: &[]u8): bool;
export fn emptyMutBytes(): []u8;
export enum SharedPermissions {
    None,
    Group,
    All,
    World,
    Custom
}

export class MetadataResult {
    ok: bool,
    value: Metadata,
    err: IndexError,
}

export class NormalizedTime {
    secs: i64,
    nsecs: u32,
}

export fn normalizeSecsNanos(secs_in: i64, nanos_in: i64): NormalizedTime?;
export class Metadata {
    st_mode: u32,
    st_size: u64,
    st_dev: u64,
    st_ino: u64,
    st_uid: u32,
    st_gid: u32,
    mtime_secs: i64,
    mtime_nsecs: u32,
    ctime_secs: i64,
    ctime_nsecs: u32,
    has_mtime: bool,
    has_ctime: bool,
    fn fromRaw(st_mode: u32, st_size: u64, st_dev: u64, st_ino: u64, st_uid: u32, st_gid: u32, mtime: FileTime, ctime: FileTime): Metadata;
    fn fromStatx(stx: std.os.linux.Statx): Metadata;
    fn fromPathNoFollow(path: &[]u8): MetadataResult;
    fn fromFd(fd: std.posix.fd_t): MetadataResult;
    fn isDir(): bool;
    fn isFile(): bool;
    fn isSymlink(): bool;
    fn isExecutable(): bool;
    fn len(): u64;
    fn dev(): u64;
    fn ino(): u64;
    fn uid(): u32;
    fn gid(): u32;
    fn modified(): FileTime?;
    fn created(): FileTime?;
}

export enum Stage {
    Unconflicted,
    Base,
    Ours,
    Theirs
}

export enum ModeChangeKind {
    Type,
    ExecutableBit
}

export class ModeChange {
    kind: ModeChangeKind,
    new_mode: EntryMode,
    fn typeChange(new_mode: EntryMode): ModeChange;
    fn executableBit(): ModeChange;
    fn apply(mode: EntryMode): EntryMode;
}

export class EntryMode {
    raw: u32,
    fn fromBits(raw_bits: u32): EntryMode?;
    fn fromBitsTruncate(raw_bits: u32): EntryMode;
    fn fromTreeModeRaw(raw_mode: u32): EntryMode?;
    fn toTreeModeRaw(): u16?;
    fn bits(): u32;
    fn eql(other: EntryMode): bool;
    fn isSparse(): bool;
    fn isSubmodule(): bool;
    fn isDirForPatternMatching(): bool;
    fn isFile(): bool;
    fn isExecutable(): bool;
    fn isSymlink(): bool;
    fn changeToMatchFs(stat: Metadata, has_symlinks: bool, executable_bit: bool): ModeChange?;
    fn changeToMatchFsWithValues(is_file: bool, is_dir: bool, is_symlink: bool, is_executable: bool, has_symlinks: bool, executable_bit: bool): ModeChange?;
}

export class AtRestFlags {
    raw: u16,
    fn fromBitsRetain(raw_bits: u16): AtRestFlags;
    fn bits(): u16;
    fn contains(mask: u16): bool;
    fn toMemory(): Flags;
}

export class AtRestFlagsExtended {
    raw: u16,
    fn fromBits(raw_bits: u16): AtRestFlagsExtended?;
    fn fromBitsRetain(raw_bits: u16): AtRestFlagsExtended;
    fn fromFlags(flags: Flags): AtRestFlagsExtended;
    fn bits(): u16;
    fn toFlags(): Flags?;
}

export class Flags {
    raw: u32,
    fn empty(): Flags;
    fn fromBits(raw_bits: u32): Flags?;
    fn fromBitsRetain(raw_bits: u32): Flags;
    fn fromStage(stage_val: Stage): Flags;
    fn bits(): u32;
    fn isEmpty(): bool;
    fn eql(other: Flags): bool;
    fn contains(other: Flags): bool;
    fn intersects(other: Flags): bool;
    fn bitOr(other: Flags): Flags;
    fn bitAnd(other: Flags): Flags;
    fn bitNot(): Flags;
    fn insert(_: auto, other: Flags);
    fn remove(_: auto, other: Flags);
    fn stageRaw(): StageRaw;
    fn stage(): Stage;
    fn toStorage(): AtRestFlags;
}

export class Time {
    secs: u32,
    nsecs: u32,
    fn zero(): Time;
    fn new(secs: u32, nsecs: u32): Time;
    fn fromFileTime(ft: FileTime): Time;
    fn toFileTime(): FileTime;
    fn eql(other: Time): bool;
    fn cmp(other: Time): Ordering;
}

export class StatOptions {
    trust_ctime: bool,
    check_stat: bool,
    use_nsec: bool,
    use_stdev: bool,
    fn default(): StatOptions;
}

export class Stat {
    mtime: Time,
    ctime: Time,
    dev: u32,
    ino: u32,
    uid: u32,
    gid: u32,
    size: u32,
    fn default(): Stat;
    fn fromFs(meta: Metadata): Stat;
    fn isRacy(timestamp: FileTime, options: StatOptions): bool;
    fn matches(other: Stat, options: StatOptions): bool;
    fn eql(other: Stat): bool;
}

export class Entry {
    stat: Stat,
    id: ObjectId,
    flags: Flags,
    mode: EntryMode,
    path: ByteRange,
    fn pathIn(backing: &[]u8): &[]u8;
    fn stage(): Stage;
    fn stageRaw(): StageRaw;
    fn cmpFilepaths(a: &[]u8, b: &[]u8): Ordering;
    fn cmpIn(other: Entry, backing: &[]u8): Ordering;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), backing: &[]u8): !void;
    fn writeToV4(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), backing: &[]u8, prev_path: &[]u8): !void;
    fn formatDebug(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), backing: &[]u8): !void;
}

export fn signatureEql(a: Signature, b: Signature): bool;
export fn signatureIsMandatory(sig: Signature): bool;
export class ExtensionHeader {
    signature: Signature,
    size: u32,
    rest: &[]u8,
}

export fn decodeExtensionHeader(data: &[]u8): ExtensionHeader?;
export class ExtensionIterItem {
    signature: Signature,
    data: &[]u8,
}

export class ExtensionIter {
    data: &[]u8,
    consumed: usize,
    fn new(data_truncated: &[]u8): ExtensionIter;
    fn newWithoutChecksum(data_to_eof: &[]u8, object_hash: HashKind): ExtensionIter?;
    fn next(_: auto): ExtensionIterItem?;
}

export class RawTreeEntry {
    mode: u32,
    filename: &[]u8,
    oid: ObjectId,
    rest: &[]u8,
}

export fn nextRawTreeEntry(data: &[]u8, object_hash: HashKind): RawTreeEntry?;
export class Tree {
    name: []u8,
    id: ObjectId,
    num_entries: u32?,
    children: std.ArrayList(Tree),
    fn new(alloc: std.mem.Allocator, name_slice: &[]u8, id: ObjectId, num_entries: u32?): !Tree;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Tree;
    fn invalidatePath(_: auto, alloc: std.mem.Allocator, path: &[]u8);
    fn decode(alloc: std.mem.Allocator, data: &[]u8, object_hash: HashKind, alloc_limit_bytes: usize?): Tree?;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn writeToInner(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), invalidate: bool): !void;
    fn verify(): IndexError;
    fn verifyWithLookup(ctx: &mut anyopaque, lookup: TreeLookupFn): IndexError;
    fn verifyEntriesCount(num_index_entries: usize): IndexError;
}

export class ExtTocEntry {
    signature: Signature,
    size: u32,
}

export fn decodeEndOfIndexEntry(data: &[]u8, object_hash: HashKind): usize?;
export fn writeEndOfIndexEntry(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), object_hash: HashKind, offset_to_extensions: u32, prior_extensions: &[]ExtTocEntry): !void;
export class IndexEntryOffset {
    from_beginning_of_file: u32,
    num_entries: u32,
}

export fn decodeIndexEntryOffsetTable(alloc: std.mem.Allocator, data_in: &[]u8): std.ArrayList(IndexEntryOffset)?;
export fn findIndexEntryOffsetTable(alloc: std.mem.Allocator, extensions_data: &[]u8, object_hash: HashKind): std.ArrayList(IndexEntryOffset)?;
export fn writeIndexEntryOffsetTable(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), offsets: &[]IndexEntryOffset): !void;
export fn writeSparseExtension(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
export class DecodedStat {
    stat: Stat,
    rest: &[]u8,
}

export fn decodeStat(data_in: &[]u8): DecodedStat?;
export fn writeStat(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), st: Stat): !void;
export class ResolveUndoStage {
    mode: u32,
    id: ObjectId,
}

export class ResolveUndoPath {
    name: []u8,
    stages: [3]ResolveUndoStage?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ResolveUndoPath;
}

export class ResolveUndo {
    paths: std.ArrayList(ResolveUndoPath),
    fn new(): ResolveUndo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ResolveUndo;
    fn decode(alloc: std.mem.Allocator, data_in: &[]u8, object_hash: HashKind): ResolveUndo?;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export enum FsMonitorTokenKind {
    V1,
    V2
}

export class FsMonitorToken {
    kind: FsMonitorTokenKind,
    nanos_since_1970: u64,
    token: []u8,
    fn v1(nanos: u64): FsMonitorToken;
    fn v2(tok: []u8): FsMonitorToken;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !FsMonitorToken;
}

export class FsMonitor {
    token: FsMonitorToken,
    entry_dirty: EwahVec,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !FsMonitor;
    fn decode(alloc: std.mem.Allocator, data_in: &[]u8): FsMonitor?;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class LinkBitmaps {
    delete: EwahVec,
    replace: EwahVec,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !LinkBitmaps;
}

export class Link {
    shared_index_checksum: ObjectId,
    bitmaps: LinkBitmaps?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Link;
    fn decode(alloc: std.mem.Allocator, data_in: &[]u8, object_hash: HashKind): LinkResult;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class LinkResult {
    ok: bool,
    value: Link,
    err: IndexError,
}

export class OidStat {
    stat: Stat,
    id: ObjectId,
}

export class UntrackedDirectory {
    name: []u8,
    untracked_entries: std.ArrayList([]u8),
    sub_directories: std.ArrayList(usize),
    stat: Stat?,
    exclude_file_oid: ObjectId?,
    check_only: bool,
    fn new(alloc: std.mem.Allocator, name_slice: &[]u8): !UntrackedDirectory;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !UntrackedDirectory;
    fn clearUntracked(_: auto, alloc: std.mem.Allocator);
}

export class UntrackedCache {
    identifier: []u8,
    info_exclude: OidStat?,
    excludes_file: OidStat?,
    exclude_filename_per_dir: []u8,
    dir_flags: u32,
    directories: std.ArrayList(UntrackedDirectory),
    fn new(alloc: std.mem.Allocator, identifier_slice: &[]u8, exclude_per_dir: &[]u8, dir_flags: u32): !UntrackedCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !UntrackedCache;
    fn invalidatePath(_: auto, alloc: std.mem.Allocator, path: &[]u8);
    fn invalidateDirectory(_: auto, alloc: std.mem.Allocator, index: usize, recursively: bool);
    fn decode(alloc: std.mem.Allocator, data_in: &[]u8, object_hash: HashKind, alloc_limit_bytes: usize?): UntrackedCache?;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), object_hash: HashKind, invalidate: bool): !void;
}

export class DecodedExtensions {
    tree: Tree?,
    link: Link?,
    resolve_undo: ResolveUndo?,
    untracked: UntrackedCache?,
    fs_monitor: FsMonitor?,
    is_sparse: bool,
    end_of_index: bool,
    offset_table: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DecodeExtensionsResult {
    ok: bool,
    outcome: DecodedExtensions,
    rest: &[]u8,
    err: IndexError,
}

export fn decodeAllExtensions(alloc: std.mem.Allocator, data: &[]u8, object_hash: HashKind, alloc_limit_bytes: usize?): DecodeExtensionsResult;
export class SparseOptions {
    sparse_checkout: bool,
    directory_patterns_only: bool,
    write_sparse_index: bool,
    fn default(): SparseOptions;
    fn sparseMode(): SparseMode;
}

export enum SparseMode {
    IncludeDirectoriesStoreIncludedEntriesAndExcludedDirs,
    IncludeDirectoriesStoreAllEntriesSkipUnmatched,
    IncludeByIgnorePatternStoreAllEntriesSkipUnmatched,
    Disabled
}

export class EntryIndexSearch {
    found: bool,
    index: usize,
}

export class EntryRange {
    start: usize,
    end: usize,
    fn len(): usize;
    fn isEmpty(): bool;
}

export class DirEntryRef {
    entry_index: usize,
    path_start: usize,
    dir_end: usize,
    hash: u64,
    fn path(backing: &[]u8): &[]u8;
}

export class AccelerateLookup {
    entry_buckets: std.ArrayList(std.ArrayList(IcaseEntrySlot)),
    dir_buckets: std.ArrayList(std.ArrayList(DirEntryRef)),
    entry_count: usize,
    dir_count: usize,
    fn init(alloc: std.mem.Allocator, entry_cap: usize): !AccelerateLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn icaseHash(data: &[]u8): u64;
    fn insertEntry(_: auto, alloc: std.mem.Allocator, hash: u64, entry_index: usize): !void;
    fn insertDirIfAbsent(_: auto, alloc: std.mem.Allocator, backing: &[]u8, hash: u64, dir_ref: DirEntryRef): !bool;
}

export class FromTreeResult {
    ok: bool,
    state: State,
    err: IndexError,
}

export fn isValidPathComponent(name: &[]u8): bool;
export fn entryIsDir(entry: Entry): bool;
export class State {
    object_hash: HashKind,
    timestamp: FileTime,
    version: Version,
    entries_list: std.ArrayList(Entry),
    path_backing_buf: std.ArrayList(u8),
    is_sparse: bool,
    end_of_index_at_decode_time: bool,
    offset_table_at_decode_time: bool,
    tree_ext: Tree?,
    link_ext: Link?,
    resolve_undo_ext: ResolveUndo?,
    untracked_ext: UntrackedCache?,
    fs_monitor_ext: FsMonitor?,
    fn new(object_hash: HashKind): State;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !State;
    fn fromTree(alloc: std.mem.Allocator, tree_id: ObjectId, ctx: &mut anyopaque, lookup: TreeLookupFn): FromTreeResult;
    fn getVersion(): Version;
    fn getTimestamp(): FileTime;
    fn setTimestamp(_: auto, ts: FileTime);
    fn objectHash(): HashKind;
    fn entries(): &[]Entry;
    fn entriesMut(_: auto): []Entry;
    fn pathBacking(): &[]u8;
    fn entry(idx: usize): Entry;
    fn entryPath(idx: usize): &[]u8;
    fn isSparse(): bool;
    fn tree(): Tree?;
    fn treeMut(_: auto): (&mut Tree)?;
    fn removeTree(_: auto): Tree?;
    fn link(): Link?;
    fn takeLink(_: auto): Link?;
    fn resolveUndo(): ResolveUndo?;
    fn removeResolveUndo(_: auto): ResolveUndo?;
    fn untracked(): UntrackedCache?;
    fn fsMonitor(): FsMonitor?;
    fn hadEndOfIndexMarker(): bool;
    fn hadOffsetTable(): bool;
    fn entryIndexByPath(path: &[]u8): EntryIndexSearch;
    fn walkEntryStages(path: &[]u8, base: usize, direction: Ordering): usize?;
    fn entryIndexByIdxAndStage(path: &[]u8, idx: usize, wanted_stage: StageRaw, stage_cmp: Ordering): usize?;
    fn entryIndexByPathAndStage(path: &[]u8, stage: Stage): usize?;
    fn entryIndexByPathAndStageBounded(path: &[]u8, stage: Stage, upper_bound: usize): usize?;
    fn entryByPathAndStage(path: &[]u8, stage: Stage): Entry?;
    fn entryMutByPathAndStage(_: auto, path: &[]u8, stage: Stage): (&mut Entry)?;
    fn entryByPath(path: &[]u8): Entry?;
    fn entryRange(path: &[]u8): EntryRange?;
    fn entrySliceByPath(path: &[]u8): (&[]Entry)?;
    fn prefixedEntriesRange(prefix: &[]u8): EntryRange?;
    fn prefixedEntries(prefix: &[]u8): (&[]Entry)?;
    fn entryClosestToDirectoryOrDirectory(directory: &[]u8): Entry?;
    fn pathIsDirectory(path: &[]u8): bool;
    fn prepareIcaseBacking(alloc: std.mem.Allocator): !AccelerateLookup;
    fn entryByPathIcase(path: &[]u8, ignore_case: bool, lookup: AccelerateLookup): Entry?;
    fn entryClosestToDirectoryOrDirectoryIcase(directory: &[]u8, ignore_case: bool, lookup: AccelerateLookup): Entry?;
    fn pathIsDirectoryIcase(path: &[]u8, ignore_case: bool, lookup: AccelerateLookup): bool;
    fn dangerouslyPushEntry(_: auto, alloc: std.mem.Allocator, stat: Stat, id: ObjectId, flags: Flags, mode: EntryMode, path: &[]u8): !void;
    fn sortEntries(_: auto);
    fn removeEntryAtIndex(_: auto, index: usize): Entry;
    fn removeEntries(_: auto, comptime Ctx: type, ctx: &mut Ctx, predicate: (&mut Ctx, usize, &[]u8, &mut Entry) => bool);
    fn copyMetadataFrom(_: auto, alloc: std.mem.Allocator, source: State): IndexError;
    fn verifyEntries(): IndexError;
    fn verifyExtensions(): IndexError;
    fn verifyExtensionsWithLookup(ctx: &mut anyopaque, lookup: TreeLookupFn): IndexError;
    fn formatDebug(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class DecodeOptions {
    thread_limit: usize?,
    min_extension_block_in_bytes_for_threading: usize,
    expected_checksum: ObjectId?,
    alloc_limit_bytes: usize?,
    fn default(): DecodeOptions;
}

export class DecodedHeader {
    ok: bool,
    version: Version,
    num_entries: u32,
    rest: &[]u8,
    err: IndexError,
}

export fn decodeHeader(data: &[]u8, object_hash: HashKind): DecodedHeader;
export fn entriesBlockSizeInBytes(on_disk_size: usize, offset_to_extensions: usize?, object_hash: HashKind): usize;
export fn onDiskEntrySansPath(object_hash: HashKind): usize;
export fn minEntrySizeInBytes(object_hash: HashKind, version: Version): usize;
export fn maxEntriesPossible(on_disk_size: usize, offset_to_extensions: usize?, object_hash: HashKind, version: Version): usize;
export fn estimatePathStorageRequirementsInBytes(num_entries: u32, on_disk_size: usize, offset_to_extensions: usize?, object_hash: HashKind, version: Version): usize;
export class DecodeEntriesChunkResult {
    ok: bool,
    is_sparse: bool,
    rest: &[]u8,
    err: IndexError,
}

export fn decodeEntriesChunk(alloc: std.mem.Allocator, data_in: &[]u8, entries: &mut std.ArrayList(Entry), path_backing: &mut std.ArrayList(u8), num_entries: u32, object_hash: HashKind, version: Version): DecodeEntriesChunkResult;
export class DecodeStateResult {
    ok: bool,
    state: State,
    checksum: ObjectId?,
    err: IndexError,
}

export fn verifyBytesChecksum(data: &[]u8, object_hash: HashKind): IndexError;
export fn decodeStateFromBytes(alloc: std.mem.Allocator, data: &[]u8, timestamp: FileTime, object_hash: HashKind, options: DecodeOptions): DecodeStateResult;
export enum WriteExtensionsMode {
    All,
    AllUnconditionally,
    Given,
    None
}

export class WriteExtensions {
    mode: WriteExtensionsMode,
    tree_cache: bool,
    untracked_cache: bool,
    end_of_index_entry: bool,
    resolve_undo: bool,
    fs_monitor: bool,
    fn all(): WriteExtensions;
    fn allUnconditionally(): WriteExtensions;
    fn none(): WriteExtensions;
    fn given(tree_cache: bool, untracked_cache: bool, end_of_index_entry: bool): WriteExtensions;
    fn shouldWrite(sig: Signature): Signature?;
}

export class WriteOptions {
    extensions: WriteExtensions,
    skip_hash: bool,
    version_override: Version?,
    fn default(): WriteOptions;
}

export class WriteResult {
    ok: bool,
    version: Version,
    checksum: ObjectId,
    err: IndexError,
}

export fn detectRequiredVersion(state: State): Version;
export fn writeStateTo(alloc: std.mem.Allocator, state: State, out: &mut std.ArrayList(u8), options: WriteOptions): WriteResult;
export fn writeIndexBytes(alloc: std.mem.Allocator, state: State, out: &mut std.ArrayList(u8), options: WriteOptions): WriteResult;
export class FileResult {
    ok: bool,
    file: File,
    err: IndexError,
}

export class File {
    state: State,
    file_path: []u8,
    checksum_val: ObjectId?,
    fn fromState(alloc: std.mem.Allocator, state: State, target_path: &[]u8): !File;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn at(alloc: std.mem.Allocator, target_path: &[]u8, object_hash: HashKind, skip_hash: bool, options: DecodeOptions): FileResult;
    fn open(alloc: std.mem.Allocator, target_path: &[]u8, object_hash: HashKind, skip_hash: bool, options: DecodeOptions): FileResult;
    fn atOrDefault(alloc: std.mem.Allocator, target_path: &[]u8, object_hash: HashKind, skip_hash: bool, options: DecodeOptions): FileResult;
    fn path(): &[]u8;
    fn setPath(_: auto, alloc: std.mem.Allocator, new_path: &[]u8): !void;
    fn checksum(): ObjectId?;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), options: WriteOptions): WriteResult;
    fn write(_: auto, alloc: std.mem.Allocator, options: WriteOptions, permissions: SharedPermissions): IndexError;
    fn verifyIntegrity(alloc: std.mem.Allocator): IndexError;
    fn verifyEntries(): IndexError;
    fn verifyExtensions(): IndexError;
    fn verifyExtensionsWithLookup(ctx: &mut anyopaque, lookup: TreeLookupFn): IndexError;
}

export fn dissolveLinkInto(alloc: std.mem.Allocator, link: Link, split_index: &mut File, object_hash: HashKind, skip_hash: bool, options: DecodeOptions): IndexError;
