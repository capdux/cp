// Type definitions for CP

import { strEq } from "cap:ascii";
export enum PEventError {
    None,
    InvalidCount,
    InvalidLimit,
    InvalidTimeout,
    IncompatibleEmitter,
    Aborted,
    Rejected,
    TimedOut
}

export class TimeoutError {
    message: &[]u8,
    timeout_ms: i64,
}

export class EventPayload {
    args: [8]&[]u8,
    argc: usize,
    multi_args: bool,
    fn fromSingle(val: &[]u8): EventPayload;
    fn fromMulti(vals: &[]&[]u8): EventPayload;
    fn empty(): EventPayload;
    fn first(): (&[]u8)?;
    fn at(idx: usize): (&[]u8)?;
    fn slice(): &[]&[]u8;
}

export class AbortSignal {
    aborted: bool,
    reason: (&[]u8)?,
    fn abort(_: auto, reason: (&[]u8)?);
    fn isAborted(): bool;
}

export enum HandlerRole {
    Value,
    Reject,
    Resolve
}

export enum EmitterFamily {
    EventTarget,
    NodeOnOff,
    NodeAddRemove,
    Incompatible
}

export class ListenerSlot {
    id: usize,
    active: bool,
    event_name: &[]u8,
    role: HandlerRole,
    ctx: (&mut anyopaque)?,
    dispatch: DispatchFn?,
}

export class EventEmitter {
    family: EmitterFamily,
    slots: [64]ListenerSlot,
    next_id: usize,
    fn isCompatible(): bool;
    fn addListener(_: auto, event_name: &[]u8, role: HandlerRole, ctx: &mut anyopaque, dispatch: DispatchFn): usize?;
    fn removeListener(_: auto, id: usize): bool;
    fn listenerCount(event_name: &[]u8): usize;
    fn totalListeners(): usize;
    fn emit(_: auto, event_name: &[]u8, val: &[]u8);
    fn emitMulti(_: auto, event_name: &[]u8, vals: &[]&[]u8);
    fn emitPayload(_: auto, event_name: &[]u8, payload: EventPayload);
}

export class HandlerSpec {
    event_name: &[]u8,
    role: HandlerRole,
}

export class HandlerMap {
    entries: [32]HandlerSpec,
    len: usize,
    fn has(name: &[]u8): bool;
    fn addFamily(_: auto, names: &[]&[]u8, role: HandlerRole);
}

export fn buildListenerHandlers(main_events: &[]&[]u8, rejection_events: &[]&[]u8, resolution_events: &[]&[]u8): HandlerMap;
export class PEventOptions {
    count: usize,
    limit: usize?,
    multi_args: bool,
    rejection_multi_args: bool,
    resolve_immediately: bool,
    timeout_ms: i64?,
    filter: FilterFn?,
    rejection_events: &[]&[]u8,
    resolution_events: &[]&[]u8,
    signal: (&mut AbortSignal)?,
}

export fn isValidTimeout(timeout_ms: i64?): bool;
export fn shapePayload(payload: EventPayload, multi_args: bool): EventPayload;
export class PEventMultiple {
    emitter: &mut EventEmitter,
    opts: PEventOptions,
    items: [64]EventPayload,
    item_count: usize,
    listener_ids: [32]usize,
    listener_id_count: usize,
    is_done: bool,
    settled: bool,
    resolved: bool,
    rejected: bool,
    err_kind: PEventError,
    rejection_payload: EventPayload?,
    abort_reason: (&[]u8)?,
    fn init(emitter: &mut EventEmitter, init_opts: PEventOptions): PEventMultiple;
    fn attach(_: auto, events: &[]&[]u8);
    fn failWith(_: auto, kind: PEventError, payload: EventPayload?, reason: (&[]u8)?);
    fn onEvent(_: auto, role: HandlerRole, raw_payload: EventPayload);
    fn checkAbort(_: auto);
    fn checkTimeout(_: auto, elapsed_ms: i64): TimeoutError?;
    fn cancel(_: auto);
    fn itemsSlice(): &[]EventPayload;
}

export fn dispatchMultiple(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);
export class PEvent {
    inner: PEventMultiple,
    fn init(emitter: &mut EventEmitter, opts_in: PEventOptions): PEvent;
    fn attach(_: auto, events: &[]&[]u8);
    fn value(): EventPayload?;
    fn cancel(_: auto);
}

export class IteratorStep {
    done: bool,
    pending: bool,
    has_error: bool,
    err_kind: PEventError,
    value: EventPayload?,
    err_payload: EventPayload?,
}

export class PEventIterator {
    emitter: &mut EventEmitter,
    opts: PEventOptions,
    value_queue: [64]EventPayload,
    queue_head: usize,
    queue_tail: usize,
    listener_ids: [32]usize,
    listener_id_count: usize,
    is_done: bool,
    is_resolving: bool,
    has_pending_error: bool,
    pending_err_kind: PEventError,
    pending_err_payload: EventPayload?,
    resolution_value: EventPayload?,
    event_count: usize,
    fn init(emitter: &mut EventEmitter, init_opts: PEventOptions): PEventIterator;
    fn attach(_: auto, events: &[]&[]u8);
    fn cancel(_: auto, final_value: EventPayload?);
    fn rejectIterator(_: auto, kind: PEventError, payload: EventPayload?);
    fn onEvent(_: auto, role: HandlerRole, raw_payload: EventPayload);
    fn next(_: auto): IteratorStep;
    fn finish(_: auto, val: EventPayload?): IteratorStep;
}

export fn dispatchIterator(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);
