// Source: crates.io/gix-trace@0.3.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2972 -> CP LOC: 2548 (85.7%)
// Lightweight tracing spans, coarse/detail levels, CPU/wall timing, and forest pretty-printer for gitoxide.

import { Level, EventLevel, Span, DisabledSpan, ScopeGuard, EventRecord, MAX_LEVEL } from "./level.cp";
import { Field, FieldValue, FieldValueKind, FieldSet, MAX_INLINE_FIELDS } from "./field.cp";
import {
    CpuTime,
    SpanTimer,
    NS_PER_US,
    NS_PER_MS,
    NS_PER_SEC,
    NS_PER_MIN,
    monotonicNowNs,
    threadCpuNowNs,
    processCpuNowNs,
    formatDurationNs,
    selfPercent,
} from "./cpu.cp";
import { Tag, TagBuilder, NoTag, DefaultTagParser } from "./tag.cp";
import {
    NO_PARENT,
    TreeNodeKind,
    TreeExpectError,
    TreeEvent,
    TreeSpan,
    TreeNode,
    TreeStats,
    TreeArena,
} from "./tree.cp";
import {
    IndentKind,
    PrettyConfig,
    PrettyFormatter,
    FilteredPretty,
    TestCapturePrinter,
    OutputStream,
    StreamPrinter,
} from "./printer.cp";
import {
    ProcessorErrorKind,
    ProcessorResult,
    LayerFilter,
    ProcessorKind,
    ForestProcessor,
} from "./processor.cp";
import {
    ForestLayer,
    init,
    testInit,
    isInitialized,
    resetGlobalInit,
} from "./forest.cp";
import {
    MAX_DIRECTIVES,
    EnvDirective,
    EnvFilter,
} from "./env_filter.cp";
import {
    JsonPrinterConfig,
    JsonPrinter,
    writeJsonString,
    writeFieldsJson,
} from "./json_printer.cp";

export {
    Level,
    EventLevel,
    MAX_LEVEL,
    Span,
    DisabledSpan,
    ScopeGuard,
    EventRecord,
    MAX_INLINE_FIELDS,
    FieldValueKind,
    FieldValue,
    Field,
    FieldSet,
    NS_PER_US,
    NS_PER_MS,
    NS_PER_SEC,
    NS_PER_MIN,
    CpuTime,
    SpanTimer,
    monotonicNowNs,
    threadCpuNowNs,
    processCpuNowNs,
    formatDurationNs,
    selfPercent,
    Tag,
    TagBuilder,
    NoTag,
    DefaultTagParser,
    NO_PARENT,
    TreeNodeKind,
    TreeExpectError,
    TreeEvent,
    TreeSpan,
    TreeNode,
    TreeStats,
    TreeArena,
    IndentKind,
    PrettyConfig,
    PrettyFormatter,
    FilteredPretty,
    TestCapturePrinter,
    OutputStream,
    StreamPrinter,
    ProcessorErrorKind,
    ProcessorResult,
    LayerFilter,
    ProcessorKind,
    ForestProcessor,
    ForestLayer,
    init,
    testInit,
    isInitialized,
    resetGlobalInit,
    MAX_DIRECTIVES,
    EnvDirective,
    EnvFilter,
    JsonPrinterConfig,
    JsonPrinter,
    writeJsonString,
    writeFieldsJson,
};

/// Create a coarse-grained tracing span (`gix_trace::coarse!`).
pub fn coarse(name: []const u8): Span {
    return Span.coarse(name);
}

/// Create a fine-grained detail tracing span (`gix_trace::detail!`).
pub fn detail(name: []const u8): Span {
    return Span.detail(name);
}

/// Construct a standalone `EventRecord` at `Error` severity.
pub fn errorEvent(msg: []const u8): EventRecord {
    return EventRecord.init(EventLevel.Error, "gix", msg);
}

/// Construct a standalone `EventRecord` at `Warn` severity.
pub fn warnEvent(msg: []const u8): EventRecord {
    return EventRecord.init(EventLevel.Warn, "gix", msg);
}

/// Construct a standalone `EventRecord` at `Info` severity.
pub fn infoEvent(msg: []const u8): EventRecord {
    return EventRecord.init(EventLevel.Info, "gix", msg);
}

/// Construct a standalone `EventRecord` at `Debug` severity.
pub fn debugEvent(msg: []const u8): EventRecord {
    return EventRecord.init(EventLevel.Debug, "gix", msg);
}

/// Construct a standalone `EventRecord` at `Trace` severity.
pub fn traceEvent(msg: []const u8): EventRecord {
    return EventRecord.init(EventLevel.Trace, "gix", msg);
}
