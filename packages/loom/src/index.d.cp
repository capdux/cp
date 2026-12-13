// Type definitions for CP

export class VersionVec {
    versions: [5]u16,
    fn new(): VersionVec;
    fn filled(v: u16): VersionVec;
    fn clone(): VersionVec;
    fn get(thread_id: usize): u16;
    fn set(_: auto, thread_id: usize, val: u16);
    fn inc(_: auto, thread_id: usize): u16;
    fn join(_: auto, other: VersionVec);
    fn happensBeforeOrEq(other: VersionVec): bool;
    fn happensBefore(other: VersionVec): bool;
    fn isConcurrentWith(other: VersionVec): bool;
    fn equals(other: VersionVec): bool;
    fn hasSeenThread(thread_id: usize, version: u16): bool;
    fn reset(_: auto);
    fn totalSteps(): u32;
}

export class Location {
    file: string,
    line: u32,
    col: u32,
    fn unknown(): Location;
    fn at(file: string, line: u32, col: u32): Location;
    fn isKnown(): bool;
    fn equals(other: Location): bool;
}

export class Access {
    dpor_vv: VersionVec,
    location: Location,
    thread_id: usize,
    is_write: bool,
    fn new(thread_id: usize, dpor_vv: VersionVec, location: Location, is_write: bool): Access;
    fn conflictsWith(other: Access): bool;
}

export class Synchronize {
    vv: VersionVec,
    sync_count: usize,
    fn new(): Synchronize;
    fn syncLoad(_: auto, thread_causality: &mut VersionVec);
    fn syncStore(_: auto, thread_causality: VersionVec);
    fn syncAcqRel(_: auto, thread_causality: &mut VersionVec);
    fn reset(_: auto);
}

export enum PathThreadState {
    Active,
    Yield,
    Visited,
    Disabled
}

export enum BranchKind {
    Schedule,
    Load,
    Spurious
}

export class ScheduleBranch {
    threads: [5]PathThreadState,
    active_thread: usize,
    preempted: bool,
    fn new(active_thread: usize): ScheduleBranch;
    fn setRunnable(_: auto, tid: usize);
    fn markVisited(_: auto, tid: usize);
    fn nextAlternative(_: auto): usize?;
    fn hasRemainingAlternatives(): bool;
}

export class LoadBranch {
    choices: [7]usize,
    choice_count: usize,
    current_idx: usize,
    fn new(): LoadBranch;
    fn pushChoice(_: auto, store_idx: usize);
    fn currentChoice(): usize;
    fn advance(_: auto): bool;
    fn hasRemaining(): bool;
}

export class SpuriousBranch {
    is_spurious: bool,
    explored_both: bool,
    fn new(): SpuriousBranch;
    fn advance(_: auto): bool;
}

export class PathNode {
    kind: BranchKind,
    schedule: ScheduleBranch,
    load: LoadBranch,
    spurious: SpuriousBranch,
    fn scheduleNode(b: ScheduleBranch): PathNode;
    fn loadNode(b: LoadBranch): PathNode;
    fn spuriousNode(b: SpuriousBranch): PathNode;
}

export class Path {
    branches: []PathNode,
    pos: usize,
    max_branches: usize,
    preemption_bound: usize?,
    current_preemptions: usize,
    is_exploring: bool,
    skip_current_branch: bool,
    total_permutations: usize,
    fn new(max_branches: usize, preemption_bound: usize?): Path;
    fn deinit(_: auto);
    fn depth(): usize;
    fn position(): usize;
    fn atBranchLimit(): bool;
    fn canPreempt(): bool;
    fn branchThread(_: auto, active_tid: usize, runnable_mask: u8): usize;
    fn branchLoad(_: auto, choices: &[]usize): usize;
    fn branchSpurious(_: auto): bool;
    fn step(_: auto): bool;
    fn reset(_: auto);
}

export class RtThreadId {
    id: usize,
    fn new(id: usize): RtThreadId;
    fn asUsize(): usize;
    fn equals(other: RtThreadId): bool;
}

export enum RtThreadState {
    Runnable,
    Blocked,
    Yield,
    Terminated
}

export class AccessError {
    message: string,
    fn new(): AccessError;
}

export class ThreadLocalSlot {
    key_id: usize,
    value: i64,
    initialized: bool,
}

export class RtThread {
    id: usize,
    name: string,
    state: RtThreadState,
    causality: VersionVec,
    dpor_vv: VersionVec,
    released_vv: VersionVec,
    unpark_token: bool,
    yield_count: usize,
    last_location: Location,
    locals: []ThreadLocalSlot,
    active: bool,
    fn empty(id: usize): RtThread;
    fn deinit(_: auto);
    fn initMain(_: auto);
    fn initSpawned(_: auto, name: string, parent_causality: VersionVec);
    fn isRunnable(): bool;
    fn isBlocked(): bool;
    fn isTerminated(): bool;
    fn setLocal(_: auto, key_id: usize, value: i64);
    fn getLocal(key_id: usize): i64?;
}

export class ThreadSet {
    threads: []RtThread,
    active_id: usize,
    max_threads: usize,
    spawned_count: usize,
    fn new(max_threads: usize): ThreadSet;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn spawn(_: auto, name: string): RtThreadId?;
    fn activeId(): usize;
    fn setActive(_: auto, tid: usize);
    fn stepActive(_: auto): VersionVec;
    fn runnableMask(): u8;
    fn parkActive(_: auto, loc: Location): bool;
    fn unpark(_: auto, tid: usize);
    fn yieldActive(_: auto);
    fn terminateActive(_: auto);
    fn tryJoin(_: auto, target_tid: usize): bool;
    fn allTerminated(): bool;
    fn isDeadlocked(): bool;
    fn firstRunnable(): usize?;
}

export enum Ordering {
    Relaxed,
    Release,
    Acquire,
    AcqRel,
    SeqCst
}

export fn hasAcquireSemantics(order: Ordering): bool;
export fn hasReleaseSemantics(order: Ordering): bool;
export fn isSeqCst(order: Ordering): bool;
export class AtomicStore {
    value: u64,
    sync: Synchronize,
    store_vv: VersionVec,
    seq_cst: bool,
    first_seen: [5]u16,
    writer_tid: usize,
    location: Location,
    fn initial(value: u64): AtomicStore;
    fn written(value: u64, writer_tid: usize, writer_vv: VersionVec, seq_cst: bool, loc: Location): AtomicStore;
    fn recordFirstSeen(_: auto, tid: usize, thread_version: u16);
}

export class CasResult {
    succeeded: bool,
    previous: u64,
    fn ok(prev: u64): CasResult;
    fn err(actual: u64): CasResult;
}

export class RtAtomic {
    history: []AtomicStore,
    seq_cst_index: usize,
    load_count: usize,
    store_count: usize,
    rmw_count: usize,
    fn new(initial_val: u64): RtAtomic;
    fn deinit(_: auto);
    fn reset(_: auto, initial_val: u64);
    fn latestValue(): u64;
    fn visibleStoreIndices(reader_vv: VersionVec, order: Ordering): []usize;
    fn load(_: auto, threads: &mut ThreadSet, path: &mut Path, order: Ordering, loc: Location): u64;
    fn store(_: auto, threads: &mut ThreadSet, val: u64, order: Ordering, loc: Location);
    fn swap(_: auto, threads: &mut ThreadSet, val: u64, order: Ordering, loc: Location): u64;
    fn compareExchange(_: auto, threads: &mut ThreadSet, current: u64, new_val: u64, success_order: Ordering, failure_order: Ordering, loc: Location): CasResult;
    fn compareExchangeWeak(_: auto, threads: &mut ThreadSet, path: &mut Path, current: u64, new_val: u64, success_order: Ordering, failure_order: Ordering, loc: Location): CasResult;
    fn fetchAdd(_: auto, threads: &mut ThreadSet, delta: u64, order: Ordering, loc: Location): u64;
    fn fetchSub(_: auto, threads: &mut ThreadSet, delta: u64, order: Ordering, loc: Location): u64;
    fn fetchAnd(_: auto, threads: &mut ThreadSet, mask: u64, order: Ordering, loc: Location): u64;
    fn fetchOr(_: auto, threads: &mut ThreadSet, mask: u64, order: Ordering, loc: Location): u64;
    fn fetchXor(_: auto, threads: &mut ThreadSet, mask: u64, order: Ordering, loc: Location): u64;
    fn fetchMax(_: auto, threads: &mut ThreadSet, val: u64, order: Ordering, loc: Location): u64;
    fn fetchMin(_: auto, threads: &mut ThreadSet, val: u64, order: Ordering, loc: Location): u64;
}

export fn rtFence(threads: &mut ThreadSet, global_seq_cst: &mut VersionVec, order: Ordering);
export class RtMutex {
    locked: bool,
    owner_tid: usize?,
    waiters: []usize,
    sync: Synchronize,
    track_seq_cst: bool,
    lock_count: usize,
    fn new(track_seq_cst: bool): RtMutex;
    fn deinit(_: auto);
    fn tryLock(_: auto, threads: &mut ThreadSet): bool;
    fn lock(_: auto, threads: &mut ThreadSet, loc: Location): bool;
    fn unlock(_: auto, threads: &mut ThreadSet): bool;
    fn isLocked(): bool;
}

export enum RwLockState {
    Unlocked,
    Reading,
    Writing
}

export class RtRwLock {
    state: RwLockState,
    reader_count: usize,
    writer_tid: usize?,
    reader_waiters: []usize,
    writer_waiters: []usize,
    sync: Synchronize,
    fn new(): RtRwLock;
    fn deinit(_: auto);
    fn tryRead(_: auto, threads: &mut ThreadSet): bool;
    fn readLock(_: auto, threads: &mut ThreadSet, loc: Location): bool;
    fn readUnlock(_: auto, threads: &mut ThreadSet): bool;
    fn tryWrite(_: auto, threads: &mut ThreadSet): bool;
    fn writeLock(_: auto, threads: &mut ThreadSet, loc: Location): bool;
    fn writeUnlock(_: auto, threads: &mut ThreadSet): bool;
    fn wakeNextWaiters(_: auto, threads: &mut ThreadSet);
}

export class RtCondvar {
    waiters: []usize,
    sync: Synchronize,
    notify_count: usize,
    fn new(): RtCondvar;
    fn deinit(_: auto);
    fn wait(_: auto, threads: &mut ThreadSet, path: &mut Path, mutex: &mut RtMutex, loc: Location): bool;
    fn notifyOne(_: auto, threads: &mut ThreadSet): bool;
    fn notifyAll(_: auto, threads: &mut ThreadSet): usize;
}

export class RtNotify {
    notified: bool,
    spurious: bool,
    waiter_tid: usize?,
    sync: Synchronize,
    fn new(spurious: bool): RtNotify;
    fn notify(_: auto, threads: &mut ThreadSet);
    fn wait(_: auto, threads: &mut ThreadSet, path: &mut Path, loc: Location): bool;
}

export class RtArc {
    ref_cnt: usize,
    weak_cnt: usize,
    sync: Synchronize,
    dropped: bool,
    fn new(): RtArc;
    fn refInc(_: auto, threads: &mut ThreadSet): usize;
    fn refDec(_: auto, threads: &mut ThreadSet): bool;
    fn weakInc(_: auto, threads: &mut ThreadSet): usize;
    fn weakDec(_: auto, threads: &mut ThreadSet): usize;
    fn strongCount(): usize;
}

export class ChannelMsg {
    value: i64,
    sender_vv: VersionVec,
}

export class RtChannel {
    queue: []ChannelMsg,
    closed: bool,
    receiver_waiter: usize?,
    fn new(): RtChannel;
    fn deinit(_: auto);
    fn sendMsg(_: auto, threads: &mut ThreadSet, value: i64): bool;
    fn tryRecv(_: auto, threads: &mut ThreadSet): i64?;
    fn close(_: auto);
    fn len(): usize;
}

export class DataRaceReport {
    detected: bool,
    reader_tid: usize,
    writer_tid: usize,
    message: string,
    location: Location,
    fn none(): DataRaceReport;
    fn race(reader_tid: usize, writer_tid: usize, message: string, loc: Location): DataRaceReport;
}

export class RtCell {
    read_access: VersionVec,
    write_access: VersionVec,
    active_readers: usize,
    active_writers: usize,
    last_writer_tid: usize,
    last_reader_tid: usize,
    last_race: DataRaceReport,
    fn new(threads: &mut ThreadSet): RtCell;
    fn empty(): RtCell;
    fn startRead(_: auto, threads: &mut ThreadSet, loc: Location): DataRaceReport;
    fn endRead(_: auto);
    fn startWrite(_: auto, threads: &mut ThreadSet, loc: Location): DataRaceReport;
    fn endWrite(_: auto);
    fn hasDetectedRace(): bool;
}

export class AllocationRecord {
    ptr_id: usize,
    size: usize,
    freed: bool,
    alloc_location: Location,
    free_location: Location,
}

export class AllocTracker {
    records: []AllocationRecord,
    double_free_count: usize,
    invalid_free_count: usize,
    fn new(): AllocTracker;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn trackAlloc(_: auto, ptr_id: usize, size: usize, loc: Location);
    fn trackDealloc(_: auto, ptr_id: usize, loc: Location): bool;
    fn leakedCount(): usize;
    fn hasErrors(): bool;
}

export class StaticSlot {
    key_id: usize,
    value: i64,
    initialized: bool,
}

export class LazyStaticSet {
    slots: []StaticSlot,
    fn new(): LazyStaticSet;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn get(key_id: usize): i64?;
    fn getOrInit(_: auto, key_id: usize, init_val: i64): i64;
}

export class ObjectId {
    execution_id: usize,
    index: usize,
    fn new(execution_id: usize, index: usize): ObjectId;
}

export class ObjectStore {
    execution_id: usize,
    atomics: []RtAtomic,
    mutexes: []RtMutex,
    rwlocks: []RtRwLock,
    condvars: []RtCondvar,
    notifies: []RtNotify,
    arcs: []RtArc,
    channels: []RtChannel,
    cells: []RtCell,
    fn new(execution_id: usize): ObjectStore;
    fn deinit(_: auto);
    fn reset(_: auto, next_execution_id: usize);
    fn createAtomic(_: auto, initial: u64): ObjectId;
    fn createMutex(_: auto, track_seq_cst: bool): ObjectId;
    fn createRwLock(_: auto): ObjectId;
    fn createCondvar(_: auto): ObjectId;
    fn createNotify(_: auto, spurious: bool): ObjectId;
    fn createArc(_: auto): ObjectId;
    fn createChannel(_: auto): ObjectId;
    fn createCell(_: auto, threads: &mut ThreadSet): ObjectId;
    fn totalObjects(): usize;
}

export class Execution {
    id: usize,
    path: Path,
    threads: ThreadSet,
    objects: ObjectStore,
    allocs: AllocTracker,
    lazy_statics: LazyStaticSet,
    seq_cst_fence: VersionVec,
    max_threads: usize,
    max_branches: usize,
    check_leaks: bool,
    race_detected: bool,
    deadlock_detected: bool,
    leak_detected: bool,
    step_count: usize,
    fn new(max_threads: usize, max_branches: usize, preemption_bound: usize?): Execution;
    fn deinit(_: auto);
    fn schedule(_: auto): usize?;
    fn spawnThread(_: auto, name: string): RtThreadId?;
    fn fence(_: auto, order: Ordering);
    fn explore(_: auto);
    fn stopExploring(_: auto);
    fn skipBranch(_: auto);
    fn finalizeIteration(_: auto): bool;
    fn nextExecution(_: auto): bool;
}

export fn spinLoopHint(exec: &mut Execution);
export fn fence(exec: &mut Execution, order: Ordering);
export class AtomicBool {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: bool): AtomicBool;
    fn load(exec: &mut Execution, order: Ordering): bool;
    fn store(exec: &mut Execution, val: bool, order: Ordering);
    fn swap(exec: &mut Execution, val: bool, order: Ordering): bool;
    fn compareExchange(exec: &mut Execution, current: bool, new_val: bool, success: Ordering, failure: Ordering): CasResult;
    fn compareExchangeWeak(exec: &mut Execution, current: bool, new_val: bool, success: Ordering, failure: Ordering): CasResult;
    fn fetchAnd(exec: &mut Execution, val: bool, order: Ordering): bool;
    fn fetchOr(exec: &mut Execution, val: bool, order: Ordering): bool;
    fn fetchXor(exec: &mut Execution, val: bool, order: Ordering): bool;
    fn unsyncLoad(exec: Execution): bool;
}

export class AtomicUsize {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: usize): AtomicUsize;
    fn load(exec: &mut Execution, order: Ordering): usize;
    fn store(exec: &mut Execution, val: usize, order: Ordering);
    fn swap(exec: &mut Execution, val: usize, order: Ordering): usize;
    fn compareExchange(exec: &mut Execution, current: usize, new_val: usize, success: Ordering, failure: Ordering): CasResult;
    fn compareExchangeWeak(exec: &mut Execution, current: usize, new_val: usize, success: Ordering, failure: Ordering): CasResult;
    fn fetchAdd(exec: &mut Execution, delta: usize, order: Ordering): usize;
    fn fetchSub(exec: &mut Execution, delta: usize, order: Ordering): usize;
    fn fetchAnd(exec: &mut Execution, mask: usize, order: Ordering): usize;
    fn fetchOr(exec: &mut Execution, mask: usize, order: Ordering): usize;
    fn fetchXor(exec: &mut Execution, mask: usize, order: Ordering): usize;
    fn fetchMax(exec: &mut Execution, val: usize, order: Ordering): usize;
    fn fetchMin(exec: &mut Execution, val: usize, order: Ordering): usize;
    fn unsyncLoad(exec: Execution): usize;
}

export class AtomicU32 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: u32): AtomicU32;
    fn load(exec: &mut Execution, order: Ordering): u32;
    fn store(exec: &mut Execution, val: u32, order: Ordering);
    fn swap(exec: &mut Execution, val: u32, order: Ordering): u32;
    fn compareExchange(exec: &mut Execution, current: u32, new_val: u32, success: Ordering, failure: Ordering): CasResult;
    fn fetchAdd(exec: &mut Execution, delta: u32, order: Ordering): u32;
    fn fetchSub(exec: &mut Execution, delta: u32, order: Ordering): u32;
    fn fetchAnd(exec: &mut Execution, mask: u32, order: Ordering): u32;
    fn fetchOr(exec: &mut Execution, mask: u32, order: Ordering): u32;
    fn fetchXor(exec: &mut Execution, mask: u32, order: Ordering): u32;
}

export class AtomicU64 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: u64): AtomicU64;
    fn load(exec: &mut Execution, order: Ordering): u64;
    fn store(exec: &mut Execution, val: u64, order: Ordering);
    fn swap(exec: &mut Execution, val: u64, order: Ordering): u64;
    fn compareExchange(exec: &mut Execution, current: u64, new_val: u64, success: Ordering, failure: Ordering): CasResult;
    fn fetchAdd(exec: &mut Execution, delta: u64, order: Ordering): u64;
    fn fetchSub(exec: &mut Execution, delta: u64, order: Ordering): u64;
    fn fetchAnd(exec: &mut Execution, mask: u64, order: Ordering): u64;
    fn fetchOr(exec: &mut Execution, mask: u64, order: Ordering): u64;
    fn fetchXor(exec: &mut Execution, mask: u64, order: Ordering): u64;
}

export class AtomicU8 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: u8): AtomicU8;
    fn load(exec: &mut Execution, order: Ordering): u8;
    fn store(exec: &mut Execution, val: u8, order: Ordering);
    fn swap(exec: &mut Execution, val: u8, order: Ordering): u8;
    fn fetchAdd(exec: &mut Execution, delta: u8, order: Ordering): u8;
}

export class AtomicU16 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: u16): AtomicU16;
    fn load(exec: &mut Execution, order: Ordering): u16;
    fn store(exec: &mut Execution, val: u16, order: Ordering);
    fn swap(exec: &mut Execution, val: u16, order: Ordering): u16;
}

export class AtomicI64 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: i64): AtomicI64;
    fn load(exec: &mut Execution, order: Ordering): i64;
    fn store(exec: &mut Execution, val: i64, order: Ordering);
    fn fetchAdd(exec: &mut Execution, delta: i64, order: Ordering): i64;
}

export class AtomicPtr {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial_addr: usize): AtomicPtr;
    fn load(exec: &mut Execution, order: Ordering): usize;
    fn store(exec: &mut Execution, addr: usize, order: Ordering);
    fn swap(exec: &mut Execution, addr: usize, order: Ordering): usize;
    fn compareExchange(exec: &mut Execution, current: usize, new_addr: usize, success: Ordering, failure: Ordering): CasResult;
}

export class AtomicIsize {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: isize): AtomicIsize;
    fn load(exec: &mut Execution, order: Ordering): isize;
    fn store(exec: &mut Execution, val: isize, order: Ordering);
    fn swap(exec: &mut Execution, val: isize, order: Ordering): isize;
    fn compareExchange(exec: &mut Execution, current: isize, new_val: isize, success: Ordering, failure: Ordering): CasResult;
    fn compareExchangeWeak(exec: &mut Execution, current: isize, new_val: isize, success: Ordering, failure: Ordering): CasResult;
    fn fetchAdd(exec: &mut Execution, delta: isize, order: Ordering): isize;
    fn fetchSub(exec: &mut Execution, delta: isize, order: Ordering): isize;
    fn fetchAnd(exec: &mut Execution, mask: isize, order: Ordering): isize;
    fn fetchOr(exec: &mut Execution, mask: isize, order: Ordering): isize;
    fn fetchXor(exec: &mut Execution, mask: isize, order: Ordering): isize;
    fn fetchMax(exec: &mut Execution, val: isize, order: Ordering): isize;
    fn fetchMin(exec: &mut Execution, val: isize, order: Ordering): isize;
    fn unsyncLoad(exec: Execution): isize;
}

export class AtomicI32 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: i32): AtomicI32;
    fn load(exec: &mut Execution, order: Ordering): i32;
    fn store(exec: &mut Execution, val: i32, order: Ordering);
    fn swap(exec: &mut Execution, val: i32, order: Ordering): i32;
    fn compareExchange(exec: &mut Execution, current: i32, new_val: i32, success: Ordering, failure: Ordering): CasResult;
    fn compareExchangeWeak(exec: &mut Execution, current: i32, new_val: i32, success: Ordering, failure: Ordering): CasResult;
    fn fetchAdd(exec: &mut Execution, delta: i32, order: Ordering): i32;
    fn fetchSub(exec: &mut Execution, delta: i32, order: Ordering): i32;
    fn fetchAnd(exec: &mut Execution, mask: i32, order: Ordering): i32;
    fn fetchOr(exec: &mut Execution, mask: i32, order: Ordering): i32;
    fn fetchXor(exec: &mut Execution, mask: i32, order: Ordering): i32;
    fn fetchMax(exec: &mut Execution, val: i32, order: Ordering): i32;
    fn fetchMin(exec: &mut Execution, val: i32, order: Ordering): i32;
    fn unsyncLoad(exec: Execution): i32;
}

export class AtomicI16 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: i16): AtomicI16;
    fn load(exec: &mut Execution, order: Ordering): i16;
    fn store(exec: &mut Execution, val: i16, order: Ordering);
    fn swap(exec: &mut Execution, val: i16, order: Ordering): i16;
    fn fetchAdd(exec: &mut Execution, delta: i16, order: Ordering): i16;
    fn fetchSub(exec: &mut Execution, delta: i16, order: Ordering): i16;
    fn fetchAnd(exec: &mut Execution, mask: i16, order: Ordering): i16;
    fn fetchOr(exec: &mut Execution, mask: i16, order: Ordering): i16;
    fn fetchXor(exec: &mut Execution, mask: i16, order: Ordering): i16;
    fn unsyncLoad(exec: Execution): i16;
}

export class AtomicI8 {
    object_id: ObjectId,
    fn new(exec: &mut Execution, initial: i8): AtomicI8;
    fn load(exec: &mut Execution, order: Ordering): i8;
    fn store(exec: &mut Execution, val: i8, order: Ordering);
    fn swap(exec: &mut Execution, val: i8, order: Ordering): i8;
    fn fetchAdd(exec: &mut Execution, delta: i8, order: Ordering): i8;
    fn fetchSub(exec: &mut Execution, delta: i8, order: Ordering): i8;
    fn fetchAnd(exec: &mut Execution, mask: i8, order: Ordering): i8;
    fn fetchOr(exec: &mut Execution, mask: i8, order: Ordering): i8;
    fn fetchXor(exec: &mut Execution, mask: i8, order: Ordering): i8;
    fn unsyncLoad(exec: Execution): i8;
}

export class LoomMutex {
    object_id: ObjectId,
    value: i64,
    fn new(exec: &mut Execution, value: i64): LoomMutex;
    fn tryLock(exec: &mut Execution): bool;
    fn lock(exec: &mut Execution): bool;
    fn unlock(exec: &mut Execution): bool;
    fn isLocked(exec: Execution): bool;
    fn getValue(): i64;
    fn setValue(_: auto, v: i64);
}

export class LoomRwLock {
    object_id: ObjectId,
    value: i64,
    fn new(exec: &mut Execution, value: i64): LoomRwLock;
    fn tryRead(exec: &mut Execution): bool;
    fn read(exec: &mut Execution): bool;
    fn readUnlock(exec: &mut Execution): bool;
    fn tryWrite(exec: &mut Execution): bool;
    fn write(exec: &mut Execution): bool;
    fn writeUnlock(exec: &mut Execution): bool;
    fn readerCount(exec: Execution): usize;
}

export class WaitTimeoutResult {
    timed_out: bool,
    fn new(timed_out: bool): WaitTimeoutResult;
    fn timedOut(): bool;
}

export class Condvar {
    object_id: ObjectId,
    fn new(exec: &mut Execution): Condvar;
    fn wait(exec: &mut Execution, mutex: LoomMutex): bool;
    fn notifyOne(exec: &mut Execution): bool;
    fn notifyAll(exec: &mut Execution): usize;
}

export class Notify {
    object_id: ObjectId,
    fn new(exec: &mut Execution): Notify;
    fn notify(exec: &mut Execution);
    fn wait(exec: &mut Execution): bool;
}

export class Arc {
    object_id: ObjectId,
    value: i64,
    fn new(exec: &mut Execution, value: i64): Arc;
    fn cloneRef(exec: &mut Execution): Arc;
    fn dropRef(exec: &mut Execution): bool;
    fn strongCount(exec: Execution): usize;
}

export class Barrier {
    threshold: usize,
    arrived: usize,
    generation: usize,
    fn new(n: usize): Barrier;
    fn wait(_: auto, exec: &mut Execution): bool;
}

export class ChannelSender {
    object_id: ObjectId,
    fn sendValue(exec: &mut Execution, value: i64): bool;
    fn close(exec: &mut Execution);
}

export class ChannelReceiver {
    object_id: ObjectId,
    fn tryRecv(exec: &mut Execution): i64?;
    fn len(exec: Execution): usize;
}

export class ChannelPair {
    sender: ChannelSender,
    receiver: ChannelReceiver,
}

export fn mpscChannel(exec: &mut Execution): ChannelPair;
export class UnsafeCell {
    object_id: ObjectId,
    value: i64,
    fn new(exec: &mut Execution, value: i64): UnsafeCell;
    fn withRead(exec: &mut Execution, race_out: &mut DataRaceReport): i64;
    fn withMut(_: auto, exec: &mut Execution, new_val: i64): DataRaceReport;
}

export class Cell {
    inner: UnsafeCell,
    fn new(exec: &mut Execution, value: i64): Cell;
    fn get(exec: &mut Execution): i64;
    fn set(_: auto, exec: &mut Execution, value: i64);
}

export class AtomicWaker {
    state: AtomicUsize,
    notify_id: ObjectId,
    registered_waker_id: usize,
    fn new(exec: &mut Execution): AtomicWaker;
    fn register(_: auto, exec: &mut Execution, waker_id: usize);
    fn wake(_: auto, exec: &mut Execution): bool;
    fn isWoken(exec: &mut Execution): bool;
}

export class Track {
    ptr_id: usize,
    value: i64,
    active: bool,
    fn new(exec: &mut Execution, ptr_id: usize, value: i64): Track;
    fn dropTracked(_: auto, exec: &mut Execution): bool;
}

export class LazyStatic {
    key_id: usize,
    default_val: i64,
    fn new(key_id: usize, default_val: i64): LazyStatic;
    fn get(exec: &mut Execution): i64;
}

export fn hintSpinLoop(exec: &mut Execution);
export class ModelBuilder {
    max_threads: usize,
    max_branches: usize,
    max_permutations: usize?,
    preemption_bound: usize?,
    check_leaks: bool,
    log: bool,
    checkpoint_interval: usize,
    fn new(): ModelBuilder;
    fn createExecution(): Execution;
}

export class ModelReport {
    permutations_explored: usize,
    races_detected: usize,
    deadlocks_detected: usize,
    leaks_detected: usize,
    fn empty(): ModelReport;
    fn recordExecution(_: auto, exec: Execution);
    fn isClean(): bool;
}

export enum DporOpKind {
    AtomicLoad,
    AtomicStore,
    AtomicRmw,
    Fence,
    MutexLock,
    MutexUnlock,
    RwReadLock,
    RwWriteLock,
    CellRead,
    CellWrite,
    ThreadSpawn,
    ThreadJoin,
    ChannelSend,
    ChannelRecv
}

export fn dporOpIsWrite(kind: DporOpKind): bool;
export class DporEvent {
    step_index: usize,
    thread_id: usize,
    object_index: usize,
    kind: DporOpKind,
    causality: VersionVec,
    location: Location,
    fn new(step_index: usize, thread_id: usize, object_index: usize, kind: DporOpKind, causality: VersionVec, loc: Location): DporEvent;
    fn isDependentWith(other: DporEvent): bool;
    fn racesWith(other: DporEvent): bool;
}

export class ConflictPair {
    earlier_step: usize,
    later_step: usize,
    earlier_tid: usize,
    later_tid: usize,
    object_index: usize,
}

export class SleepSet {
    thread_mask: u8,
    fn empty(): SleepSet;
    fn add(_: auto, tid: usize);
    fn remove(_: auto, tid: usize);
    fn contains(tid: usize): bool;
    fn isEmpty(): bool;
    fn count(): usize;
    fn clear(_: auto);
}

export class BacktrackSet {
    thread_mask: u8,
    done_mask: u8,
    fn empty(): BacktrackSet;
    fn add(_: auto, tid: usize);
    fn markDone(_: auto, tid: usize);
    fn nextPending(): usize?;
    fn hasPending(): bool;
    fn pendingCount(): usize;
}

export class DporTrace {
    events: []DporEvent,
    conflicts: []ConflictPair,
    backtrack_sets: []BacktrackSet,
    sleep_sets: []SleepSet,
    fn new(): DporTrace;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn recordEvent(_: auto, thread_id: usize, object_index: usize, kind: DporOpKind, causality: VersionVec, loc: Location): usize;
    fn analyzeConflicts(_: auto): usize;
    fn totalPendingBacktracks(): usize;
    fn isPrunedBySleepSet(step_idx: usize, tid: usize): bool;
    fn propagateSleepSet(_: auto, step_idx: usize);
    fn len(): usize;
    fn conflictCount(): usize;
}

export class CheckpointStep {
    kind: BranchKind,
    value: usize,
    alt_count: usize,
}

export class Checkpoint {
    iteration: usize,
    max_branches: usize,
    steps: []CheckpointStep,
    fn empty(iteration: usize, max_branches: usize): Checkpoint;
    fn deinit(_: auto);
    fn capture(path: Path): Checkpoint;
    fn restoreIntoPath(preemption_bound: usize?): Path;
    fn encodeToBytes(): []u8;
    fn decodeFromBytes(raw: string, max_branches: usize): Checkpoint;
    fn len(): usize;
}

export enum TaskQuantumResult {
    Continue,
    Yielded,
    Blocked,
    Completed
}

export class ScheduleLogEntry {
    step: usize,
    tid: usize,
    prev_tid: usize,
    preempted: bool,
    result: TaskQuantumResult,
}

export class SimulatedTask {
    tid: usize,
    name: string,
    pc: usize,
    total_steps: usize,
    completed: bool,
    wait_on_tid: usize?,
    fn new(tid: usize, name: string, total_steps: usize): SimulatedTask;
    fn remainingSteps(): usize;
    fn isDone(): bool;
}

export class CooperativeScheduler {
    tasks: []SimulatedTask,
    audit_log: []ScheduleLogEntry,
    last_tid: usize,
    preemption_count: usize,
    max_steps_per_run: usize,
    step_limit_hit: bool,
    fn new(max_steps_per_run: usize): CooperativeScheduler;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn registerTask(_: auto, tid: usize, name: string, total_steps: usize);
    fn findTaskIndex(tid: usize): usize?;
    fn stepOnce(_: auto, exec: &mut Execution): usize?;
    fn runToCompletion(_: auto, exec: &mut Execution): usize;
    fn hasWaitCycle(): bool;
    fn logLen(): usize;
}

export enum PollStatus {
    Pending,
    Ready
}

export class TaskWaker {
    notify_id: ObjectId,
    wake_count: usize,
    fn new(exec: &mut Execution): TaskWaker;
    fn wake(_: auto, exec: &mut Execution);
    fn wait(_: auto, exec: &mut Execution): bool;
    fn isNotified(exec: Execution): bool;
}

export class YieldNowFuture {
    yielded: bool,
    fn new(): YieldNowFuture;
    fn poll(_: auto, exec: &mut Execution, waker: &mut TaskWaker): PollStatus;
}

export class WaitThresholdFuture {
    counter: AtomicUsize,
    threshold: usize,
    polls: usize,
    fn new(counter: AtomicUsize, threshold: usize): WaitThresholdFuture;
    fn poll(_: auto, exec: &mut Execution): PollStatus;
}

export class JoinTwoState {
    left_done: bool,
    right_done: bool,
    left_value: i64,
    right_value: i64,
    fn new(): JoinTwoState;
    fn completeLeft(_: auto, val: i64);
    fn completeRight(_: auto, val: i64);
    fn status(): PollStatus;
}

export class SelectTwoState {
    winner: u8,
    value: i64,
    fn new(): SelectTwoState;
    fn tryCompleteLeft(_: auto, val: i64): bool;
    fn tryCompleteRight(_: auto, val: i64): bool;
    fn status(): PollStatus;
}

export class BlockOnExecutor {
    waker: TaskWaker,
    poll_count: usize,
    max_polls: usize,
    completed: bool,
    fn new(exec: &mut Execution, max_polls: usize): BlockOnExecutor;
    fn driveYieldNow(_: auto, exec: &mut Execution, fut: &mut YieldNowFuture): bool;
}

export class ThreadHandle {
    id: RtThreadId,
    name: string,
    fn current(exec: Execution): ThreadHandle;
    fn getId(): RtThreadId;
    fn getName(): string;
    fn unpark(exec: &mut Execution);
}

export class JoinHandle {
    thread: ThreadHandle,
    joined: bool,
    result_value: i64,
    panicked: bool,
    fn new(thread: ThreadHandle): JoinHandle;
    fn isFinished(exec: Execution): bool;
    fn tryJoin(_: auto, exec: &mut Execution): bool;
}

export class ThreadBuilder {
    name: string,
    stack_size: usize?,
    fn new(): ThreadBuilder;
    fn withName(_: auto, name: string);
    fn withStackSize(_: auto, size: usize);
    fn spawn(exec: &mut Execution): JoinHandle?;
}

export class LocalKey {
    key_id: usize,
    default_value: i64,
    fn new(key_id: usize, default_value: i64): LocalKey;
    fn get(exec: &mut Execution): i64;
    fn set(exec: &mut Execution, val: i64);
    fn tryGet(exec: Execution): i64?;
}

export fn threadPark(exec: &mut Execution): bool;
export fn threadYieldNow(exec: &mut Execution);
export fn threadSpawn(exec: &mut Execution): JoinHandle?;
export class ThreadScope {
    handles: []JoinHandle,
    fn new(): ThreadScope;
    fn deinit(_: auto);
    fn spawn(_: auto, exec: &mut Execution, name: string): bool;
    fn allFinished(exec: Execution): bool;
    fn joinAll(_: auto, exec: &mut Execution): usize;
}

export enum CoherenceAxiom {
    CoRR,
    CoWR,
    CoRW,
    CoWW,
    SeqCstCycle
}

export class AxiomViolation {
    axiom: CoherenceAxiom,
    object_index: usize,
    earlier_mo_index: usize,
    later_mo_index: usize,
    thread_id: usize,
}

export class CoherenceEvent {
    object_index: usize,
    thread_id: usize,
    is_write: bool,
    mo_index: usize,
    order: Ordering,
    causality: VersionVec,
}

export class CoherenceChecker {
    events: []CoherenceEvent,
    violations: []AxiomViolation,
    fn new(): CoherenceChecker;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn recordRead(_: auto, object_index: usize, tid: usize, mo_index: usize, order: Ordering, vv: VersionVec);
    fn recordWrite(_: auto, object_index: usize, tid: usize, mo_index: usize, order: Ordering, vv: VersionVec);
    fn verifyAll(_: auto): usize;
    fn isCoherent(): bool;
}

export enum OnceState {
    Incomplete,
    Running,
    Complete,
    Poisoned
}

export class Once {
    state: AtomicUsize,
    mutex: LoomMutex,
    init_count: usize,
    fn new(exec: &mut Execution): Once;
    fn currentState(exec: &mut Execution): OnceState;
    fn isCompleted(exec: &mut Execution): bool;
    fn beginInit(_: auto, exec: &mut Execution): bool;
    fn finishInit(_: auto, exec: &mut Execution);
    fn poisonInit(_: auto, exec: &mut Execution);
}

export class TreiberNode {
    value: i64,
    next_index: usize?,
    active: bool,
}

export class TreiberStack {
    nodes: []TreiberNode,
    head_tagged: AtomicUsize,
    push_count: usize,
    pop_count: usize,
    fn new(exec: &mut Execution): TreiberStack;
    fn deinit(_: auto);
    fn push(_: auto, exec: &mut Execution, value: i64): bool;
    fn pop(_: auto, exec: &mut Execution): i64?;
    fn isEmpty(exec: &mut Execution): bool;
}

export class BoundedRingQueue {
    slots: []i64,
    capacity: usize,
    head: AtomicUsize,
    tail: AtomicUsize,
    fn new(exec: &mut Execution, capacity: usize): BoundedRingQueue;
    fn deinit(_: auto);
    fn len(exec: &mut Execution): usize;
    fn isFull(exec: &mut Execution): bool;
    fn isEmpty(exec: &mut Execution): bool;
    fn tryPush(_: auto, exec: &mut Execution, value: i64): bool;
    fn tryPop(_: auto, exec: &mut Execution): i64?;
}

export class RwTableEntry {
    key: i64,
    value: i64,
}

export class RwTable {
    lock: LoomRwLock,
    entries: []RwTableEntry,
    fn new(exec: &mut Execution): RwTable;
    fn deinit(_: auto);
    fn insert(_: auto, exec: &mut Execution, key: i64, value: i64): bool;
    fn get(exec: &mut Execution, key: i64): i64?;
    fn len(exec: &mut Execution): usize;
}

export class SpinLock {
    locked: AtomicBool,
    value: i64,
    contention_spins: usize,
    fn new(exec: &mut Execution, value: i64): SpinLock;
    fn tryLock(_: auto, exec: &mut Execution): bool;
    fn unlock(_: auto, exec: &mut Execution);
    fn isLocked(exec: &mut Execution): bool;
}

export class Semaphore {
    permits: AtomicUsize,
    max_permits: usize,
    notify: Notify,
    acquired_total: usize,
    released_total: usize,
    fn new(exec: &mut Execution, initial_permits: usize): Semaphore;
    fn availablePermits(exec: &mut Execution): usize;
    fn tryAcquire(_: auto, exec: &mut Execution, n: usize): bool;
    fn release(_: auto, exec: &mut Execution, n: usize);
    fn waitForPermit(_: auto, exec: &mut Execution): bool;
}

export class CountDownLatch {
    remaining: AtomicUsize,
    notify: Notify,
    fn new(exec: &mut Execution, count: usize): CountDownLatch;
    fn countDown(_: auto, exec: &mut Execution): usize;
    fn isZero(exec: &mut Execution): bool;
    fn wait(_: auto, exec: &mut Execution): bool;
}

export class SeqLock {
    seq: AtomicUsize,
    data_a: i64,
    data_b: i64,
    read_retries: usize,
    fn new(exec: &mut Execution, a: i64, b: i64): SeqLock;
    fn write(_: auto, exec: &mut Execution, a: i64, b: i64);
    fn tryRead(_: auto, exec: &mut Execution, out_a: &mut i64, out_b: &mut i64): bool;
    fn sequence(exec: &mut Execution): usize;
}

export class TicketLock {
    next_ticket: AtomicUsize,
    now_serving: AtomicUsize,
    value: i64,
    fn new(exec: &mut Execution, value: i64): TicketLock;
    fn takeTicket(exec: &mut Execution): usize;
    fn isMyTurn(exec: &mut Execution, ticket: usize): bool;
    fn unlock(exec: &mut Execution);
    fn waitersCount(exec: &mut Execution): usize;
}

export class EpochTracker {
    global_epoch: AtomicUsize,
    thread_epochs: [5]usize,
    pinned: [5]bool,
    fn new(exec: &mut Execution): EpochTracker;
    fn pin(_: auto, exec: &mut Execution): usize;
    fn unpin(_: auto, exec: &mut Execution);
    fn tryAdvance(_: auto, exec: &mut Execution): bool;
    fn currentEpoch(exec: &mut Execution): usize;
}

export enum TraceEventKind {
    ThreadSpawn,
    ThreadSwitch,
    ThreadPark,
    ThreadUnpark,
    ThreadExit,
    AtomicLoad,
    AtomicStore,
    AtomicRmw,
    Fence,
    MutexLock,
    MutexUnlock,
    RwRead,
    RwWrite,
    CellRead,
    CellWrite,
    DataRace,
    Deadlock,
    Leak
}

export fn traceEventLabel(kind: TraceEventKind): string;
export fn orderingName(order: Ordering): string;
export class TraceRecord {
    step: usize,
    tid: usize,
    kind: TraceEventKind,
    object_index: usize,
    value: u64,
    causality: VersionVec,
    location: Location,
}

export class ExecutionLog {
    records: []TraceRecord,
    enabled: bool,
    max_records: usize,
    fn new(enabled: bool, max_records: usize): ExecutionLog;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn record(_: auto, tid: usize, kind: TraceEventKind, object_index: usize, value: u64, causality: VersionVec, loc: Location);
    fn countByKind(kind: TraceEventKind): usize;
    fn countByThread(tid: usize): usize;
    fn hasErrors(): bool;
    fn len(): usize;
    fn formatSummary(): []u8;
}

export class RunMetrics {
    total_permutations: usize,
    total_branches: usize,
    max_depth_seen: usize,
    total_atomic_ops: usize,
    total_lock_ops: usize,
    total_races: usize,
    total_deadlocks: usize,
    total_leaks: usize,
    fn zero(): RunMetrics;
    fn recordPermutation(_: auto, depth: usize, atomic_ops: usize, lock_ops: usize, race: bool, deadlock: bool, leak: bool);
    fn averageDepth(): usize;
    fn isAllClean(): bool;
}

export class LitmusBucket {
    r0: usize,
    r1: usize,
    count: usize,
}

export class LitmusHistogram {
    buckets: []LitmusBucket,
    total_runs: usize,
    fn new(): LitmusHistogram;
    fn deinit(_: auto);
    fn record(_: auto, r0: usize, r1: usize);
    fn countOf(r0: usize, r1: usize): usize;
    fn observed(r0: usize, r1: usize): bool;
    fn distinctOutcomes(): usize;
}

export fn runMessagePassingLitmus(store_order: Ordering, load_order: Ordering): ModelReport;
export fn runStoreBufferingLitmus(order: Ordering): LitmusHistogram;
export fn runLockOrderDeadlockLitmus(): ModelReport;
export enum OneshotState {
    Empty,
    Sent,
    Received,
    Closed
}

export class OneshotChannel {
    state: AtomicUsize,
    value: i64,
    notify: Notify,
    fn new(exec: &mut Execution): OneshotChannel;
    fn currentState(exec: &mut Execution): OneshotState;
    fn sendValue(_: auto, exec: &mut Execution, val: i64): bool;
    fn tryRecv(_: auto, exec: &mut Execution): i64?;
    fn close(_: auto, exec: &mut Execution);
    fn isClosed(exec: &mut Execution): bool;
}

export class WatchChannel {
    version: AtomicUsize,
    value: i64,
    closed: AtomicBool,
    lock: LoomMutex,
    notify: Notify,
    fn new(exec: &mut Execution, initial: i64): WatchChannel;
    fn sendValue(_: auto, exec: &mut Execution, new_val: i64): bool;
    fn borrow(exec: &mut Execution): i64;
    fn currentVersion(exec: &mut Execution): usize;
    fn close(_: auto, exec: &mut Execution);
    fn isClosed(exec: &mut Execution): bool;
}

export class WatchCursor {
    seen_version: usize,
    fn new(initial_version: usize): WatchCursor;
    fn hasChanged(exec: &mut Execution, ch: WatchChannel): bool;
    fn markAndRead(_: auto, exec: &mut Execution, ch: WatchChannel): i64;
}

export class BroadcastRing {
    buffer: []i64,
    capacity: usize,
    tail_seq: AtomicUsize,
    lock: LoomMutex,
    closed: AtomicBool,
    fn new(exec: &mut Execution, capacity: usize): BroadcastRing;
    fn deinit(_: auto);
    fn publish(_: auto, exec: &mut Execution, value: i64): usize?;
    fn latestSeq(exec: &mut Execution): usize;
    fn close(_: auto, exec: &mut Execution);
}

export enum BroadcastRecvKind {
    Value,
    Empty,
    Lagged,
    Closed
}

export class BroadcastRecvResult {
    kind: BroadcastRecvKind,
    value: i64,
    skipped: usize,
}

export class BroadcastSub {
    next_seq: usize,
    fn new(start_seq: usize): BroadcastSub;
    fn tryRecv(_: auto, exec: &mut Execution, ring: BroadcastRing): BroadcastRecvResult;
}

export class WeakRef {
    object_id: ObjectId,
    value: i64,
    alive: bool,
    fn downgrade(exec: &mut Execution, arc: Arc): WeakRef;
    fn upgrade(exec: &mut Execution): Arc?;
    fn cloneWeak(exec: &mut Execution): WeakRef;
    fn dropWeak(_: auto, exec: &mut Execution);
    fn strongCount(exec: Execution): usize;
    fn weakCount(exec: Execution): usize;
}

export class AtomicArcSlot {
    current_index: AtomicUsize,
    swap_count: usize,
    fn new(exec: &mut Execution, initial: Arc): AtomicArcSlot;
    fn loadIndex(exec: &mut Execution): usize;
    fn swapArc(_: auto, exec: &mut Execution, next: Arc): usize;
    fn compareSwapArc(_: auto, exec: &mut Execution, expected_idx: usize, next: Arc): bool;
}

export class RefAuditEntry {
    object_index: usize,
    tid: usize,
    delta: i32,
    is_weak: bool,
    resulting_count: usize,
}

export class RefCountAuditor {
    entries: []RefAuditEntry,
    underflow_count: usize,
    fn new(): RefCountAuditor;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn recordStrongInc(_: auto, obj_idx: usize, tid: usize, new_cnt: usize);
    fn recordStrongDec(_: auto, obj_idx: usize, tid: usize, new_cnt: usize);
    fn recordWeakInc(_: auto, obj_idx: usize, tid: usize, new_cnt: usize);
    fn recordWeakDec(_: auto, obj_idx: usize, tid: usize, new_cnt: usize);
    fn countLeakedArcs(exec: Execution): usize;
    fn len(): usize;
}

export enum PreemptionPolicy {
    Unbounded,
    Bounded,
    CooperativeOnly
}

export class PreemptionBudget {
    policy: PreemptionPolicy,
    max_preemptions: usize,
    used_preemptions: usize,
    pruned_branches: usize,
    total_switches: usize,
    fn unbounded(): PreemptionBudget;
    fn bounded(max_preemptions: usize): PreemptionBudget;
    fn cooperativeOnly(): PreemptionBudget;
    fn canPreempt(): bool;
    fn consumePreemption(_: auto): bool;
    fn recordVoluntarySwitch(_: auto);
    fn resetForIteration(_: auto);
    fn remaining(): usize;
}

export class FairnessMonitor {
    consecutive_yields: [5]usize,
    total_steps: [5]usize,
    max_consecutive_yields: usize,
    livelock_detected: bool,
    starved_tid: usize?,
    fn new(max_consecutive_yields: usize): FairnessMonitor;
    fn reset(_: auto);
    fn recordProgress(_: auto, tid: usize);
    fn recordYield(_: auto, tid: usize): bool;
    fn stepsFor(tid: usize): usize;
    fn isFair(): bool;
}

export class ScheduleRng {
    state: u64,
    fn seeded(seed: u64): ScheduleRng;
    fn nextU64(_: auto): u64;
    fn chooseIndex(_: auto, upper_bound: usize): usize;
}

export class ReentrantMutex {
    inner: LoomMutex,
    owner_tid: usize?,
    recursion_depth: usize,
    value: i64,
    fn new(exec: &mut Execution, value: i64): ReentrantMutex;
    fn tryLock(_: auto, exec: &mut Execution): bool;
    fn unlock(_: auto, exec: &mut Execution): bool;
    fn depth(): usize;
}

export class OnceLock {
    state: AtomicUsize,
    value: i64,
    fn new(exec: &mut Execution): OnceLock;
    fn isInitialized(exec: &mut Execution): bool;
    fn get(exec: &mut Execution): i64?;
    fn set(_: auto, exec: &mut Execution, val: i64): bool;
    fn getOrInit(_: auto, exec: &mut Execution, val: i64): i64;
    fn take(_: auto, exec: &mut Execution): i64?;
}

export class ParkWaiter {
    key: usize,
    tid: usize,
    token: usize,
}

export class ParkingLot {
    waiters: []ParkWaiter,
    park_count: usize,
    unpark_count: usize,
    fn new(): ParkingLot;
    fn deinit(_: auto);
    fn park(_: auto, exec: &mut Execution, key: usize, token: usize);
    fn unparkOne(_: auto, exec: &mut Execution, key: usize): bool;
    fn unparkAll(_: auto, exec: &mut Execution, key: usize): usize;
    fn waitingCount(key: usize): usize;
}

export enum StealKind {
    Empty,
    Success,
    Retry
}

export class StealOutcome {
    kind: StealKind,
    value: i64,
    fn empty(): StealOutcome;
    fn success(val: i64): StealOutcome;
    fn retry(): StealOutcome;
}

export class ChaseLevDeque {
    buffer: []i64,
    capacity: usize,
    top: AtomicUsize,
    bottom: AtomicUsize,
    push_ops: usize,
    pop_ops: usize,
    steal_ops: usize,
    fn new(exec: &mut Execution, capacity: usize): ChaseLevDeque;
    fn deinit(_: auto);
    fn push(_: auto, exec: &mut Execution, task: i64): bool;
    fn pop(_: auto, exec: &mut Execution): i64?;
    fn steal(_: auto, exec: &mut Execution): StealOutcome;
    fn len(exec: &mut Execution): usize;
    fn isEmpty(exec: &mut Execution): bool;
}

export class WorkStealingAudit {
    pushed_sum: i64,
    executed_sum: i64,
    pushed_count: usize,
    executed_count: usize,
    fn new(): WorkStealingAudit;
    fn recordPush(_: auto, task_id: i64);
    fn recordExec(_: auto, task_id: i64);
    fn isConserved(): bool;
}

export class PhasedBarrier {
    parties: usize,
    arrived: usize,
    phase: usize,
    waiters: []usize,
    fn new(parties: usize): PhasedBarrier;
    fn deinit(_: auto);
    fn arriveAndWait(_: auto, exec: &mut Execution): bool;
    fn currentPhase(): usize;
    fn waitingCount(): usize;
}

export class Exchanger {
    state: AtomicUsize,
    first_val: i64,
    second_val: i64,
    notify: Notify,
    exchange_count: usize,
    fn new(exec: &mut Execution): Exchanger;
    fn tryExchange(_: auto, exec: &mut Execution, val: i64): i64?;
    fn takePartnerValue(_: auto, exec: &mut Execution): i64?;
}

