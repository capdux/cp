const std = @import("std");
import { ListenerOptions, TypedEvent } from "./event.cp";

/// Built-in emitter lifecycle hooks matching rettime's `emitter.hooks`.
pub enum HookKind {
    newListener,
    removeListener,
    beforeEmit,
}

pub fn hookKindName(kind: HookKind): []const u8 {
    return switch (kind) {
        .newListener => "newListener",
        .removeListener => "removeListener",
        .beforeEmit => "beforeEmit",
    };
}

/// Callback invoked for `newListener` and `removeListener` hooks.
pub type LifecycleHookFn = *const fn ([]const u8, u64, usize): void;

/// Callback invoked for `beforeEmit` hooks. Returning `false` skips the listener.
pub type BeforeEmitHookFn = *const fn (*TypedEvent, usize): bool;

pub struct HookEntry {
    id: u64;
    kind: HookKind;
    lifecycle_cb: LifecycleHookFn?;
    before_emit_cb: BeforeEmitHookFn?;
    ctx: usize;
    once: bool;
    persist: bool;
    active: bool;
}

/// Manages emitter lifecycle hooks with snapshot-safe iteration and `once`/`persist` support.
pub struct HookRegistry {
    alloc: std.mem.Allocator;
    entries: std.ArrayList(HookEntry);
    next_id: u64;

    pub static fn init(alloc: std.mem.Allocator): HookRegistry {
        return HookRegistry {
            alloc: alloc,
            entries: .empty,
            next_id: 1,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
    }

    pub fn onLifecycle(*_, kind: HookKind, cb: LifecycleHookFn, ctx: usize, opts: ListenerOptions): !u64 {
        if (sig := opts.signal) {
            if (sig.isAborted()) return 0;
        }
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(_.alloc, HookEntry {
            id: id,
            kind: kind,
            lifecycle_cb: cb,
            before_emit_cb: null,
            ctx: ctx,
            once: opts.once,
            persist: opts.persist,
            active: true,
        });
        return id;
    }

    pub fn onBeforeEmit(*_, cb: BeforeEmitHookFn, ctx: usize, opts: ListenerOptions): !u64 {
        if (sig := opts.signal) {
            if (sig.isAborted()) return 0;
        }
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(_.alloc, HookEntry {
            id: id,
            kind: .beforeEmit,
            lifecycle_cb: null,
            before_emit_cb: cb,
            ctx: ctx,
            once: opts.once,
            persist: opts.persist,
            active: true,
        });
        return id;
    }

    pub fn removeHookById(*_, id: u64): bool {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].id == id && _.entries.items[i].active) {
                _.entries.items[i].active = false;
                return true;
            }
        }
        return false;
    }

    pub fn removeNonPersistent(*_) {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].active && !_.entries.items[i].persist) {
                _.entries.items[i].active = false;
            }
        }
    }

    pub fn countActive(kind: HookKind?): usize {
        let n: usize = 0;
        for (entry of _.entries.items) {
            if (!entry.active) continue;
            if (k := kind) {
                if (entry.kind != k) continue;
            }
            n += 1;
        }
        return n;
    }

    pub fn fireLifecycle(*_, kind: HookKind, event_type: []const u8, listener_id: u64) {
        let ids: [64]u64 = undefined;
        let count: usize = 0;
        for (entry of _.entries.items) {
            if (entry.active && entry.kind == kind && count < ids.len) {
                ids[count] = entry.id;
                count += 1;
            }
        }
        for (k of 0..count) {
            const target_id = ids[k];
            for (i of 0.._.entries.items.len) {
                if (_.entries.items[i].id == target_id && _.entries.items[i].active) {
                    const cb = _.entries.items[i].lifecycle_cb;
                    const ctx = _.entries.items[i].ctx;
                    if (_.entries.items[i].once) _.entries.items[i].active = false;
                    if (f := cb) f(event_type, listener_id, ctx);
                    break;
                }
            }
        }
    }

    pub fn fireBeforeEmit(*_, ev: *TypedEvent): bool {
        let ids: [64]u64 = undefined;
        let count: usize = 0;
        for (entry of _.entries.items) {
            if (entry.active && entry.kind == .beforeEmit && count < ids.len) {
                ids[count] = entry.id;
                count += 1;
            }
        }
        for (k of 0..count) {
            const target_id = ids[k];
            for (i of 0.._.entries.items.len) {
                if (_.entries.items[i].id == target_id && _.entries.items[i].active) {
                    const cb = _.entries.items[i].before_emit_cb;
                    const ctx = _.entries.items[i].ctx;
                    if (_.entries.items[i].once) _.entries.items[i].active = false;
                    if (f := cb) {
                        if (!f(ev, ctx)) return false;
                    }
                    break;
                }
            }
        }
        return true;
    }
}
