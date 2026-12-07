// Type definitions for CP

import { LensList } from "./lens_list.cp";
import { AbortSignal, EventListenerFn, ListenerOptions, ListenerResult, TypedEvent } from "./event.cp";
import { BeforeEmitHookFn, HookKind, HookRegistry, LifecycleHookFn } from "./hooks.cp";
export enum InsertMode {
    append,
    prepend
}

export class ListenerSlot {
    id: u64,
    lens_id: u64,
    cb: EventListenerFn,
    ctx: usize,
    once: bool,
    is_typeless: bool,
    active: bool,
    signal: (&mut AbortSignal)?,
}

export class ListenerHandle {
    id: u64,
    cb: EventListenerFn,
    ctx: usize,
    once: bool,
    is_typeless: bool,
}

export class EmitIterator {
    emitter: &mut Emitter,
    ev: &mut TypedEvent,
    snapshot_ids: []u64,
    cursor: usize,
    done: bool,
    fn deinit(_: auto);
    fn next(_: auto): ListenerResult?;
}

export class Emitter {
    alloc: std.mem.Allocator,
    emitter_id: u64,
    lens: LensList,
    slots: std.ArrayList(ListenerSlot),
    hooks: HookRegistry,
    next_listener_id: u64,
    fn init(alloc: std.mem.Allocator): Emitter;
    fn deinit(_: auto);
    fn onLifecycleHook(_: auto, kind: HookKind, cb: LifecycleHookFn, ctx: usize, opts: ListenerOptions): !u64;
    fn onBeforeEmitHook(_: auto, cb: BeforeEmitHookFn, ctx: usize, opts: ListenerOptions): !u64;
    fn removeHook(_: auto, hook_id: u64): bool;
    fn on(_: auto, event_type: &[]u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64;
    fn once(_: auto, event_type: &[]u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64;
    fn earlyOn(_: auto, event_type: &[]u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64;
    fn earlyOnce(_: auto, event_type: &[]u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64;
    fn addListener(_: auto, event_type: &[]u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions, mode: InsertMode): !u64;
    fn removeBySlotIndex(_: auto, slot_idx: usize): bool;
    fn off(_: auto, event_type: &[]u8, cb: EventListenerFn): bool;
    fn removeListener(_: auto, event_type: &[]u8, cb: EventListenerFn): bool;
    fn removeListenerById(_: auto, listener_id: u64): bool;
    fn removeAllListeners(_: auto, event_type: (&[]u8)?);
    fn listeners(alloc: std.mem.Allocator, event_type: (&[]u8)?): ![]ListenerHandle;
    fn listenerCount(event_type: (&[]u8)?): usize;
    fn eventNames(alloc: std.mem.Allocator): ![]&[]u8;
    fn invokeSlot(_: auto, slot_idx: usize, ev: &mut TypedEvent): ListenerResult;
    fn emit(_: auto, ev: &mut TypedEvent): !bool;
    fn emitCollect(_: auto, alloc: std.mem.Allocator, ev: &mut TypedEvent): ![]ListenerResult;
    fn emitAsIterator(_: auto, ev: &mut TypedEvent): !EmitIterator;
}

