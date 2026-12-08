// packages/chumsky/src/input.cp — Input abstractions, cursors, checkpoints, InputRef, Emitter, MapExtra (chumsky::input)
// Faithful port of chumsky@0.14.2 src/input.rs with UTF-8 string, byte slice, token stream,
// spanned, mapped, and context-wrapped inputs.

const std = @import("std");
import { decodeCodepoint, utf8SeqLen } from "cap:utf8";
import { startsWithBytes, bytesEq } from "cap:bin";
import { SimpleSpan } from "./span.cp";
import { ParseMode, ParserExtra, ParseValue } from "./extra.cp";
import { Rich, RichPattern, ErrorBag } from "./error.cp";
import { LabelStack, LabelConfig } from "./label.cp";
import { ParserState, StateCheckpoint } from "./inspector.cp";
import { DebugTrace } from "./debug.cp";

/// Logical position inside an input stream (mirrors `chumsky::input::Cursor`).
pub struct Cursor {
    offset: usize = 0,
    token_index: usize = 0,

    static fn init(offset: usize): Cursor {
        return Cursor{ offset: offset, token_index: offset };
    }

    static fn withIndex(offset: usize, token_index: usize): Cursor {
        return Cursor{ offset: offset, token_index: token_index };
    }

    fn inner(): usize {
        return _.offset;
    }

    fn eq(other: Cursor): bool {
        return _.offset == other.offset && _.token_index == other.token_index;
    }

    fn isBefore(other: Cursor): bool {
        return _.offset < other.offset;
    }

    fn isAfter(other: Cursor): bool {
        return _.offset > other.offset;
    }
}

/// Saved parser execution state allowing O(1) backtracking (mirrors `chumsky::input::Checkpoint`).
pub struct Checkpoint {
    cursor: Cursor = Cursor{},
    err_count: usize = 0,
    label_depth: usize = 0,
    state_cp: StateCheckpoint = StateCheckpoint{},
    context_id: usize = 0,

    static fn init(cursor: Cursor, err_count: usize, label_depth: usize, state_cp: StateCheckpoint, ctx_id: usize): Checkpoint {
        return Checkpoint{
            cursor: cursor,
            err_count: err_count,
            label_depth: label_depth,
            state_cp: state_cp,
            context_id: ctx_id,
        };
    }

    fn getCursor(): Cursor {
        return _.cursor;
    }

    fn offset(): usize {
        return _.cursor.offset;
    }
}

/// Token item yielded by token-based or spanned inputs.
pub struct SpannedToken {
    tag: u32 = 0,
    text: string = "",
    span: SimpleSpan = SimpleSpan{},

    static fn init(tag: u32, text: string, span: SimpleSpan): SpannedToken {
        return SpannedToken{
            tag: tag,
            text: text,
            span: span,
        };
    }

    fn eq(other: SpannedToken): bool {
        return _.tag == other.tag && _.span.eq(other.span) && bytesEq(_.text, other.text);
    }
}

/// Discriminator for concrete input sources backed by `Input`.
pub enum InputKind {
    Str,
    Bytes,
    SpannedTokens,
    Mapped,
    Stream,
}

/// Zero-copy UTF-8 string input (`chumsky::input::StrInput`).
pub struct StrInput {
    source: string = "",
    context_id: usize = 0,

    static fn init(source: string): StrInput {
        return StrInput{ source: source, context_id: 0 };
    }

    static fn withContext(source: string, ctx_id: usize): StrInput {
        return StrInput{ source: source, context_id: ctx_id };
    }

    fn len(): usize {
        return _.source.len;
    }

    fn isEmpty(): bool {
        return _.source.len == 0;
    }

    fn slice(start: usize, end: usize): string {
        const s = if (start <= _.source.len) start else _.source.len;
        const e = if (end <= _.source.len) end else _.source.len;
        if (e < s) return "";
        return _.source[s..e];
    }

    fn sliceFrom(start: usize): string {
        if (start >= _.source.len) return "";
        return _.source[start..];
    }

    /// Peek the next UTF-8 codepoint at `offset` without advancing.
    fn peekChar(offset: usize): u32? {
        if (offset >= _.source.len) return null;
        const decoded = decodeCodepoint(_.source, offset);
        if (!decoded.valid) return u32(_.source[offset]);
        return decoded.codepoint;
    }

    /// Return the byte length of the UTF-8 character starting at `offset`.
    fn nextCharLen(offset: usize): usize {
        if (offset >= _.source.len) return 0;
        const n = utf8SeqLen(_.source[offset]);
        if (n == 0 || offset + n > _.source.len) return 1;
        return n;
    }

    fn peekByte(offset: usize): u8? {
        if (offset >= _.source.len) return null;
        return _.source[offset];
    }

    fn startsWithAt(offset: usize, prefix: string): bool {
        if (offset > _.source.len) return false;
        return startsWithBytes(_.source[offset..], prefix);
    }

    fn spanSince(start: usize, end: usize): SimpleSpan {
        return SimpleSpan.init(_.context_id, start, end);
    }

    fn eoi(): SimpleSpan {
        return SimpleSpan.init(_.context_id, _.source.len, _.source.len);
    }
}

/// Zero-copy raw byte slice input (`chumsky::input::SliceInput` / `ValueInput` / `BorrowInput`).
pub struct SliceInput {
    bytes: []const u8 = "",
    context_id: usize = 0,

    static fn init(bytes: []const u8): SliceInput {
        return SliceInput{ bytes: bytes, context_id: 0 };
    }

    static fn withContext(bytes: []const u8, ctx_id: usize): SliceInput {
        return SliceInput{ bytes: bytes, context_id: ctx_id };
    }

    fn len(): usize {
        return _.bytes.len;
    }

    fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    fn peek(offset: usize): u8? {
        if (offset >= _.bytes.len) return null;
        return _.bytes[offset];
    }

    fn slice(start: usize, end: usize): []const u8 {
        const s = if (start <= _.bytes.len) start else _.bytes.len;
        const e = if (end <= _.bytes.len) end else _.bytes.len;
        if (e < s) return "";
        return _.bytes[s..e];
    }

    fn startsWithAt(offset: usize, prefix: []const u8): bool {
        if (offset > _.bytes.len) return false;
        return startsWithBytes(_.bytes[offset..], prefix);
    }

    fn spanSince(start: usize, end: usize): SimpleSpan {
        return SimpleSpan.init(_.context_id, start, end);
    }

    fn eoi(): SimpleSpan {
        return SimpleSpan.init(_.context_id, _.bytes.len, _.bytes.len);
    }
}

/// Token slice input where each token carries an explicit `SimpleSpan` (mirrors `chumsky::input::SpannedInput`).
pub struct SpannedInput {
    tokens: []const SpannedToken = [],
    eoi_span: SimpleSpan = SimpleSpan{},

    static fn init(tokens: []const SpannedToken, eoi_span: SimpleSpan): SpannedInput {
        return SpannedInput{
            tokens: tokens,
            eoi_span: eoi_span,
        };
    }

    fn len(): usize {
        return _.tokens.len;
    }

    fn isEmpty(): bool {
        return _.tokens.len == 0;
    }

    fn peek(index: usize): SpannedToken? {
        if (index >= _.tokens.len) return null;
        return _.tokens[index];
    }

    fn tokenSpan(index: usize): SimpleSpan {
        if (index < _.tokens.len) return _.tokens[index].span;
        return _.eoi_span;
    }

    fn spanBetween(start_idx: usize, end_idx: usize): SimpleSpan {
        if (_.tokens.len == 0 || start_idx >= _.tokens.len) {
            return _.eoi_span;
        }
        const s = _.tokens[start_idx].span.start;
        const e = if (end_idx > start_idx && end_idx <= _.tokens.len) _.tokens[end_idx - 1].span.end else s;
        return SimpleSpan.init(_.tokens[start_idx].span.context, s, e);
    }
}

/// Span-remapping wrapper around an input (mirrors `chumsky::input::MappedSpan`).
pub struct MappedSpan {
    base_offset: usize = 0,
    context_id: usize = 0,
    scale: usize = 1,

    static fn init(base_offset: usize, context_id: usize): MappedSpan {
        return MappedSpan{
            base_offset: base_offset,
            context_id: context_id,
            scale: 1,
        };
    }

    fn mapSpan(sp: SimpleSpan): SimpleSpan {
        return SimpleSpan.init(
            _.context_id,
            _.base_offset + sp.start * _.scale,
            _.base_offset + sp.end * _.scale,
        );
    }
}

/// Context-tagged wrapper around an input (mirrors `chumsky::input::WithContext`).
pub struct WithContext {
    source: string = "",
    context_id: usize = 0,

    static fn init(source: string, context_id: usize): WithContext {
        return WithContext{
            source: source,
            context_id: context_id,
        };
    }

    fn toStrInput(): StrInput {
        return StrInput.withContext(_.source, _.context_id);
    }
}

/// Mapped input projecting bytes through a transformation function (mirrors `chumsky::input::MappedInput`).
pub struct MappedInput {
    source: []const u8 = "",
    eoi_span: SimpleSpan = SimpleSpan{},
    map_fn: (fn (u8) u8)? = null,

    static fn init(source: []const u8, map_fn: (fn (u8) u8)?): MappedInput {
        return MappedInput{
            source: source,
            eoi_span: SimpleSpan.splat(source.len),
            map_fn: map_fn,
        };
    }

    fn len(): usize {
        return _.source.len;
    }

    fn peek(offset: usize): u8? {
        if (offset >= _.source.len) return null;
        const b = _.source[offset];
        if (f := _.map_fn) {
            return f(b);
        }
        return b;
    }
}

/// Buffered streaming I/O input (mirrors `chumsky::input::IoInput`).
pub struct IoInput {
    buffer: std.ArrayListUnmanaged(u8) = .empty,
    context_id: usize = 0,
    finished: bool = false,

    static fn init(): IoInput {
        return IoInput{ buffer: .empty, context_id: 0, finished: false };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.buffer.deinit(alloc);
    }

    fn feed(*_, alloc: std.mem.Allocator, chunk: []const u8)! {
        try _.buffer.appendSlice(alloc, chunk);
    }

    fn markEof(*_) {
        _.finished = true;
    }

    fn isFinished(): bool {
        return _.finished;
    }

    fn len(): usize {
        return _.buffer.items.len;
    }

    fn asSlice(): []const u8 {
        return _.buffer.items;
    }

    fn toStrInput(): StrInput {
        return StrInput.withContext(_.buffer.items, _.context_id);
    }
}

/// Unified input source passed into `InputRef` for parsing.
pub struct Input {
    kind: InputKind = .Str,
    data: []const u8 = "",
    tokens: []const SpannedToken = [],
    context_id: usize = 0,
    eoi_span: SimpleSpan = SimpleSpan{},
    byte_map: (fn (u8) u8)? = null,

    static fn fromStr(source: string): Input {
        return Input{
            kind: .Str,
            data: source,
            context_id: 0,
            eoi_span: SimpleSpan.splat(source.len),
        };
    }

    static fn fromStrWithContext(source: string, ctx_id: usize): Input {
        return Input{
            kind: .Str,
            data: source,
            context_id: ctx_id,
            eoi_span: SimpleSpan.splatWithContext(ctx_id, source.len),
        };
    }

    static fn fromBytes(bytes: []const u8): Input {
        return Input{
            kind: .Bytes,
            data: bytes,
            context_id: 0,
            eoi_span: SimpleSpan.splat(bytes.len),
        };
    }

    static fn fromTokens(tokens: []const SpannedToken, eoi_span: SimpleSpan): Input {
        return Input{
            kind: .SpannedTokens,
            data: "",
            tokens: tokens,
            context_id: eoi_span.context,
            eoi_span: eoi_span,
        };
    }

    static fn fromMapped(bytes: []const u8, map_fn: fn (u8) u8): Input {
        return Input{
            kind: .Mapped,
            data: bytes,
            context_id: 0,
            eoi_span: SimpleSpan.splat(bytes.len),
            byte_map: map_fn,
        };
    }

    fn len(): usize {
        if (_.kind == .SpannedTokens) return _.tokens.len;
        return _.data.len;
    }

    fn isEmpty(): bool {
        return _.len() == 0;
    }

    fn slice(start: usize, end: usize): []const u8 {
        if (_.kind == .SpannedTokens) return "";
        const s = if (start <= _.data.len) start else _.data.len;
        const e = if (end <= _.data.len) end else _.data.len;
        if (e < s) return "";
        return _.data[s..e];
    }

    fn spanSince(start: usize, end: usize): SimpleSpan {
        if (_.kind == .SpannedTokens) {
            const si = SpannedInput.init(_.tokens, _.eoi_span);
            return si.spanBetween(start, end);
        }
        return SimpleSpan.init(_.context_id, start, end);
    }

    fn makeFoundPattern(offset: usize): RichPattern? {
        if (_.kind == .SpannedTokens) {
            if (offset >= _.tokens.len) return null;
            return RichPattern.token(_.tokens[offset].text);
        }
        if (offset >= _.data.len) return null;
        if (_.kind == .Str) {
            const decoded = decodeCodepoint(_.data, offset);
            if (decoded.valid) {
                return RichPattern.char(decoded.codepoint);
            }
        }
        if (_.kind == .Mapped) {
            if (f := _.byte_map) {
                return RichPattern.byte(f(_.data[offset]));
            }
        }
        return RichPattern.byte(_.data[offset]);
    }
}

/// Auxiliary error emitter passed to `validate` and `map_with` callbacks (mirrors `chumsky::input::Emitter`).
pub struct Emitter {
    alloc: std.mem.Allocator,
    errors: *ErrorBag!,

    static fn init(alloc: std.mem.Allocator, errors: *ErrorBag!): Emitter {
        return Emitter{
            alloc: alloc,
            errors: errors,
        };
    }

    fn emit(err_val: *Rich)! {
        try unsafe { _.errors.emit(_.alloc, err_val) };
    }

    fn emitCustom(span: SimpleSpan, msg: string)! {
        let e = Rich.custom(span, msg);
        try unsafe { _.errors.emit(_.alloc, *e) };
    }
}

/// Metadata passed to `map_with`, `try_map`, and `validate` callbacks (mirrors `chumsky::input::MapExtra`).
pub struct MapExtra {
    span: SimpleSpan,
    slice_text: []const u8,
    context_id: usize,
    state: *ParserState!,

    static fn init(span: SimpleSpan, slice_text: []const u8, ctx_id: usize, state: *ParserState!): MapExtra {
        return MapExtra{
            span: span,
            slice_text: slice_text,
            context_id: ctx_id,
            state: state,
        };
    }

    fn getSpan(): SimpleSpan {
        return _.span;
    }

    fn slice(): []const u8 {
        return _.slice_text;
    }

    fn getContext(): usize {
        return _.context_id;
    }

    fn getStateInt(): i64 {
        return unsafe { _.state.int_val };
    }

    fn setStateInt(val: i64) {
        unsafe {
            _.state.int_val = val;
        }
    }
}

/// Mutable parsing cursor & runtime context passed to every parser (mirrors `chumsky::input::InputRef`).
pub struct InputRef {
    alloc: std.mem.Allocator,
    input: Input,
    cursor: Cursor = Cursor{},
    extra: ParserExtra = ParserExtra{},
    mode: ParseMode = .Emit,
    errors: ErrorBag = ErrorBag{},
    labels: LabelStack = LabelStack{},
    state: ParserState = ParserState{},
    trace: DebugTrace = DebugTrace{},
    recursion_depth: usize = 0,

    static fn init(alloc: std.mem.Allocator, input: Input, extra: ParserExtra): InputRef {
        return InputRef{
            alloc: alloc,
            input: input,
            cursor: Cursor.init(0),
            extra: extra,
            mode: .Emit,
            errors: ErrorBag.init(extra.max_errors),
            labels: LabelStack.init(),
            state: ParserState.init(),
            trace: DebugTrace.init(extra.enable_trace),
            recursion_depth: 0,
        };
    }

    fn deinit(*_) {
        _.errors.deinit(_.alloc);
        _.labels.deinit(_.alloc);
        _.state.deinit(_.alloc);
        _.trace.deinit(_.alloc);
    }

    fn offset(): usize {
        return _.cursor.offset;
    }

    fn remainingLen(): usize {
        const total = _.input.len();
        if (_.cursor.offset >= total) return 0;
        return total - _.cursor.offset;
    }

    fn isAtEnd(): bool {
        return _.cursor.offset >= _.input.len();
    }

    fn remaining(): []const u8 {
        if (_.input.kind == .SpannedTokens) return "";
        if (_.cursor.offset >= _.input.data.len) return "";
        return _.input.data[_.cursor.offset..];
    }

    /// Save a backtracking `Checkpoint`.
    fn save(*_): Checkpoint! {
        const scp = try _.state.onSave(_.alloc, _.cursor.offset);
        return Checkpoint.init(
            _.cursor,
            _.errors.len(),
            _.labels.depth(),
            scp,
            _.extra.context_id,
        );
    }

    /// Rewind cursor, errors, labels, and rollbackable state to `cp`.
    fn rewind(*_, cp: Checkpoint)! {
        _.cursor = cp.cursor;
        _.errors.truncate(_.alloc, cp.err_count);
        _.labels.truncate(cp.label_depth);
        _.extra.context_id = cp.context_id;
        try _.state.onRewind(_.alloc, cp.cursor.offset, cp.state_cp);
    }

    /// Rewind only the cursor (preserving emitted errors — used for lookahead / `rewind()`).
    fn rewindCursorOnly(*_, cp: Checkpoint) {
        _.cursor = cp.cursor;
        _.extra.context_id = cp.context_id;
    }

    /// Peek the next byte at the current cursor without advancing.
    fn peekByte(): u8? {
        if (_.input.kind == .SpannedTokens) return null;
        if (_.cursor.offset >= _.input.data.len) return null;
        const b = _.input.data[_.cursor.offset];
        if (_.input.kind == .Mapped) {
            if (f := _.input.byte_map) return f(b);
        }
        return b;
    }

    /// Peek the next UTF-8 codepoint without advancing.
    fn peekChar(): u32? {
        if (_.input.kind == .SpannedTokens) return null;
        if (_.cursor.offset >= _.input.data.len) return null;
        if (_.input.kind == .Str) {
            const decoded = decodeCodepoint(_.input.data, _.cursor.offset);
            if (decoded.valid) return decoded.codepoint;
        }
        return u32(_.peekByte().?);
    }

    /// Peek the next `SpannedToken` (for token inputs).
    fn peekToken(): SpannedToken? {
        if (_.input.kind != .SpannedTokens) return null;
        if (_.cursor.offset >= _.input.tokens.len) return null;
        return _.input.tokens[_.cursor.offset];
    }

    /// Advance by one byte and return it, or `null` at EOF.
    fn nextByte(*_): u8?! {
        const opt = _.peekByte();
        if (b := opt) {
            const pos = _.cursor.offset;
            _.cursor.offset += 1;
            _.cursor.token_index += 1;
            try _.state.onToken(_.alloc, pos, b);
            return b;
        }
        return null;
    }

    /// Advance by one UTF-8 scalar value and return it, or `null` at EOF.
    fn nextChar(*_): u32?! {
        if (_.input.kind == .SpannedTokens) return null;
        if (_.cursor.offset >= _.input.data.len) return null;
        const pos = _.cursor.offset;
        if (_.input.kind == .Str) {
            const decoded = decodeCodepoint(_.input.data, pos);
            const adv = if (decoded.valid && decoded.len > 0) decoded.len else 1;
            _.cursor.offset += adv;
            _.cursor.token_index += 1;
            try _.state.onToken(_.alloc, pos, _.input.data[pos]);
            return if (decoded.valid) decoded.codepoint else u32(_.input.data[pos]);
        }
        const b = _.peekByte().?;
        _.cursor.offset += 1;
        _.cursor.token_index += 1;
        try _.state.onToken(_.alloc, pos, b);
        return u32(b);
    }

    /// Advance by one `SpannedToken` (for token inputs).
    fn nextToken(*_): SpannedToken? {
        const opt = _.peekToken();
        if (tok := opt) {
            _.cursor.offset += 1;
            _.cursor.token_index += 1;
            return tok;
        }
        return null;
    }

    /// Skip `n` bytes/tokens forward (clamped to input length).
    fn skip(*_, n: usize) {
        const total = _.input.len();
        const next_off = _.cursor.offset + n;
        _.cursor.offset = if (next_off <= total) next_off else total;
        _.cursor.token_index = _.cursor.offset;
    }

    /// Return the slice between `start_cursor` and the current cursor.
    fn sliceSince(start_cursor: Cursor): []const u8 {
        return _.input.slice(start_cursor.offset, _.cursor.offset);
    }

    /// Return the `SimpleSpan` between `start_cursor` and the current cursor.
    fn spanSince(start_cursor: Cursor): SimpleSpan {
        return _.input.spanSince(start_cursor.offset, _.cursor.offset);
    }

    /// Build a `SimpleSpan` covering the single token at the current cursor (or EOI).
    fn currentTokenSpan(): SimpleSpan {
        if (_.input.kind == .SpannedTokens) {
            if (_.cursor.offset < _.input.tokens.len) {
                return _.input.tokens[_.cursor.offset].span;
            }
            return _.input.eoi_span;
        }
        if (_.cursor.offset >= _.input.data.len) {
            return SimpleSpan.splatWithContext(_.input.context_id, _.input.data.len);
        }
        const adv = if (_.input.kind == .Str) (if (utf8SeqLen(_.input.data[_.cursor.offset]) > 0) utf8SeqLen(_.input.data[_.cursor.offset]) else 1) else 1;
        const end_off = if (_.cursor.offset + adv <= _.input.data.len) _.cursor.offset + adv else _.input.data.len;
        return SimpleSpan.init(_.input.context_id, _.cursor.offset, end_off);
    }

    /// Record an expected-pattern error at the current cursor into `errors.alt_error`.
    fn addExpectedError(*_, pat: RichPattern)! {
        if (_.extra.error_detail == .Empty) return;
        const sp = _.currentTokenSpan();
        const found = _.input.makeFoundPattern(_.cursor.offset);
        let e = try Rich.expectedOne(_.alloc, pat, found, sp);
        try _.labels.decorateError(_.alloc, *e, _.cursor.offset);
        try _.errors.mergeAlt(_.alloc, *e);
    }

    /// Record a custom error at `span` directly into the error bag.
    fn emitCustomError(*_, span: SimpleSpan, msg: string)! {
        if (_.extra.error_detail == .Empty) return;
        let e = Rich.custom(span, msg);
        try _.labels.decorateError(_.alloc, *e, _.cursor.offset);
        try _.errors.emit(_.alloc, *e);
    }

    /// Create a `MapExtra` for callbacks spanning from `start_cursor` to the current cursor.
    fn makeMapExtra(*_, start_cursor: Cursor): MapExtra {
        const sp = _.spanSince(start_cursor);
        const sl = _.sliceSince(start_cursor);
        return MapExtra.init(sp, sl, _.extra.context_id, unsafe { *_.state! });
    }
}
