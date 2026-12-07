// Type definitions for CP

import { LEVEL_TRACE, LEVEL_DEBUG, LEVEL_INFO, LEVEL_WARN, LEVEL_ERROR, LEVEL_FATAL, LEVEL_MIN, LogLevels, LogLevelNames, LogLevelValues, LogLevelsScale, logLevelNameFor, logLevelUpperFor, parseLogLevel } from "./level.cp";
import { LogContexts, ContextEntry, LogContext } from "./context.cp";
import { LogMessage, LogFormatterFn, NamedFormatter, FormatterRegistry, formatSimple, formatJson } from "./formatter.cp";
import { DEFAULT_LOG_TARGET, TargetKind, LogTargetMock, LogTarget, parseLogTargets } from "./target.cp";
export fn resetSequence(next: u64);
export fn lastSequenceNumber(): u64;
export class LoggerOptions {
    context: (&[]ContextEntry)?,
    targets_spec: string?,
    mock_target: (&mut LogTargetMock)?,
    translate: LogTranslatorFn?,
    time_ms: i64,
}

export class Logger {
    base_context: LogContext,
    targets: std.ArrayList(LogTarget),
    translate: LogTranslatorFn?,
    fixed_time: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn child(alloc: std.mem.Allocator, extra: &[]ContextEntry): !Logger;
    fn childWithTranslator(alloc: std.mem.Allocator, tr: LogTranslatorFn): !Logger;
    fn log(alloc: std.mem.Allocator, level: i32?, extra: &[]ContextEntry, text: string): !void;
    fn trace(alloc: std.mem.Allocator, text: string): !void;
    fn debug(alloc: std.mem.Allocator, text: string): !void;
    fn info(alloc: std.mem.Allocator, text: string): !void;
    fn warn(alloc: std.mem.Allocator, text: string): !void;
    fn err(alloc: std.mem.Allocator, text: string): !void;
    fn fatal(alloc: std.mem.Allocator, text: string): !void;
}

export fn createLogger(alloc: std.mem.Allocator, reg: &FormatterRegistry, opts: LoggerOptions): !Logger;
export fn createLoggerMock(alloc: std.mem.Allocator, reg: &FormatterRegistry, mock: &mut LogTargetMock, entries: &[]ContextEntry): !Logger;
