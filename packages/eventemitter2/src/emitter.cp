const std = @import("std");
import { ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";
import {
    DEFAULT_MAX_LISTENERS,
    DEFAULT_DELIMITER,
    EVENT_NEW_LISTENER,
    EVENT_REMOVE_LISTENER,
    EVENT_ERROR,
    EmitterError,
    EventPayload,
    AsyncOutcome,
    ListenerFn,
    AsyncListenerFn,
    EmitterOptions,
    ListenerOptions,
    ListenerEntry,
    AnyListenerEntry,
    ListenerHandle,
    MemoryLeakWarning,
    WaitForOptions,
    WaitForState,
    WaitForEntry,
    EventMapping,
    EmitAsyncResult,
} from "./types.cp";
import { ListenerTree, splitNamespace, matchPattern } from "./tree.cp";
import { ObserverManager, forwardTrampoline } from "./observer.cp";

fn hostForwardEmit(host_ptr: (*anyopaque)?, event_name: []const u8, payload: EventPayload) {
    const raw = host_ptr orelse return;
    let emitter: *EventEmitter2 = unsafe { @ptrCast(@alignCast(raw)) };
    * = emitter.emit(event_name, payload) catch false;
}

/// Full-featured wildcard & delimiter-namespaced EventEmitter2 (1:1 port of hij1nx/EventEmitter2).
pub struct EventEmitter2 {
    alloc: std.mem.Allocator,
    wildcard: bool,
    delimiter: []const u8,
    new_listener: bool,
    remove_listener: bool,
    max_listeners: usize,
    verbose_memory_leak: bool,
    ignore_errors: bool,
    current_event: []const u8 = "",
    next_id: u64 = 1,
    tree: ListenerTree,
    entries: std.ArrayListUnmanaged(ListenerEntry) = .empty,
    any_listeners: std.ArrayListUnmanaged(AnyListenerEntry) = .empty,
    waiters: std.ArrayListUnmanaged(WaitForEntry) = .empty,
    leak_warnings: std.ArrayListUnmanaged(MemoryLeakWarning) = .empty,
    observers: ObserverManager,

    pub static fn init(alloc: std.mem.Allocator, opts: EmitterOptions): !EventEmitter2 {
        const tree = try ListenerTree.init(alloc);
        return EventEmitter2 {
            alloc: alloc,
            wildcard: opts.wildcard,
            delimiter: if (opts.delimiter.len > 0) opts.delimiter else DEFAULT_DELIMITER,
            new_listener: opts.new_listener,
            remove_listener: opts.remove_listener,
            max_listeners: opts.max_listeners,
            verbose_memory_leak: opts.verbose_memory_leak,
            ignore_errors: opts.ignore_errors,
            tree: tree,
            observers: ObserverManager.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.observers.deinit();
        _.tree.deinit();
        for (e of _.entries.items) {
            unsafe { _.alloc.free(e.event_pattern); }
        }
        _.entries.deinit(_.alloc);
        _.any_listeners.deinit(_.alloc);
        for (w of _.waiters.items) {
            unsafe { _.alloc.free(w.event_pattern); }
            if (me := w.matched_event) unsafe { _.alloc.free(me); }
        }
        _.waiters.deinit(_.alloc);
        for (lw of _.leak_warnings.items) {
            unsafe { _.alloc.free(lw.event_name); }
        }
        _.leak_warnings.deinit(_.alloc);
    }

    pub fn setMaxListeners(*_, n: usize) {
        _.max_listeners = n;
    }

    pub fn getMaxListeners(): usize {
        return _.max_listeners;
    }

    pub fn currentEvent(): []const u8 {
        return _.current_event;
    }

    pub fn leakWarningCount(): usize {
        return _.leak_warnings.items.len;
    }

    pub fn clearLeakWarnings(*_) {
        for (lw of _.leak_warnings.items) {
            unsafe { _.alloc.free(lw.event_name); }
        }
        _.leak_warnings.clearRetainingCapacity();
    }

    fn findEntryIdx(id: u64): usize? {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].id == id) return i;
        }
        return null;
    }

    fn findWaiterIdx(id: u64): usize? {
        for (i of 0.._.waiters.items.len) {
            if (_.waiters.items[i].id == id) return i;
        }
        return null;
    }

    fn checkMemoryLeak(*_, event_name: []const u8): !void {
        if (_.max_listeners == 0) return;
        const count = try _.listenerCount(event_name);
        if (count > _.max_listeners) {
            const dup_name = try unsafe { _.alloc.dupe(u8, event_name) };
            try _.leak_warnings.append(_.alloc, MemoryLeakWarning {
                event_name: dup_name,
                count: count,
                max_listeners: _.max_listeners,
                verbose: _.verbose_memory_leak,
            });
        }
    }

    fn registerListener(
        *_,
        event_pattern: []const u8,
        callback: ListenerFn?,
        async_callback: AsyncListenerFn?,
        ctx: (*anyopaque)?,
        ttl: usize?,
        prepend: bool,
        opts: ListenerOptions,
    ): !ListenerHandle {
        if (_.new_listener && !strEq(event_pattern, EVENT_NEW_LISTENER)) {
            * = try _.emit(EVENT_NEW_LISTENER, EventPayload.fromStr(event_pattern));
        }

        const id = _.next_id;
        _.next_id += 1;
        const dup_pat = try unsafe { _.alloc.dupe(u8, event_pattern) };
        errdefer { unsafe { _.alloc.free(dup_pat); } }

        try _.entries.append(_.alloc, ListenerEntry {
            id: id,
            event_pattern: dup_pat,
            callback: callback,
            async_callback: async_callback,
            ctx: ctx,
            ttl: ttl,
            options: opts,
            active: true,
        });

        if (_.wildcard) {
            let segs = try splitNamespace(_.alloc, event_pattern, _.delimiter);
            defer segs.deinit(_.alloc);
            try _.tree.grow(segs.items, id, prepend);
        } else {
            const single: [1][]const u8 = [event_pattern];
            try _.tree.grow(&single, id, prepend);
        }

        try _.checkMemoryLeak(event_pattern);

        return ListenerHandle {
            id: id,
            event_pattern: dup_pat,
            is_any: false,
        };
    }

    /// Registers a persistent listener at the end of the listener list for `event`.
    pub fn on(*_, event: []const u8, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        return try _.registerListener(event, callback, null, ctx, null, false, ListenerOptions {});
    }

    /// Alias for `on`.
    pub fn addListener(*_, event: []const u8, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        return try _.on(event, callback, ctx);
    }

    /// Registers a persistent listener with explicit `ListenerOptions`.
    pub fn onWithOptions(*_, event: []const u8, callback: ListenerFn, ctx: (*anyopaque)?, opts: ListenerOptions): !ListenerHandle {
        return try _.registerListener(event, callback, null, ctx, null, false, opts);
    }

    /// Registers a persistent listener at the front of the listener list for `event`.
    pub fn prependListener(*_, event: []const u8, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        return try _.registerListener(event, callback, null, ctx, null, true, ListenerOptions {});
    }

    /// Registers an async-outcome listener for `emitAsync`.
    pub fn onAsync(*_, event: []const u8, callback: AsyncListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        return try _.registerListener(event, null, callback, ctx, null, false, ListenerOptions { async_flag: true });
    }

    /// Registers a one-shot listener that automatically unregisters after firing once.
    pub fn once(*_, event: []const u8, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        return try _.registerListener(event, callback, null, ctx, 1, false, ListenerOptions {});
    }

    /// Prepends a one-shot listener.
    pub fn prependOnceListener(*_, event: []const u8, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        return try _.registerListener(event, callback, null, ctx, 1, true, ListenerOptions {});
    }

    /// Registers a listener that fires at most `ttl` times before auto-removal.
    pub fn many(*_, event: []const u8, ttl: usize, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        if (ttl == 0) return EmitterError.InvalidTtl;
        return try _.registerListener(event, callback, null, ctx, ttl, false, ListenerOptions {});
    }

    /// Prepends a TTL-limited listener.
    pub fn prependMany(*_, event: []const u8, ttl: usize, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        if (ttl == 0) return EmitterError.InvalidTtl;
        return try _.registerListener(event, callback, null, ctx, ttl, true, ListenerOptions {});
    }

    /// Registers a catch-all listener invoked on every emitted event.
    pub fn onAny(*_, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        const id = _.next_id;
        _.next_id += 1;
        try _.any_listeners.append(_.alloc, AnyListenerEntry {
            id: id,
            callback: callback,
            ctx: ctx,
            active: true,
        });
        return ListenerHandle {
            id: id,
            event_pattern: "*",
            is_any: true,
        };
    }

    /// Prepends a catch-all listener.
    pub fn prependAny(*_, callback: ListenerFn, ctx: (*anyopaque)?): !ListenerHandle {
        const id = _.next_id;
        _.next_id += 1;
        try _.any_listeners.insert(_.alloc, 0, AnyListenerEntry {
            id: id,
            callback: callback,
            ctx: ctx,
            active: true,
        });
        return ListenerHandle {
            id: id,
            event_pattern: "*",
            is_any: true,
        };
    }

    /// Removes a catch-all listener matching `callback` (and optional `ctx`).
    pub fn offAny(*_, callback: ListenerFn): bool {
        let i: usize = 0;
        while (i < _.any_listeners.items.len) {
            if (_.any_listeners.items[i].callback == callback) {
                * = _.any_listeners.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Removes a catch-all listener by handle ID.
    pub fn offAnyById(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.any_listeners.items.len) {
            if (_.any_listeners.items[i].id == id) {
                * = _.any_listeners.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Returns a slice of all active `onAny` listener entries.
    pub fn listenersAny(): []const AnyListenerEntry {
        return _.any_listeners.items;
    }

    /// Removes a specific listener by `(event, callback)`.
    pub fn off(*_, event: []const u8, callback: ListenerFn): !bool {
        let target_id: u64? = null;
        for (e of _.entries.items) {
            if (!e.active) continue;
            if (strEq(e.event_pattern, event)) {
                if (cb := e.callback) {
                    if (cb == callback) {
                        target_id = e.id;
                        break;
                    }
                }
            }
        }
        const id = target_id orelse return false;
        return try _.offById(id);
    }

    /// Alias for `off`.
    pub fn removeListener(*_, event: []const u8, callback: ListenerFn): !bool {
        return try _.off(event, callback);
    }

    /// Removes a listener by its `ListenerHandle.id`.
    pub fn offById(*_, id: u64): !bool {
        if (_.offAnyById(id)) return true;
        const idx = _.findEntryIdx(id) orelse return false;
        if (!_.entries.items[idx].active) return false;
        _.entries.items[idx].active = false;
        const pat = _.entries.items[idx].event_pattern;
        if (_.wildcard) {
            let segs = try splitNamespace(_.alloc, pat, _.delimiter);
            defer segs.deinit(_.alloc);
            * = _.tree.remove(segs.items, id);
        } else {
            const single: [1][]const u8 = [pat];
            * = _.tree.remove(&single, id);
        }
        if (_.remove_listener && !strEq(pat, EVENT_REMOVE_LISTENER)) {
            * = try _.emit(EVENT_REMOVE_LISTENER, EventPayload.fromStr(pat));
        }
        return true;
    }

    /// Removes all listeners for `event`, or all listeners across the emitter if `event == null`.
    pub fn removeAllListeners(*_, event: ([]const u8)?): !void {
        if (ev := event) {
            let removed_ids: std.ArrayListUnmanaged(u64) = .empty;
            defer removed_ids.deinit(_.alloc);
            if (_.wildcard) {
                let segs = try splitNamespace(_.alloc, ev, _.delimiter);
                defer segs.deinit(_.alloc);
                try _.tree.removePath(segs.items, &removed_ids);
            } else {
                const single: [1][]const u8 = [ev];
                try _.tree.removePath(&single, &removed_ids);
            }
            for (rid of removed_ids.items) {
                if (e_idx := _.findEntryIdx(rid)) {
                    _.entries.items[e_idx].active = false;
                }
            }
        } else {
            _.tree.clear();
            for (i of 0.._.entries.items.len) {
                _.entries.items[i].active = false;
            }
            _.any_listeners.clearRetainingCapacity();
        }
    }

    fn collectMatchingIds(event: []const u8, out: *std.ArrayListUnmanaged(u64)): !void {
        if (_.wildcard) {
            let segs = try splitNamespace(_.alloc, event, _.delimiter);
            defer segs.deinit(_.alloc);
            try _.tree.search(segs.items, out);
        } else {
            const single: [1][]const u8 = [event];
            try _.tree.search(&single, out);
        }
    }

    fn resolveWaitersForEvent(*_, event: []const u8, payload: EventPayload): !void {
        const is_err = strEq(event, EVENT_ERROR);
        for (i of 0.._.waiters.items.len) {
            if (_.waiters.items[i].state != .pending) continue;
            if (is_err && !_.waiters.items[i].handle_error && !strEq(_.waiters.items[i].event_pattern, EVENT_ERROR)) {
                _.waiters.items[i].state = .rejected;
                _.waiters.items[i].err_msg = payload.asStr() orelse "error";
                continue;
            }
            const matched = if (_.wildcard)
                try matchPattern(_.alloc, _.waiters.items[i].event_pattern, event, _.delimiter)
            else
                strEq(_.waiters.items[i].event_pattern, event);
            if (!matched) continue;
            if (flt := _.waiters.items[i].filter) {
                if (!flt(_.waiters.items[i].filter_ctx, event, payload)) continue;
            }
            _.waiters.items[i].state = .resolved;
            _.waiters.items[i].result_payload = payload;
            _.waiters.items[i].matched_event = try unsafe { _.alloc.dupe(u8, event) };
        }
    }

    /// Emits `event` with `payload`, invoking all matching listeners and `onAny` listeners.
    /// Returns `true` if at least one listener was invoked, or `EmitterError.UnhandledError`
    /// if `"error"` was emitted with no listeners and `ignore_errors == false`.
    pub fn emit(*_, event: []const u8, payload: EventPayload): !bool {
        let matched_ids: std.ArrayListUnmanaged(u64) = .empty;
        defer matched_ids.deinit(_.alloc);
        try _.collectMatchingIds(event, &matched_ids);

        const prev_event = _.current_event;
        _.current_event = event;
        defer _.current_event = prev_event;

        let invoked: bool = false;

        // Snapshot `onAny` listeners before invoking.
        let any_snap: std.ArrayListUnmanaged(AnyListenerEntry) = .empty;
        defer any_snap.deinit(_.alloc);
        try any_snap.appendSlice(_.alloc, _.any_listeners.items);

        for (a of any_snap.items) {
            if (!a.active) continue;
            a.callback(a.ctx, event, payload);
            invoked = true;
        }

        // Invoke matched listeners in registration order, updating TTL for `once`/`many`.
        let to_remove = ManagedVec<u64>.init(_.alloc);

        for (lid of matched_ids.items) {
            const idx = _.findEntryIdx(lid) orelse continue;
            if (!_.entries.items[idx].active) continue;
            const cb_opt = _.entries.items[idx].callback;
            const ctx = _.entries.items[idx].ctx;

            if (rem := _.entries.items[idx].ttl) {
                if (rem <= 1) {
                    _.entries.items[idx].ttl = 0;
                    try to_remove.push(lid);
                } else {
                    _.entries.items[idx].ttl = rem - 1;
                }
            }

            if (cb := cb_opt) {
                cb(ctx, event, payload);
                invoked = true;
            }
        }

        for (rid of to_remove.items) {
            * = try _.offById(rid);
        }

        try _.resolveWaitersForEvent(event, payload);

        if (!invoked && strEq(event, EVENT_ERROR) && !_.ignore_errors) {
            return EmitterError.UnhandledError;
        }
        return invoked;
    }

    /// Emits `event` and collects outcomes from all matching sync and async listeners.
    pub fn emitAsync(*_, event: []const u8, payload: EventPayload): !EmitAsyncResult {
        let result = EmitAsyncResult.init(_.alloc);
        errdefer result.deinit();

        let matched_ids: std.ArrayListUnmanaged(u64) = .empty;
        defer matched_ids.deinit(_.alloc);
        try _.collectMatchingIds(event, &matched_ids);

        const prev_event = _.current_event;
        _.current_event = event;
        defer _.current_event = prev_event;

        for (a of _.any_listeners.items) {
            if (!a.active) continue;
            a.callback(a.ctx, event, payload);
            try result.outcomes.append(_.alloc, AsyncOutcome { .ok = .none });
        }

        let to_remove = ManagedVec<u64>.init(_.alloc);

        for (lid of matched_ids.items) {
            const idx = _.findEntryIdx(lid) orelse continue;
            if (!_.entries.items[idx].active) continue;

            if (rem := _.entries.items[idx].ttl) {
                if (rem <= 1) {
                    _.entries.items[idx].ttl = 0;
                    try to_remove.push(lid);
                } else {
                    _.entries.items[idx].ttl = rem - 1;
                }
            }

            if (acb := _.entries.items[idx].async_callback) {
                const outcome = acb(_.entries.items[idx].ctx, event, payload);
                try result.outcomes.append(_.alloc, outcome);
            } else if (cb := _.entries.items[idx].callback) {
                cb(_.entries.items[idx].ctx, event, payload);
                try result.outcomes.append(_.alloc, AsyncOutcome { .ok = .none });
            }
        }

        for (rid of to_remove.items) {
            * = try _.offById(rid);
        }

        try _.resolveWaitersForEvent(event, payload);
        return result;
    }

    /// Returns all active listener entries matching `event` (or all listeners if `event == null`).
    pub fn listeners(alloc: std.mem.Allocator, event: ([]const u8)?): !std.ArrayListUnmanaged(ListenerEntry) {
        let ids: std.ArrayListUnmanaged(u64) = .empty;
        defer ids.deinit(alloc);
        if (ev := event) {
            try _.collectMatchingIds(ev, &ids);
        } else {
            try _.tree.collectAllListenerIds(&ids);
        }
        let out: std.ArrayListUnmanaged(ListenerEntry) = .empty;
        errdefer out.deinit(alloc);
        for (lid of ids.items) {
            if (idx := _.findEntryIdx(lid)) {
                if (_.entries.items[idx].active) {
                    try out.append(alloc, _.entries.items[idx]);
                }
            }
        }
        return out;
    }

    /// Returns all active event names registered on this emitter.
    pub fn eventNames(alloc: std.mem.Allocator): !std.ArrayListUnmanaged([]u8) {
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            for (s of out.items) unsafe { alloc.free(s); }
            out.deinit(alloc);
        }
        try _.tree.collectEvents(alloc, _.delimiter, &out);
        return out;
    }

    /// Returns the number of active listeners matching `event`.
    pub fn listenerCount(event: []const u8): !usize {
        let ids: std.ArrayListUnmanaged(u64) = .empty;
        defer ids.deinit(_.alloc);
        try _.collectMatchingIds(event, &ids);
        let count: usize = 0;
        for (lid of ids.items) {
            if (idx := _.findEntryIdx(lid)) {
                if (_.entries.items[idx].active) count += 1;
            }
        }
        return count;
    }

    /// Returns true if any listener matches `event` (or if any listener exists when `event == null`).
    pub fn hasListeners(event: ([]const u8)?): !bool {
        if (ev := event) {
            if (_.any_listeners.items.len > 0) return true;
            return (try _.listenerCount(ev)) > 0;
        }
        if (_.any_listeners.items.len > 0) return true;
        for (e of _.entries.items) {
            if (e.active) return true;
        }
        return false;
    }

    /// Registers a `waitFor` watcher for `event` with optional filter and timeout.
    pub fn waitFor(*_, event: []const u8, opts: WaitForOptions, now_ms: u64): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        const dup_pat = try unsafe { _.alloc.dupe(u8, event) };
        errdefer { unsafe { _.alloc.free(dup_pat); } }
        try _.waiters.append(_.alloc, WaitForEntry {
            id: id,
            event_pattern: dup_pat,
            filter: opts.filter,
            filter_ctx: opts.filter_ctx,
            handle_error: opts.handle_error,
            deadline_ms: if (opts.timeout_ms > 0) now_ms + opts.timeout_ms else 0,
            has_timeout: opts.timeout_ms > 0,
            state: .pending,
        });
        return id;
    }

    /// Expires pending `waitFor` entries whose deadline <= `now_ms`.
    pub fn pollWaitForTimeouts(*_, now_ms: u64): usize {
        let expired: usize = 0;
        for (i of 0.._.waiters.items.len) {
            if (_.waiters.items[i].state == .pending && _.waiters.items[i].has_timeout) {
                if (now_ms >= _.waiters.items[i].deadline_ms) {
                    _.waiters.items[i].state = .timed_out;
                    _.waiters.items[i].err_msg = "timeout";
                    expired += 1;
                }
            }
        }
        return expired;
    }

    /// Cancels a pending `waitFor` watcher by ID.
    pub fn cancelWaitFor(*_, waiter_id: u64): bool {
        const idx = _.findWaiterIdx(waiter_id) orelse return false;
        if (_.waiters.items[idx].state != .pending) return false;
        _.waiters.items[idx].state = .canceled;
        _.waiters.items[idx].err_msg = "canceled";
        return true;
    }

    /// Retrieves a snapshot of a `waitFor` entry by ID.
    pub fn getWaitFor(waiter_id: u64): WaitForEntry? {
        if (idx := _.findWaiterIdx(waiter_id)) return _.waiters.items[idx];
        return null;
    }

    /// Subscribes this emitter to forward `mappings` emitted by `target` (mirrors `listenTo`).
    pub fn listenTo(*_, target: *EventEmitter2, mappings: []const EventMapping, prefix: ([]const u8)?): !void {
        const target_raw: (*anyopaque)? = unsafe { @ptrCast(target) };
        const host_raw: (*anyopaque)? = unsafe { @ptrCast(_) };
        let obs = try _.observers.getOrCreateObserver(target_raw);
        for (m of mappings) {
            const dst_name = try ObserverManager.formatMappedEvent(_.alloc, m.target_event, prefix, _.delimiter);
            defer { unsafe { _.alloc.free(dst_name); } }
            let binding = try obs.addBinding(host_raw, hostForwardEmit, m.source_event, dst_name);
            const bind_raw: (*anyopaque)? = unsafe { @ptrCast(binding) };
            const handle = try target.on(m.source_event, forwardTrampoline, bind_raw);
            binding.listener_id = handle.id;
        }
    }

    /// Stops forwarding events from `target` (all events if `event == null`, or matching `event`).
    pub fn stopListeningTo(*_, target: *EventEmitter2, event: ([]const u8)?): !bool {
        const target_raw: (*anyopaque)? = unsafe { @ptrCast(target) };
        const idx = _.observers.findTargetIndex(target_raw) orelse return false;
        let removed_ids: std.ArrayListUnmanaged(u64) = .empty;
        defer removed_ids.deinit(_.alloc);
        try _.observers.observers.items[idx].removeBindingsForEvent(event, &removed_ids);
        for (rid of removed_ids.items) {
            * = try target.offById(rid);
        }
        _.observers.removeObserverIfEmpty(target_raw);
        return removed_ids.items.len > 0;
    }
}
