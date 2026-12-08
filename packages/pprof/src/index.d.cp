// Type definitions for CP

import { PprofErr, ErrorKind, PprofError } from "./error.cp";
import { MAX_DEPTH, MAX_THREAD_NAME, Symbol, RawFrame, UnresolvedFrames, Frames, fnvMixBytes, fnvMixU64 } from "./frames.cp";
import { MemoryRange, AddressValidator, validateAddr } from "./addr_validate.cp";
import { PerfMapEntry, PerfMap } from "./perfmap.cp";
import { DEFAULT_BUCKETS, BUCKETS_ASSOCIATIVITY, Entry, Bucket, HashCounter, SpillBuffer, Collector } from "./collector.cp";
import { MAX_FREQUENCY_HZ, DEFAULT_FREQUENCY_HZ, Timeval, Itimerval, ReportTiming, Timer } from "./timer.cp";
import { UnwindMethod, UnwindConfig, SymbolRange, SymbolResolver, FramePointerUnwinder } from "./backtrace.cp";
import { ResolvedSample, FunctionStat, FlamegraphOptions, UnresolvedReport, ReportBuilder, Report } from "./report.cp";
import { ProfilerGuardBuilder, ProfilerGuard, CriterionOutput, PProfProfiler } from "./profiler.cp";
import { SharedObject, SharedObjectMap, mergeReports, filterReportByThread, filterReportByFunction, DiffEntry, diffReportsAlloc } from "./shlib.cp";
