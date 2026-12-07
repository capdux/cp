const std = @import("std");

/// Abort callback invoked when an AbortSignal transitions to aborted.
pub type AbortCallback = *const fn (usize): void;

struct AbortSubscription {
    id: u64;
    cb: AbortCallback;
    ctx: usize;
}

/// Lightweight AbortSignal matching Web/Node AbortController semantics.
pub struct AbortSignal {
    alloc: std.mem.Allocator;
    aborted: bool;
    reason: ([]const u8)?;
    subs: std.ArrayList(AbortSubscription);
    next_sub_id: u64;

    pub static fn init(alloc: std.mem.Allocator): AbortSignal {
        return AbortSignal {
            alloc: alloc,
            aborted: false,
            reason: null,
            subs: .empty,
            next_sub_id: 1,
        };
    }

    pub fn deinit(*_) {
        _.subs.deinit(_.alloc);
    }

    pub fn isAborted(): bool {
        return _.aborted;
    }

    pub fn addAbortListener(*_, cb: AbortCallback, ctx: usize): !u64 {
        const id = _.next_sub_id;
        _.next_sub_id += 1;
        try _.subs.append(_.alloc, AbortSubscription {
            id: id,
            cb: cb,
            ctx: ctx,
        });
        return id;
    }

    pub fn removeAbortListener(*_, id: u64): bool {
        for (i of 0.._.subs.items.len) {
            if (_.subs.items[i].id == id) {
                * = _.subs.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn abort(*_, reason: ([]const u8)?) {
        if (_.aborted) return;
        _.aborted = true;
        _.reason = reason;
        let snapshot = _.subs.items;
        for (sub of snapshot) {
            sub.cb(sub.ctx);
        }
        _.subs.clearRetainingCapacity();
    }
}

/// Options passed when registering an event listener or lifecycle hook.
pub struct ListenerOptions {
    once: bool = false;
    signal: (*AbortSignal)? = null;
    persist: bool = false;
}

/// Typed event payload with propagation control and optional return value.
pub struct TypedEvent {
    event_type: []const u8;
    data: []const u8;
    cancelable: bool;
    default_prevented: bool;
    propagation_stopped_by: u64?;
    immediate_propagation_stopped: bool;
    tag: usize;

    pub static fn init(event_type: []const u8, data: []const u8): TypedEvent {
        return TypedEvent {
            event_type: event_type,
            data: data,
            cancelable: true,
            default_prevented: false,
            propagation_stopped_by: null,
            immediate_propagation_stopped: false,
            tag: 0,
        };
    }

    pub static fn initWithTag(event_type: []const u8, data: []const u8, tag: usize): TypedEvent {
        return TypedEvent {
            event_type: event_type,
            data: data,
            cancelable: true,
            default_prevented: false,
            propagation_stopped_by: null,
            immediate_propagation_stopped: false,
            tag: tag,
        };
    }

    pub fn preventDefault(*_) {
        if (_.cancelable) {
            _.default_prevented = true;
        }
    }

    pub fn isDefaultPrevented(): bool {
        return _.default_prevented;
    }

    pub fn stopPropagation(*_, emitter_id: u64) {
        _.propagation_stopped_by = emitter_id;
    }

    pub fn stopImmediatePropagation(*_) {
        _.immediate_propagation_stopped = true;
    }

    pub fn isStoppedForOtherEmitter(emitter_id: u64): bool {
        if (owner := _.propagation_stopped_by) {
            return owner != emitter_id;
        }
        return false;
    }

    pub fn isImmediateStopped(): bool {
        return _.immediate_propagation_stopped;
    }

    pub fn resetPropagation(*_) {
        _.propagation_stopped_by = null;
        _.immediate_propagation_stopped = false;
    }
}

/// Result value returned by a listener invocation.
pub struct ListenerResult {
    has_value: bool;
    int_val: i64;
    str_val: []const u8;

    pub static fn none(): ListenerResult {
        return ListenerResult { has_value: false, int_val: 0, str_val: "" };
    }

    pub static fn fromInt(v: i64): ListenerResult {
        return ListenerResult { has_value: true, int_val: v, str_val: "" };
    }

    pub static fn fromStr(s: []const u8): ListenerResult {
        return ListenerResult { has_value: true, int_val: 0, str_val: s };
    }
}

/// Listener callback signature receiving mutable event pointer and caller context.
pub type EventListenerFn = *const fn (*TypedEvent, usize): ListenerResult;
