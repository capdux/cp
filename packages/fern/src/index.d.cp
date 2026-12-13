// Type definitions for CP

export enum Level {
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

export class Metadata {
    level: Level,
    target: &[]u8,
    fn init(level: Level, target: &[]u8): Metadata;
    fn getLevel(): Level;
    fn getTarget(): &[]u8;
    fn eql(other: Metadata): bool;
}

export class Record {
    metadata: Metadata,
    body: &[]u8,
    module_path: (&[]u8)?,
    file: (&[]u8)?,
    line: u32?,
    fn init(lvl: Level, tgt: &[]u8, body: &[]u8): Record;
    fn initFull(lvl: Level, tgt: &[]u8, body: &[]u8, module_path: (&[]u8)?, file: (&[]u8)?, line: u32?): Record;
    fn level(): Level;
    fn target(): &[]u8;
    fn args(): &[]u8;
    fn getMetadata(): Metadata;
    fn modulePath(): (&[]u8)?;
    fn fileName(): (&[]u8)?;
    fn lineNumber(): u32?;
    fn withBody(new_body: &[]u8): Record;
}

export error SetLoggerError { LoggerAlreadySet }

export class LogVTable {
    ctx: &mut anyopaque,
    enabled_fn: &(&mut anyopaque, Metadata) => bool,
    log_fn: &(&mut anyopaque, Record) => void,
    flush_fn: &(&mut anyopaque) => void,
    fn enabled(meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
}

export fn setGlobalLogger(logger: LogVTable, max_lvl: LevelFilter): !void;
export fn resetGlobalLogger();
export fn maxLevel(): LevelFilter;
export fn setMaxLevel(lvl: LevelFilter);
export fn hasGlobalLogger(): bool;
export fn globalEnabled(meta: Metadata): bool;
export fn logGlobal(record: Record);
export fn flushGlobal();
export error FernError { IoError, LoggerAlreadySet, InvalidFormat, InvalidPath, OutOfMemory }

export enum InitErrorKind {
    io,
    set_logger
}

export class InitError {
    kind: InitErrorKind,
    detail: &[]u8,
    fn fromIo(detail: &[]u8): InitError;
    fn fromSetLogger(_err: SetLoggerError): InitError;
    fn isIo(): bool;
    fn isSetLogger(): bool;
    fn description(): &[]u8;
    fn detailMessage(): &[]u8;
    fn formatDisplay(buf: []u8): !&[]u8;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn toError(): FernError;
}

export enum Color {
    black,
    red,
    green,
    yellow,
    blue,
    magenta,
    cyan,
    white,
    bright_black,
    bright_red,
    bright_green,
    bright_yellow,
    bright_blue,
    bright_magenta,
    bright_cyan,
    bright_white
}

export class WithFgColor {
    text: &[]u8,
    fg_color: Color,
    fn init(text: &[]u8, fg_color: Color): WithFgColor;
    fn rawText(): &[]u8;
    fn getColor(): Color;
    fn formattedLen(): usize;
    fn formatBuf(buf: []u8): !&[]u8;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn appendTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class ColoredLevelConfig {
    err_color: Color,
    warn_color: Color,
    info_color: Color,
    debug_color: Color,
    trace_color: Color,
    fn init(): ColoredLevelConfig;
    fn defaultConfig(): ColoredLevelConfig;
    fn withError(c: Color): ColoredLevelConfig;
    fn withWarn(c: Color): ColoredLevelConfig;
    fn withInfo(c: Color): ColoredLevelConfig;
    fn withDebug(c: Color): ColoredLevelConfig;
    fn withTrace(c: Color): ColoredLevelConfig;
    fn getColor(level: Level): Color;
    fn color(level: Level): WithFgColor;
    fn colorText(level: Level, text: &[]u8): WithFgColor;
    fn colorLevelBuf(level: Level, buf: []u8): !&[]u8;
    fn colorLevelAlloc(alloc: std.mem.Allocator, level: Level): ![]u8;
}

export fn stripAnsiSgr(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export enum SyslogFacility {
    kern = 0,
    user = 1,
    mail = 2,
    daemon = 3,
    auth = 4,
    syslog = 5,
    lpr = 6,
    news = 7,
    uucp = 8,
    cron = 9,
    authpriv = 10,
    ftp = 11,
    ntp = 12,
    security = 13,
    console = 14,
    clock = 15,
    local0 = 16,
    local1 = 17,
    local2 = 18,
    local3 = 19,
    local4 = 20,
    local5 = 21,
    local6 = 22,
    local7 = 23
}

export enum SyslogSeverity {
    emerg = 0,
    alert = 1,
    crit = 2,
    err = 3,
    warning = 4,
    notice = 5,
    info = 6,
    debug = 7
}

export fn computePriority(facility: SyslogFacility, severity: SyslogSeverity): u16;
export enum SyslogFormat {
    rfc3164,
    rfc5424
}

export class Formatter3164 {
    facility: SyslogFacility,
    hostname: (&[]u8)?,
    process: &[]u8,
    pid: u32,
    fn formatRecord(alloc: std.mem.Allocator, record: Record): ![]u8;
}

export class Formatter5424 {
    facility: SyslogFacility,
    hostname: (&[]u8)?,
    process: &[]u8,
    pid: u32,
    msg_id: (&[]u8)?,
    structured_data: (&[]u8)?,
    fn formatRecord(alloc: std.mem.Allocator, record: Record): ![]u8;
}

export class SyslogOutput {
    alloc: std.mem.Allocator,
    format_kind: SyslogFormat,
    fmt3164: Formatter3164,
    fmt5424: Formatter5424,
    emit_ctx: (&mut anyopaque)?,
    emit_fn: SyslogEmitFn?,
    captured: std.ArrayList([]u8),
    fn init3164(alloc: std.mem.Allocator, formatter: Formatter3164): SyslogOutput;
    fn init5424(alloc: std.mem.Allocator, formatter: Formatter5424): SyslogOutput;
    fn withEmitter(ctx: &mut anyopaque, callback: SyslogEmitFn): SyslogOutput;
    fn logRecord(_: auto, record: Record);
    fn messages(): &[][]u8;
    fn deinit(_: auto);
}

export enum ConfiguredTimezone {
    local,
    utc
}

export class DateTimeParts {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    fn fromEpochSeconds(epoch_sec: i64): DateTimeParts;
    fn nowUtc(): DateTimeParts;
    fn now(tz: ConfiguredTimezone): DateTimeParts;
}

export fn currentEpochSeconds(): i64;
export fn formatDatePattern(alloc: std.mem.Allocator, pattern: &[]u8, parts: DateTimeParts): ![]u8;
export class DateBasedConfig {
    line_sep: &[]u8,
    file_prefix: &[]u8,
    file_suffix: &[]u8,
    timezone: ConfiguredTimezone,
    fn init(line_sep: &[]u8, file_prefix: &[]u8, file_suffix: &[]u8, timezone: ConfiguredTimezone): DateBasedConfig;
    fn computeCurrentSuffix(alloc: std.mem.Allocator): ![]u8;
    fn computeSuffixForEpoch(alloc: std.mem.Allocator, epoch_sec: i64): ![]u8;
    fn computeFilePath(alloc: std.mem.Allocator, suffix: &[]u8): ![]u8;
    fn openLogFile(alloc: std.mem.Allocator, path: &[]u8): !i32;
    fn openCurrentLogFile(alloc: std.mem.Allocator, suffix: &[]u8): !i32;
}

export class DateBasedState {
    current_suffix: []u8,
    fd: i32,
    fn init(current_suffix: []u8, fd: i32): DateBasedState;
    fn replaceFile(_: auto, alloc: std.mem.Allocator, new_suffix: []u8, new_fd: i32);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DateBased {
    alloc: std.mem.Allocator,
    config: DateBasedConfig,
    state: DateBasedState,
    initialized: bool,
    fn init(alloc: std.mem.Allocator, file_prefix: &[]u8, file_suffix: &[]u8): DateBased;
    fn utcTime(): DateBased;
    fn localTime(): DateBased;
    fn lineSep(sep: &[]u8): DateBased;
    fn openInitial(_: auto): !void;
    fn logRecord(_: auto, record: Record);
    fn logRecordAtEpoch(_: auto, record: Record, epoch_sec: i64);
    fn activeSuffix(): &[]u8;
    fn flush(_: auto);
    fn deinit(_: auto);
}

export class ModuleLevelEntry {
    module: []u8,
    level: LevelFilter,
}

export class LevelConfiguration {
    alloc: std.mem.Allocator,
    mode: LevelConfigMode,
    minimal_entries: []ModuleLevelEntry,
    many_map: std.StringHashMap(LevelFilter)?,
    fn empty(alloc: std.mem.Allocator): LevelConfiguration;
    fn fromEntries(alloc: std.mem.Allocator, entries: []ModuleLevelEntry): !LevelConfiguration;
    fn findModule(module: &[]u8): LevelFilter?;
    fn findExact(module: &[]u8): LevelFilter?;
    fn maxLevel(default_level: LevelFilter): LevelFilter;
    fn count(): usize;
    fn deinit(_: auto);
}

export class FormatCallback {
    finished: bool,
    dispatch: &mut RuntimeDispatch,
    record: Record,
    fn init(dispatch: &mut RuntimeDispatch, record: Record): FormatCallback;
    fn finish(_: auto, formatted_message: &[]u8);
    fn finishFmt(_: auto, alloc: std.mem.Allocator, comptime fmt_str: &[]u8, args: auto);
    fn wasFinished(): bool;
}

export class Formatter {
    plain_fn: PlainFormatterFn?,
    ctx_fn: CtxFormatterFn?,
    ctx: (&mut anyopaque)?,
    fn fromFn(func: PlainFormatterFn): Formatter;
    fn fromCtx(ctx: &mut anyopaque, func: CtxFormatterFn): Formatter;
    fn call(callback: &mut FormatCallback, message: &[]u8, record: Record);
}

export class Filter {
    plain_fn: PlainFilterFn?,
    ctx_fn: CtxFilterFn?,
    ctx: (&mut anyopaque)?,
    fn fromFn(func: PlainFilterFn): Filter;
    fn fromCtx(ctx: &mut anyopaque, func: CtxFilterFn): Filter;
    fn matches(meta: Metadata): bool;
}

export class StdoutOutput {
    line_sep: &[]u8,
    fn enabled(_meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
}

export class StderrOutput {
    line_sep: &[]u8,
    fn enabled(_meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
}

export class FileOutput {
    fd: i32,
    owns_fd: bool,
    line_sep: &[]u8,
    fn enabled(_meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
    fn deinit(_: auto);
}

export class BufferOutput {
    alloc: std.mem.Allocator,
    buf: &mut std.ArrayList(u8),
    line_sep: &[]u8,
    fn enabled(_meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
}

export class ChannelOutput {
    alloc: std.mem.Allocator,
    queue: &mut std.ArrayList([]u8),
    line_sep: &[]u8,
    fn enabled(_meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
}

export class CallbackOutput {
    ctx: &mut anyopaque,
    callback: LogCallbackFn,
    fn enabled(_meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
}

export class PanicOutput {
    _marker: u0,
    fn enabled(_meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
}

export class NullOutput {
    _marker: u0,
    fn enabled(_meta: Metadata): bool;
    fn log(_record: Record);
    fn flush();
}

export class SharedRuntimeDispatch {
    alloc: std.mem.Allocator,
    ptr: &mut RuntimeDispatch,
    ref_count: &mut usize,
    fn init(alloc: std.mem.Allocator, inner: &mut RuntimeDispatch): !SharedRuntimeDispatch;
    fn cloneRef(): SharedRuntimeDispatch;
    fn enabled(meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
    fn deinit(_: auto);
}

export union RuntimeOutput {
    stdout_out: StdoutOutput,
    stderr_out: StderrOutput,
    file_out: FileOutput,
    buffer_out: BufferOutput,
    channel_out: ChannelOutput,
    callback_out: CallbackOutput,
    vtable_out: LogVTable,
    syslog_out: &mut SyslogOutput,
    date_based_out: &mut DateBased,
    dispatch_out: &mut RuntimeDispatch,
    shared_dispatch_out: SharedRuntimeDispatch,
    panic_out: PanicOutput,
    null_out: NullOutput,
    fn enabled(meta: Metadata): bool;
    fn log(_: auto, record: Record);
    fn flush(_: auto);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RuntimeDispatch {
    alloc: std.mem.Allocator,
    outputs: []RuntimeOutput,
    default_level: LevelFilter,
    levels: LevelConfiguration,
    format: Formatter?,
    filters: []Filter,
    fn baseEnabled(meta: Metadata): bool;
    fn enabled(meta: Metadata): bool;
    fn log(_: auto, record: Record);
    fn finishLogging(_: auto, record: Record);
    fn flush(_: auto);
    fn asVTable(_: auto): LogVTable;
    fn deinit(_: auto);
}

export class Panic {
    _marker: u0,
    fn init(): Panic;
}

export class CompiledLogger {
    alloc: std.mem.Allocator,
    max_level: LevelFilter,
    root: &mut RuntimeDispatch,
    fn maxLevel(): LevelFilter;
    fn enabled(meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
    fn asVTable(): LogVTable;
    fn installGlobal(): !void;
    fn deinit(_: auto);
}

export class SharedDispatch {
    inner: SharedRuntimeDispatch,
    max_level: LevelFilter,
    fn clone(): SharedDispatch;
    fn maxLevel(): LevelFilter;
    fn enabled(meta: Metadata): bool;
    fn log(record: Record);
    fn flush();
    fn deinit(_: auto);
}

export class Output {
    kind: OutputInner,
    line_sep: &[]u8,
    fn stdout(line_sep: &[]u8): Output;
    fn stderr(line_sep: &[]u8): Output;
    fn file(fd: i32, owns_fd: bool, line_sep: &[]u8): Output;
    fn filePath(alloc: std.mem.Allocator, path: &[]u8, line_sep: &[]u8): !Output;
    fn buffer(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), line_sep: &[]u8): Output;
    fn channel(alloc: std.mem.Allocator, queue: &mut std.ArrayList([]u8), line_sep: &[]u8): Output;
    fn call(ctx: &mut anyopaque, callback: LogCallbackFn): Output;
    fn logger(vtable: LogVTable): Output;
    fn syslog(sys_out: &mut SyslogOutput): Output;
    fn dateBased(db: &mut DateBased): Output;
    fn dispatch(child: &mut Dispatch): Output;
    fn sharedDispatch(shared: SharedDispatch): Output;
    fn panicOutput(): Output;
    fn nullOutput(): Output;
    fn withLineSep(sep: &[]u8): Output;
}

export class Dispatch {
    alloc: std.mem.Allocator,
    formatter: Formatter?,
    outputs: std.ArrayList(Output),
    default_level: LevelFilter,
    levels: std.ArrayList(ModuleLevelEntry),
    filters: std.ArrayList(Filter),
    consumed: bool,
    fn init(alloc: std.mem.Allocator): Dispatch;
    fn create(alloc: std.mem.Allocator): !&mut Dispatch;
    fn format(_: auto, fmt: Formatter): &mut Dispatch;
    fn formatFn(_: auto, func: PlainFormatterFn): &mut Dispatch;
    fn formatCtx(_: auto, ctx: &mut anyopaque, func: CtxFormatterFn): &mut Dispatch;
    fn chain(_: auto, out: Output): !&mut Dispatch;
    fn chainDispatch(_: auto, child: &mut Dispatch): !&mut Dispatch;
    fn chainShared(_: auto, shared: SharedDispatch): !&mut Dispatch;
    fn level(_: auto, lvl: LevelFilter): &mut Dispatch;
    fn levelFor(_: auto, module: &[]u8, lvl: LevelFilter): !&mut Dispatch;
    fn filter(_: auto, flt: Filter): !&mut Dispatch;
    fn filterFn(_: auto, func: PlainFilterFn): !&mut Dispatch;
    fn filterCtx(_: auto, ctx: &mut anyopaque, func: CtxFilterFn): !&mut Dispatch;
    fn isEmpty(): bool;
    fn outputCount(): usize;
    fn levelOverrideCount(): usize;
    fn intoLog(_: auto): !CompiledLogger;
    fn intoShared(_: auto): !SharedDispatch;
    fn apply(_: auto): !CompiledLogger;
    fn intoRuntimeDispatch(_: auto): !CompiledRoot;
    fn deinit(_: auto);
}

export fn logFile(alloc: std.mem.Allocator, path: &[]u8): !i32;
