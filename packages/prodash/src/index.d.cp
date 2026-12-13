// Type definitions for CP

export class List {
    ptr: []T,
    len: usize,
    cap: usize,
    fn new(): List<T>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn asSlice(): &[]T;
    fn asMutSlice(_: auto): []T;
    fn push(_: auto, item: T);
    fn pop(_: auto): T?;
}

export class Duration {
    nanos: u64,
    fn zero(): Duration;
    fn fromNanos(ns: u64): Duration;
    fn fromMicros(us: u64): Duration;
    fn fromMillis(ms: u64): Duration;
    fn fromSecs(secs: u64): Duration;
    fn fromSecsF64(secs: f64): Duration;
    fn asNanos(): u64;
    fn asMicros(): u64;
    fn asMillis(): u64;
    fn asSecs(): u64;
    fn subsecNanos(): u32;
    fn asSecsF64(): f64;
    fn isZero(): bool;
    fn saturatingAdd(other: Duration): Duration;
    fn saturatingSub(other: Duration): Duration;
    fn checkedSub(other: Duration): Duration?;
    fn cmp(other: Duration): i8;
    fn eql(other: Duration): bool;
}

export class DateTimeParts {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    fn fromUnixSeconds(unix_secs: i64): DateTimeParts;
}

export fn formatTimeForMessages(unix_ms: i64, buf: []u8): &[]u8;
export fn formatDatetimeSeconds(unix_secs: i64, buf: []u8): &[]u8;
export enum MessageLevel {
    Info,
    Failure,
    Success
}

export class LogMessage {
    time_ms: i64,
    level: MessageLevel,
    origin: &[]u8,
    text: &[]u8,
    fn create(time_ms: i64, level: MessageLevel, origin: &[]u8, text: &[]u8): LogMessage;
    fn now(level: MessageLevel, origin: &[]u8, text: &[]u8): LogMessage;
    fn cloneOwned(allocator: std.mem.Allocator): !LogMessage;
    fn freeOwned(_: auto, allocator: std.mem.Allocator);
    fn eql(other: LogMessage): bool;
}

export class MessageCopyState {
    cursor: usize,
    buf_len: usize,
    total: usize,
    fn zero(): MessageCopyState;
    fn eql(other: MessageCopyState): bool;
}

export class MessageRingBuffer {
    allocator: std.mem.Allocator,
    buf: List<LogMessage>,
    max_capacity: usize,
    cursor: usize,
    total: usize,
    fn withCapacity(allocator: std.mem.Allocator, cap_val: usize): MessageRingBuffer;
    fn deinit(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn totalReceived(): usize;
    fn hasCapacity(): bool;
    fn pushOverwrite(_: auto, time_ms: i64, level: MessageLevel, origin: &[]u8, text: &[]u8): !void;
    fn clear(_: auto);
    fn copyAll(out: &mut List<LogMessage>);
    fn copyNew(out: &mut List<LogMessage>, previous: MessageCopyState?): MessageCopyState;
    fn latest(): LogMessage?;
    fn countByLevel(level: MessageLevel): usize;
}

export enum SiblingLocation {
    Above,
    Below,
    AboveAndBelow,
    NotFound
}

export class Adjacency {
    levels: [6]SiblingLocation,
    fn default(): Adjacency;
    fn level(): Level;
    fn get(lvl: Level): SiblingLocation?;
    fn set(_: auto, lvl: Level, loc: SiblingLocation);
    fn mergeAt(_: auto, lvl: Level, loc: SiblingLocation);
    fn eql(other: Adjacency): bool;
}

export class Key {
    slots: [6]KeyId?,
    fn default(): Key;
    fn root(): Key;
    fn fromSlice(ids: &[]KeyId): Key;
    fn addChild(child_id: KeyId): Key;
    fn level(): Level;
    fn get(lvl: Level): KeyId?;
    fn parent(): Key;
    fn sharesParentWith(other: Key, parent_level: Level): bool;
    fn isAncestorOf(other: Key): bool;
    fn cmp(other: Key): i8;
    fn eql(other: Key): bool;
    fn lessThan(other: Key): bool;
    fn adjacency(sorted_keys: &[]Key, index: usize): Adjacency;
    fn format(buf: []u8): &[]u8;
}

export class ThroughputDisplay {
    value_change_in_timespan: Step,
    timespan: Duration,
    fn perSecond(steps: Step): ThroughputDisplay;
    fn create(change: Step, span: Duration): ThroughputDisplay;
}

export class DisplayMode {
    bits: u8,
    fn none(): DisplayMode;
    fn withPercentage(): DisplayMode;
    fn withThroughput(): DisplayMode;
    fn withPercentageAndThroughput(): DisplayMode;
    fn hasPercentage(): bool;
    fn hasThroughput(): bool;
    fn andThroughput(): DisplayMode;
    fn andPercentage(): DisplayMode;
}

export enum UnitKind {
    Label,
    Bytes,
    Duration,
    Human,
    Range
}

export class Unit {
    kind: UnitKind,
    name: &[]u8,
    mode: DisplayMode,
    fn label(name: &[]u8): Unit;
    fn labelAndMode(name: &[]u8, mode: DisplayMode): Unit;
    fn bytes(): Unit;
    fn bytesWithMode(mode: DisplayMode): Unit;
    fn duration(): Unit;
    fn human(name: &[]u8): Unit;
    fn humanAndMode(name: &[]u8, mode: DisplayMode): Unit;
    fn range(name: &[]u8): Unit;
    fn displayMode(): DisplayMode;
    fn formatValue(out: &mut List<u8>, value: Step, upper_bound: Step?, throughput: ThroughputDisplay?);
    fn formatThroughput(out: &mut List<u8>, tp: ThroughputDisplay);
}

export fn appendSlice(out: &mut List<u8>, s: &[]u8);
export fn appendUint(out: &mut List<u8>, val: usize);
export fn appendFloat1(out: &mut List<u8>, val: f64);
export fn appendFloat2(out: &mut List<u8>, val: f64);
export fn formatBytesSingle(out: &mut List<u8>, bytes: Step);
export fn formatBytesValue(out: &mut List<u8>, value: Step, upper_bound: Step?);
export fn formatDurationSecs(out: &mut List<u8>, total_secs: Step);
export fn formatDuration(out: &mut List<u8>, d: Duration);
export fn formatHumanNumber(out: &mut List<u8>, value: Step);
export fn formatRangeValue(out: &mut List<u8>, value: Step, upper_bound: Step?, name: &[]u8);
export fn formatPercentage(out: &mut List<u8>, value: Step, upper_bound: Step);
export class DynamicUnit {
    formatter: CustomValueFormatter,
    mode: DisplayMode,
    label: &[]u8,
    fn create(formatter: CustomValueFormatter, label: &[]u8): DynamicUnit;
    fn withMode(formatter: CustomValueFormatter, label: &[]u8, mode: DisplayMode): DynamicUnit;
    fn format(out: &mut List<u8>, value: Step, upper_bound: Step?, tp: ThroughputDisplay?);
}

export class EtaEstimator {
    alpha: f64,
    smoothed_rate: f64,
    has_sample: bool,
    fn new(alpha: f64): EtaEstimator;
    fn default(): EtaEstimator;
    fn observe(_: auto, delta_steps: Step, elapsed: Duration);
    fn estimate(remaining_steps: Step): Duration?;
    fn formatEta(remaining_steps: Step, out: &mut List<u8>);
    fn currentRate(): f64;
    fn reset(_: auto);
}

export class BarStyle {
    left_cap: u8,
    right_cap: u8,
    filled: u8,
    head: u8,
    empty: u8,
    fn ascii(): BarStyle;
    fn equals(): BarStyle;
    fn dots(): BarStyle;
    fn render(out: &mut List<u8>, fraction: f32, width: usize);
}

export fn formatPrecisePercentage(out: &mut List<u8>, value: Step, upper_bound: Step);
export enum ProgressState {
    Running,
    Blocked,
    Halted
}

export class ProgressStateInfo {
    state: ProgressState,
    reason: &[]u8,
    eta_ms: i64?,
    fn running(): ProgressStateInfo;
    fn blocked(reason: &[]u8, eta_ms: i64?): ProgressStateInfo;
    fn halted(reason: &[]u8, eta_ms: i64?): ProgressStateInfo;
}

export class ProgressValue {
    step: Step,
    done_at: Step?,
    unit: Unit?,
    state: ProgressStateInfo,
    fn new(done_at: Step?, unit: Unit?): ProgressValue;
    fn fraction(): f32?;
    fn isComplete(): bool;
    fn remaining(): Step?;
    fn set(_: auto, step: Step);
    fn incBy(_: auto, delta: Step);
    fn inc(_: auto);
}

export class ProgressTask {
    name: &[]u8,
    id: ProgressId,
    progress: ProgressValue?,
    fn create(name: &[]u8, id: ProgressId): ProgressTask;
    fn withProgress(name: &[]u8, id: ProgressId, value: ProgressValue): ProgressTask;
    fn hasProgress(): bool;
}

export class DiscardProgress {
    id: ProgressId,
    fn new(): DiscardProgress;
    fn init(_: auto, _max: Step?, _unit: Unit?);
    fn set(_: auto, _step: Step);
    fn incBy(_: auto, _step: Step);
    fn inc(_: auto);
    fn step(): Step;
    fn setName(_: auto, _name: &[]u8);
    fn name(): &[]u8;
    fn addChild(child_name: &[]u8): DiscardProgress;
    fn addChildWithId(child_name: &[]u8, child_id: ProgressId): DiscardProgress;
    fn message(_: auto, _level: MessageLevel, _msg: &[]u8);
    fn info(_: auto, _msg: &[]u8);
    fn done(_: auto, _msg: &[]u8);
    fn fail(_: auto, _msg: &[]u8);
}

export class StepCounter {
    value: Step,
    fn new(initial: Step): StepCounter;
    fn load(): Step;
    fn store(_: auto, v: Step);
    fn fetchAdd(_: auto, delta: Step): Step;
    fn reset(_: auto);
}

export class LogProgress {
    task_name: &[]u8,
    id: ProgressId,
    max_step: Step?,
    current_step: Step,
    unit: Unit?,
    current_level: usize,
    max_level: usize?,
    lines: List<u8>,
    fn new(task_name: &[]u8, max_level: usize?): LogProgress;
    fn deinit(_: auto);
    fn init(_: auto, max: Step?, unit: Unit?);
    fn set(_: auto, val: Step);
    fn incBy(_: auto, delta: Step);
    fn inc(_: auto);
    fn step(): Step;
    fn setName(_: auto, new_name: &[]u8);
    fn name(): &[]u8;
    fn isWithinMaxLevel(): bool;
    fn emitLine(_: auto, level: MessageLevel, msg: &[]u8);
    fn info(_: auto, msg: &[]u8);
    fn done(_: auto, msg: &[]u8);
    fn fail(_: auto, msg: &[]u8);
    fn showThroughput(_: auto, elapsed: Duration);
    fn output(): &[]u8;
}

export class IoProgressTracker {
    counter: &mut StepCounter,
    total_calls: usize,
    fn attach(counter: &mut StepCounter): IoProgressTracker;
    fn recordBytes(_: auto, n: usize);
    fn bytesTransferred(): Step;
}

export class ThroughputSample {
    elapsed: Duration,
    delta: Step,
}

export class ThroughputState {
    observed: Duration,
    last_value: Step,
    samples: List<ThroughputSample>,
    last_update_duration: Duration,
    precomputed: Step?,
    fn new(value: Step, elapsed: Duration): ThroughputState;
    fn deinit(_: auto);
    fn computeThroughput(_: auto): Step;
    fn update(_: auto, value: Step, elapsed: Duration): ThroughputDisplay?;
    fn current(): ThroughputDisplay?;
}

export class ThroughputEntry {
    key: Key,
    state: ThroughputState,
}

export class Throughput {
    entries: List<ThroughputEntry>,
    last_timestamp_ns: u64?,
    elapsed: Duration?,
    fn new(): Throughput;
    fn deinit(_: auto);
    fn updateElapsedAt(_: auto, now_ns: u64);
    fn setElapsed(_: auto, elapsed: Duration);
    fn updateAndGet(_: auto, key: Key, progress: ProgressValue?): ThroughputDisplay?;
    fn reconcileKeys(_: auto, active_keys: &[]Key);
    fn trackedCount(): usize;
}

export class TreeOptions {
    initial_capacity: usize,
    message_buffer_capacity: usize,
    auto_remove_empty: bool,
    fn default(): TreeOptions;
    fn withInitialCapacity(cap: usize): TreeOptions;
    fn withMessageBufferCapacity(cap: usize): TreeOptions;
    fn create(allocator: std.mem.Allocator): TreeRoot;
}

export class TreeEntry {
    key: Key,
    task: ProgressTask,
    active: bool,
    next_child_id: KeyId,
}

export class SnapshotItem {
    key: Key,
    task: ProgressTask,
}

export class TreeRoot {
    allocator: std.mem.Allocator,
    entries: List<TreeEntry>,
    messages: MessageRingBuffer,
    next_root_child_id: KeyId,
    current_time_ms: i64,
    fn new(allocator: std.mem.Allocator): TreeRoot;
    fn withOptions(allocator: std.mem.Allocator, opts: TreeOptions): TreeRoot;
    fn deinit(_: auto);
    fn setCurrentTimeMs(_: auto, now_ms: i64);
    fn numTasks(): usize;
    fn messagesCapacity(): usize;
    fn findIndex(key: Key): usize?;
    fn addChild(_: auto, name: &[]u8): !TreeItem;
    fn addChildWithId(_: auto, name: &[]u8, id: ProgressId): !TreeItem;
    fn addNestedChild(_: auto, parent_key: Key, name: &[]u8, id: ProgressId): !TreeItem;
    fn insertEntry(_: auto, key: Key, name: &[]u8, id: ProgressId): !void;
    fn removeKey(_: auto, key: Key): bool;
    fn forgetChildren(_: auto, parent_key: Key): usize;
    fn sortedSnapshot(out: &mut List<SnapshotItem>);
    fn copyMessages(out: &mut List<LogMessage>);
    fn copyNewMessages(out: &mut List<LogMessage>, prev: MessageCopyState?): MessageCopyState;
    fn pushMessage(_: auto, level: MessageLevel, origin: &[]u8, text: &[]u8): !void;
}

export class TreeItem {
    root: &mut TreeRoot,
    key: Key,
    fn id(): ProgressId;
    fn name(): &[]u8;
    fn setName(_: auto, new_name: &[]u8): !void;
    fn init(_: auto, max_val: Step?, unit: Unit?);
    fn set(_: auto, val: Step);
    fn incBy(_: auto, delta: Step);
    fn inc(_: auto);
    fn step(): Step;
    fn max(): Step?;
    fn setMax(_: auto, new_max: Step?);
    fn blocked(_: auto, reason: &[]u8, eta_ms: i64?);
    fn halted(_: auto, reason: &[]u8, eta_ms: i64?);
    fn running(_: auto);
    fn addChild(_: auto, child_name: &[]u8): !TreeItem;
    fn addChildWithId(_: auto, child_name: &[]u8, child_id: ProgressId): !TreeItem;
    fn message(_: auto, level: MessageLevel, text: &[]u8): !void;
    fn info(_: auto, text: &[]u8): !void;
    fn done(_: auto, text: &[]u8): !void;
    fn fail(_: auto, text: &[]u8): !void;
    fn close(_: auto);
}

export class DoOrDiscard {
    inner: TreeItem?,
    fn some(item: TreeItem): DoOrDiscard;
    fn discard(): DoOrDiscard;
    fn isEnabled(): bool;
    fn init(_: auto, max_val: Step?, unit: Unit?);
    fn set(_: auto, val: Step);
    fn incBy(_: auto, delta: Step);
    fn inc(_: auto);
    fn step(): Step;
    fn max(): Step?;
    fn setMax(_: auto, new_max: Step?);
    fn name(): &[]u8;
    fn setName(_: auto, new_name: &[]u8): !void;
    fn addChild(_: auto, child_name: &[]u8): !DoOrDiscard;
    fn addChildWithId(_: auto, child_name: &[]u8, id: ProgressId): !DoOrDiscard;
    fn message(_: auto, level: MessageLevel, text: &[]u8): !void;
    fn info(_: auto, text: &[]u8): !void;
    fn done(_: auto, text: &[]u8): !void;
    fn fail(_: auto, text: &[]u8): !void;
    fn close(_: auto);
}

export class ThroughputOnDrop {
    item: TreeItem,
    unit: Unit,
    finished: bool,
    fn wrap(item: TreeItem, unit: Unit): ThroughputOnDrop;
    fn set(_: auto, val: Step);
    fn incBy(_: auto, delta: Step);
    fn inc(_: auto);
    fn step(): Step;
    fn finish(_: auto, elapsed: Duration): !void;
}

export class ProgressReader {
    data: &[]u8,
    pos: usize,
    item: TreeItem?,
    counter: (&mut StepCounter)?,
    fn fromSlice(data: &[]u8, item: TreeItem?): ProgressReader;
    fn withCounter(data: &[]u8, counter: &mut StepCounter): ProgressReader;
    fn read(_: auto, dest: []u8): usize;
    fn remaining(): usize;
    fn isEof(): bool;
}

export class ProgressWriter {
    out: &mut List<u8>,
    written: usize,
    item: TreeItem?,
    counter: (&mut StepCounter)?,
    fn attach(out: &mut List<u8>, item: TreeItem?): ProgressWriter;
    fn withCounter(out: &mut List<u8>, counter: &mut StepCounter): ProgressWriter;
    fn write(_: auto, bytes: &[]u8): usize;
    fn totalWritten(): usize;
}

export class ProgressSummary {
    total_tasks: usize,
    running_tasks: usize,
    blocked_tasks: usize,
    halted_tasks: usize,
    completed_tasks: usize,
    total_steps: Step,
    total_max: Step,
    fn empty(): ProgressSummary;
    fn fromRoot(root: &TreeRoot): ProgressSummary;
    fn overallFraction(): f32?;
}

export enum StreamKind {
    Stderr,
    Stdout,
    Buffer
}

export class LevelFilter {
    min_level: Level,
    max_level: Level,
    fn all(): LevelFilter;
    fn upTo(max_lvl: Level): LevelFilter;
    fn allows(lvl: Level): bool;
}

export class LineOptions {
    stream_kind: StreamKind,
    colored: bool,
    frames_per_second: f32,
    initial_delay_ms: u64,
    throughput: bool,
    keep_running_if_progress_is_empty: bool,
    level_filter: LevelFilter,
    terminal_width: usize,
    hide_cursor: bool,
    timestamp: bool,
    fn default(): LineOptions;
    fn autoConfigure(width: usize, is_tty: bool): LineOptions;
    fn withWidth(width: usize): LineOptions;
    fn withColor(enabled: bool): LineOptions;
}

export class LineState {
    tick: usize,
    last_lines_drawn: usize,
    message_copy_state: MessageCopyState?,
    throughput: Throughput,
    paused: bool,
    fn new(): LineState;
    fn deinit(_: auto);
    fn spinnerChar(): &[]u8;
    fn advanceTick(_: auto);
}

export class LineRenderer {
    options: LineOptions,
    state: LineState,
    fn new(options: LineOptions): LineRenderer;
    fn deinit(_: auto);
    fn renderFrame(_: auto, root: &mut TreeRoot, elapsed: Duration, out: &mut List<u8>): usize;
    fn renderMessageLine(out: &mut List<u8>, msg: LogMessage);
    fn renderTaskLine(out: &mut List<u8>, key: Key, task: ProgressTask, adj: Adjacency, tp: ThroughputDisplay?);
    fn renderProgressBar(out: &mut List<u8>, fraction: f32, bar_width: usize);
    fn clearPreviousFrame(out: &mut List<u8>);
}

export enum LineStepOutcome {
    WaitingInitialDelay,
    Rendered,
    FinishedEmpty,
    Stopped
}

export class TerminalCapabilities {
    is_tty: bool,
    supports_color: bool,
    supports_unicode: bool,
    width: usize,
    height: usize,
    fn headless(width: usize): TerminalCapabilities;
    fn standardTty(width: usize, height: usize): TerminalCapabilities;
    fn toLineOptions(): LineOptions;
}

export class LineEngineStats {
    frames_rendered: usize,
    total_lines_written: usize,
    peak_tasks: usize,
    total_elapsed_ns: u64,
    fn zero(): LineEngineStats;
    fn averageFps(): f64;
}

export class LineEngine {
    renderer: LineRenderer,
    stats: LineEngineStats,
    elapsed_since_start_ms: u64,
    cursor_hidden: bool,
    running: bool,
    frame_interval_ms: u64,
    fn start(options: LineOptions): LineEngine;
    fn deinit(_: auto);
    fn isRunning(): bool;
    fn frameInterval(): Duration;
    fn step(_: auto, root: &mut TreeRoot, delta: Duration, out: &mut List<u8>): LineStepOutcome;
    fn shutdown(_: auto, out: &mut List<u8>);
    fn shutdownAndFlush(_: auto, root: &mut TreeRoot, out: &mut List<u8>);
}

export fn stripAnsiCodes(input: &[]u8, out: &mut List<u8>);
export fn visibleWidth(input: &[]u8): usize;
export fn fitToWidth(text: &[]u8, max_width: usize, out: &mut List<u8>);
export class LineColumnBudget {
    name_width: usize,
    bar_width: usize,
    metric_width: usize,
    fn compute(terminal_width: usize): LineColumnBudget;
}

export enum TuiColor {
    Reset,
    Black,
    Red,
    Green,
    Yellow,
    Blue,
    Magenta,
    Cyan,
    White,
    BrightBlack,
    BrightRed,
    BrightGreen,
    BrightYellow,
    BrightBlue,
    BrightMagenta,
    BrightCyan,
    BrightWhite
}

export class CellStyle {
    fg: TuiColor,
    bg: TuiColor,
    bold: bool,
    dim: bool,
    reversed: bool,
    fn default(): CellStyle;
    fn fgColor(fg: TuiColor): CellStyle;
    fn boldFg(fg: TuiColor): CellStyle;
    fn withBg(bg: TuiColor): CellStyle;
    fn withBold(enabled: bool): CellStyle;
    fn withDim(enabled: bool): CellStyle;
    fn withReversed(enabled: bool): CellStyle;
}

export class Cell {
    ch: u8,
    style: CellStyle,
    fn blank(): Cell;
    fn of(ch: u8, style: CellStyle): Cell;
}

export class Rect {
    x: u16,
    y: u16,
    width: u16,
    height: u16,
    fn create(x: u16, y: u16, width: u16, height: u16): Rect;
    fn right(): u16;
    fn bottom(): u16;
    fn area(): usize;
    fn isEmpty(): bool;
    fn inner(margin: u16): Rect;
    fn splitVertical(top_height: u16): RectPair;
    fn splitHorizontal(left_width: u16): RectPair;
}

export class RectPair {
    first: Rect,
    second: Rect,
}

export class CellBuffer {
    width: u16,
    height: u16,
    cells: List<Cell>,
    fn new(width: u16, height: u16): CellBuffer;
    fn deinit(_: auto);
    fn bounds(): Rect;
    fn clear(_: auto);
    fn resize(_: auto, new_width: u16, new_height: u16);
    fn setCell(_: auto, x: u16, y: u16, ch: u8, style: CellStyle);
    fn getCell(x: u16, y: u16): Cell?;
    fn drawText(_: auto, x: u16, y: u16, text: &[]u8, style: CellStyle, max_width: u16): u16;
    fn fillRect(_: auto, area: Rect, ch: u8, style: CellStyle);
    fn drawBox(_: auto, area: Rect, title: &[]u8, border_style: CellStyle, title_style: CellStyle);
    fn toPlainText(out: &mut List<u8>);
    fn copyRow(y: u16, out: &mut List<u8>);
}

export class TuiOptions {
    title: &[]u8,
    frames_per_second: f32,
    stop_if_progress_missing: bool,
    throughput: bool,
    recompute_column_width_every_nth_frame: usize,
    hide_info_messages: bool,
    initial_window_width: u16,
    initial_window_height: u16,
    fn default(): TuiOptions;
    fn withTitle(title: &[]u8): TuiOptions;
    fn withSize(width: u16, height: u16): TuiOptions;
}

export enum TuiEventKind {
    Tick,
    Resize,
    ScrollUp,
    ScrollDown,
    PageUp,
    PageDown,
    ToggleMessages,
    ToggleHelp,
    TogglePause,
    ToggleHideInfo,
    SetTitle,
    Quit
}

export class TuiEvent {
    kind: TuiEventKind,
    width: u16,
    height: u16,
    title: &[]u8,
    fn simple(kind: TuiEventKind): TuiEvent;
    fn resize(width: u16, height: u16): TuiEvent;
    fn setTitle(title: &[]u8): TuiEvent;
}

export class TuiState {
    title: &[]u8,
    frame_count: usize,
    progress_scroll: usize,
    message_scroll: usize,
    show_messages: bool,
    show_help: bool,
    paused: bool,
    hide_info_messages: bool,
    should_quit: bool,
    throughput: Throughput,
    fn fromOptions(opts: TuiOptions): TuiState;
    fn deinit(_: auto);
    fn handleEvent(_: auto, ev: TuiEvent, buffer: &mut CellBuffer);
}

export class TuiRenderer {
    options: TuiOptions,
    state: TuiState,
    buffer: CellBuffer,
    fn new(options: TuiOptions): TuiRenderer;
    fn deinit(_: auto);
    fn dispatch(_: auto, ev: TuiEvent);
    fn drawAll(_: auto, root: &mut TreeRoot, elapsed: Duration);
    fn drawProgressPane(_: auto, area: Rect, snap: &[]SnapshotItem);
    fn drawProgressRow(_: auto, x: u16, y: u16, width: u16, key: Key, task: ProgressTask, adj: Adjacency, tp: ThroughputDisplay?);
    fn drawMessagesPane(_: auto, area: Rect, msgs: &[]LogMessage);
    fn drawMessageRow(_: auto, x: u16, y: u16, width: u16, msg: LogMessage);
    fn drawInformationBar(_: auto, area: Rect, summary: ProgressSummary, msg_count: usize);
    fn dumpText(out: &mut List<u8>);
}

export fn ansiFgCode(color: TuiColor): &[]u8;
export fn ansiBgCode(color: TuiColor): &[]u8;
export fn styleEql(a: CellStyle, b: CellStyle): bool;
export fn cellEql(a: Cell, b: Cell): bool;
export fn emitCellStyle(out: &mut List<u8>, style: CellStyle);
export fn emitMoveCursor(out: &mut List<u8>, x: u16, y: u16);
export class AnsiDiffEncoder {
    prev: CellBuffer,
    has_prev: bool,
    fn new(width: u16, height: u16): AnsiDiffEncoder;
    fn deinit(_: auto);
    fn encodeDiff(_: auto, current: &CellBuffer, out: &mut List<u8>): usize;
}

export class TuiInputParser {
    bytes_parsed: usize,
    fn new(): TuiInputParser;
    fn parse(_: auto, input: &[]u8): TuiEvent?;
}

export fn drawHelpOverlay(buffer: &mut CellBuffer);
export class TuiEngine {
    renderer: TuiRenderer,
    encoder: AnsiDiffEncoder,
    input_parser: TuiInputParser,
    fn start(options: TuiOptions): TuiEngine;
    fn deinit(_: auto);
    fn feedInput(_: auto, raw_bytes: &[]u8): bool;
    fn shouldQuit(): bool;
    fn renderTick(_: auto, root: &mut TreeRoot, elapsed: Duration, ansi_out: &mut List<u8>): usize;
}

