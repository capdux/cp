// Source: cp/lib/time/index.cp (Unified Public Exports for cap:time)
// lib/time/index.cp
// Industrial-grade pure CP time, RFC 3339/ISO 8601, POSIX Cron scheduler & rate limiting suite

export {
    TimeUnit,
    Duration,
    WallClock,
} from "./clock.cp";

export {
    CivilDateTime,
    Iso8601,
    IsoDuration,
} from "./iso8601.cp";

export {
    CronExpr,
} from "./cron.cp";

export {
    TokenBucket,
    SlidingWindowLimiter,
    ExponentialBackoff,
} from "./ratelimit.cp";

export * from "./duration.cp";
export * from "./rfc3339.cp";

export {
    TzError,
    DstRule,
    LocalDateTime,
    Timezone,
    isValidDateTime,
    daysFromCivil,
    weekdayFromDays,
} from "./tz.cp";

export {
    HLC_MAX_PHYSICAL_MS,
    HLC_MAX_LOGICAL,
    HLC_DEFAULT_MAX_DRIFT_MS,
    HLC_STR_LEN,
    HlcTimestamp,
    HlcClock,
    formatHlc,
    parseHlc,
} from "./hlc.cp";

export {
    PTP_ETHERTYPE,
    PTP_UDP_EVENT_PORT,
    PTP_UDP_GENERAL_PORT,
    PTP_V2,
    PTP_HEADER_SIZE,
    PTP_TIMESTAMP_SIZE,
    PTP_ANNOUNCE_BODY_SIZE,
    PTP_DELAY_RESP_BODY_SIZE,
    MSG_SYNC,
    MSG_DELAY_REQ,
    MSG_PDELAY_REQ,
    MSG_PDELAY_RESP,
    MSG_FOLLOW_UP,
    MSG_DELAY_RESP,
    MSG_PDELAY_RESP_FOLLOW_UP,
    MSG_ANNOUNCE,
    MSG_SIGNALING,
    MSG_MANAGEMENT,
    FLAG_ALTERNATE_MASTER,
    FLAG_TWO_STEP,
    FLAG_UNICAST,
    FLAG_LEAP61,
    FLAG_LEAP59,
    FLAG_UTC_OFFSET_VALID,
    FLAG_PTP_TIMESCALE,
    FLAG_TIME_TRACEABLE,
    FLAG_FREQ_TRACEABLE,
    PtpTimestamp,
    PtpPortIdentity,
    PtpHeader,
    PtpPacket,
    PtpAnnounceBody,
    PtpDelayRespBody,
    isPtp,
    parsePtp,
    parsePtpTimestamp,
    parsePtpAnnounce,
    parsePtpDelayResp,
    encodePtpHeader,
} from "./ptp.cp";

export {
    SupervisorError,
    RestartStrategy,
    ChildRestartPolicy,
    ExitReason,
    ChildState,
    SupervisionDecisionKind,
    ChildSpec,
    SupervisorConfig,
    SupervisionDecision,
    SupervisorTree,
} from "./supervisor.cp";

export {
    BackoffKind,
    BackoffPolicy,
    Bulkhead,
    RetryBudget,
} from "./supervisorResilience.cp";

export {
    PQueueError,
    PriorityItem,
    TopKEntry,
    IndexedMinHeap,
    BoundedTopK,
    StreamingMedian,
} from "./pqueue.cp";

export {
    PoolError,
    BorrowOrder,
    PoolConfig,
    CreateFn,
    DestroyFn,
    ValidateFn,
    PooledHandle,
    PoolStats,
    ResourcePool,
} from "./pool.cp";

export {
    TimeSeriesError,
    AggOp,
    DataPoint,
    AnomalyPoint,
    SeriesSummary,
    TimeSeries,
} from "./timeseries.cp";

export {
    PromError,
    MetricType,
    LabelPair,
    ParsedSample,
    PromRegistry,
    parseExposition,
    freeParsedSamples,
} from "./prometheus.cp";

export * from "./promql.cp";

export {
    IntervalError,
    Interval,
    IntervalSet,
    IntervalEntry,
    IntervalTree,
} from "./interval.cp";

export {
    TweenError,
    EaseKind,
    Easing,
    Tween,
    Keyframe,
    KeyframeTrack,
    SpringDamper,
} from "./tween.cp";

export {
    HealthError,
    ProbeKind,
    HealthStatus,
    CheckOutcome,
    ProbeReport,
    CheckFn,
    ShutdownHookFn,
    HealthRegistry,
    ShutdownCoordinator,
} from "./health.cp";

export * from "./uuidV7.cp";

export {
    QueueError,
    JobPriority,
    JobState,
    RetryPolicy,
    Job,
} from "./job.cp";

export {
    QueueStats,
    JobQueue,
} from "./jobSched.cp";

export {
    VcdTimeUnit,
    VcdVarType,
    VcdEventKind,
    VcdTimescale,
    VcdVarDef,
    VcdHeader,
    VcdEvent,
    parseVcdTimescale,
    parseVcdHeader,
    VcdVarIter,
    VcdValueIter,
} from "./vcd.cp";

export {
    ScheduleKind,
    ScheduleState,
    ScheduledTaskSlot,
    SchedulerStats,
    RecurringScheduler,
} from "./recurring.cp";

export {
    GcraConfig,
    GcraDecision,
    GcraTenantSlot,
    GcraStats,
    GcraLimiter,
} from "./gcra.cp";

export {
    TW_SLOTS_PER_LEVEL,
    TW_LEVELS,
    TW_MAX_TIMERS,
    TW_INVALID_IDX,
    TimerHandle,
    WheelTimerEntry,
    TimingWheelStats,
    HierarchicalTimingWheel,
} from "./timingWheel.cp";

export {
    RRULE_MAX_ITER_STEPS,
    RRuleFreq,
    RRuleWeekday,
    RRuleDateTime,
    RRule,
    isLeapYear,
    daysInMonth,
    rruleDateTimeToUnix,
    rruleUnixToDateTime,
    rruleWeekdayOfUnix,
    parseRRuleUtcTimestamp,
    parseRRule,
    formatRRule,
    rruleNextOccurrence,
    rruleExpandOccurrences,
} from "./rrule.cp";

export {
    LEASE_LOCK_MAX_LOCKS,
    LeaseAcquireStatus,
    LeaseOpStatus,
    FencingCheckStatus,
    LeaseSlot,
    LeaseAcquireResult,
    LeaseView,
    LeaseSweepResult,
    LeaseManagerStats,
    LeaseLockManager,
} from "./leaseLock.cp";

export {
    TIMELIKE_NS_PER_S,
    TIMELIKE_NS_PER_MS,
    TIMELIKE_MS_PER_S,
    UTIME_NOW_LINUX,
    UTIME_OMIT_LINUX,
    TimeLikeError,
    TimeLikeSpec,
} from "./timeLike.cp";

export {
    RATE_WINDOW_MAX_KEYS,
    RateWindowConfig,
    RateWindowDecision,
    RateWindowSlot,
    RateWindowStats,
    RateWindowLimiter,
} from "./rateWindow.cp";

export {
    WATCHDOG_MAX_NODES,
    WATCHDOG_SAMPLE_WINDOW,
    WatchdogMode,
    WatchdogState,
    WatchdogEventKind,
    WatchdogNodeConfig,
    WatchdogNodeState,
    WatchdogTransitionEvent,
    WatchdogStats,
    computePhiAccrual,
    HeartbeatWatchdog,
} from "./watchdog.cp";

export {
    DEADLINE_MAX_NODES,
    DEADLINE_NO_NODE,
    DEADLINE_TAG_MAX_LEN,
    GRPC_TIMEOUT_MAX_DIGITS,
    DeadlineStatus,
    DeadlineUnit,
    RequestDeadline,
    DeadlineNode,
    DeadlineTreeStats,
    formatDeadlineStatus,
    formatDeadlineUnit,
    parseGrpcTimeoutHeader,
    formatGrpcTimeoutHeader,
    DeadlineTree,
} from "./deadlines.cp";

export {
    EVENT_LOOP_DELAY_DEFAULT_RESOLUTION_MS,
    EVENT_LOOP_DELAY_NS_PER_MS,
    EVENT_LOOP_DELAY_MAX_RECORDABLE_NS,
    EVENT_LOOP_DELAY_HIST_BUCKETS,
    EventLoopDelayError,
    EventLoopDelaySample,
    EventLoopDelayStats,
    EventLoopDelayMonitor,
} from "./eventLoopDelay.cp";

// --- Human-Readable Duration Parser & Formatter (npm `ms` + Rust `humantime` parity) ---
export {
    MsError,
    NS_PER_US,
    NS_PER_MS,
    NS_PER_SEC,
    NS_PER_MIN,
    NS_PER_HOUR,
    NS_PER_DAY,
    NS_PER_WEEK,
    MS_PER_SEC,
    MS_PER_MIN,
    MS_PER_HOUR,
    MS_PER_DAY,
    MS_PER_WEEK,
    MS_PER_YEAR,
    parseMs,
    parseDurationNs,
    formatShort,
    formatLong,
    formatDurationNs,
} from "./human.cp";

// --- Deterministic Fake Clock & Virtual Timer Scheduler (absorbed from Playwright Clock) ---
export {
    FakeClockError,
    FakeClockMode,
    MAX_FAKE_TIMERS,
    FakeTimerEntry,
    FakeClock,
} from "./fakeClock.cp";
