// Type definitions for CP

export enum EntryMode {
    File,
    FileExecutable,
    Symlink,
    Dir,
    Commit
}

export class FsCapabilities {
    symlink: bool,
    executable_bit: bool,
    ignore_case: bool,
    precompose_unicode: bool,
    fn defaultCapabilities(): FsCapabilities;
}

export class ValidateOptions {
    protect_windows: bool,
    protect_hfs: bool,
    protect_ntfs: bool,
    fn defaultOptions(): ValidateOptions;
}

export class StatOptions {
    check_stat: bool,
    use_nsec: bool,
    use_stdev: bool,
    trust_ctime: bool,
    fn defaultOptions(): StatOptions;
}

export enum FilterDelayMode {
    Allow,
    Forbid
}

export class EntryStat {
    mtime_secs: i64,
    mtime_nsecs: u32,
    ctime_secs: i64,
    ctime_nsecs: u32,
    size: u32,
    uid: u32,
    gid: u32,
    ino: u32,
    dev: u32,
    fn zero(): EntryStat;
    fn fromSize(sz: usize): EntryStat;
}

export class IndexEntry {
    path: &[]u8,
    oid: &[]u8,
    mode: EntryMode,
    flags: u32,
    stat: EntryStat,
    fn init(path: &[]u8, oid: &[]u8, mode: EntryMode): IndexEntry;
    fn isSkipWorktree(): bool;
}

export class IndexState {
    entries: std.ArrayListUnmanaged(IndexEntry),
    fn init(): IndexState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addEntry(_: auto, alloc: std.mem.Allocator, entry: IndexEntry): !void;
    fn len(): usize;
}

export class ObjectStore {
    blobs: std.StringHashMapUnmanaged([]const u8),
    fn init(): ObjectStore;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insertBlob(_: auto, alloc: std.mem.Allocator, oid: &[]u8, data: &[]u8): !void;
    fn findBlob(oid: &[]u8): (&[]u8)?;
}

export enum CollisionKind {
    AlreadyExists,
    IsADirectory,
    NotADirectory,
    PermissionDenied,
    Other
}

export class Collision {
    path: []u8,
    error_kind: CollisionKind,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ErrorRecord {
    path: []u8,
    message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum FilterOutcomeKind {
    Unchanged,
    Transformed,
    Delayed
}

export class FilterResult {
    kind: FilterOutcomeKind,
    data: &[]u8,
    owned: bool,
    delay_key: &[]u8,
}

export class DelayedDriverItem {
    key: &[]u8,
    rela_path: &[]u8,
    content: &[]u8,
}

export class FilterPipeline {
    crlf_to_lf: bool,
    lf_to_crlf: bool,
    delay_prefix: (&[]u8)?,
    delay_key: &[]u8,
    delayed_items: std.ArrayListUnmanaged(DelayedDriverItem),
    extra_unknown_delayed: std.ArrayListUnmanaged([]const u8),
    drop_delayed_paths: bool,
    shutdown_called: bool,
    fn init(): FilterPipeline;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn convertToWorktree(_: auto, alloc: std.mem.Allocator, data: &[]u8, entry_path: &[]u8, can_delay: FilterDelayMode): !FilterResult;
    fn shutdown(_: auto);
}

export class Outcome {
    files_updated: usize,
    bytes_written: u64,
    collisions: std.ArrayListUnmanaged(Collision),
    errors: std.ArrayListUnmanaged(ErrorRecord),
    delayed_paths_unknown: std.ArrayListUnmanaged([]u8),
    delayed_paths_unprocessed: std.ArrayListUnmanaged([]u8),
    fn init(): Outcome;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Options {
    fs: FsCapabilities,
    validate: ValidateOptions,
    thread_limit: usize?,
    destination_is_initially_empty: bool,
    overwrite_existing: bool,
    keep_going: bool,
    stat_options: StatOptions,
    filter_process_delay: FilterDelayMode,
    fn defaultOptions(): Options;
    fn effectiveThreadLimit(): usize?;
}

export class ProgressCounter {
    value: std.atomic.Value(usize),
    fn init(): ProgressCounter;
    fn add(_: auto, delta: usize);
    fn load(): usize;
}

export fn validateEntryPath(path: &[]u8, opts: ValidateOptions): bool;
export enum ExecutableBitChange {
    NoChange,
    Set,
    Remove
}

export class DelayedFilteredStream {
    key: &[]u8,
    fs_supports_executable_bit: bool,
    validated_file_path: []u8,
    entry_index: usize,
    entry_path: &[]u8,
    processed: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum EntryOutcomeKind {
    Written,
    Delayed,
    DelayedSymlink
}

export class EntryOutcome {
    kind: EntryOutcomeKind,
    bytes: usize,
    delayed: DelayedFilteredStream?,
    entry_index: usize,
    fn written(num_bytes: usize): EntryOutcome;
    fn delayedStream(stream: DelayedFilteredStream): EntryOutcome;
    fn delayedSymlink(entry_index: usize): EntryOutcome;
    fn asBytes(): usize?;
}

export class OpenedFile {
    path: &[]u8,
    exec_change: ExecutableBitChange,
    create_mode: u32,
}

export class EntryChunkOptions {
    fs: FsCapabilities,
    validate: ValidateOptions,
    destination_is_initially_empty: bool,
    overwrite_existing: bool,
    keep_going: bool,
    filter_process_delay: FilterDelayMode,
    delay_symlinks: bool,
}

export fn adjustModeExecutableBits(mode: u32, executable: bool): u32;
export fn chmodPath(path: &[]u8, mode: u32): !void;
export fn mkdirAll(path: &[]u8);
export fn isSymlinkPath(path: &[]u8): bool;
export fn readSymlinkTarget(path: &[]u8, out_buf: []u8): !&[]u8;
export fn createSymlink(target: &[]u8, link_path: &[]u8): !void;
export fn tryUnlinkPath(path: &[]u8): !void;
export fn ensureParentDirs(alloc: std.mem.Allocator, root_dir: &[]u8, rel_path: &[]u8, overwrite_existing: bool): !void;
export fn openFile(path: &[]u8, destination_is_initially_empty: bool, overwrite_existing: bool, fs_supports_executable_bit: bool, entry_mode: EntryMode): !OpenedFile;
export fn finalizeEntry(entry: &mut IndexEntry, opened: OpenedFile, content: &[]u8): !void;
export fn checkoutEntry(alloc: std.mem.Allocator, entry: &mut IndexEntry, entry_index: usize, root_dir: &[]u8, objects: &ObjectStore, filters: &mut FilterPipeline, opts: EntryChunkOptions): !EntryOutcome;
export class ChunkOutcome {
    collisions: std.ArrayListUnmanaged(Collision),
    errors: std.ArrayListUnmanaged(ErrorRecord),
    delayed_symlinks: std.ArrayListUnmanaged(usize),
    bytes_written: u64,
    files: usize,
    delayed_paths_unknown: std.ArrayListUnmanaged([]u8),
    delayed_paths_unprocessed: std.ArrayListUnmanaged([]u8),
    fn init(): ChunkOutcome;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn mergeFrom(_: auto, alloc: std.mem.Allocator, other: &mut ChunkOutcome): !void;
}

export fn chunkOptionsFrom(opts: &Options): EntryChunkOptions;
export fn classifyCollision(e: anyerror): CollisionKind?;
export fn recordCollision(alloc: std.mem.Allocator, e: anyerror, entry_path: &[]u8, collisions: &mut std.ArrayListUnmanaged(Collision), files: &mut ProgressCounter): !bool;
export fn handleError(alloc: std.mem.Allocator, e: anyerror, entry_path: &[]u8, files: &mut ProgressCounter, errors: &mut std.ArrayListUnmanaged(ErrorRecord), keep_going: bool): !void;
export fn checkoutEntryHandleResult(alloc: std.mem.Allocator, entry: &mut IndexEntry, entry_index: usize, root_dir: &[]u8, objects: &ObjectStore, filters: &mut FilterPipeline, errors: &mut std.ArrayListUnmanaged(ErrorRecord), collisions: &mut std.ArrayListUnmanaged(Collision), files: &mut ProgressCounter, bytes: &mut ProgressCounter, opts: EntryChunkOptions): !EntryOutcome;
export fn processChunk(alloc: std.mem.Allocator, index: &mut IndexState, start_idx: usize, end_idx: usize, root_dir: &[]u8, objects: &ObjectStore, filters: &mut FilterPipeline, files: &mut ProgressCounter, bytes: &mut ProgressCounter, should_interrupt: &std.atomic.Value(bool), delayed_filter_results: &mut std.ArrayListUnmanaged(DelayedFilteredStream), opts: EntryChunkOptions): !ChunkOutcome;
export fn processDelayedFilterResults(alloc: std.mem.Allocator, index: &mut IndexState, delayed_filter_results: &mut std.ArrayListUnmanaged(DelayedFilteredStream), filters: &mut FilterPipeline, files: &mut ProgressCounter, bytes: &mut ProgressCounter, out: &mut ChunkOutcome, opts: EntryChunkOptions): !void;
export fn computeChunkSize(total_entries: usize, thread_limit: usize?): usize;
export fn checkout(alloc: std.mem.Allocator, index: &mut IndexState, dir: &[]u8, objects: &ObjectStore, filters: &mut FilterPipeline, files: &mut ProgressCounter, bytes: &mut ProgressCounter, should_interrupt: &std.atomic.Value(bool), options: Options): !Outcome;
