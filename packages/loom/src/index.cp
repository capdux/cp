// Source: crates.io/loom@0.7.3 (https://github.com/tokio-rs/loom, MIT) | Upstream LOC: 8710 -> CP LOC: 7025 (80.7%)
//
// Pure-CP port of `loom` (crates.io/loom@0.7.3):
// Permutation testing and C11 memory-model concurrency checker featuring CDSChecker
// exploration paths, DPOR vector clocks, atomic modification-order histories,
// LoomMutex/LoomRwLock/Condvar/Notify/Arc/Weak/Barrier/MPSC/Once/Semaphore/ChaseLev primitives,
// UnsafeCell data-race detection, allocation leak tracking, coherence checking, and ModelBuilder.

export {
    MAX_THREADS,
    MAX_ATOMIC_HISTORY,
    VersionVec,
    Location,
    Access,
    Synchronize,
} from "./rt_vv.cp";

export {
    PathThreadState,
    BranchKind,
    ScheduleBranch,
    LoadBranch,
    SpuriousBranch,
    PathNode,
    Path,
} from "./rt_path.cp";

export {
    RtThreadId,
    RtThreadState,
    AccessError,
    ThreadLocalSlot,
    RtThread,
    ThreadSet,
} from "./rt_thread.cp";

export {
    Ordering,
    hasAcquireSemantics,
    hasReleaseSemantics,
    isSeqCst,
    AtomicStore,
    CasResult,
    RtAtomic,
    rtFence,
} from "./rt_atomic.cp";

export {
    RtMutex,
    RwLockState,
    RtRwLock,
    RtCondvar,
    RtNotify,
    RtArc,
    ChannelMsg,
    RtChannel,
} from "./rt_sync_primitives.cp";

export {
    DataRaceReport,
    RtCell,
    AllocationRecord,
    AllocTracker,
    StaticSlot,
    LazyStaticSet,
} from "./rt_cell_alloc.cp";

export {
    ObjectId,
    ObjectStore,
    Execution,
} from "./rt_execution.cp";

export {
    spinLoopHint,
    fence,
    AtomicBool,
    AtomicUsize,
    AtomicU32,
    AtomicU64,
    AtomicU8,
    AtomicU16,
    AtomicI64,
    AtomicPtr,
} from "./sync_atomic.cp";

export {
    AtomicIsize,
    AtomicI32,
    AtomicI16,
    AtomicI8,
} from "./sync_atomic_signed.cp";

export {
    LoomMutex,
    LoomRwLock,
    WaitTimeoutResult,
    Condvar,
    Notify,
    Arc,
    Barrier,
    ChannelSender,
    ChannelReceiver,
    ChannelPair,
    mpscChannel,
} from "./sync_locks.cp";

export {
    DEFAULT_MAX_THREADS,
    DEFAULT_MAX_BRANCHES,
    UnsafeCell,
    Cell,
    AtomicWaker,
    Track,
    LazyStatic,
    hintSpinLoop,
    ModelBuilder,
    ModelReport,
} from "./cell_future_model.cp";

export {
    DporOpKind,
    dporOpIsWrite,
    DporEvent,
    ConflictPair,
    SleepSet,
    BacktrackSet,
    DporTrace,
} from "./rt_dpor.cp";

export {
    CheckpointStep,
    Checkpoint,
} from "./rt_checkpoint.cp";

export {
    TaskQuantumResult,
    ScheduleLogEntry,
    SimulatedTask,
    CooperativeScheduler,
} from "./rt_scheduler.cp";

export {
    PollStatus,
    TaskWaker,
    YieldNowFuture,
    WaitThresholdFuture,
    JoinTwoState,
    SelectTwoState,
    BlockOnExecutor,
} from "./rt_futures.cp";

export {
    ThreadHandle,
    JoinHandle,
    ThreadBuilder,
    LocalKey,
    threadPark,
    threadYieldNow,
    threadSpawn,
    ThreadScope,
} from "./thread_api.cp";

export {
    CoherenceAxiom,
    AxiomViolation,
    CoherenceEvent,
    CoherenceChecker,
} from "./rt_memory_model.cp";

export {
    OnceState,
    Once,
    TreiberNode,
    TreiberStack,
    BoundedRingQueue,
    RwTableEntry,
    RwTable,
    SpinLock,
} from "./sync_collections.cp";

export {
    Semaphore,
    CountDownLatch,
    SeqLock,
    TicketLock,
    EpochTracker,
} from "./sync_semaphore.cp";

export {
    TraceEventKind,
    traceEventLabel,
    orderingName,
    TraceRecord,
    ExecutionLog,
    RunMetrics,
} from "./rt_diagnostics.cp";

export {
    LitmusBucket,
    LitmusHistogram,
    runMessagePassingLitmus,
    runStoreBufferingLitmus,
    runLockOrderDeadlockLitmus,
} from "./rt_litmus.cp";

export {
    OneshotState,
    OneshotChannel,
    WatchChannel,
    WatchCursor,
    BroadcastRing,
    BroadcastRecvKind,
    BroadcastRecvResult,
    BroadcastSub,
} from "./sync_oneshot_watch.cp";

export {
    WeakRef,
    AtomicArcSlot,
    RefAuditEntry,
    RefCountAuditor,
} from "./rt_arc_weak.cp";

export {
    PreemptionPolicy,
    PreemptionBudget,
    FairnessMonitor,
    ScheduleRng,
} from "./rt_preemption.cp";

export {
    ReentrantMutex,
    OnceLock,
    ParkWaiter,
    ParkingLot,
} from "./sync_parking_lot.cp";

export {
    StealKind,
    StealOutcome,
    ChaseLevDeque,
    WorkStealingAudit,
} from "./rt_work_stealing.cp";

export {
    PhasedBarrier,
    Exchanger,
} from "./rt_barrier_phase.cp";
