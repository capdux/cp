// Type definitions for CP

export error ConcurrentlyError { NoCommandsProvided, InvalidOption, CommandFailed, UnknownInputTarget, OutOfMemory }

export enum KillOthersOn {
    none,
    failure,
    success,
    both
}

export class ConcurrentlyOptions {
    prefix: &[]u8,
    prefix_colors: &[]&[]u8,
    prefix_length: usize,
    pad_prefix: bool,
    raw: bool,
    timestamp_format: &[]u8,
    hide: &[]&[]u8,
    show: &[]&[]u8,
    group: bool,
    max_processes: usize,
    success_condition: &[]u8,
    kill_others_on: KillOthersOn,
    kill_signal: &[]u8,
    restart_tries: i32,
    restart_delay: u64,
    restart_backoff: bool,
    timings: bool,
    passthrough_arguments: bool,
    additional_arguments: &[]&[]u8,
    default_input_target: usize,
    handle_input: bool,
    teardown: &[]&[]u8,
    handle_color: bool,
}

export fn escapeRegExp(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn stripJsonc(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn normalizeCliCommand(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export class DateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millis: u16,
    tz_offset_minutes: i32,
    fn fromEpochMillis(epoch_ms: i64): DateTime;
}

export class DateFormatter {
    format_str: &[]u8,
    fn init(format_str: &[]u8): DateFormatter;
    fn format(allocator: std.mem.Allocator, dt: DateTime): ![]u8;
}

export class PrefixColorSelector {
    custom_colors: std.ArrayList([]const u8),
    next_auto_colors: std.ArrayList([]const u8),
    custom_idx: usize,
    auto_idx: usize,
    cycle_idx: usize,
    last_color: &[]u8,
    in_tail: bool,
    repeat_last_forever: bool,
    fn init(allocator: std.mem.Allocator, custom_colors: &[]&[]u8): !PrefixColorSelector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn shiftNextAuto(_: auto, allocator: std.mem.Allocator): !&[]u8;
    fn getNextColor(_: auto, allocator: std.mem.Allocator): !&[]u8;
}

export fn ansiCodeForToken(token: &[]u8): (&[]u8)?;
export fn applyAnsiColor(allocator: std.mem.Allocator, text: &[]u8, color_spec: &[]u8): ![]u8;
export class CommandInfo {
    command: []u8,
    name: []u8,
    prefix_color: []u8,
    cwd: ([]u8)?,
    raw: bool,
    hide: bool,
    fn init(allocator: std.mem.Allocator, command: &[]u8, name: &[]u8, prefix_color: &[]u8): !CommandInfo;
    fn clone(allocator: std.mem.Allocator): !CommandInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn stripOuterQuotes(allocator: std.mem.Allocator, cmd: &[]u8): ![]u8;
export fn expandShortcut(allocator: std.mem.Allocator, info: CommandInfo): !CommandInfo;
export fn expandWildcard(allocator: std.mem.Allocator, info: CommandInfo, available_scripts: &[]&[]u8): ![]CommandInfo;
export fn expandArguments(allocator: std.mem.Allocator, info: CommandInfo, additional_args: &[]&[]u8): !CommandInfo;
export enum CommandState {
    stopped,
    started,
    errored,
    exited
}

export class TimingInfo {
    start_ms: i64,
    end_ms: i64,
    duration_ms: i64,
}

export class CloseEvent {
    command_index: usize,
    command_name: &[]u8,
    command_str: &[]u8,
    exit_code: i32,
    killed: bool,
    timings: TimingInfo,
}

export class Command {
    index: usize,
    info: CommandInfo,
    state: CommandState,
    pid: i64,
    exit_code: i32?,
    killed: bool,
    timings: TimingInfo,
    restart_count: u32,
    output_log: std.ArrayList(u8),
    fn init(index: usize, info: CommandInfo): Command;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn start(_: auto, pid: i64, start_ms: i64);
    fn recordOutput(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn recordClose(_: auto, exit_code: i32, end_ms: i64): CloseEvent;
    fn recordError(_: auto, end_ms: i64): CloseEvent;
    fn canKill(): bool;
    fn kill(_: auto);
}

export fn matchesCommandId(cmd_index: usize, cmd_name: &[]u8, id: &[]u8): bool;
export class CompletionListener {
    success_condition: &[]u8,
    fn init(success_condition: &[]u8): CompletionListener;
    fn isSuccess(events: &[]CloseEvent): bool;
}

export fn sortCloseEventsByEndTime(events: []CloseEvent);
export class OutputWriter {
    group: bool,
    active_index: usize,
    buffers: std.ArrayList(std.ArrayList(u8)),
    output: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator, command_count: usize, group: bool): !OutputWriter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn write(_: auto, allocator: std.mem.Allocator, cmd_index: usize?, text: &[]u8): !void;
    fn flushGroup(_: auto, allocator: std.mem.Allocator, finished_index: usize): !void;
    fn flushAll(_: auto, allocator: std.mem.Allocator): !void;
}

export class LoggerOptions {
    hide: &[]&[]u8,
    show: &[]&[]u8,
    prefix_format: &[]u8,
    prefix_length: usize,
    raw: bool,
    timestamp_format: &[]u8,
    handle_color: bool,
}

export fn shortenText(allocator: std.mem.Allocator, text: &[]u8, max_len: usize): ![]u8;
export class Logger {
    opts: LoggerOptions,
    prefix_padding: usize,
    date_formatter: DateFormatter,
    fn init(opts: LoggerOptions): Logger;
    fn setPrefixLength(_: auto, pad_len: usize);
    fn shouldLog(cmd: Command): bool;
    fn getPrefix(allocator: std.mem.Allocator, cmd: Command, dt: DateTime): ![]u8;
    fn colorText(allocator: std.mem.Allocator, text: &[]u8, color_spec: &[]u8): ![]u8;
    fn logCommandText(allocator: std.mem.Allocator, writer: &mut OutputWriter, cmd: Command, text: &[]u8, dt: DateTime): !void;
    fn logCommandEvent(allocator: std.mem.Allocator, writer: &mut OutputWriter, cmd: Command, text: &[]u8, dt: DateTime): !void;
    fn logGlobalEvent(allocator: std.mem.Allocator, writer: &mut OutputWriter, text: &[]u8): !void;
}

export fn computeMaxPrefixLength(allocator: std.mem.Allocator, logger: Logger, commands: &[]Command, dt: DateTime): !usize;
export fn shouldKillOthers(condition: KillOthersOn, exit_code: i32): bool;
export fn killOtherCommands(commands: &mut std.ArrayList(Command), trigger_index: usize): usize;
export fn killAllCommands(commands: &mut std.ArrayList(Command)): usize;
export class RestartPolicy {
    tries: i32,
    delay_ms: u64,
    exponential_backoff: bool,
    fn shouldRestart(exit_code: i32, current_restarts: u32): bool;
    fn nextDelayMs(attempt: u32): u64;
}

export class RoutedInput {
    target_index: usize,
    payload: &[]u8,
}

export fn routeInput(commands: &[]Command, default_target: usize, raw_input: &[]u8): !RoutedInput;
export fn formatExitMessage(allocator: std.mem.Allocator, cmd: Command, exit_code: i32): ![]u8;
export fn formatErrorMessage(allocator: std.mem.Allocator, cmd: Command, err_msg: &[]u8): ![]u8;
export fn formatTimingsTable(allocator: std.mem.Allocator, events: &[]CloseEvent): ![]u8;
export class ExecOutcome {
    pid: i64,
    exit_code: i32,
    stdout: &[]u8,
    start_ms: i64,
    end_ms: i64,
}

export class ConcurrentlyResult {
    success: bool,
    events: []CloseEvent,
    output: []u8,
    teardown_ran: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CommandSpec {
    command: &[]u8,
    name: &[]u8,
    prefix_color: &[]u8,
    raw: bool,
    hide: bool,
}

export fn runConcurrently(allocator: std.mem.Allocator, specs: &[]CommandSpec, opts: ConcurrentlyOptions, available_scripts: &[]&[]u8, executor: CommandExecutor): !ConcurrentlyResult;
export class SpawnOptions {
    shell: &[]u8,
    shell_flag: &[]u8,
    command: &[]u8,
    cwd: (&[]u8)?,
    raw: bool,
    ipc: bool,
}

export fn getDefaultShell(is_windows: bool): &[]u8;
export fn getSpawnOptions(command: &[]u8, cwd: (&[]u8)?, raw: bool, is_windows: bool): SpawnOptions;
export fn extractScriptNamesFromJsonc(allocator: std.mem.Allocator, raw_jsonc: &[]u8, section_name: &[]u8): ![][]u8;
export fn readPackageJsonScripts(allocator: std.mem.Allocator, pkg_path: &[]u8): ![][]u8;
export fn splitCsv(allocator: std.mem.Allocator, raw: &[]u8, sep: u8): ![]&[]u8;
export class ParsedCliArgs {
    commands: std.ArrayList([]u8),
    names: std.ArrayList([]const u8),
    name_separator: u8,
    prefix_colors: std.ArrayList([]const u8),
    hide: std.ArrayList([]const u8),
    show: std.ArrayList([]const u8),
    teardown: std.ArrayList([]const u8),
    additional_args: std.ArrayList([]const u8),
    prefix: &[]u8,
    prefix_length: usize,
    pad_prefix: bool,
    raw: bool,
    group: bool,
    timings: bool,
    handle_input: bool,
    default_input_target: usize,
    passthrough_arguments: bool,
    max_processes: usize,
    success_condition: &[]u8,
    kill_others_on: KillOthersOn,
    kill_signal: &[]u8,
    restart_tries: i32,
    restart_delay: u64,
    restart_backoff: bool,
    timestamp_format: &[]u8,
    no_color: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn toOptions(): ConcurrentlyOptions;
    fn buildCommandSpecs(allocator: std.mem.Allocator): ![]CommandSpec;
}

export fn parseCliArgs(allocator: std.mem.Allocator, argv: &[]&[]u8): !ParsedCliArgs;
export enum StreamEventKind {
    stdout_data,
    stderr_data,
    error_event,
    close_event,
    timer_start,
    timer_end
}

export class StreamEvent {
    kind: StreamEventKind,
    command_index: usize,
    exit_code: i32,
    timestamp_ms: i64,
    payload: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EventBus {
    events: std.ArrayList(StreamEvent),
    subscribers: std.ArrayList(EventSubscriber),
    completed: bool,
    fn init(): EventBus;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn subscribe(_: auto, allocator: std.mem.Allocator, cb: EventSubscriber): !void;
    fn next(_: auto, allocator: std.mem.Allocator, kind: StreamEventKind, cmd_idx: usize, payload: &[]u8, ts_ms: i64): !void;
    fn emitClose(_: auto, allocator: std.mem.Allocator, cmd_idx: usize, exit_code: i32, ts_ms: i64): !void;
    fn complete(_: auto);
    fn countByKind(kind: StreamEventKind): usize;
}

export class OutputErrorHandler {
    aborted: bool,
    last_error: ([]u8)?,
    fn init(): OutputErrorHandler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn handleWriteError(_: auto, allocator: std.mem.Allocator, err_code: &[]u8): !bool;
    fn isBrokenPipe(): bool;
}

export class ConsoleCodepageState {
    original_codepage: u32,
    current_codepage: u32,
    switched: bool,
    fn init(original: u32): ConsoleCodepageState;
    fn enableUtf8(_: auto): bool;
    fn restore(_: auto): bool;
}

export fn parseChcpOutput(output: &[]u8): u32?;
export fn countRunningCommands(commands: &[]Command): usize;
