// Type definitions for CP

export { Chunks } from "gix-utils";
export { CacheDebug, CacheDebugNoop } from "gix-utils";
export class CacheStats {
    owner: &[]u8,
    hits: usize,
    misses: usize,
    puts: usize,
    fn totalLookups(): usize;
    fn hitRatioPercent(): f64;
    fn hitToMissRatio(): f32;
}

export class CacheEfficiencyTracker {
    owner: &[]u8,
    hits: usize,
    puts: usize,
    misses: usize,
    fn new(owner: &[]u8): CacheEfficiencyTracker;
    fn put(_: auto);
    fn hit(_: auto);
    fn miss(_: auto);
    fn reset(_: auto);
    fn stats(): CacheStats;
    fn formatSummary(alloc: std.mem.Allocator): ![]u8;
}

export { Leb64ErrorKind, Leb64Result, leb64FromSlice } from "gix-utils";
export class ByteCursor {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): ByteCursor;
    fn remaining(): usize;
    fn isEof(): bool;
    fn readByte(_: auto): u8?;
    fn readExact(_: auto, dst: []u8): bool;
    fn peekSlice(): &[]u8;
    fn reset(_: auto);
}

export fn leb64FromRead(cursor: &mut ByteCursor): Leb64Result;
export fn leb64Encode(out: &mut [10]u8, value_in: u64): usize;
export class Crc32Hasher {
    state: u32,
    amount: u64,
    fn new(): Crc32Hasher;
    fn newWithInitial(init_crc: u32): Crc32Hasher;
    fn newWithInitialLen(init_crc: u32, amount: u64): Crc32Hasher;
    fn update(_: auto, bytes: &[]u8);
    fn finalize(): u32;
    fn reset(_: auto);
    fn bytesHashed(): u64;
}

export fn crc32Update(previous_value: u32, bytes: &[]u8): u32;
export fn crc32(bytes: &[]u8): u32;
export fn adler32Update(previous: u32, bytes: &[]u8): u32;
export fn adler32(bytes: &[]u8): u32;
export fn crc32Combine(crc1_in: u32, crc2: u32, len2_in: u64): u32;
export class AtomicFlag {
    raw: std.atomic.Value(bool),
    fn init(initial: bool): AtomicFlag;
    fn load(): bool;
    fn store(_: auto, val: bool);
    fn trigger(_: auto);
    fn reset(_: auto);
}

export class InterruptIoResult {
    bytes: usize,
    interrupted: bool,
}

export class InterruptSliceIter {
    items: &[]T,
    pos: usize,
    should_interrupt: &AtomicFlag,
    fn new(items: &[]T, should_interrupt: &AtomicFlag): InterruptSliceIter<T>;
    fn next(_: auto): T?;
}

export enum IterErrStatus {
    Item,
    Interrupted,
    Done
}

export class IterErrItem {
    status: IterErrStatus,
    value: T?,
    err_msg: &[]u8,
}

export class InterruptIterWithErr {
    items: &[]T,
    pos: usize,
    should_interrupt: &AtomicFlag,
    err_msg: &[]u8,
    finished: bool,
    fn new(items: &[]T, err_msg: &[]u8, should_interrupt: &AtomicFlag): InterruptIterWithErr<T>;
    fn next(_: auto): IterErrItem<T>;
    fn remaining(): usize;
}

export class InterruptBufReader {
    data: &[]u8,
    pos: usize,
    should_interrupt: &AtomicFlag,
    fn new(data: &[]u8, should_interrupt: &AtomicFlag): InterruptBufReader;
    fn read(_: auto, dst: []u8): InterruptIoResult;
    fn fillBuf(): &[]u8;
    fn consume(_: auto, amt: usize);
}

export class InterruptWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8),
    should_interrupt: &AtomicFlag,
    fn init(alloc: std.mem.Allocator, should_interrupt: &AtomicFlag): InterruptWriter;
    fn write(_: auto, src: &[]u8): InterruptIoResult;
    fn deinit(_: auto);
}

export { PipeChannel, PipeWriter, PipeReader, PipeEnds, unidirectionalPipe } from "gix-utils";
export enum PipeStatus {
    Ok,
    Closed,
    WouldBlock
}

export class PipeOpResult {
    status: PipeStatus,
    bytes: usize,
}

export class BoundedPipe {
    alloc: std.mem.Allocator,
    buf: []u8,
    head: usize,
    tail: usize,
    len: usize,
    writer_closed: bool,
    reader_closed: bool,
    fn init(alloc: std.mem.Allocator, cap_in: usize): !BoundedPipe;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn available(): usize;
    fn freeSpace(): usize;
    fn closeWriter(_: auto);
    fn closeReader(_: auto);
    fn write(_: auto, src: &[]u8): PipeOpResult;
    fn read(_: auto, dst: []u8): PipeOpResult;
}

export { ByteSize, ProgressUnit, bytesUnit, countUnit, countUnitWithDecimals, stepsUnit, ProgressCounter, ProgressReader, ProgressWriter } from "gix-utils";
export fn bytes(): ProgressUnit;
export fn count(name: &[]u8): ProgressUnit;
export fn countWithDecimals(name: &[]u8, decimals: usize): ProgressUnit;
export fn steps(): ProgressUnit;
export class DiscardProgress {
    fn init(_: auto, max_val: usize?, unit: ProgressUnit?);
    fn set(_: auto, step_val: usize);
    fn incBy(_: auto, delta: usize);
    fn inc(_: auto);
    fn step(): usize;
    fn max(): usize?;
}

export class NestedProgress {
    name: &[]u8,
    current_step: usize,
    max_step: usize?,
    unit: ProgressUnit?,
    message: &[]u8,
    child_count: usize,
    fn new(name: &[]u8, max_val: usize?, unit: ProgressUnit?): NestedProgress;
    fn addChild(_: auto, child_name: &[]u8): NestedProgress;
    fn init(_: auto, max_val: usize?, unit: ProgressUnit?);
    fn set(_: auto, step_val: usize);
    fn incBy(_: auto, delta: usize);
    fn inc(_: auto);
    fn setName(_: auto, name: &[]u8);
    fn info(_: auto, msg: &[]u8);
    fn step(): usize;
    fn fraction(): f64;
}

export class OnceCell {
    value: T?,
    fn new(): OnceCell<T>;
    fn get(): T?;
    fn isInitialized(): bool;
    fn set(_: auto, val: T): bool;
    fn getOrInit(_: auto, fallback: T): T;
    fn take(_: auto): T?;
}

export class OwnShared {
    alloc: std.mem.Allocator,
    val_ptr: &mut T,
    rc_ptr: &mut usize,
    fn new(alloc: std.mem.Allocator, value: T): !OwnShared<T>;
    fn clone(_: auto): OwnShared<T>;
    fn strongCount(): usize;
    fn get(): &T;
    fn makeMut(_: auto): !&mut T;
    fn deinit(_: auto);
}

export class MutableOnDemand {
    value: T,
    readers: usize,
    writing: bool,
    fn new(value: T): MutableOnDemand<T>;
    fn getRef(_: auto): &T;
    fn releaseRef(_: auto);
    fn getMut(_: auto): &mut T;
    fn releaseMut(_: auto);
    fn downgradeMutToRef(_: auto): &T;
    fn intoInner(): T;
}

export class Mutable {
    value: T,
    locked: bool,
    fn new(value: T): Mutable<T>;
    fn lock(_: auto): &mut T;
    fn unlock(_: auto);
    fn isLocked(): bool;
    fn intoInner(): T;
}

export fn getRef(v: &mut MutableOnDemand<T>): &T;
export fn getMut(v: &mut MutableOnDemand<T>): &mut T;
export fn lock(v: &mut Mutable<T>): &mut T;
export fn makeMut(v: &mut OwnShared<T>): !&mut T;
export enum EntryKind {
    File,
    Directory,
    Symlink,
    Other
}

export class WalkDirEntry {
    path: []u8,
    depth: usize,
    kind: EntryKind,
    fn fileName(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class WalkDirOptions {
    follow_links: bool,
    max_depth: usize?,
    min_depth: usize,
    sort_by_name: bool,
    skip_hidden: bool,
    fn defaultOptions(): WalkDirOptions;
    fn sorted(): WalkDirOptions;
}

export class OpenOptionsNoFollow {
    read: bool,
    write: bool,
    create: bool,
    truncate: bool,
    no_follow: bool,
    fn withRead(v: bool): OpenOptionsNoFollow;
    fn withWrite(v: bool): OpenOptionsNoFollow;
    fn withCreate(v: bool): OpenOptionsNoFollow;
}

export fn openOptionsNoFollow(): OpenOptionsNoFollow;
export class FileMetadata {
    kind: EntryKind,
    size: u64,
    mode: u32,
    is_readonly: bool,
    fn isFile(): bool;
    fn isDir(): bool;
    fn isSymlink(): bool;
}

export fn statPath(path: &[]u8, follow_links: bool): FileMetadata?;
export class WalkDir {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(WalkDirEntry),
    cursor: usize,
    fn new(alloc: std.mem.Allocator, root: &[]u8): !WalkDir;
    fn sortedNew(alloc: std.mem.Allocator, root: &[]u8): !WalkDir;
    fn withOptions(alloc: std.mem.Allocator, root: &[]u8, opts: WalkDirOptions): !WalkDir;
    fn next(_: auto): (&WalkDirEntry)?;
    fn len(): usize;
    fn deinit(_: auto);
}

export fn walkDirCollect(alloc: std.mem.Allocator, root: &[]u8, opts: WalkDirOptions): !std.ArrayList(WalkDirEntry);
export fn freeWalkDirEntries(alloc: std.mem.Allocator, entries: &mut std.ArrayList(WalkDirEntry));
export class ChunkOptimization {
    chunk_size: usize,
    thread_limit: usize?,
    threads_to_use: usize,
}

export fn optimizeChunkSizeAndThreadLimit(desired_chunk_size: usize, num_items: usize?, thread_limit: usize?, available_threads: usize?): ChunkOptimization;
export fn numThreads(thread_limit: usize?, logical_cores_override: usize?): usize;
export class SequencedEntry {
    id: SequenceId,
    value: T,
}

export class InOrderReorderer {
    alloc: std.mem.Allocator,
    store: std.ArrayList(SequencedEntry<T>),
    next_chunk: SequenceId,
    is_done: bool,
    fn init(alloc: std.mem.Allocator): InOrderReorderer<T>;
    fn deinit(_: auto);
    fn push(_: auto, id: SequenceId, value: T): !T?;
    fn popReady(_: auto): T?;
    fn fail(_: auto);
    fn bufferedCount(): usize;
    fn nextExpectedId(): SequenceId;
}

export class EagerChunkIter {
    data: &[]T,
    pos: usize,
    chunk_size: usize,
    fn new(data: &[]T, chunk_size: usize): EagerChunkIter<T>;
    fn nextChunk(_: auto): (&[]T)?;
    fn remaining(): usize;
}

export enum StepAction {
    Continue,
    Break
}

export class IdentityReducer {
    alloc: std.mem.Allocator,
    items: std.ArrayList(T),
    fn init(alloc: std.mem.Allocator): IdentityReducer<T>;
    fn feed(_: auto, item: T): !StepAction;
    fn finalize(_: auto): []T;
    fn deinit(_: auto);
}

export class JoinPair {
    left: A,
    right: B,
}

export fn joinPair(left_fn: () => A, right_fn: () => B): JoinPair<A, B>;
export class SliceMapReduce {
    fn run(items: &[]In, init_state: () => State, consume: (In, &mut State) => Out, acc: &mut Acc, reduce_fn: (&mut Acc, Out) => StepAction);
}

export enum PipelineErrorKind {
    None,
    Interrupted,
    WorkerFailed,
    ReduceFailed,
    EmptyInput
}

export class PipelineError {
    kind: PipelineErrorKind,
    msg: &[]u8,
    fn ok(): PipelineError;
    fn interrupted(): PipelineError;
    fn workerFailed(msg: &[]u8): PipelineError;
    fn reduceFailed(msg: &[]u8): PipelineError;
    fn isOk(): bool;
}

export class PipelineStats {
    items_processed: usize,
    chunks_processed: usize,
    errors_seen: usize,
    early_stopped: bool,
    threads_configured: usize,
    chunk_size_used: usize,
    fn zero(): PipelineStats;
}

export class ParallelOptions {
    thread_limit: usize?,
    chunk_size: usize,
    available_threads: usize?,
    eager: bool,
    fn defaultOptions(): ParallelOptions;
    fn withThreadLimit(limit: usize?): ParallelOptions;
    fn withChunkSize(sz: usize): ParallelOptions;
    fn optimize(num_items: usize?): ChunkOptimization;
}

export enum EagerMode {
    Eager,
    OnDemand
}

export class EagerIterIf {
    mode: EagerMode,
    data: &[]T,
    pos: usize,
    chunk_size: usize,
    fn new(data: &[]T, chunk_size: usize, condition: bool): EagerIterIf<T>;
    fn next(_: auto): (&[]T)?;
    fn remaining(): usize;
}

export class Stepwise {
    data: &[]T,
    pos: usize,
    chunk_size: usize,
    stats: PipelineStats,
    err: PipelineError,
    fn new(data: &[]T, opts: ParallelOptions): Stepwise<T>;
    fn nextChunk(_: auto): (&[]T)?;
    fn stop(_: auto);
    fn fail(_: auto, err: PipelineError);
    fn isComplete(): bool;
    fn finalize(): PipelineStats;
}

export class CountingReducer {
    count: usize,
    sum: u64,
    min_val: u64,
    max_val: u64,
    fn new(): CountingReducer;
    fn feed(_: auto, val: u64): StepAction;
    fn average(): f64;
}

export class ParallelFinalizeRunner {
    fn run(items: &[]In, opts: ParallelOptions, init_state: () => State, consume: (In, &mut State) => Out, acc: &mut Acc, reduce_fn: (&mut Acc, Out) => StepAction, finalize_state: (&mut State, &mut Acc) => void);
}

