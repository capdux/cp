// Source: npm/node-abort-controller@3.1.1 (https://github.com/southpolesteve/node-abort-controller, MIT) | Upstream LOC: 89 -> CP LOC: 84 (94.4%)
const std = @import("std");

pub const AbortError = error { AbortError, TimeoutError, OutOfMemory };
pub struct AbortEvent { pub event_type: []const u8, pub target: *AbortSignal }
pub type AbortListener = *const fn (AbortEvent, usize): void;
pub struct AbortListenerEntry { pub name: []const u8, pub handler: AbortListener, pub ctx: usize = 0 }

pub struct AbortSignal {
    pub aborted: bool = false,
    pub reason: ([]const u8)? = null,
    pub onabort: AbortListener? = null,
    pub onabort_ctx: usize = 0,
    pub timeout_ms: u64? = null,
    listeners: std.ArrayListUnmanaged(AbortListenerEntry) = .empty,

    pub static fn init(): AbortSignal { return AbortSignal {}; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.listeners.deinit(alloc); }
    pub fn toString(): []const u8 { return "[object AbortSignal]"; }
    pub fn toStringTag(): []const u8 { return "AbortSignal"; }

    pub fn addEventListener(*_, alloc: std.mem.Allocator, name: []const u8, handler: AbortListener, ctx: usize): !void {
        try _.listeners.append(alloc, AbortListenerEntry { name: name, handler: handler, ctx: ctx });
    }

    pub fn removeEventListener(*_, name: []const u8, handler: AbortListener) {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            const item = _.listeners.items[i];
            if (std.mem.eql(u8, item.name, name) && item.handler == handler) {
                * = _.listeners.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn dispatchEvent(*_, event_type: []const u8) {
        const ev = AbortEvent { event_type: event_type, target: _ };
        if (std.mem.eql(u8, event_type, "abort")) {
            if (cb := _.onabort) { cb(ev, _.onabort_ctx); }
        }
        for (item of _.listeners.items) {
            if (std.mem.eql(u8, item.name, event_type)) item.handler(ev, item.ctx);
        }
    }

    pub fn throwIfAborted(): !void {
        if (!_.aborted) return;
        if (r := _.reason) {
            if (std.mem.eql(u8, r, "TimeoutError")) return AbortError.TimeoutError;
        }
        return AbortError.AbortError;
    }

    pub static fn createAborted(reason: ([]const u8)?): AbortSignal {
        let ctrl = AbortController.init();
        ctrl.abort(reason);
        return ctrl.signal;
    }

    pub static fn timeout(ms: u64): AbortSignal {
        let sig = AbortSignal.init();
        sig.timeout_ms = ms;
        if (ms == 0) { sig.aborted = true; sig.reason = "TimeoutError"; }
        return sig;
    }
}

pub struct AbortController {
    pub signal: AbortSignal = AbortSignal.init(),

    pub static fn init(): AbortController { return AbortController { signal: AbortSignal.init() }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.signal.deinit(alloc); }
    pub fn toString(): []const u8 { return "[object AbortController]"; }
    pub fn toStringTag(): []const u8 { return "AbortController"; }

    pub fn abort(*_, reason: ([]const u8)?) {
        if (_.signal.aborted) return;
        _.signal.aborted = true;
        _.signal.reason = reason ?? "AbortError";
        _.signal.dispatchEvent("abort");
    }
}
