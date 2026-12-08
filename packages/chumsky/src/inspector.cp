// packages/chumsky/src/inspector.cp — Parser state inspection, checkpoints, rollback & truncation (chumsky::inspector)
// Faithful port of chumsky@0.14.2 src/inspector.rs: Inspector, SimpleState, RollbackState, TruncateState.

const std = @import("std");
import { SimpleSpan } from "./span.cp";

/// Event kind emitted to an `Inspector` as tokens are consumed and checkpoints are saved/rewound.
pub enum InspectorEventKind {
    TokenConsumed,
    CheckpointSaved,
    CheckpointRewound,
    StateUpdated,
    ErrorEmitted,
    RecoveryTriggered,
}

/// Recorded inspector event with offset and optional tag.
pub struct InspectorEvent {
    kind: InspectorEventKind,
    offset: usize = 0,
    span: SimpleSpan = SimpleSpan{},
    tag: string = "",
    token_byte: u8 = 0,

    static fn token(offset: usize, b: u8): InspectorEvent {
        return InspectorEvent{
            kind: .TokenConsumed,
            offset: offset,
            span: SimpleSpan.new(offset, offset + 1),
            tag: "",
            token_byte: b,
        };
    }

    static fn saved(offset: usize): InspectorEvent {
        return InspectorEvent{
            kind: .CheckpointSaved,
            offset: offset,
            span: SimpleSpan.splat(offset),
        };
    }

    static fn rewound(offset: usize): InspectorEvent {
        return InspectorEvent{
            kind: .CheckpointRewound,
            offset: offset,
            span: SimpleSpan.splat(offset),
        };
    }

    static fn stateUpdate(offset: usize, tag: string): InspectorEvent {
        return InspectorEvent{
            kind: .StateUpdated,
            offset: offset,
            span: SimpleSpan.splat(offset),
            tag: tag,
        };
    }
}

/// Simple non-backtracking user state container (mirrors `chumsky::inspector::SimpleState<T>`).
/// Mutations persist even if the parser backtracks.
pub struct SimpleState<T> {
    value: T,

    static fn init(initial: T): SimpleState<T> {
        return SimpleState<T>{ value: initial };
    }

    fn get(): T {
        return _.value;
    }

    fn set(*_, next_val: T) {
        _.value = next_val;
    }

    /// Save returns a dummy checkpoint (SimpleState does not roll back on rewind).
    fn save(): usize {
        return 0;
    }

    /// Rewind is a no-op for `SimpleState`.
    fn rewind(*_, checkpoint: usize) {
        * = checkpoint;
    }
}

/// Backtracking-aware state container (mirrors `chumsky::inspector::RollbackState<T>`).
/// Snapshots its value at every checkpoint and restores it on rewind.
pub struct RollbackState<T> {
    value: T,
    history: std.ArrayListUnmanaged(T) = .empty,

    static fn init(initial: T): RollbackState<T> {
        return RollbackState<T>{
            value: initial,
            history: .empty,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.history.deinit(alloc);
    }

    fn get(): T {
        return _.value;
    }

    fn set(*_, next_val: T) {
        _.value = next_val;
    }

    /// Push a snapshot of the current value and return its checkpoint index.
    fn save(*_, alloc: std.mem.Allocator): usize! {
        const idx = _.history.items.len;
        try _.history.append(alloc, _.value);
        return idx;
    }

    /// Restore the state to the snapshot saved at `checkpoint`.
    fn rewind(*_, checkpoint: usize) {
        if (checkpoint < _.history.items.len) {
            _.value = _.history.items[checkpoint];
            _.history.items.len = checkpoint;
        }
    }

    fn historyDepth(): usize {
        return _.history.items.len;
    }
}

/// Append-only vector state that truncates back to checkpoint length on rewind.
/// Mirrors `chumsky::inspector::TruncateState<T>`.
pub struct TruncateState<T> {
    items: std.ArrayListUnmanaged(T) = .empty,

    static fn init(): TruncateState<T> {
        return TruncateState<T>{ items: .empty };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.items.deinit(alloc);
    }

    fn push(*_, alloc: std.mem.Allocator, item: T)! {
        try _.items.append(alloc, item);
    }

    fn len(): usize {
        return _.items.items.len;
    }

    fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    fn slice(): []const T {
        return _.items.items;
    }

    fn save(): usize {
        return _.items.items.len;
    }

    fn rewind(*_, checkpoint: usize) {
        if (checkpoint <= _.items.items.len) {
            _.items.items.len = checkpoint;
        }
    }

    fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}

/// Built-in parser state store combining integer counters, string flags, and event recording.
/// Used directly inside `InputRef` for stateful parsing (`set_state`, `map_with`, `validate`, `semantic_indentation`).
pub struct ParserState {
    int_val: i64 = 0,
    indent_level: usize = 0,
    indent_stack: std.ArrayListUnmanaged(usize) = .empty,
    flags: u64 = 0,
    tag: string = "",
    tokens_consumed: usize = 0,
    checkpoints_saved: usize = 0,
    rewinds: usize = 0,
    record_events: bool = false,
    events: std.ArrayListUnmanaged(InspectorEvent) = .empty,

    static fn init(): ParserState {
        return ParserState{};
    }

    static fn withInt(v: i64): ParserState {
        return ParserState{ int_val: v };
    }

    static fn recording(): ParserState {
        return ParserState{ record_events: true };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.indent_stack.deinit(alloc);
        _.events.deinit(alloc);
    }

    fn onToken(*_, alloc: std.mem.Allocator, offset: usize, b: u8)! {
        _.tokens_consumed += 1;
        if (_.record_events) {
            try _.events.append(alloc, InspectorEvent.token(offset, b));
        }
    }

    fn onSave(*_, alloc: std.mem.Allocator, offset: usize): StateCheckpoint! {
        _.checkpoints_saved += 1;
        if (_.record_events) {
            try _.events.append(alloc, InspectorEvent.saved(offset));
        }
        return StateCheckpoint{
            int_val: _.int_val,
            indent_level: _.indent_level,
            indent_depth: _.indent_stack.items.len,
            flags: _.flags,
            tag: _.tag,
        };
    }

    fn onRewind(*_, alloc: std.mem.Allocator, offset: usize, cp: StateCheckpoint)! {
        _.rewinds += 1;
        _.int_val = cp.int_val;
        _.indent_level = cp.indent_level;
        if (cp.indent_depth <= _.indent_stack.items.len) {
            _.indent_stack.items.len = cp.indent_depth;
        }
        _.flags = cp.flags;
        _.tag = cp.tag;
        if (_.record_events) {
            try _.events.append(alloc, InspectorEvent.rewound(offset));
        }
    }

    fn pushIndent(*_, alloc: std.mem.Allocator, level: usize)! {
        try _.indent_stack.append(alloc, level);
        _.indent_level = level;
    }

    fn popIndent(*_): usize? {
        if (_.indent_stack.items.len == 0) return null;
        const popped = _.indent_stack.pop().?;
        _.indent_level = if (_.indent_stack.items.len > 0) _.indent_stack.items[_.indent_stack.items.len - 1] else 0;
        return popped;
    }

    fn currentIndent(): usize {
        return _.indent_level;
    }

    fn setFlag(*_, bit: u6) {
        _.flags |= (u64(1) << bit);
    }

    fn clearFlag(*_, bit: u6) {
        _.flags &= ~(u64(1) << bit);
    }

    fn hasFlag(bit: u6): bool {
        return (_.flags & (u64(1) << bit)) != 0;
    }

    fn eventCount(): usize {
        return _.events.items.len;
    }
}

/// Snapshot of `ParserState` captured inside an input `Checkpoint`.
pub struct StateCheckpoint {
    int_val: i64 = 0,
    indent_level: usize = 0,
    indent_depth: usize = 0,
    flags: u64 = 0,
    tag: string = "",
}
