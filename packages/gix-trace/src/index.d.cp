// Type definitions for CP

import { Level, EventLevel, Span, DisabledSpan, ScopeGuard, EventRecord, MAX_LEVEL } from "./level.cp";
import { Field, FieldValue, FieldValueKind, FieldSet, MAX_INLINE_FIELDS } from "./field.cp";
import { CpuTime, SpanTimer, NS_PER_US, NS_PER_MS, NS_PER_SEC, NS_PER_MIN, monotonicNowNs, threadCpuNowNs, processCpuNowNs, formatDurationNs, selfPercent } from "./cpu.cp";
import { Tag, TagBuilder, NoTag, DefaultTagParser } from "./tag.cp";
import { NO_PARENT, TreeNodeKind, TreeExpectError, TreeEvent, TreeSpan, TreeNode, TreeStats, TreeArena } from "./tree.cp";
import { IndentKind, PrettyConfig, PrettyFormatter, FilteredPretty, TestCapturePrinter, OutputStream, StreamPrinter } from "./printer.cp";
import { ProcessorErrorKind, ProcessorResult, LayerFilter, ProcessorKind, ForestProcessor } from "./processor.cp";
import { ForestLayer, init, testInit, isInitialized, resetGlobalInit } from "./forest.cp";
import { MAX_DIRECTIVES, EnvDirective, EnvFilter } from "./env_filter.cp";
import { JsonPrinterConfig, JsonPrinter, writeJsonString, writeFieldsJson } from "./json_printer.cp";
export fn coarse(name: &[]u8): Span;
export fn detail(name: &[]u8): Span;
export fn errorEvent(msg: &[]u8): EventRecord;
export fn warnEvent(msg: &[]u8): EventRecord;
export fn infoEvent(msg: &[]u8): EventRecord;
export fn debugEvent(msg: &[]u8): EventRecord;
export fn traceEvent(msg: &[]u8): EventRecord;
