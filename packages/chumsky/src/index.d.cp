// Type definitions for CP

export enum SpanOrder {
    Less,
    Equal,
    Greater
}

export class SimpleSpan {
    start: usize,
    end: usize,
    context: usize,
    fn init(context: usize, start: usize, end: usize): SimpleSpan;
    fn new(start: usize, end: usize): SimpleSpan;
    fn splat(offset: usize): SimpleSpan;
    fn splatWithContext(context: usize, offset: usize): SimpleSpan;
    fn full(total_len: usize): SimpleSpan;
    fn getStart(): usize;
    fn getEnd(): usize;
    fn getContext(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(offset: usize): bool;
    fn containsInclusive(offset: usize): bool;
    fn containsSpan(other: SimpleSpan): bool;
    fn overlaps(other: SimpleSpan): bool;
    fn touches(other: SimpleSpan): bool;
    fn unionWith(other: SimpleSpan): SimpleSpan;
    fn intersection(other: SimpleSpan): SimpleSpan?;
    fn toEnd(other: SimpleSpan): SimpleSpan;
    fn toStart(): SimpleSpan;
    fn atEnd(): SimpleSpan;
    fn shift(delta: usize): SimpleSpan;
    fn shiftBack(delta: usize): SimpleSpan;
    fn withContext(ctx: usize): SimpleSpan;
    fn clamp(max_len: usize): SimpleSpan;
    fn sliceOf(source: &[]u8): &[]u8;
    fn eq(other: SimpleSpan): bool;
    fn cmp(other: SimpleSpan): SpanOrder;
    fn hash(): u64;
    fn formatInto(buf: []u8): &[]u8;
}

export fn simpleSpan(start: usize, end: usize): SimpleSpan;
export fn simpleSpanWithCtx(context: usize, start: usize, end: usize): SimpleSpan;
export trait Span {
    fn getStart(): usize;
    fn getEnd(): usize;
    fn getContext(): usize;
}

export class SpanRange {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): SpanRange;
    fn toSimpleSpan(): SimpleSpan;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(offset: usize): bool;
    fn eq(other: SpanRange): bool;
}

export class Spanned {
    inner: T,
    span: SimpleSpan,
    fn init(inner: T, span: SimpleSpan): Spanned<T>;
    fn intoInner(): T;
    fn getSpan(): SimpleSpan;
    fn withSpan(new_span: SimpleSpan): Spanned<T>;
}

export fn withSpan(comptime T: type, value: T, span: SimpleSpan): Spanned(T);
export class SpannedStr {
    text: string,
    span: SimpleSpan,
    fn init(text: string, span: SimpleSpan): SpannedStr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eq(other: SpannedStr): bool;
}

export class LineCol {
    line: usize,
    col: usize,
    byte_offset: usize,
    fn init(line: usize, col: usize, byte_offset: usize): LineCol;
    fn eq(other: LineCol): bool;
    fn formatInto(buf: []u8): &[]u8;
}

export class LineColSpan {
    start: LineCol,
    end: LineCol,
    fn init(start: LineCol, end: LineCol): LineColSpan;
    fn isSingleLine(): bool;
    fn lineCount(): usize;
}

export class SourceMap {
    source: string,
    line_starts: std.ArrayListUnmanaged(usize),
    name: string,
    fn init(alloc: std.mem.Allocator, source: string): !SourceMap;
    fn initNamed(alloc: std.mem.Allocator, name: string, source: string): !SourceMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn lineCount(): usize;
    fn lineCol(offset: usize): LineCol;
    fn spanToLineCol(span: SimpleSpan): LineColSpan;
    fn lineText(line_num: usize): string?;
    fn lineSpan(line_num: usize): SimpleSpan?;
    fn slice(span: SimpleSpan): string;
    fn formatSnippet(alloc: std.mem.Allocator, span: SimpleSpan, message: string): ![]u8;
}

export class SpanContextRegistry {
    sources: std.ArrayListUnmanaged(SourceMap),
    fn init(): SpanContextRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addSource(_: auto, alloc: std.mem.Allocator, name: string, source: string): !usize;
    fn get(ctx_id: usize): SourceMap?;
    fn resolveSlice(span: SimpleSpan): string?;
    fn count(): usize;
}

export enum EitherSide {
    Left,
    Right
}

export class Either {
    side: EitherSide,
    left_val: L?,
    right_val: R?,
    fn left(val: L): Either<L, R>;
    fn right(val: R): Either<L, R>;
    fn isLeft(): bool;
    fn isRight(): bool;
    fn asLeft(): L?;
    fn asRight(): R?;
    fn unwrapLeft(): L;
    fn unwrapRight(): R;
    fn leftOr(default_val: L): L;
    fn rightOr(default_val: R): R;
    fn flip(): Either<R, L>;
}

export class MaybeRef {
    is_owned: bool,
    val: T?,
    ptr: *&T!?,
    fn fromVal(v: T): MaybeRef<T>;
    fn fromRef(p: *&T!): MaybeRef<T>;
    fn isVal(): bool;
    fn isRef(): bool;
    fn get(): T;
    fn intoInner(): T;
}

export class MaybeMut {
    is_owned: bool,
    val: T?,
    ptr: *T!?,
    fn fromVal(v: T): MaybeMut<T>;
    fn fromRef(p: *T!): MaybeMut<T>;
    fn isVal(): bool;
    fn isRef(): bool;
    fn get(): T;
    fn set(_: auto, value: T);
}

export class CowStr {
    data: string,
    owned: bool,
    fn borrowed(s: string): CowStr;
    fn fromOwned(s: []u8): CowStr;
    fn cloneInto(alloc: std.mem.Allocator, s: string): !CowStr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asStr(): string;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isOwned(): bool;
    fn eq(other: CowStr): bool;
    fn eqStr(other: string): bool;
    fn clone(alloc: std.mem.Allocator): !CowStr;
    fn hash(): u64;
}

export enum ParseMode {
    Emit,
    Check
}

export enum ErrorDetail {
    Empty,
    Cheap,
    Simple,
    Rich
}

export class ParserExtra {
    error_detail: ErrorDetail,
    context_id: usize,
    context_tag: string,
    enable_recovery: bool,
    enable_memo: bool,
    enable_trace: bool,
    max_recursion_depth: usize,
    max_errors: usize,
    fn defaultExtra(): ParserExtra;
    fn withErrorDetail(detail: ErrorDetail): ParserExtra;
    fn withContext(ctx_id: usize, tag: string): ParserExtra;
    fn fast(): ParserExtra;
    fn memoised(): ParserExtra;
    fn traced(): ParserExtra;
    fn withMaxRecursion(depth: usize): ParserExtra;
    fn withMaxErrors(limit: usize): ParserExtra;
    fn withRecovery(enabled: bool): ParserExtra;
}

export enum ParseValueKind {
    Unit,
    Bool,
    Int,
    UInt,
    Float,
    Byte,
    Char,
    Str,
    OwnedStr,
    Bytes,
    Span,
    Spanned,
    Pair,
    List,
    KeyValue,
    Map,
    Optional,
    EitherLeft,
    EitherRight,
    Tagged,
    ErrorPlaceholder
}

export class ParseEntry {
    key: string,
    value: ParseValue,
}

export class TaggedValue {
    tag: string,
    children: []ParseValue,
}

export class ParsePair {
    first: *ParseValue!,
    second: *ParseValue!,
}

export class SpannedValue {
    inner: *ParseValue!,
    span: SimpleSpan,
}

export enum ParseValue {
    Unit,
    Bool,
    Int,
    UInt,
    Float,
    Byte,
    Char,
    Str,
    OwnedStr,
    Bytes,
    Span,
    Spanned,
    Pair,
    List,
    Map,
    Optional,
    EitherLeft,
    EitherRight,
    Tagged,
    ErrorPlaceholder
}

export class EmptyErr {
    _unused: u8,
    fn defaultErr(): EmptyErr;
    fn merge(other: EmptyErr): EmptyErr;
    fn eq(other: EmptyErr): bool;
    fn formatInto(buf: []u8): &[]u8;
}

export class Cheap {
    span: SimpleSpan,
    fn init(span: SimpleSpan): Cheap;
    fn getSpan(): SimpleSpan;
    fn merge(other: Cheap): Cheap;
    fn eq(other: Cheap): bool;
    fn formatInto(buf: []u8): &[]u8;
}

export class Simple {
    span: SimpleSpan,
    found: string?,
    found_byte: u8?,
    fn init(found: string?, span: SimpleSpan): Simple;
    fn fromByte(found_b: u8?, span: SimpleSpan): Simple;
    fn getSpan(): SimpleSpan;
    fn getFound(): string?;
    fn getFoundByte(): u8?;
    fn isEndOfInput(): bool;
    fn merge(other: Simple): Simple;
    fn eq(other: Simple): bool;
    fn formatInto(buf: []u8): &[]u8;
}

export enum RichPattern {
    Token,
    Byte,
    Char,
    Label,
    Identifier,
    SomethingElse,
    EndOfInput
}

export enum RichReasonKind {
    ExpectedFound,
    Custom
}

export class RichContext {
    label: RichPattern,
    span: SimpleSpan,
    fn init(label: RichPattern, span: SimpleSpan): RichContext;
    fn eq(other: RichContext): bool;
}

export class RichReason {
    kind: RichReasonKind,
    expected: std.ArrayListUnmanaged(RichPattern),
    found: RichPattern?,
    custom_msg: CowStr,
    fn expectedFound(alloc: std.mem.Allocator, expected_slice: &[]RichPattern, found: RichPattern?): !RichReason;
    fn expectedOne(alloc: std.mem.Allocator, pat: RichPattern, found: RichPattern?): !RichReason;
    fn custom(msg: string): RichReason;
    fn customOwned(alloc: std.mem.Allocator, msg: string): !RichReason;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isCustom(): bool;
    fn isExpectedFound(): bool;
    fn getMessage(): string?;
    fn addExpected(_: auto, alloc: std.mem.Allocator, pat: RichPattern): !void;
    fn replaceExpected(_: auto, alloc: std.mem.Allocator, pat: RichPattern): !void;
    fn mergeWith(_: auto, alloc: std.mem.Allocator, other: RichReason): !void;
    fn clone(alloc: std.mem.Allocator): !RichReason;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class Rich {
    span: SimpleSpan,
    reason: RichReason,
    contexts: std.ArrayListUnmanaged(RichContext),
    fn expectedFound(alloc: std.mem.Allocator, expected_slice: &[]RichPattern, found: RichPattern?, span: SimpleSpan): !Rich;
    fn expectedOne(alloc: std.mem.Allocator, pat: RichPattern, found: RichPattern?, span: SimpleSpan): !Rich;
    fn custom(span: SimpleSpan, msg: string): Rich;
    fn customOwned(alloc: std.mem.Allocator, span: SimpleSpan, msg: string): !Rich;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getSpan(): SimpleSpan;
    fn getFound(): RichPattern?;
    fn expectedItems(): &[]RichPattern;
    fn contextItems(): &[]RichContext;
    fn pushContext(_: auto, alloc: std.mem.Allocator, label: RichPattern, ctx_span: SimpleSpan): !void;
    fn labelWith(_: auto, alloc: std.mem.Allocator, label: RichPattern): !void;
    fn mergeWith(_: auto, alloc: std.mem.Allocator, other: Rich): !void;
    fn clone(alloc: std.mem.Allocator): !Rich;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn formatWithSource(alloc: std.mem.Allocator, source_map: SourceMap): ![]u8;
}

export class ErrorBag {
    items: std.ArrayListUnmanaged(Rich),
    alt_error: Rich?,
    max_errors: usize,
    fn init(max_errors: usize): ErrorBag;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn hasErrors(): bool;
    fn emit(_: auto, alloc: std.mem.Allocator, err_val: &mut Rich): !void;
    fn mergeAlt(_: auto, alloc: std.mem.Allocator, err_val: &mut Rich): !void;
    fn takeAlt(_: auto): Rich?;
    fn truncate(_: auto, alloc: std.mem.Allocator, saved_len: usize);
    fn formatAll(alloc: std.mem.Allocator): ![]u8;
}

export enum DebugInfoOverride {
    None,
    Name,
    Hidden
}

export class LabelConfig {
    label: RichPattern,
    is_context: bool,
    override_debug: DebugInfoOverride,
    override_expected: bool,
    fn expected(name: string): LabelConfig;
    fn context(name: string): LabelConfig;
    fn expectedAndContext(name: string): LabelConfig;
    fn fromPattern(pat: RichPattern): LabelConfig;
    fn asContext(): LabelConfig;
    fn withHiddenDebug(): LabelConfig;
    fn applyToError(alloc: std.mem.Allocator, err_val: &mut Rich, parser_span: SimpleSpan): !void;
}

export class LabelFrame {
    config: LabelConfig,
    start_offset: usize,
    context_id: usize,
    fn init(config: LabelConfig, start_offset: usize, context_id: usize): LabelFrame;
    fn makeSpan(end_offset: usize): SimpleSpan;
}

export class LabelStack {
    frames: std.ArrayListUnmanaged(LabelFrame),
    fn init(): LabelStack;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, config: LabelConfig, start_offset: usize, ctx_id: usize): !void;
    fn pop(_: auto): LabelFrame?;
    fn depth(): usize;
    fn isEmpty(): bool;
    fn top(): LabelFrame?;
    fn decorateError(alloc: std.mem.Allocator, err_val: &mut Rich, current_offset: usize): !void;
    fn truncate(_: auto, saved_depth: usize);
}

export class LabelledSpec {
    inner_id: usize,
    config: LabelConfig,
    fn init(inner_id: usize, label_name: string): LabelledSpec;
    fn withConfig(inner_id: usize, cfg: LabelConfig): LabelledSpec;
    fn asContext(): LabelledSpec;
}

export trait LabelError {
    fn labelWith(_: auto, alloc: std.mem.Allocator, label: RichPattern): !void;
    fn pushContext(_: auto, alloc: std.mem.Allocator, label: RichPattern, span: SimpleSpan): !void;
}

export enum InspectorEventKind {
    TokenConsumed,
    CheckpointSaved,
    CheckpointRewound,
    StateUpdated,
    ErrorEmitted,
    RecoveryTriggered
}

export class InspectorEvent {
    kind: InspectorEventKind,
    offset: usize,
    span: SimpleSpan,
    tag: string,
    token_byte: u8,
    fn token(offset: usize, b: u8): InspectorEvent;
    fn saved(offset: usize): InspectorEvent;
    fn rewound(offset: usize): InspectorEvent;
    fn stateUpdate(offset: usize, tag: string): InspectorEvent;
}

export class SimpleState {
    value: T,
    fn init(initial: T): SimpleState<T>;
    fn get(): T;
    fn set(_: auto, next_val: T);
    fn save(): usize;
    fn rewind(_: auto, checkpoint: usize);
}

export class RollbackState {
    value: T,
    history: std.ArrayListUnmanaged(T),
    fn init(initial: T): RollbackState<T>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(): T;
    fn set(_: auto, next_val: T);
    fn save(_: auto, alloc: std.mem.Allocator): !usize;
    fn rewind(_: auto, checkpoint: usize);
    fn historyDepth(): usize;
}

export class TruncateState {
    items: std.ArrayListUnmanaged(T),
    fn init(): TruncateState<T>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, item: T): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]T;
    fn save(): usize;
    fn rewind(_: auto, checkpoint: usize);
    fn clear(_: auto);
}

export class ParserState {
    int_val: i64,
    indent_level: usize,
    indent_stack: std.ArrayListUnmanaged(usize),
    flags: u64,
    tag: string,
    tokens_consumed: usize,
    checkpoints_saved: usize,
    rewinds: usize,
    record_events: bool,
    events: std.ArrayListUnmanaged(InspectorEvent),
    fn init(): ParserState;
    fn withInt(v: i64): ParserState;
    fn recording(): ParserState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn onToken(_: auto, alloc: std.mem.Allocator, offset: usize, b: u8): !void;
    fn onSave(_: auto, alloc: std.mem.Allocator, offset: usize): !StateCheckpoint;
    fn onRewind(_: auto, alloc: std.mem.Allocator, offset: usize, cp: StateCheckpoint): !void;
    fn pushIndent(_: auto, alloc: std.mem.Allocator, level: usize): !void;
    fn popIndent(_: auto): usize?;
    fn currentIndent(): usize;
    fn setFlag(_: auto, bit: u6);
    fn clearFlag(_: auto, bit: u6);
    fn hasFlag(bit: u6): bool;
    fn eventCount(): usize;
}

export class StateCheckpoint {
    int_val: i64,
    indent_level: usize,
    indent_depth: usize,
    flags: u64,
    tag: string,
}

export enum DebugNodeKind {
    Token,
    OneOf,
    NoneOf,
    Any,
    End,
    Empty,
    Seq,
    Choice,
    Repeat,
    Optional,
    Negated,
    Lookahead,
    Labelled,
    Recursive,
    Pratt,
    Regex,
    Custom
}

export class DebugNode {
    kind: DebugNodeKind,
    label: string,
    min_rep: usize,
    max_rep: usize?,
    children: std.ArrayListUnmanaged(DebugNode),
    fn token(text: string): DebugNode;
    fn labelNode(name: string): DebugNode;
    fn endNode(): DebugNode;
    fn emptyNode(): DebugNode;
    fn anyNode(): DebugNode;
    fn custom(name: string): DebugNode;
    fn regexNode(pat: string): DebugNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addChild(_: auto, alloc: std.mem.Allocator, child: DebugNode): !void;
    fn toEbnf(alloc: std.mem.Allocator): ![]u8;
    fn writeEbnf(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), depth: usize): !void;
}

export enum TraceEventKind {
    Enter,
    ExitOk,
    ExitErr,
    MemoHit,
    Recover
}

export class TraceEvent {
    kind: TraceEventKind,
    parser_id: usize,
    name: string,
    depth: usize,
    offset: usize,
    span: SimpleSpan,
    fn enter(parser_id: usize, name: string, depth: usize, offset: usize): TraceEvent;
    fn exitOk(parser_id: usize, name: string, depth: usize, span: SimpleSpan): TraceEvent;
    fn exitErr(parser_id: usize, name: string, depth: usize, offset: usize): TraceEvent;
    fn memoHit(parser_id: usize, name: string, depth: usize, offset: usize): TraceEvent;
    fn recover(parser_id: usize, name: string, depth: usize, span: SimpleSpan): TraceEvent;
}

export class DebugTrace {
    events: std.ArrayListUnmanaged(TraceEvent),
    enabled: bool,
    max_events: usize,
    fn init(enabled: bool): DebugTrace;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn record(_: auto, alloc: std.mem.Allocator, ev: TraceEvent): !void;
    fn len(): usize;
    fn clear(_: auto);
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class Cursor {
    offset: usize,
    token_index: usize,
    fn init(offset: usize): Cursor;
    fn withIndex(offset: usize, token_index: usize): Cursor;
    fn inner(): usize;
    fn eq(other: Cursor): bool;
    fn isBefore(other: Cursor): bool;
    fn isAfter(other: Cursor): bool;
}

export class Checkpoint {
    cursor: Cursor,
    err_count: usize,
    label_depth: usize,
    state_cp: StateCheckpoint,
    context_id: usize,
    fn init(cursor: Cursor, err_count: usize, label_depth: usize, state_cp: StateCheckpoint, ctx_id: usize): Checkpoint;
    fn getCursor(): Cursor;
    fn offset(): usize;
}

export class SpannedToken {
    tag: u32,
    text: string,
    span: SimpleSpan,
    fn init(tag: u32, text: string, span: SimpleSpan): SpannedToken;
    fn eq(other: SpannedToken): bool;
}

export enum InputKind {
    Str,
    Bytes,
    SpannedTokens,
    Mapped,
    Stream
}

export class StrInput {
    source: string,
    context_id: usize,
    fn init(source: string): StrInput;
    fn withContext(source: string, ctx_id: usize): StrInput;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(start: usize, end: usize): string;
    fn sliceFrom(start: usize): string;
    fn peekChar(offset: usize): u32?;
    fn nextCharLen(offset: usize): usize;
    fn peekByte(offset: usize): u8?;
    fn startsWithAt(offset: usize, prefix: string): bool;
    fn spanSince(start: usize, end: usize): SimpleSpan;
    fn eoi(): SimpleSpan;
}

export class SliceInput {
    bytes: &[]u8,
    context_id: usize,
    fn init(bytes: &[]u8): SliceInput;
    fn withContext(bytes: &[]u8, ctx_id: usize): SliceInput;
    fn len(): usize;
    fn isEmpty(): bool;
    fn peek(offset: usize): u8?;
    fn slice(start: usize, end: usize): &[]u8;
    fn startsWithAt(offset: usize, prefix: &[]u8): bool;
    fn spanSince(start: usize, end: usize): SimpleSpan;
    fn eoi(): SimpleSpan;
}

export class SpannedInput {
    tokens: &[]SpannedToken,
    eoi_span: SimpleSpan,
    fn init(tokens: &[]SpannedToken, eoi_span: SimpleSpan): SpannedInput;
    fn len(): usize;
    fn isEmpty(): bool;
    fn peek(index: usize): SpannedToken?;
    fn tokenSpan(index: usize): SimpleSpan;
    fn spanBetween(start_idx: usize, end_idx: usize): SimpleSpan;
}

export class MappedSpan {
    base_offset: usize,
    context_id: usize,
    scale: usize,
    fn init(base_offset: usize, context_id: usize): MappedSpan;
    fn mapSpan(sp: SimpleSpan): SimpleSpan;
}

export class WithContext {
    source: string,
    context_id: usize,
    fn init(source: string, context_id: usize): WithContext;
    fn toStrInput(): StrInput;
}

export class MappedInput {
    source: &[]u8,
    eoi_span: SimpleSpan,
    map_fn: ((u8) => u8)?,
    fn init(source: &[]u8, map_fn: ((u8) => u8)?): MappedInput;
    fn len(): usize;
    fn peek(offset: usize): u8?;
}

export class IoInput {
    buffer: std.ArrayListUnmanaged(u8),
    context_id: usize,
    finished: bool,
    fn init(): IoInput;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn feed(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !void;
    fn markEof(_: auto);
    fn isFinished(): bool;
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn toStrInput(): StrInput;
}

export class Input {
    kind: InputKind,
    data: &[]u8,
    tokens: &[]SpannedToken,
    context_id: usize,
    eoi_span: SimpleSpan,
    byte_map: ((u8) => u8)?,
    fn fromStr(source: string): Input;
    fn fromStrWithContext(source: string, ctx_id: usize): Input;
    fn fromBytes(bytes: &[]u8): Input;
    fn fromTokens(tokens: &[]SpannedToken, eoi_span: SimpleSpan): Input;
    fn fromMapped(bytes: &[]u8, map_fn: (u8) => u8): Input;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(start: usize, end: usize): &[]u8;
    fn spanSince(start: usize, end: usize): SimpleSpan;
    fn makeFoundPattern(offset: usize): RichPattern?;
}

export class Emitter {
    alloc: std.mem.Allocator,
    errors: *ErrorBag!,
    fn init(alloc: std.mem.Allocator, errors: *ErrorBag!): Emitter;
    fn emit(err_val: &mut Rich): !void;
    fn emitCustom(span: SimpleSpan, msg: string): !void;
}

export class MapExtra {
    span: SimpleSpan,
    slice_text: &[]u8,
    context_id: usize,
    state: *ParserState!,
    fn init(span: SimpleSpan, slice_text: &[]u8, ctx_id: usize, state: *ParserState!): MapExtra;
    fn getSpan(): SimpleSpan;
    fn slice(): &[]u8;
    fn getContext(): usize;
    fn getStateInt(): i64;
    fn setStateInt(val: i64);
}

export class InputRef {
    alloc: std.mem.Allocator,
    input: Input,
    cursor: Cursor,
    extra: ParserExtra,
    mode: ParseMode,
    errors: ErrorBag,
    labels: LabelStack,
    state: ParserState,
    trace: DebugTrace,
    recursion_depth: usize,
    fn init(alloc: std.mem.Allocator, input: Input, extra: ParserExtra): InputRef;
    fn deinit(_: auto);
    fn offset(): usize;
    fn remainingLen(): usize;
    fn isAtEnd(): bool;
    fn remaining(): &[]u8;
    fn save(_: auto): !Checkpoint;
    fn rewind(_: auto, cp: Checkpoint): !void;
    fn rewindCursorOnly(_: auto, cp: Checkpoint);
    fn peekByte(): u8?;
    fn peekChar(): u32?;
    fn peekToken(): SpannedToken?;
    fn nextByte(_: auto): !u8?;
    fn nextChar(_: auto): !u32?;
    fn nextToken(_: auto): SpannedToken?;
    fn skip(_: auto, n: usize);
    fn sliceSince(start_cursor: Cursor): &[]u8;
    fn spanSince(start_cursor: Cursor): SimpleSpan;
    fn currentTokenSpan(): SimpleSpan;
    fn addExpectedError(_: auto, pat: RichPattern): !void;
    fn emitCustomError(_: auto, span: SimpleSpan, msg: string): !void;
    fn makeMapExtra(_: auto, start_cursor: Cursor): MapExtra;
}

export enum TokenKind {
    Ident,
    Int,
    Float,
    Str,
    Char,
    Punct,
    Keyword,
    Whitespace,
    Newline,
    Comment,
    Custom,
    Eof
}

export class Token {
    kind: TokenKind,
    tag: u32,
    lexeme: string,
    span: SimpleSpan,
    fn init(kind: TokenKind, lexeme: string, span: SimpleSpan): Token;
    fn withTag(kind: TokenKind, tag: u32, lexeme: string, span: SimpleSpan): Token;
    fn toSpannedToken(): SpannedToken;
    fn eq(other: Token): bool;
}

export class Stream {
    tokens: std.ArrayListUnmanaged(SpannedToken),
    eoi_span: SimpleSpan,
    position: usize,
    fn init(): Stream;
    fn fromSlice(alloc: std.mem.Allocator, items: &[]SpannedToken, eoi: SimpleSpan): !Stream;
    fn fromRichTokens(alloc: std.mem.Allocator, items: &[]Token, eoi: SimpleSpan): !Stream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, tok: SpannedToken): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn peek(): SpannedToken?;
    fn next(_: auto): SpannedToken?;
    fn reset(_: auto);
    fn remaining(): usize;
    fn asInput(): Input;
    fn remapSpans(_: auto, delta: usize, ctx_id: usize);
}

export class IterStream {
    ctx: *auto!?,
    next_fn: (*auto!?) => SpannedToken?,
    buffer: std.ArrayListUnmanaged(SpannedToken),
    exhausted: bool,
    eoi_span: SimpleSpan,
    fn init(ctx: *auto!?, next_fn: (*auto!?) => SpannedToken?, eoi_span: SimpleSpan): IterStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pull(_: auto, alloc: std.mem.Allocator, limit: usize): !usize;
    fn drainAll(_: auto, alloc: std.mem.Allocator): !usize;
    fn bufferedLen(): usize;
    fn isExhausted(): bool;
    fn asInput(): Input;
}

export class ChunkedStream {
    chunks: std.ArrayListUnmanaged([]const u8),
    flat: std.ArrayListUnmanaged(u8),
    dirty: bool,
    context_id: usize,
    fn init(): ChunkedStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushChunk(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !void;
    fn chunkCount(): usize;
    fn totalBytes(): usize;
    fn materialize(_: auto, alloc: std.mem.Allocator): !Input;
}

export class RepeatBounds {
    min: usize,
    max: usize?,
    allow_leading: bool,
    allow_trailing: bool,
    fn zeroOrMore(): RepeatBounds;
    fn oneOrMore(): RepeatBounds;
    fn exactly(n: usize): RepeatBounds;
    fn atLeast(n: usize): RepeatBounds;
    fn atMost(n: usize): RepeatBounds;
    fn between(min_n: usize, max_n: usize): RepeatBounds;
    fn withAtLeast(n: usize): RepeatBounds;
    fn withAtMost(n: usize): RepeatBounds;
    fn withExactly(n: usize): RepeatBounds;
    fn withAllowLeading(allow: bool): RepeatBounds;
    fn withAllowTrailing(allow: bool): RepeatBounds;
    fn hasReachedMax(count: usize): bool;
    fn satisfiesMin(count: usize): bool;
    fn isExact(): bool;
}

export enum ContainerKind {
    List,
    String,
    Count,
    Discard,
    First,
    Last,
    Map,
    Set
}

export class ContainerAccumulator {
    kind: ContainerKind,
    list: std.ArrayListUnmanaged(ParseValue),
    text: std.ArrayListUnmanaged(u8),
    entries: std.ArrayListUnmanaged(ParseEntry),
    count: u64,
    first_item: ParseValue?,
    last_item: ParseValue?,
    fn init(kind: ContainerKind): ContainerAccumulator;
    fn withCapacity(alloc: std.mem.Allocator, kind: ContainerKind, cap: usize): !ContainerAccumulator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, item: ParseValue): !void;
    fn finish(_: auto, alloc: std.mem.Allocator): !ParseValue;
    fn len(): usize;
}

export enum SeqKind {
    SingleByte,
    ByteSlice,
    ByteRange,
    CharRange,
    StringSlice
}

export class Seq {
    kind: SeqKind,
    single_byte: u8,
    bytes: &[]u8,
    range_lo: u32,
    range_hi: u32,
    strings: &[]string,
    fn byte(b: u8): Seq;
    fn fromBytes(s: &[]u8): Seq;
    fn fromStr(s: string): Seq;
    fn byteRange(lo: u8, hi: u8): Seq;
    fn charRange(lo: u32, hi: u32): Seq;
    fn fromStrings(items: &[]string): Seq;
    fn containsByte(b: u8): bool;
    fn containsChar(cp: u32): bool;
    fn containsStr(text: string): bool;
    fn isOrdered(): bool;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class TypedContainer {
    items: std.ArrayListUnmanaged(T),
    fn init(): TypedContainer<T>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, val: T): !void;
    fn len(): usize;
    fn slice(): &[]T;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]T;
}

export class ParseResult {
    output: ParseValue?,
    errors: std.ArrayListUnmanaged(Rich),
    fn ok(val: ParseValue): ParseResult;
    fn fail(alloc: std.mem.Allocator, err_val: &mut Rich): !ParseResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasOutput(): bool;
    fn hasErrors(): bool;
    fn isOk(): bool;
    fn errorCount(): usize;
    fn getOutput(): ParseValue?;
    fn getErrors(): &[]Rich;
    fn intoOutputIfClean(): ParseValue?;
    fn unwrap(): ParseValue;
    fn formatErrors(alloc: std.mem.Allocator): ![]u8;
}

export class OptParseValue {
    val: ParseValue?,
    fn some(v: ParseValue): OptParseValue;
    fn none(): OptParseValue;
}

export class MemoKey {
    parser_id: usize,
    offset: usize,
    fn eq(other: MemoKey): bool;
    fn hash(): u64;
}

export class MemoEntry {
    key: MemoKey,
    succeeded: bool,
    end_offset: usize,
    value: ParseValue,
}

export class MemoTable {
    entries: std.ArrayListUnmanaged(MemoEntry),
    hits: usize,
    misses: usize,
    fn init(): MemoTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn lookup(_: auto, parser_id: usize, offset: usize): MemoEntry?;
    fn store(_: auto, alloc: std.mem.Allocator, parser_id: usize, offset: usize, succeeded: bool, end_offset: usize, val: ParseValue): !void;
    fn clear(_: auto, alloc: std.mem.Allocator);
}

export enum PrattOpKind {
    InfixLeft,
    InfixRight,
    InfixNone,
    Prefix,
    Postfix
}

export class PrattOpEntry {
    kind: PrattOpKind,
    precedence: u16,
    op_parser_id: usize,
    infix_cb: PrattInfixCallback?,
    unary_cb: PrattUnaryCallback?,
    tag: string,
}

export enum RecoveryKind {
    ViaParser,
    SkipThenRetryUntil,
    SkipUntil,
    NestedDelimiters
}

export class DelimPair {
    open: u8,
    close: u8,
}

export enum BinaryEndian {
    Big,
    Little,
    Native
}

export enum BinaryNumKind {
    U8,
    I8,
    U16,
    I16,
    U32,
    I32,
    U64,
    I64,
    F32,
    F64
}

export enum ParserKind {
    End,
    Empty,
    Any,
    Todo,
    JustBytes,
    JustByte,
    JustTokenTag,
    OneOf,
    NoneOf,
    Custom,
    Select,
    Choice,
    Group,
    MapCtx,
    SetState,
    Map,
    MapWith,
    TryMap,
    To,
    Ignored,
    Filter,
    Validate,
    Slice,
    ToSlice,
    Spanned,
    Foldl,
    Foldr,
    Then,
    ThenIgnore,
    IgnoreThen,
    DelimitedBy,
    PaddedBy,
    SeparatedBy,
    Repeated,
    Or,
    OrNot,
    AndIs,
    Not,
    Rewind,
    Labelled,
    Boxed,
    Memoised,
    RecoverWith,
    RecursiveRef,
    Pratt,
    Whitespace,
    InlineWhitespace,
    Newline,
    AsciiIdent,
    UnicodeIdent,
    Keyword,
    Digits,
    IntLiteral,
    SemanticIndent,
    BinaryNumber,
    RegexMatch
}

export class ParserNode {
    kind: ParserKind,
    name: string,
    child_a: usize,
    child_b: usize,
    child_c: usize,
    children_start: usize,
    children_len: usize,
    text: string,
    byte_val: u8,
    token_tag: u32,
    seq: Seq,
    bounds: RepeatBounds,
    container: ContainerKind,
    label_cfg: LabelConfig,
    recovery_kind: RecoveryKind,
    delim_open: u8,
    delim_close: u8,
    recursive_slot: usize,
    pratt_ops_start: usize,
    pratt_ops_len: usize,
    radix: u32,
    min_indent: usize,
    const_val: ParseValue,
    endian: BinaryEndian,
    num_kind: BinaryNumKind,
    map_cb: MapCallback?,
    map_with_cb: MapWithCallback?,
    try_map_cb: TryMapCallback?,
    filter_cb: FilterCallback?,
    validate_cb: ValidateCallback?,
    fold_cb: FoldCallback?,
    custom_cb: CustomCallback?,
    select_cb: SelectCallback?,
    map_ctx_cb: MapCtxCallback?,
    state_cb: StateCallback?,
    fallback_cb: RecoverFallbackCallback?,
}

export class Parser {
    engine: *ParserEngine!,
    id: usize,
    fn init(engine: *ParserEngine!, id: usize): Parser;
    fn getId(): usize;
    fn parse(source: string): !ParseResult;
    fn parseWithExtra(source: string, extra: ParserExtra): !ParseResult;
    fn parseBytes(bytes: &[]u8): !ParseResult;
    fn parseInput(input: Input, extra: ParserExtra): !ParseResult;
    fn check(source: string): !ParseResult;
    fn map(cb: MapCallback): !Parser;
    fn mapWith(cb: MapWithCallback): !Parser;
    fn tryMap(cb: TryMapCallback): !Parser;
    fn to(val: ParseValue): !Parser;
    fn ignored(): !Parser;
    fn then(other: Parser): !Parser;
    fn thenIgnore(other: Parser): !Parser;
    fn ignoreThen(other: Parser): !Parser;
    fn delimitedBy(open_p: Parser, close_p: Parser): !Parser;
    fn paddedBy(pad_p: Parser): !Parser;
    fn padded(): !Parser;
    fn separatedBy(sep_p: Parser, bounds: RepeatBounds, container: ContainerKind): !Parser;
    fn repeated(bounds: RepeatBounds, container: ContainerKind): !Parser;
    fn orElse(other: Parser): !Parser;
    fn orNot(): !Parser;
    fn andIs(other: Parser): !Parser;
    fn notParser(): !Parser;
    fn rewind(): !Parser;
    fn filter(cb: FilterCallback): !Parser;
    fn validate(cb: ValidateCallback): !Parser;
    fn foldl(rhs: Parser, cb: FoldCallback): !Parser;
    fn foldr(lhs: Parser, cb: FoldCallback): !Parser;
    fn slice(): !Parser;
    fn toSlice(): !Parser;
    fn spanned(): !Parser;
    fn labelled(label_name: string): !Parser;
    fn asContext(label_name: string): !Parser;
    fn boxed(): !Parser;
    fn memoised(): !Parser;
    fn recoverVia(fallback_parser: Parser): !Parser;
    fn recoverSkipUntil(skip_p: Parser, until_p: Parser, fallback: RecoverFallbackCallback?): !Parser;
    fn recoverSkipRetryUntil(skip_p: Parser, until_p: Parser): !Parser;
    fn recoverNestedDelims(open_b: u8, close_b: u8, fallback: RecoverFallbackCallback?): !Parser;
    fn mapCtx(cb: MapCtxCallback): !Parser;
    fn toDebugNode(alloc: std.mem.Allocator): !DebugNode;
}

export class IndexRange {
    start: usize,
    len: usize,
}

export class ParserEngine {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(ParserNode),
    child_ids: std.ArrayListUnmanaged(usize),
    recursive_targets: std.ArrayListUnmanaged(usize?),
    pratt_ops: std.ArrayListUnmanaged(PrattOpEntry),
    memo: MemoTable,
    fn init(alloc: std.mem.Allocator): ParserEngine;
    fn deinit(_: auto);
    fn nodeCount(): usize;
    fn addNode(_: auto, node: ParserNode): !usize;
    fn appendChildIds(_: auto, ids: &[]usize): !IndexRange;
    fn appendPrattOps(_: auto, ops: &[]PrattOpEntry): !IndexRange;
    fn allocRecursiveSlot(_: auto): !usize;
    fn defineRecursiveSlot(_: auto, slot: usize, target_id: usize);
    fn parserOf(_: auto, id: usize): Parser;
    fn parseStr(_: auto, root_id: usize, source: string): !ParseResult;
    fn parseInput(_: auto, root_id: usize, input: Input, extra: ParserExtra): !ParseResult;
    fn checkInput(_: auto, root_id: usize, input: Input, extra: ParserExtra): !ParseResult;
    fn finishParse(_: auto, root_id: usize, inp: &mut InputRef): !ParseResult;
    fn evalNode(_: auto, node_id: usize, inp: &mut InputRef): !ParseValue?;
    fn evalNodeInner(_: auto, node_id: usize, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalChoice(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalGroup(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalThen(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalThenIgnore(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalIgnoreThen(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalDelimitedBy(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalPaddedBy(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalRepeated(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalSeparatedBy(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalOr(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalOrNot(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalAndIs(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalNot(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalFoldl(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalFoldr(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalLabelled(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalRecoverWith(_: auto, node: ParserNode, inp: &mut InputRef): !ParseValue?;
    fn evalPratt(_: auto, node: ParserNode, inp: &mut InputRef, min_bp: u16): !ParseValue?;
    fn evalWhitespace(_: auto, inp: &mut InputRef, inline_only: bool): !ParseValue?;
    fn evalNewline(_: auto, inp: &mut InputRef): !ParseValue?;
    fn evalAsciiIdent(_: auto, inp: &mut InputRef): !ParseValue?;
    fn evalUnicodeIdent(_: auto, inp: &mut InputRef): !ParseValue?;
    fn evalKeyword(_: auto, kw: string, inp: &mut InputRef): !ParseValue?;
    fn evalDigits(_: auto, radix: u32, bounds: RepeatBounds, inp: &mut InputRef): !ParseValue?;
    fn evalIntLiteral(_: auto, radix: u32, inp: &mut InputRef): !ParseValue?;
    fn evalSemanticIndent(_: auto, min_indent: usize, inp: &mut InputRef): !ParseValue?;
    fn evalBinaryNumber(_: auto, endian: BinaryEndian, num_kind: BinaryNumKind, inp: &mut InputRef): !ParseValue?;
    fn evalSimpleRegex(_: auto, pattern: string, inp: &mut InputRef): !ParseValue?;
    fn buildDebugNode(alloc: std.mem.Allocator, node_id: usize, depth: usize): !DebugNode;
}

export fn isDigitInRadix(b: u8, radix: u32): bool;
export fn isNonZeroDigitInRadix(b: u8, radix: u32): bool;
export fn matchRegexPrefix(pattern: string, text: &[]u8): usize?;
export class End {
    parser: Parser,
    fn init(engine: &mut ParserEngine): !End;
    fn asParser(): Parser;
}

export class Empty {
    parser: Parser,
    fn init(engine: &mut ParserEngine): !Empty;
    fn asParser(): Parser;
}

export class JustCfg {
    seq: Seq,
    case_sensitive: bool,
    fn fromStr(s: string): JustCfg;
    fn fromByte(b: u8): JustCfg;
    fn withCaseSensitive(cs: bool): JustCfg;
}

export class Just {
    parser: Parser,
    expected: string,
    expected_byte: u8?,
    fn fromStr(engine: &mut ParserEngine, text: string): !Just;
    fn fromByte(engine: &mut ParserEngine, b: u8): !Just;
    fn fromTokenTag(engine: &mut ParserEngine, tag: u32, label: string): !Just;
    fn asParser(): Parser;
}

export class OneOfCfg {
    seq: Seq,
    fn fromSeq(s: Seq): OneOfCfg;
    fn fromStr(chars: string): OneOfCfg;
    fn fromByteRange(lo: u8, hi: u8): OneOfCfg;
}

export class OneOf {
    parser: Parser,
    seq: Seq,
    fn init(engine: &mut ParserEngine, seq: Seq, label: string): !OneOf;
    fn fromStr(engine: &mut ParserEngine, chars: string): !OneOf;
    fn fromByteRange(engine: &mut ParserEngine, lo: u8, hi: u8): !OneOf;
    fn asParser(): Parser;
}

export class NoneOf {
    parser: Parser,
    seq: Seq,
    fn init(engine: &mut ParserEngine, seq: Seq, label: string): !NoneOf;
    fn fromStr(engine: &mut ParserEngine, chars: string): !NoneOf;
    fn fromByteRange(engine: &mut ParserEngine, lo: u8, hi: u8): !NoneOf;
    fn asParser(): Parser;
}

export class Any {
    parser: Parser,
    fn init(engine: &mut ParserEngine): !Any;
    fn asParser(): Parser;
}

export class AnyRef {
    parser: Parser,
    fn init(engine: &mut ParserEngine): !AnyRef;
    fn asParser(): Parser;
}

export class Todo {
    parser: Parser,
    fn init(engine: &mut ParserEngine): !Todo;
    fn asParser(): Parser;
}

export class Custom {
    parser: Parser,
    fn init(engine: &mut ParserEngine, name: string, cb: CustomCallback): !Custom;
    fn asParser(): Parser;
}

export class Select {
    parser: Parser,
    fn init(engine: &mut ParserEngine, name: string, cb: SelectCallback): !Select;
    fn asParser(): Parser;
}

export class Choice {
    parser: Parser,
    branch_count: usize,
    fn init(engine: &mut ParserEngine, parsers: &[]Parser): !Choice;
    fn asParser(): Parser;
    fn len(): usize;
}

export class Group {
    parser: Parser,
    member_count: usize,
    fn init(engine: &mut ParserEngine, parsers: &[]Parser): !Group;
    fn asParser(): Parser;
    fn len(): usize;
}

export class Set {
    parser: Parser,
    member_count: usize,
    fn init(engine: &mut ParserEngine, parsers: &[]Parser): !Set;
    fn asParser(): Parser;
}

export class MapCtx {
    parser: Parser,
    fn init(engine: &mut ParserEngine, inner: Parser, cb: MapCtxCallback): !MapCtx;
    fn asParser(): Parser;
}

export class SetState {
    parser: Parser,
    fn init(engine: &mut ParserEngine, cb: StateCallback): !SetState;
    fn asParser(): Parser;
}

export fn endOfInput(engine: &mut ParserEngine): !Parser;
export fn empty(engine: &mut ParserEngine): !Parser;
export fn any(engine: &mut ParserEngine): !Parser;
export fn anyToken(engine: &mut ParserEngine): !Parser;
export fn anyRef(engine: &mut ParserEngine): !Parser;
export fn todo(engine: &mut ParserEngine): !Parser;
export fn just(engine: &mut ParserEngine, text: string): !Parser;
export fn justByte(engine: &mut ParserEngine, b: u8): !Parser;
export fn justToken(engine: &mut ParserEngine, tag: u32, label: string): !Parser;
export fn oneOf(engine: &mut ParserEngine, chars: string): !Parser;
export fn oneOfRange(engine: &mut ParserEngine, lo: u8, hi: u8): !Parser;
export fn oneOfSeq(engine: &mut ParserEngine, seq: Seq, label: string): !Parser;
export fn noneOf(engine: &mut ParserEngine, chars: string): !Parser;
export fn noneOfRange(engine: &mut ParserEngine, lo: u8, hi: u8): !Parser;
export fn custom(engine: &mut ParserEngine, name: string, cb: CustomCallback): !Parser;
export fn select(engine: &mut ParserEngine, name: string, cb: SelectCallback): !Parser;
export fn choice(engine: &mut ParserEngine, parsers: &[]Parser): !Parser;
export fn group(engine: &mut ParserEngine, parsers: &[]Parser): !Parser;
export fn set(engine: &mut ParserEngine, parsers: &[]Parser): !Parser;
export fn mapCtx(engine: &mut ParserEngine, inner: Parser, cb: MapCtxCallback): !Parser;
export fn setState(engine: &mut ParserEngine, cb: StateCallback): !Parser;
export class Map {
    parser: Parser,
    fn init(inner: Parser, cb: MapCallback): !Map;
    fn asParser(): Parser;
}

export class MapWith {
    parser: Parser,
    fn init(inner: Parser, cb: MapWithCallback): !MapWith;
    fn asParser(): Parser;
}

export class TryMap {
    parser: Parser,
    fn init(inner: Parser, cb: TryMapCallback): !TryMap;
    fn asParser(): Parser;
}

export class To {
    parser: Parser,
    fn init(inner: Parser, val: ParseValue): !To;
    fn asParser(): Parser;
}

export class Ignored {
    parser: Parser,
    fn init(inner: Parser): !Ignored;
    fn asParser(): Parser;
}

export class Filter {
    parser: Parser,
    fn init(inner: Parser, cb: FilterCallback): !Filter;
    fn asParser(): Parser;
}

export class Validate {
    parser: Parser,
    fn init(inner: Parser, cb: ValidateCallback): !Validate;
    fn asParser(): Parser;
}

export class ToSlice {
    parser: Parser,
    fn init(inner: Parser): !ToSlice;
    fn asParser(): Parser;
}

export class SlicePair {
    parser: Parser,
    fn init(inner: Parser): !SlicePair;
    fn asParser(): Parser;
}

export class SpannedComb {
    parser: Parser,
    fn init(inner: Parser): !SpannedComb;
    fn asParser(): Parser;
}

export class Foldl {
    parser: Parser,
    fn init(init_p: Parser, rhs_p: Parser, cb: FoldCallback): !Foldl;
    fn asParser(): Parser;
}

export class Foldr {
    parser: Parser,
    fn init(lhs_p: Parser, base_p: Parser, cb: FoldCallback): !Foldr;
    fn asParser(): Parser;
}

export fn mapParseI64(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! AnyErr;
export fn mapParseU64(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! AnyErr;
export fn mapParseF64(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! AnyErr;
export fn tryMapParseI64(alloc: std.mem.Allocator, val: ParseValue, span: SimpleSpan): OptParseValue ! AnyErr;
export fn mapValueLen(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! AnyErr;
export fn mapNegateNum(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! AnyErr;
export fn mapPairToList(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! AnyErr;
export fn foldAddInt(alloc: std.mem.Allocator, lhs: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn foldSubInt(alloc: std.mem.Allocator, lhs: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn foldMulInt(alloc: std.mem.Allocator, lhs: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export class Then {
    parser: Parser,
    fn init(first: Parser, second: Parser): !Then;
    fn asParser(): Parser;
}

export class ThenIgnore {
    parser: Parser,
    fn init(first: Parser, ignored_second: Parser): !ThenIgnore;
    fn asParser(): Parser;
}

export class IgnoreThen {
    parser: Parser,
    fn init(ignored_first: Parser, second: Parser): !IgnoreThen;
    fn asParser(): Parser;
}

export class DelimitedBy {
    parser: Parser,
    fn init(inner: Parser, open_p: Parser, close_p: Parser): !DelimitedBy;
    fn asParser(): Parser;
}

export class PaddedBy {
    parser: Parser,
    fn init(inner: Parser, pad_p: Parser): !PaddedBy;
    fn asParser(): Parser;
}

export class Repeated {
    inner: Parser,
    bounds: RepeatBounds,
    container: ContainerKind,
    fn init(inner: Parser): Repeated;
    fn atLeast(n: usize): Repeated;
    fn atMost(n: usize): Repeated;
    fn exactly(n: usize): Repeated;
    fn collect(kind: ContainerKind): Repeated;
    fn collectList(): !Parser;
    fn collectString(): !Parser;
    fn collectCount(): !Parser;
    fn collectSet(): !Parser;
    fn collectMap(): !Parser;
    fn discard(): !Parser;
    fn build(): !Parser;
}

export class SeparatedBy {
    inner: Parser,
    separator: Parser,
    bounds: RepeatBounds,
    container: ContainerKind,
    fn init(inner: Parser, sep: Parser): SeparatedBy;
    fn atLeast(n: usize): SeparatedBy;
    fn atMost(n: usize): SeparatedBy;
    fn exactly(n: usize): SeparatedBy;
    fn allowLeading(): SeparatedBy;
    fn allowTrailing(): SeparatedBy;
    fn collect(kind: ContainerKind): SeparatedBy;
    fn collectList(): !Parser;
    fn collectString(): !Parser;
    fn collectMap(): !Parser;
    fn build(): !Parser;
}

export class Or {
    parser: Parser,
    fn init(first: Parser, second: Parser): !Or;
    fn asParser(): Parser;
}

export class OrNot {
    parser: Parser,
    fn init(inner: Parser): !OrNot;
    fn asParser(): Parser;
}

export class AndIs {
    parser: Parser,
    fn init(first: Parser, constraint: Parser): !AndIs;
    fn asParser(): Parser;
}

export class Not {
    parser: Parser,
    fn init(inner: Parser): !Not;
    fn asParser(): Parser;
}

export class Rewind {
    parser: Parser,
    fn init(inner: Parser): !Rewind;
    fn asParser(): Parser;
}

export fn repeated(inner: Parser): Repeated;
export fn separatedBy(inner: Parser, sep: Parser): SeparatedBy;
export class Boxed {
    parser: Parser,
    fn init(inner: Parser): !Boxed;
    fn asParser(): Parser;
}

export class Memoised {
    parser: Parser,
    fn init(inner: Parser): !Memoised;
    fn asParser(): Parser;
}

export class LabelledComb {
    parser: Parser,
    label_name: string,
    fn init(inner: Parser, label: string): !LabelledComb;
    fn asContext(inner: Parser, label: string): !LabelledComb;
    fn asParser(): Parser;
    fn name(): string;
}

export class WithCtx {
    parser: Parser,
    context_id: usize,
    fn init(inner: Parser, cb: MapCtxCallback, ctx_id: usize): !WithCtx;
    fn asParser(): Parser;
}

export class DebugComb {
    parser: Parser,
    tag: string,
    fn init(inner: Parser, tag: string): !DebugComb;
    fn asParser(): Parser;
    fn parseTraced(source: string): !ParseResult;
    fn toEbnf(alloc: std.mem.Allocator): ![]u8;
}

export class ParserCache {
    engine: ParserEngine,
    root_id: usize?,
    parse_count: usize,
    fn init(alloc: std.mem.Allocator): ParserCache;
    fn deinit(_: auto);
    fn setRoot(_: auto, p: Parser);
    fn parse(_: auto, source: string): !ParseResult;
    fn check(_: auto, source: string): !ParseResult;
    fn getParseCount(): usize;
}

export fn boxed(p: Parser): !Parser;
export fn memoised(p: Parser): !Parser;
export fn labelled(p: Parser, name: string): !Parser;
export enum IterStepKind {
    Item,
    Done,
    Error
}

export class IterStep {
    kind: IterStepKind,
    value: ParseValue,
    span: SimpleSpan,
    fn item(val: ParseValue, span: SimpleSpan): IterStep;
    fn done(): IterStep;
    fn failed(): IterStep;
    fn isItem(): bool;
    fn isDone(): bool;
    fn isError(): bool;
}

export class IterParserConfig {
    bounds: RepeatBounds,
    separator: Parser?,
    terminator: Parser?,
    map_cb: MapCallback?,
    filter_cb: FilterCallback?,
    skip_first: usize,
    take_limit: usize?,
    dedup_consecutive: bool,
    fn defaultConfig(): IterParserConfig;
    fn withBounds(b: RepeatBounds): IterParserConfig;
    fn withAtLeast(n: usize): IterParserConfig;
    fn withAtMost(n: usize): IterParserConfig;
    fn withExactly(n: usize): IterParserConfig;
    fn withSeparator(sep: Parser): IterParserConfig;
    fn withTerminator(term: Parser): IterParserConfig;
    fn withMap(cb: MapCallback): IterParserConfig;
    fn withFilter(cb: FilterCallback): IterParserConfig;
    fn withSkip(n: usize): IterParserConfig;
    fn withTake(n: usize): IterParserConfig;
    fn withDedup(enable: bool): IterParserConfig;
}

export class IterParser {
    engine: *ParserEngine!,
    item_parser: Parser,
    config: IterParserConfig,
    fn init(item_parser: Parser): IterParser;
    fn withConfig(item_parser: Parser, cfg: IterParserConfig): IterParser;
    fn atLeast(n: usize): IterParser;
    fn atMost(n: usize): IterParser;
    fn exactly(n: usize): IterParser;
    fn separatedBy(sep: Parser): IterParser;
    fn until(term: Parser): IterParser;
    fn mapEach(cb: MapCallback): IterParser;
    fn filterEach(cb: FilterCallback): IterParser;
    fn skipItems(n: usize): IterParser;
    fn takeItems(n: usize): IterParser;
    fn dedup(): IterParser;
    fn collectFromInput(inp: &mut InputRef, kind: ContainerKind): !ParseValue?;
    fn collectStr(alloc: std.mem.Allocator, source: string, kind: ContainerKind): !ParseValue?;
    fn countStr(alloc: std.mem.Allocator, source: string): !usize;
    fn foldStr(alloc: std.mem.Allocator, source: string, initial: ParseValue, cb: (std.mem.Allocator, ParseValue, ParseValue) => ParseValue ! AnyErr): !ParseValue?;
    fn nthStr(alloc: std.mem.Allocator, source: string, index: usize): !ParseValue?;
    fn findStr(alloc: std.mem.Allocator, source: string, pred: (ParseValue) => bool): !ParseValue?;
    fn allStr(alloc: std.mem.Allocator, source: string, pred: (ParseValue) => bool): !bool;
    fn anyStr(alloc: std.mem.Allocator, source: string, pred: (ParseValue) => bool): !bool;
    fn partitionStr(alloc: std.mem.Allocator, source: string, pred: (ParseValue) => bool): !PartitionResult;
    fn enumerateStr(alloc: std.mem.Allocator, source: string): !ParseValue?;
    fn intoParser(kind: ContainerKind): !Parser;
}

export class PartitionResult {
    matched: std.ArrayListUnmanaged(ParseValue),
    unmatched: std.ArrayListUnmanaged(ParseValue),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matchedCount(): usize;
    fn unmatchedCount(): usize;
}

export fn iterParser(item_parser: Parser): IterParser;
export fn between(open_p: Parser, inner: Parser, close_p: Parser): !Parser;
export fn surroundedBy(inner: Parser, pad_p: Parser): !Parser;
export fn optionalPrefix(pref: Parser, inner: Parser): !Parser;
export fn optionalSuffix(inner: Parser, suff: Parser): !Parser;
export fn separatedPair(key: Parser, sep: Parser, val: Parser): !Parser;
export fn keyValueList(key: Parser, sep_kv: Parser, val: Parser, sep_item: Parser, bounds: RepeatBounds): !Parser;
export fn delimitedList(open_p: Parser, item: Parser, sep: Parser, close_p: Parser, bounds: RepeatBounds): !Parser;
export fn parenList(engine: &mut ParserEngine, item: Parser): !Parser;
export fn bracketList(engine: &mut ParserEngine, item: Parser): !Parser;
export fn braceList(engine: &mut ParserEngine, item: Parser): !Parser;
export class CountedParser {
    engine: *ParserEngine!,
    count_parser: Parser,
    item_parser: Parser,
    max_items: usize,
    fn init(count_p: Parser, item_p: Parser): CountedParser;
    fn withMaxItems(limit: usize): CountedParser;
    fn parseInput(alloc: std.mem.Allocator, input: Input): !ParseResult;
    fn parseBytes(alloc: std.mem.Allocator, bytes: &[]u8): !ParseResult;
    fn parseStr(alloc: std.mem.Allocator, source: string): !ParseResult;
}

export class NestedInParser {
    engine: *ParserEngine!,
    outer: Parser,
    inner: Parser,
    fn init(outer_p: Parser, inner_p: Parser): NestedInParser;
    fn parseStr(alloc: std.mem.Allocator, source: string): !ParseResult;
}

export class BalancedSliceParser {
    open_b: u8,
    close_b: u8,
    fn init(open_b: u8, close_b: u8): BalancedSliceParser;
    fn matchEnd(source: string, offset: usize): usize?;
    fn extractInner(source: string, offset: usize): string?;
}

export fn takeUntilStr(source: string, offset: usize, sentinel: string): string?;
export fn splitDelimited(alloc: std.mem.Allocator, source: string, delimiter: string): ![]string;
export fn counted(count_p: Parser, item_p: Parser): CountedParser;
export fn nestedIn(outer_p: Parser, inner_p: Parser): NestedInParser;
export class RecoveryStrategy {
    kind: RecoveryKind,
    fallback_parser: Parser?,
    skip_parser: Parser?,
    until_parser: Parser?,
    open_delim: u8,
    close_delim: u8,
    fallback_cb: RecoverFallbackCallback?,
    fn apply(parser: Parser): !Parser;
}

export class ViaParser {
    fallback: Parser,
    fn init(fallback: Parser): ViaParser;
    fn asStrategy(): RecoveryStrategy;
    fn apply(parser: Parser): !Parser;
}

export class SkipThenRetryUntil {
    skip: Parser,
    until: Parser,
    fn init(skip_p: Parser, until_p: Parser): SkipThenRetryUntil;
    fn asStrategy(): RecoveryStrategy;
    fn apply(parser: Parser): !Parser;
}

export class SkipUntil {
    skip: Parser,
    until: Parser,
    fallback: RecoverFallbackCallback?,
    fn init(skip_p: Parser, until_p: Parser, fallback: RecoverFallbackCallback?): SkipUntil;
    fn asStrategy(): RecoveryStrategy;
    fn apply(parser: Parser): !Parser;
}

export class NestedDelimiters {
    open: u8,
    close: u8,
    others: &[]DelimPair,
    fallback: RecoverFallbackCallback?,
    fn init(open_b: u8, close_b: u8, others: &[]DelimPair, fallback: RecoverFallbackCallback?): NestedDelimiters;
    fn asStrategy(): RecoveryStrategy;
    fn apply(parser: Parser): !Parser;
    fn findMatchingClose(slice: &[]u8, offset: usize): usize?;
}

export class RecoverWith {
    parser: Parser,
    fn init(inner: Parser, strategy: RecoveryStrategy): !RecoverWith;
    fn asParser(): Parser;
}

export fn viaParser(fallback: Parser): ViaParser;
export fn skipThenRetryUntil(skip_p: Parser, until_p: Parser): SkipThenRetryUntil;
export fn skipUntil(skip_p: Parser, until_p: Parser, fallback: RecoverFallbackCallback?): SkipUntil;
export fn nestedDelimiters(open_b: u8, close_b: u8, others: &[]DelimPair, fallback: RecoverFallbackCallback?): NestedDelimiters;
export fn defaultRecoveryFallback(alloc: std.mem.Allocator, span: SimpleSpan): ParseValue ! AnyErr;
export enum RecursiveMode {
    Direct,
    Indirect
}

export class Recursive {
    engine: *ParserEngine!,
    slot: usize,
    node_id: usize,
    mode: RecursiveMode,
    name: string,
    defined: bool,
    fn declare(engine: &mut ParserEngine, label: string): !Recursive;
    fn declareWithMode(engine: &mut ParserEngine, label: string, mode: RecursiveMode): !Recursive;
    fn asParser(): Parser;
    fn asMemoisedParser(): !Parser;
    fn define(_: auto, body: Parser);
    fn isDefined(): bool;
    fn getSlot(): usize;
    fn getMode(): RecursiveMode;
    fn getName(): string;
}

export fn recursive(engine: &mut ParserEngine, label: string, builder: RecursiveBuilderFn): !Parser;
export fn recursiveDirect(engine: &mut ParserEngine, label: string, builder: RecursiveBuilderFn): !Parser;
export fn recursiveIndirect(engine: &mut ParserEngine, label: string, builder: RecursiveBuilderFn): !Parser;
export class MutualRecursiveGroup {
    rules: std.ArrayListUnmanaged(Recursive),
    fn init(): MutualRecursiveGroup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn declareRule(_: auto, alloc: std.mem.Allocator, engine: &mut ParserEngine, label: string): !usize;
    fn refOf(idx: usize): Parser;
    fn defineRule(_: auto, idx: usize, body: Parser);
    fn allDefined(): bool;
    fn len(): usize;
}

export enum Associativity {
    Left,
    Right,
    None
}

export fn assocLeft(precedence: u16): Associativity;
export fn assocRight(precedence: u16): Associativity;
export fn assocNone(precedence: u16): Associativity;
export enum OperatorResult {
    Ok,
    NoMatch,
    Err
}

export class Infix {
    assoc: Associativity,
    op_parser: Parser,
    fold_cb: PrattInfixCallback?,
    tag: string,
    fn init(assoc: Associativity, op_parser: Parser, cb: PrattInfixCallback?): Infix;
    fn withTag(t: string): Infix;
    fn toEntry(): PrattOpEntry;
}

export class Prefix {
    precedence: u16,
    op_parser: Parser,
    fold_cb: PrattUnaryCallback?,
    tag: string,
    fn init(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Prefix;
    fn withTag(t: string): Prefix;
    fn toEntry(): PrattOpEntry;
}

export class Postfix {
    precedence: u16,
    op_parser: Parser,
    fold_cb: PrattUnaryCallback?,
    tag: string,
    fn init(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Postfix;
    fn withTag(t: string): Postfix;
    fn toEntry(): PrattOpEntry;
}

export class Operator {
    entry: PrattOpEntry,
    fn fromInfix(op: Infix): Operator;
    fn fromPrefix(op: Prefix): Operator;
    fn fromPostfix(op: Postfix): Operator;
    fn precedence(): u16;
}

export class Pratt {
    atom: Parser,
    ops: std.ArrayListUnmanaged(PrattOpEntry),
    name: string,
    fn init(atom: Parser): Pratt;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addInfix(_: auto, alloc: std.mem.Allocator, op: Infix): !void;
    fn addPrefix(_: auto, alloc: std.mem.Allocator, op: Prefix): !void;
    fn addPostfix(_: auto, alloc: std.mem.Allocator, op: Postfix): !void;
    fn addOperator(_: auto, alloc: std.mem.Allocator, op: Operator): !void;
    fn build(engine: &mut ParserEngine): !Parser;
    fn operatorCount(): usize;
}

export fn infix(assoc: Associativity, op_parser: Parser, cb: PrattInfixCallback?): Infix;
export fn prefix(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Prefix;
export fn postfix(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Postfix;
export fn pratt(engine: &mut ParserEngine, atom: Parser, ops: &[]Operator): !Parser;
export fn prattAddI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn prattSubI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn prattMulI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn prattDivI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn prattPowI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn prattNegI64(alloc: std.mem.Allocator, op: ParseValue, rhs: ParseValue): ParseValue ! AnyErr;
export fn prattFactorialI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue): ParseValue ! AnyErr;
export enum TextExpected {
    Whitespace,
    InlineWhitespace,
    Newline,
    Digit,
    IdentifierPart,
    Identifier,
    Int
}

export class Padded {
    parser: Parser,
    fn init(inner: Parser): !Padded;
    fn asParser(): Parser;
}

export class CharClass {
    fn isWhitespace(cp: u32): bool;
    fn isInlineWhitespace(cp: u32): bool;
    fn isAsciiIdentStart(cp: u32): bool;
    fn isAsciiIdentContinue(cp: u32): bool;
    fn isUnicodeIdentStart(cp: u32): bool;
    fn isUnicodeIdentContinue(cp: u32): bool;
    fn toDigit(b: u8, radix: u32): u32?;
}

export class IndentConfig {
    min_indent: usize,
    tab_width: usize,
    allow_tabs: bool,
    fn init(min_indent: usize): IndentConfig;
    fn withTabWidth(width: usize): IndentConfig;
    fn withAllowTabs(allow: bool): IndentConfig;
}

export fn whitespace(engine: &mut ParserEngine): !Parser;
export fn inlineWhitespace(engine: &mut ParserEngine): !Parser;
export fn newline(engine: &mut ParserEngine): !Parser;
export fn digits(engine: &mut ParserEngine, radix: u32): !Parser;
export fn digitsBounded(engine: &mut ParserEngine, radix: u32, bounds: RepeatBounds): !Parser;
export fn int(engine: &mut ParserEngine, radix: u32): !Parser;
export fn asciiIdent(engine: &mut ParserEngine): !Parser;
export fn unicodeIdent(engine: &mut ParserEngine): !Parser;
export fn ident(engine: &mut ParserEngine): !Parser;
export fn keyword(engine: &mut ParserEngine, kw: string): !Parser;
export fn semanticIndentation(engine: &mut ParserEngine, min_indent: usize): !Parser;
export fn quotedString(engine: &mut ParserEngine): !Parser;
export fn lineComment(engine: &mut ParserEngine): !Parser;
export fn blockComment(engine: &mut ParserEngine): !Parser;
export class ExpectedNumber {
    kind: BinaryNumKind,
    endian: BinaryEndian,
    fn init(kind: BinaryNumKind, endian: BinaryEndian): ExpectedNumber;
    fn byteWidth(): usize;
    fn toRichPattern(): RichPattern;
}

export class NumberParser {
    parser: Parser,
    endian: BinaryEndian,
    kind: BinaryNumKind,
    fn init(engine: &mut ParserEngine, endian: BinaryEndian, kind: BinaryNumKind): !NumberParser;
    fn asParser(): Parser;
    fn byteWidth(): usize;
}

export fn binaryNumber(engine: &mut ParserEngine, endian: BinaryEndian, kind: BinaryNumKind): !Parser;
export fn beU8(engine: &mut ParserEngine): !Parser;
export fn beI8(engine: &mut ParserEngine): !Parser;
export fn beU16(engine: &mut ParserEngine): !Parser;
export fn beI16(engine: &mut ParserEngine): !Parser;
export fn beU32(engine: &mut ParserEngine): !Parser;
export fn beI32(engine: &mut ParserEngine): !Parser;
export fn beU64(engine: &mut ParserEngine): !Parser;
export fn beI64(engine: &mut ParserEngine): !Parser;
export fn beF32(engine: &mut ParserEngine): !Parser;
export fn beF64(engine: &mut ParserEngine): !Parser;
export fn leU8(engine: &mut ParserEngine): !Parser;
export fn leI8(engine: &mut ParserEngine): !Parser;
export fn leU16(engine: &mut ParserEngine): !Parser;
export fn leI16(engine: &mut ParserEngine): !Parser;
export fn leU32(engine: &mut ParserEngine): !Parser;
export fn leI32(engine: &mut ParserEngine): !Parser;
export fn leU64(engine: &mut ParserEngine): !Parser;
export fn leI64(engine: &mut ParserEngine): !Parser;
export fn leF32(engine: &mut ParserEngine): !Parser;
export fn leF64(engine: &mut ParserEngine): !Parser;
export fn signedInt(engine: &mut ParserEngine): !Parser;
export fn floatLiteral(engine: &mut ParserEngine): !Parser;
export fn hexLiteral(engine: &mut ParserEngine): !Parser;
export class RegexMatch {
    start: usize,
    end: usize,
    text: string,
    fn init(source: string, start: usize, end: usize): RegexMatch;
    fn span(): SimpleSpan;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class RegexFlags {
    case_insensitive: bool,
    dot_matches_newline: bool,
    multiline: bool,
    fn defaultFlags(): RegexFlags;
    fn withCaseInsensitive(ci: bool): RegexFlags;
    fn withDotAll(dot_all: bool): RegexFlags;
}

export class Regex {
    parser: Parser,
    pattern: string,
    fn init(engine: &mut ParserEngine, pattern: string): !Regex;
    fn asParser(): Parser;
    fn getPattern(): string;
}

export fn regex(engine: &mut ParserEngine, pattern: string): !Parser;
export class RegexEngine {
    pattern: string,
    flags: RegexFlags,
    fn compile(pattern: string): RegexEngine;
    fn compileWithFlags(pattern: string, flags: RegexFlags): RegexEngine;
    fn matchAt(text: string, start: usize): RegexMatch?;
    fn find(text: string): RegexMatch?;
    fn isMatch(text: string): bool;
    fn isFullMatch(text: string): bool;
    fn findAll(alloc: std.mem.Allocator, text: string): ![]RegexMatch;
}

export class ExtDescriptor {
    name: string,
    version: u32,
    callback: CustomCallback,
    fn init(name: string, cb: CustomCallback): ExtDescriptor;
    fn getName(): string;
    fn getVersion(): u32;
}

export class Ext {
    parser: Parser,
    descriptor: ExtDescriptor,
    fn init(engine: &mut ParserEngine, desc: ExtDescriptor): !Ext;
    fn asParser(): Parser;
    fn getName(): string;
}

export class ExtensionRegistry {
    entries: std.ArrayListUnmanaged(ExtDescriptor),
    fn init(): ExtensionRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn register(_: auto, alloc: std.mem.Allocator, desc: ExtDescriptor): !void;
    fn lookup(ext_name: string): ExtDescriptor?;
    fn instantiate(engine: &mut ParserEngine, ext_name: string): !Parser?;
    fn len(): usize;
}

export fn ext(engine: &mut ParserEngine, name: string, cb: CustomCallback): !Parser;
export class KeywordDef {
    word: string,
    tag: u32,
    fn init(word: string, tag: u32): KeywordDef;
}

export class OperatorDef {
    symbol: string,
    tag: u32,
    fn init(symbol: string, tag: u32): OperatorDef;
}

export class LexerConfig {
    keywords: &[]KeywordDef,
    operators: &[]OperatorDef,
    skip_whitespace: bool,
    skip_comments: bool,
    emit_newlines: bool,
    track_indentation: bool,
    line_comment_prefix: string,
    hash_comments: bool,
    block_comments: bool,
    context_id: usize,
    fn defaultConfig(): LexerConfig;
    fn pythonStyle(): LexerConfig;
    fn withKeywords(kws: &[]KeywordDef): LexerConfig;
    fn withOperators(ops: &[]OperatorDef): LexerConfig;
    fn withEmitNewlines(emit: bool): LexerConfig;
    fn withTrackIndentation(track: bool): LexerConfig;
    fn withContextId(ctx_id: usize): LexerConfig;
}

export class LexResult {
    tokens: std.ArrayListUnmanaged(Token),
    spanned: std.ArrayListUnmanaged(SpannedToken),
    errors: std.ArrayListUnmanaged(Rich),
    eoi_span: SimpleSpan,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn hasErrors(): bool;
    fn errorCount(): usize;
    fn asInput(): Input;
    fn toStream(alloc: std.mem.Allocator): !Stream;
}

export class Lexer {
    config: LexerConfig,
    fn init(cfg: LexerConfig): Lexer;
    fn defaultLexer(): Lexer;
    fn tokenize(alloc: std.mem.Allocator, source: string): !LexResult;
}

export enum DiagnosticSeverity {
    Error,
    Warning,
    Note,
    Help
}

export class DiagnosticLabel {
    span: SimpleSpan,
    message: string,
    is_primary: bool,
    fn primary(span: SimpleSpan, msg: string): DiagnosticLabel;
    fn secondary(span: SimpleSpan, msg: string): DiagnosticLabel;
}

export class DiagnosticReport {
    severity: DiagnosticSeverity,
    code: string,
    headline: string,
    primary_span: SimpleSpan,
    labels: std.ArrayListUnmanaged(DiagnosticLabel),
    notes: std.ArrayListUnmanaged(string),
    help: string?,
    fn init(severity: DiagnosticSeverity, headline: string, span: SimpleSpan): DiagnosticReport;
    fn fromRich(alloc: std.mem.Allocator, err_val: Rich): !DiagnosticReport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withCode(c: string): DiagnosticReport;
    fn withHelp(h: string): DiagnosticReport;
    fn addLabel(_: auto, alloc: std.mem.Allocator, lbl: DiagnosticLabel): !void;
    fn addNote(_: auto, alloc: std.mem.Allocator, note: string): !void;
}

export class RenderConfig {
    use_color: bool,
    show_line_numbers: bool,
    context_lines: usize,
    tab_width: usize,
    fn plain(): RenderConfig;
    fn colored(): RenderConfig;
}

export class DiagnosticRenderer {
    config: RenderConfig,
    fn init(cfg: RenderConfig): DiagnosticRenderer;
    fn renderRich(alloc: std.mem.Allocator, err_val: Rich, source_map: SourceMap): ![]u8;
    fn renderReport(alloc: std.mem.Allocator, report: DiagnosticReport, source_map: SourceMap): ![]u8;
}

export fn editDistance(a: string, b: string): usize;
export fn suggestClosest(found: string, candidates: &[]string, max_dist: usize): string?;
export class ByteSet {
    words: [4]u64,
    fn empty(): ByteSet;
    fn full(): ByteSet;
    fn fromBytes(bytes: &[]u8): ByteSet;
    fn fromRange(lo: u8, hi: u8): ByteSet;
    fn asciiDigits(): ByteSet;
    fn asciiHexDigits(): ByteSet;
    fn asciiAlpha(): ByteSet;
    fn asciiAlnum(): ByteSet;
    fn asciiIdentStart(): ByteSet;
    fn asciiIdentContinue(): ByteSet;
    fn asciiWhitespace(): ByteSet;
    fn inlineWhitespace(): ByteSet;
    fn insert(_: auto, b: u8);
    fn remove(_: auto, b: u8);
    fn contains(b: u8): bool;
    fn unionWith(other: ByteSet): ByteSet;
    fn unionInPlace(_: auto, other: ByteSet);
    fn intersectWith(other: ByteSet): ByteSet;
    fn invert(): ByteSet;
    fn count(): usize;
    fn isEmpty(): bool;
    fn scanWhile(data: &[]u8, offset: usize): usize;
    fn scanUntil(data: &[]u8, offset: usize): usize;
    fn eq(other: ByteSet): bool;
}

export class TrieMatch {
    tag: u32,
    len: usize,
    word: string,
    fn init(tag: u32, len: usize, word: string): TrieMatch;
}

export class TrieEntry {
    word: string,
    tag: u32,
    case_insensitive: bool,
}

export class KeywordTrie {
    entries: std.ArrayListUnmanaged(TrieEntry),
    fn init(): KeywordTrie;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, word: string, tag: u32): !void;
    fn insertCaseInsensitive(_: auto, alloc: std.mem.Allocator, word: string, tag: u32): !void;
    fn len(): usize;
    fn matchPrefix(data: &[]u8, offset: usize): TrieMatch?;
    fn matchKeyword(data: &[]u8, offset: usize): TrieMatch?;
}

export class UnicodeRange {
    lo: u32,
    hi: u32,
    fn init(lo: u32, hi: u32): UnicodeRange;
    fn contains(cp: u32): bool;
}

export enum UnicodeCategory {
    Letter,
    Digit,
    Whitespace,
    Punctuation,
    Symbol,
    Control,
    Other
}

export fn classifyUnicode(cp: u32): UnicodeCategory;
export fn countUtf8Codepoints(text: string): usize;
export fn nthCodepointOffset(text: string, n: usize): usize?;
export enum GrammarIssueKind {
    UndefinedRecursiveSlot,
    InvalidChildNodeId,
    PotentialLeftRecursion,
    EmptyChoice,
    UnreachableNode
}

export class GrammarIssue {
    kind: GrammarIssueKind,
    node_id: usize,
    message: string,
    fn init(kind: GrammarIssueKind, node_id: usize, msg: string): GrammarIssue;
}

export class GrammarReport {
    total_nodes: usize,
    reachable_nodes: usize,
    recursive_slots: usize,
    memoised_nodes: usize,
    pratt_nodes: usize,
    recovery_nodes: usize,
    issues: std.ArrayListUnmanaged(GrammarIssue),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isValid(): bool;
    fn issueCount(): usize;
}

export class GrammarAnalyzer {
    fn analyze(alloc: std.mem.Allocator, engine: ParserEngine, root_id: usize): !GrammarReport;
}

export enum AstKind {
    LiteralInt,
    LiteralFloat,
    LiteralStr,
    LiteralBool,
    Null,
    Ident,
    UnaryOp,
    BinaryOp,
    Call,
    List,
    Object,
    Field,
    Block,
    ErrorNode
}

export class AstNode {
    kind: AstKind,
    span: SimpleSpan,
    text: string,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    children_start: usize,
    children_len: usize,
}

export class AstArena {
    nodes: std.ArrayListUnmanaged(AstNode),
    child_indices: std.ArrayListUnmanaged(usize),
    fn init(): AstArena;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addInt(_: auto, alloc: std.mem.Allocator, val: i64, span: SimpleSpan): !usize;
    fn addFloat(_: auto, alloc: std.mem.Allocator, val: f64, span: SimpleSpan): !usize;
    fn addStr(_: auto, alloc: std.mem.Allocator, text: string, span: SimpleSpan): !usize;
    fn addIdent(_: auto, alloc: std.mem.Allocator, name: string, span: SimpleSpan): !usize;
    fn addBinary(_: auto, alloc: std.mem.Allocator, op: string, lhs: usize, rhs: usize, span: SimpleSpan): !usize;
    fn addList(_: auto, alloc: std.mem.Allocator, children: &[]usize, span: SimpleSpan): !usize;
    fn get(id: usize): AstNode?;
    fn childrenOf(id: usize): &[]usize;
    fn len(): usize;
}

export class NodePrediction {
    nullable: bool,
    first_bytes: ByteSet,
    can_match_eoi: bool,
    is_deterministic: bool,
}

export class PredictionTable {
    entries: std.ArrayListUnmanaged(NodePrediction),
    iterations: usize,
    fn init(): PredictionTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn compute(alloc: std.mem.Allocator, engine: ParserEngine): !PredictionTable;
    fn get(node_id: usize): NodePrediction?;
    fn isNullable(node_id: usize): bool;
    fn firstBytes(node_id: usize): ByteSet;
    fn canStartWith(node_id: usize, b: u8): bool;
    fn len(): usize;
}

export enum EbnfExprKind {
    Literal,
    CharRange,
    RuleRef,
    AnyChar,
    Seq,
    Alt,
    ZeroOrMore,
    OneOrMore,
    Optional,
    Negated
}

export class EbnfExpr {
    kind: EbnfExprKind,
    text: string,
    lo: u8,
    hi: u8,
    child_a: usize,
    children_start: usize,
    children_len: usize,
    span: SimpleSpan,
}

export class EbnfRule {
    name: string,
    body_expr: usize,
    span: SimpleSpan,
}

export class EbnfGrammar {
    exprs: std.ArrayListUnmanaged(EbnfExpr),
    child_ids: std.ArrayListUnmanaged(usize),
    rules: std.ArrayListUnmanaged(EbnfRule),
    fn init(): EbnfGrammar;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn ruleCount(): usize;
    fn findRule(rule_name: string): usize?;
    fn parse(alloc: std.mem.Allocator, source: string): !EbnfGrammar?;
    fn compile(alloc: std.mem.Allocator, engine: &mut ParserEngine, entry_rule: string): !Parser?;
    fn compileExpr(alloc: std.mem.Allocator, engine: &mut ParserEngine, expr_id: usize, slots: &[]Recursive): !Parser;
}

export class BinaryCursor {
    data: &[]u8,
    byte_pos: usize,
    bit_pos: u3,
    fn init(data: &[]u8): BinaryCursor;
    fn remainingBytes(): usize;
    fn isAtEnd(): bool;
    fn offset(): usize;
    fn alignToByte(_: auto);
    fn readBits(_: auto, count: u7): u64?;
    fn readBoolBit(_: auto): bool?;
    fn readU8(_: auto): u8?;
    fn readU16Be(_: auto): u16?;
    fn readU16Le(_: auto): u16?;
    fn readU32Be(_: auto): u32?;
    fn readU32Le(_: auto): u32?;
    fn readVarintU64(_: auto): u64?;
    fn readVarintI64(_: auto): i64?;
    fn readSlice(_: auto, n: usize): (&[]u8)?;
    fn readLengthPrefixedU16Be(_: auto): (&[]u8)?;
    fn readLengthPrefixedVarint(_: auto): (&[]u8)?;
    fn readCString(_: auto): string?;
    fn expectMagic(_: auto, magic: &[]u8): bool;
}

export class TlvRecord {
    tag: u16,
    value: &[]u8,
    span: SimpleSpan,
}

export fn parseTlvStream(alloc: std.mem.Allocator, data: &[]u8): ![]TlvRecord;
export class IndentBlock {
    indent: usize,
    header: string,
    span: SimpleSpan,
    children: std.ArrayListUnmanaged(IndentBlock),
    fn init(indent: usize, header: string, span: SimpleSpan): IndentBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn childCount(): usize;
}

export fn parseIndentBlocks(alloc: std.mem.Allocator, source: string): ![]IndentBlock;
export enum Delimiter {
    Parenthesis,
    Brace,
    Bracket,
    None
}

export enum TokenTreeKind {
    Group,
    Ident,
    Punct,
    Literal
}

export class TokenTree {
    kind: TokenTreeKind,
    delimiter: Delimiter,
    text: string,
    span: SimpleSpan,
    children: std.ArrayListUnmanaged(TokenTree),
    fn leaf(kind: TokenTreeKind, text: string, span: SimpleSpan): TokenTree;
    fn groupNode(delim: Delimiter, span: SimpleSpan): TokenTree;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn childCount(): usize;
    fn isGroup(): bool;
}

export class TokenTreeResult {
    trees: std.ArrayListUnmanaged(TokenTree),
    errors: std.ArrayListUnmanaged(Rich),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasErrors(): bool;
    fn len(): usize;
}

export fn parseTokenTrees(alloc: std.mem.Allocator, tokens: &[]SpannedToken): !TokenTreeResult;
export enum FeedStatus {
    NeedMore,
    Complete,
    BufferLimitExceeded
}

export class IncrementalParser {
    alloc: std.mem.Allocator,
    buffer: std.ArrayListUnmanaged(u8),
    max_buffer_bytes: usize,
    eof: bool,
    chunks_received: usize,
    fn init(alloc: std.mem.Allocator): IncrementalParser;
    fn withLimit(alloc: std.mem.Allocator, max_bytes: usize): IncrementalParser;
    fn deinit(_: auto);
    fn feed(_: auto, chunk: &[]u8): !FeedStatus;
    fn finish(_: auto): FeedStatus;
    fn parseWith(_: auto, parser: Parser): !ParseResult;
    fn parseWithExtra(_: auto, parser: Parser, extra: ParserExtra): !ParseResult;
    fn reset(_: auto);
    fn bufferedBytes(): usize;
    fn chunkCount(): usize;
}

export fn buildJsonParser(engine: &mut ParserEngine): !Parser;
export fn buildCalcParser(engine: &mut ParserEngine): !Parser;
export fn buildSExprParser(engine: &mut ParserEngine): !Parser;
export class CsvRow {
    fields: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn get(idx: usize): string?;
}

export class CsvTable {
    rows: std.ArrayListUnmanaged(CsvRow),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn rowCount(): usize;
    fn cell(row: usize, col: usize): string?;
}

export fn parseCsv(alloc: std.mem.Allocator, source: string, delim: u8): !CsvTable;
export class IniEntry {
    section: string,
    key: string,
    value: string,
    span: SimpleSpan,
}

export class IniDoc {
    entries: std.ArrayListUnmanaged(IniEntry),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn get(section: string, key: string): string?;
}

export fn parseIni(alloc: std.mem.Allocator, source: string): !IniDoc;
export class SemVer {
    major: u64,
    minor: u64,
    patch: u64,
    pre: string,
    build: string,
    fn eq(other: SemVer): bool;
}

export fn parseSemVer(source: string): SemVer?;
export enum GlobTokenKind {
    Literal,
    AnyChar,
    Star,
    DoubleStar,
    CharClass
}

export class GlobToken {
    kind: GlobTokenKind,
    byte_val: u8,
    class_spec: string,
    negated: bool,
}

export class GlobPattern {
    tokens: std.ArrayListUnmanaged(GlobToken),
    fn compile(alloc: std.mem.Allocator, pattern: string): !GlobPattern;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matches(path: string): bool;
    fn tokenCount(): usize;
}

export class ParsedUri {
    scheme: string,
    host: string,
    port: u16?,
    path: string,
    query: string,
    fragment: string,
    fn hasAuthority(): bool;
    fn hasQuery(): bool;
    fn hasFragment(): bool;
}

export fn parseUri(source: string): ParsedUri?;
export class ParsedDuration {
    nanos: u64,
    fn asMicros(): u64;
    fn asMillis(): u64;
    fn asSecs(): u64;
}

export fn parseDuration(source: string): ParsedDuration?;
export fn buildBoolExprParser(engine: &mut ParserEngine): !Parser;
