// Source: crates.io/fern@0.7.1 (https://github.com/daboross/fern, MIT) | Upstream LOC: 3632 -> CP LOC: 2995 (82.5%)
//
// Simple, efficient, composable logging for CP.
// Ported from Rust `fern` v0.7.1:
// - `src/lib.rs`      -> `index.cp` + `log_types.cp`
// - `src/builders.rs` -> `builders.cp`
// - `src/log_impl.rs` -> `log_impl.cp`
// - `src/colors.rs`   -> `colors.cp`
// - `src/errors.rs`   -> `errors.cp`
// - `src/syslog.rs`   -> `syslog.cp`
// - `src/meta.rs`     -> meta-logging guidance documented below
//
// ============================================================================
// Architecture Overview
// ============================================================================
//
// `fern` models logging as a directed acyclic graph (DAG) of `Dispatch` nodes
// and `Output` sinks:
//
// 1. **Level Filtering (`Dispatch.level`, `Dispatch.levelFor`)**:
//    Each `Dispatch` holds a `default_level` and optional per-module overrides
//    stored in a `LevelConfiguration` (linear slice for <= 15 overrides, hash
//    map for > 15 overrides). Module lookup performs exact match followed by
//    reverse `"::"` prefix walk (e.g. `"hyper::http::h1"` -> `"hyper::http"`
//    -> `"hyper"`), falling back to `default_level`.
//
// 2. **Metadata Predicates (`Dispatch.filter`, `filterFn`, `filterCtx`)**:
//    Arbitrary predicates inspect `Metadata` (`level` and `target`) before any
//    formatting work runs.
//
// 3. **Zero-Copy Formatting Callbacks (`Dispatch.format`, `FormatCallback`)**:
//    Formatters receive `(*FormatCallback, message, record)` and invoke
//    `out.finish(formatted)` (or `out.finishFmt(alloc, fmt, args)`) to forward
//    the formatted message down to all chained child outputs without forcing
//    heap allocation when stack formatting suffices.
//
// 4. **Composable Fan-Out & Diamond DAGs (`chain`, `chainDispatch`, `SharedDispatch`)**:
//    A parent `Dispatch` can fan out to multiple child `Dispatch`es (each with
//    its own level, filters, and formatter) and leaf `Output` sinks (stdout,
//    stderr, file, buffer, channel, callback, syslog RFC 3164/5424, date-based
//    rotating file, panic, or null). `SharedDispatch` provides refcounted
//    sharing across multiple branches.
//
// 5. **Colored Levels (`ColoredLevelConfig`, `WithFgColor`, `Color`)**:
//    Provides allocation-free ANSI SGR coloring (`\x1B[<code>m<LEVEL>\x1B[0m`)
//    with sensible defaults (`ERROR`=red, `WARN`=yellow, `INFO`/`DEBUG`/`TRACE`=white).
//
// 6. **Meta-Logging Safety Note (from upstream `src/meta.rs`)**:
//    When formatting complex objects whose formatting routine might itself
//    invoke global logging, pre-format the message into an owned buffer before
//    calling `out.finish(...)` so formatting completes prior to acquiring any
//    backend output sink.

export {
    Level,
    LevelFilter,
    Metadata,
    Record,
    SetLoggerError,
    LogVTable,
    setGlobalLogger,
    resetGlobalLogger,
    maxLevel,
    setMaxLevel,
    hasGlobalLogger,
    globalEnabled,
    logGlobal,
    flushGlobal,
} from "./log_types";

export {
    FernError,
    InitErrorKind,
    InitError,
} from "./errors";

export {
    Color,
    ANSI_ESC_PREFIX,
    ANSI_RESET,
    WithFgColor,
    ColoredLevelConfig,
    stripAnsiSgr,
} from "./colors";

export {
    SyslogFacility,
    SyslogSeverity,
    SyslogFormat,
    Formatter3164,
    Formatter5424,
    SyslogEmitFn,
    SyslogOutput,
    computePriority,
} from "./syslog";

export {
    ConfiguredTimezone,
    DateTimeParts,
    DateBasedConfig,
    DateBasedState,
    DateBased,
    currentEpochSeconds,
    formatDatePattern,
} from "./date_based";

export {
    LEVEL_MAP_THRESHOLD,
    ModuleLevelEntry,
    LevelConfiguration,
    FormatCallback,
    PlainFormatterFn,
    CtxFormatterFn,
    Formatter,
    PlainFilterFn,
    CtxFilterFn,
    Filter,
    StdoutOutput,
    StderrOutput,
    FileOutput,
    BufferOutput,
    ChannelOutput,
    LogCallbackFn,
    CallbackOutput,
    PanicOutput,
    NullOutput,
    SharedRuntimeDispatch,
    RuntimeOutput,
    RuntimeDispatch,
} from "./log_impl";

export {
    Panic,
    CompiledLogger,
    SharedDispatch,
    Output,
    Dispatch,
    logFile,
} from "./builders";
