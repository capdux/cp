// Type definitions for CP

export enum LogLevel {
    err = 1,
    warn = 2,
    info = 3,
    debug = 4,
    trace = 5
}

export enum LevelFilter {
    off = 0,
    err = 1,
    warn = 2,
    info = 3,
    debug = 4,
    trace = 5
}

export enum ConsoleMethod {
    console_error,
    console_warn,
    console_info,
    console_log,
    console_debug
}

export class Style {
    trace: &[]u8,
    debug: &[]u8,
    info: &[]u8,
    warn: &[]u8,
    err: &[]u8,
    fileLine: &[]u8,
    text: &[]u8,
    fn default(): Style;
    fn forLevel(level: LogLevel): &[]u8;
}

export class LogMetadata {
    level: LogLevel,
    target: &[]u8,
}

export class LogRecord {
    metadata: LogMetadata,
    message: &[]u8,
    file: (&[]u8)?,
    line: u32?,
    fn level(): LogLevel;
    fn target(): &[]u8;
}

export class FormattedLog {
    method: ConsoleMethod,
    message: []u8,
    levelStyle: (&[]u8)?,
    fileLineStyle: (&[]u8)?,
    textStyle: (&[]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn formatPlain(allocator: std.mem.Allocator, record: &LogRecord): !FormattedLog;
export fn formatStyled(allocator: std.mem.Allocator, record: &LogRecord, style: &Style): !FormattedLog;
export class WebConsoleLogger {
    allocator: std.mem.Allocator,
    maxLevel: LevelFilter,
    colorEnabled: bool,
    style: Style,
    initialized: bool,
    entries: std.ArrayList(FormattedLog),
    fn init(allocator: std.mem.Allocator): WebConsoleLogger;
    fn initWithLevel(allocator: std.mem.Allocator, level: LogLevel, colorEnabled: bool): WebConsoleLogger;
    fn deinit(_: auto);
    fn enabled(metadata: &LogMetadata): bool;
    fn logRecord(_: auto, record: &LogRecord): !bool;
    fn flush(_: auto);
    fn count(): usize;
    fn last(_: auto): (&FormattedLog)?;
}

