// Source: crates.io/pprof@0.15.0 (https://github.com/tikv/pprof-rs, Apache-2.0) | Upstream LOC: 2432 -> CP LOC: 2198 (90.4%)
// Pure CP port of crates.io/pprof — CPU profiler with set-associative Collector, PerfMap, Flamegraph, and pprof protobuf export reusing packages/pprof-format.

pub import {
    PprofErr,
    ErrorKind,
    PprofError,
} from "./error.cp";

pub import {
    MAX_DEPTH,
    MAX_THREAD_NAME,
    Symbol,
    RawFrame,
    UnresolvedFrames,
    Frames,
    fnvMixBytes,
    fnvMixU64,
} from "./frames.cp";

pub import {
    MemoryRange,
    AddressValidator,
    validateAddr,
} from "./addr_validate.cp";

pub import {
    PerfMapEntry,
    PerfMap,
} from "./perfmap.cp";

pub import {
    DEFAULT_BUCKETS,
    BUCKETS_ASSOCIATIVITY,
    Entry,
    Bucket,
    HashCounter,
    SpillBuffer,
    Collector,
} from "./collector.cp";

pub import {
    MAX_FREQUENCY_HZ,
    DEFAULT_FREQUENCY_HZ,
    Timeval,
    Itimerval,
    ReportTiming,
    Timer,
} from "./timer.cp";

pub import {
    UnwindMethod,
    UnwindConfig,
    SymbolRange,
    SymbolResolver,
    FramePointerUnwinder,
} from "./backtrace.cp";

pub import {
    ResolvedSample,
    FunctionStat,
    FlamegraphOptions,
    UnresolvedReport,
    ReportBuilder,
    Report,
} from "./report.cp";

pub import {
    ProfilerGuardBuilder,
    ProfilerGuard,
    CriterionOutput,
    PProfProfiler,
} from "./profiler.cp";

pub import {
    SharedObject,
    SharedObjectMap,
    mergeReports,
    filterReportByThread,
    filterReportByFunction,
    DiffEntry,
    diffReportsAlloc,
} from "./shlib.cp";
