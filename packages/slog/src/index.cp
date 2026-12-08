// Source: crates.io/slog@2.8.2 (https://github.com/slog-rs/slog, MPL-2.0 OR MIT OR Apache-2.0) | Upstream LOC: 4592 -> CP LOC: 3779 (82.3%)
// Structured, extensible, composable logging framework (port of crates.io/slog).

export {
    LOG_LEVEL_NAMES,
    LOG_LEVEL_SHORT_NAMES,
    Level,
    FilterLevel,
    staticMaxLevel,
    SlogError,
    FlushErrorKind,
    FlushError,
    DuplicateDrainFlushError,
    MutexDrainErrorKind,
    MutexDrainError,
} from "./level.cp";

export {
    Key,
    BytesKind,
    LogValueTag,
    LogValue,
    appendJsonEscapedString,
} from "./key.cp";

export {
    SingleKV,
    BorrowedKV,
    OwnedKV,
    OwnedKVList,
    LazyValueFn,
    FnValue,
    ErrorValue,
} from "./kv.cp";

export {
    RecordLocation,
    RecordStatic,
    Record,
} from "./record.cp";

export {
    TextSerializer,
    JsonSerializer,
    CountingSerializer,
    CollectedField,
    CollectingSerializer,
} from "./serializer.cp";

export {
    DrainFormat,
    DrainLogFn,
    DrainEnabledFn,
    DrainFlushFn,
    Drain,
    Discard,
    BufferDrain,
    CapturedRecord,
    MemoryDrain,
    FdDrain,
    LevelFilter,
    RecordPredicateFn,
    Filter,
    Duplicate,
    Fuse,
    IgnoreResult,
    MutexDrain,
} from "./drain.cp";

export {
    Logger,
} from "./logger.cp";

export {
    MapErrorFn,
    MapError,
    RuntimeLevelFilter,
    SamplingDrain,
    TagFilterDrain,
    RingBufferDrain,
    FanoutDrain,
} from "./combinators.cp";

export {
    PushFnValueSerializer,
    PushValueCallback,
    PushFnValue,
    ANSI_RESET,
    ANSI_BOLD_RED,
    ANSI_RED,
    ANSI_YELLOW,
    ANSI_GREEN,
    ANSI_CYAN,
    ANSI_DIM,
    levelAnsiColor,
    formatCompact,
    formatJsonPretty,
    ModuleRule,
    EnvFilterSpec,
    ModuleLevelFilter,
} from "./formatters.cp";

export {
    LogStats,
    StatsDrain,
    kvStr,
    kvInt,
    kvUint,
    kvFloat,
    kvBool,
    kvErr,
    kvBytes,
    discardLogger,
} from "./prelude.cp";
