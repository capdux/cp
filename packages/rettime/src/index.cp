// Source: npm/rettime@0.11.13 (https://github.com/kettanaito/rettime, MIT) | Upstream LOC: 1016 -> CP LOC: 916 (90.2%)
const std = @import("std");

export { LensItem, LensList } from "./lens_list.cp";
export { AbortCallback, AbortSignal, ListenerOptions, TypedEvent, ListenerResult, EventListenerFn } from "./event.cp";
export { HookKind, hookKindName, LifecycleHookFn, BeforeEmitHookFn, HookEntry, HookRegistry } from "./hooks.cp";

import { LensList } from "./lens_list.cp";
import { AbortSignal, EventListenerFn, ListenerOptions, ListenerResult, TypedEvent } from "./event.cp";
import { BeforeEmitHookFn, HookKind, HookRegistry, LifecycleHookFn } from "./hooks.cp";

pub enum InsertMode { append, prepend }

pub struct ListenerSlot {
    id: u64;
    lens_id: u64;
    cb: EventListenerFn;
    ctx: usize;
    once: bool;
    is_typeless: bool;
    active: bool;
    signal: (*AbortSignal)?;
}

pub struct ListenerHandle {
    id: u64;
    cb: EventListenerFn;
    ctx: usize;
    once: bool;
    is_typeless: bool;
}

/// Step-by-step generator over matching listeners (clean-room parity with `emitAsGenerator`).
pub struct EmitIterator {
    emitter: *Emitter;
    ev: *TypedEvent;
    snapshot_ids: []u64;
    cursor: usize;
    done: bool;

    pub fn deinit(*_) {
        unsafe { _.emitter.alloc.free(_.snapshot_ids); }
    }

    pub fn next(*_): ListenerResult? {
        if (_.done) return null;
        while (_.cursor < _.snapshot_ids.len) {
            const lens_id = _.snapshot_ids[_.cursor];
            _.cursor += 1;
            if (_.ev.isStoppedForOtherEmitter(_.emitter.emitter_id)) {
                _.done = true;
                return null;
            }
            if (_.ev.isImmediateStopped()) {
                _.done = true;
                return null;
            }
            const slot_idx = _.emitter.lens.findPayloadById(lens_id) orelse continue;
            if (slot_idx >= _.emitter.slots.items.len) continue;
            const slot = _.emitter.slots.items[slot_idx];
            if (!slot.active) continue;
            if (sig := slot.signal) {
                if (sig.isAborted()) {
                    * = _.emitter.removeBySlotIndex(slot_idx);
                    continue;
                }
            }
            const is_typeless = slot.is_typeless;
            const res = _.emitter.invokeSlot(slot_idx, _.ev);
            if (!is_typeless) return res;
        }
        _.done = true;
        return null;
    }
}

let g_next_emitter_id: u64 = 1;

/// Type-safe EventEmitter with LensList ordering, wildcard listeners ("*"),
/// earlyOn/earlyOnce prepending, AbortSignal cancellation, and lifecycle hooks.
pub struct Emitter {
    alloc: std.mem.Allocator;
    emitter_id: u64;
    lens: LensList;
    slots: std.ArrayList(ListenerSlot);
    hooks: HookRegistry;
    next_listener_id: u64;

    pub static fn init(alloc: std.mem.Allocator): Emitter {
        const eid = g_next_emitter_id;
        g_next_emitter_id += 1;
        return Emitter {
            alloc: alloc,
            emitter_id: eid,
            lens: LensList.init(alloc),
            slots: .empty,
            hooks: HookRegistry.init(alloc),
            next_listener_id: 1,
        };
    }

    pub fn deinit(*_) {
        _.lens.deinit();
        _.slots.deinit(_.alloc);
        _.hooks.deinit();
    }

    /// Registers a lifecycle hook (`newListener` or `removeListener`).
    pub fn onLifecycleHook(*_, kind: HookKind, cb: LifecycleHookFn, ctx: usize, opts: ListenerOptions): !u64 {
        return _.hooks.onLifecycle(kind, cb, ctx, opts);
    }

    /// Registers a `beforeEmit` hook.
    pub fn onBeforeEmitHook(*_, cb: BeforeEmitHookFn, ctx: usize, opts: ListenerOptions): !u64 {
        return _.hooks.onBeforeEmit(cb, ctx, opts);
    }

    /// Removes a previously registered hook by id.
    pub fn removeHook(*_, hook_id: u64): bool {
        return _.hooks.removeHookById(hook_id);
    }

    /// Adds a listener for `event_type` (use `"*"` for typeless wildcard listeners).
    pub fn on(*_, event_type: []const u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64 {
        return _.addListener(event_type, cb, ctx, opts, .append);
    }

    /// Adds a one-time listener for `event_type`.
    pub fn once(*_, event_type: []const u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64 {
        const once_opts = ListenerOptions { once: true, signal: opts.signal, persist: opts.persist };
        return _.addListener(event_type, cb, ctx, once_opts, .append);
    }

    /// Prepends a listener before existing listeners for `event_type`.
    pub fn earlyOn(*_, event_type: []const u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64 {
        return _.addListener(event_type, cb, ctx, opts, .prepend);
    }

    /// Prepends a one-time listener before existing listeners for `event_type`.
    pub fn earlyOnce(*_, event_type: []const u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions): !u64 {
        const once_opts = ListenerOptions { once: true, signal: opts.signal, persist: opts.persist };
        return _.addListener(event_type, cb, ctx, once_opts, .prepend);
    }

    fn addListener(*_, event_type: []const u8, cb: EventListenerFn, ctx: usize, opts: ListenerOptions, mode: InsertMode): !u64 {
        if (sig := opts.signal) {
            if (sig.isAborted()) return 0;
        }
        const lid = _.next_listener_id;
        _.next_listener_id += 1;
        _.hooks.fireLifecycle(.newListener, event_type, lid);

        const slot_idx = _.slots.items.len;
        const lens_id = switch (mode) {
            .append => try _.lens.append(event_type, slot_idx),
            .prepend => try _.lens.prepend(event_type, slot_idx),
        };
        try _.slots.append(_.alloc, ListenerSlot {
            id: lid,
            lens_id: lens_id,
            cb: cb,
            ctx: ctx,
            once: opts.once,
            is_typeless: std.mem.eql(u8, event_type, "*"),
            active: true,
            signal: opts.signal,
        });
        return lid;
    }

    fn removeBySlotIndex(*_, slot_idx: usize): bool {
        if (slot_idx >= _.slots.items.len) return false;
        if (!_.slots.items[slot_idx].active) return false;
        const lid = _.slots.items[slot_idx].id;
        const lens_id = _.slots.items[slot_idx].lens_id;
        let type_buf: [128]u8 = undefined;
        let type_len: usize = 0;
        if (k := _.lens.findKeyById(lens_id)) {
            type_len = if (k.len < type_buf.len) k.len else type_buf.len;
            for (i of 0..type_len) type_buf[i] = k[i];
        }
        _.slots.items[slot_idx].active = false;
        * = _.lens.deleteById(lens_id);
        _.hooks.fireLifecycle(.removeListener, type_buf[0..type_len], lid);
        return true;
    }

    /// Removes a listener matching `(event_type, cb)` (alias for `removeListener`).
    pub fn off(*_, event_type: []const u8, cb: EventListenerFn): bool {
        return _.removeListener(event_type, cb);
    }

    /// Removes the first active listener matching `(event_type, cb)`.
    pub fn removeListener(*_, event_type: []const u8, cb: EventListenerFn): bool {
        const ids = _.lens.snapshotExactIds(_.alloc, event_type) catch return false;
        defer { unsafe { _.alloc.free(ids); } }
        for (lens_id of ids) {
            const slot_idx = _.lens.findPayloadById(lens_id) orelse continue;
            if (slot_idx < _.slots.items.len && _.slots.items[slot_idx].active && _.slots.items[slot_idx].cb == cb) {
                return _.removeBySlotIndex(slot_idx);
            }
        }
        return false;
    }

    /// Removes a listener by its unique registration id.
    pub fn removeListenerById(*_, listener_id: u64): bool {
        for (i of 0.._.slots.items.len) {
            if (_.slots.items[i].id == listener_id && _.slots.items[i].active) {
                return _.removeBySlotIndex(i);
            }
        }
        return false;
    }

    /// Removes all listeners for `event_type`, or all listeners and non-persistent hooks if null.
    pub fn removeAllListeners(*_, event_type: ([]const u8)?) {
        if (et := event_type) {
            const ids = _.lens.snapshotExactIds(_.alloc, et) catch return;
            defer { unsafe { _.alloc.free(ids); } }
            for (lens_id of ids) {
                if (slot_idx := _.lens.findPayloadById(lens_id)) {
                    * = _.removeBySlotIndex(slot_idx);
                }
            }
            return;
        }
        const all_slots = _.lens.getAll(_.alloc) catch return;
        defer { unsafe { _.alloc.free(all_slots); } }
        for (slot_idx of all_slots) {
            * = _.removeBySlotIndex(slot_idx);
        }
        _.hooks.removeNonPersistent();
    }

    /// Returns the list of active listeners for `event_type` (or all if null).
    pub fn listeners(alloc: std.mem.Allocator, event_type: ([]const u8)?): ![]ListenerHandle {
        const slot_indices = try _.lens.get(alloc, event_type);
        defer { unsafe { alloc.free(slot_indices); } }
        let out: std.ArrayList(ListenerHandle) = .empty;
        errdefer out.deinit(alloc);
        for (idx of slot_indices) {
            if (idx >= _.slots.items.len) continue;
            const s = _.slots.items[idx];
            if (!s.active) continue;
            if (sig := s.signal) {
                if (sig.isAborted()) continue;
            }
            try out.append(alloc, ListenerHandle {
                id: s.id,
                cb: s.cb,
                ctx: s.ctx,
                once: s.once,
                is_typeless: s.is_typeless,
            });
        }
        return out.toOwnedSlice(alloc);
    }

    /// Returns the number of active listeners for `event_type` (or total if null).
    pub fn listenerCount(event_type: ([]const u8)?): usize {
        if (event_type == null) {
            let total: usize = 0;
            for (s of _.slots.items) {
                if (!s.active) continue;
                if (sig := s.signal) {
                    if (sig.isAborted()) continue;
                }
                total += 1;
            }
            return total;
        }
        const et = event_type.?;
        let count: usize = 0;
        for (item of _.lens.items.items) {
            if (!std.mem.eql(u8, item.key, et)) continue;
            if (item.payload_idx >= _.slots.items.len) continue;
            const s = _.slots.items[item.payload_idx];
            if (!s.active) continue;
            if (sig := s.signal) {
                if (sig.isAborted()) continue;
            }
            count += 1;
        }
        return count;
    }

    /// Returns distinct event types currently registered.
    pub fn eventNames(alloc: std.mem.Allocator): ![][]const u8 {
        return _.lens.uniqueKeys(alloc);
    }

    fn invokeSlot(*_, slot_idx: usize, ev: *TypedEvent): ListenerResult {
        if (!_.hooks.fireBeforeEmit(ev)) return ListenerResult.none();
        const cb = _.slots.items[slot_idx].cb;
        const ctx = _.slots.items[slot_idx].ctx;
        const is_once = _.slots.items[slot_idx].once;
        if (is_once) {
            * = _.removeBySlotIndex(slot_idx);
        }
        return cb(ev, ctx);
    }

    /// Emits `ev` synchronously to all matching listeners (including `"*"` wildcard listeners).
    /// Returns true if the event had at least one listener for `ev.event_type`.
    pub fn emit(*_, ev: *TypedEvent): !bool {
        if (_.lens.isEmpty()) return false;
        const has_listeners = _.listenerCount(ev.event_type) > 0;
        const snapshot = try _.lens.snapshotMatchingIds(_.alloc, ev.event_type);
        defer { unsafe { _.alloc.free(snapshot); } }
        for (lens_id of snapshot) {
            if (ev.isStoppedForOtherEmitter(_.emitter_id)) return false;
            if (ev.isImmediateStopped()) break;
            const slot_idx = _.lens.findPayloadById(lens_id) orelse continue;
            if (slot_idx >= _.slots.items.len) continue;
            const slot = _.slots.items[slot_idx];
            if (!slot.active) continue;
            if (sig := slot.signal) {
                if (sig.isAborted()) {
                    * = _.removeBySlotIndex(slot_idx);
                    continue;
                }
            }
            * = _.invokeSlot(slot_idx, ev);
        }
        return has_listeners;
    }

    /// Emits `ev` and collects return values from all typed listeners (skipping `"*"` listeners).
    pub fn emitCollect(*_, alloc: std.mem.Allocator, ev: *TypedEvent): ![]ListenerResult {
        let out: std.ArrayList(ListenerResult) = .empty;
        errdefer out.deinit(alloc);
        if (_.lens.isEmpty()) return out.toOwnedSlice(alloc);
        const snapshot = try _.lens.snapshotMatchingIds(_.alloc, ev.event_type);
        defer { unsafe { _.alloc.free(snapshot); } }
        for (lens_id of snapshot) {
            if (ev.isStoppedForOtherEmitter(_.emitter_id)) break;
            if (ev.isImmediateStopped()) break;
            const slot_idx = _.lens.findPayloadById(lens_id) orelse continue;
            if (slot_idx >= _.slots.items.len) continue;
            const slot = _.slots.items[slot_idx];
            if (!slot.active) continue;
            if (sig := slot.signal) {
                if (sig.isAborted()) {
                    * = _.removeBySlotIndex(slot_idx);
                    continue;
                }
            }
            const is_typeless = slot.is_typeless;
            const res = _.invokeSlot(slot_idx, ev);
            if (!is_typeless) try out.append(alloc, res);
        }
        return out.toOwnedSlice(alloc);
    }

    /// Creates a lazy step-by-step iterator over matching listeners (mirrors `emitAsGenerator`).
    pub fn emitAsIterator(*_, ev: *TypedEvent): !EmitIterator {
        const snapshot = try _.lens.snapshotMatchingIds(_.alloc, ev.event_type);
        return EmitIterator {
            emitter: _,
            ev: ev,
            snapshot_ids: snapshot,
            cursor: 0,
            done: false,
        };
    }
}
