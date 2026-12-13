// nan::uv_loop_bridge — libuv event loop / async / timer / work request abstractions used by NAN
const std = @import("std");

pub const NanTimerCallbackFn = *const fn (u64, usize) void;

/// Virtual `uv_timer_t` entry scheduled on `NanEventLoop`.
pub struct NanTimerEntry {
    pub id: u64,
    pub fire_at_ms: u64,
    pub repeat_ms: u64,
    pub callback: NanTimerCallbackFn,
    pub user_data: usize,
    pub active: bool,
    pub refed: bool,
    pub fire_count: u64,
}

/// Virtual `uv_async_t` wakeup handle (`Nan::AsyncProgressWorker` async trigger).
pub struct NanAsyncHandle {
    pub id: u64,
    pub pending_signals: u64,
    pub closed: bool,
    pub refed: bool,

    pub static fn init(id: u64): NanAsyncHandle {
        return NanAsyncHandle{
            id: id,
            pending_signals: 0,
            closed: false,
            refed: true,
        };
    }

    pub fn send(*_): bool {
        if (_.closed) return false;
        _.pending_signals += 1;
        return true;
    }

    pub fn consume(*_): u64 {
        let n = _.pending_signals;
        _.pending_signals = 0;
        return n;
    }

    pub fn close(*_) {
        _.closed = true;
        _.refed = false;
    }
}

/// Deterministic `uv_loop_t` bridge (`Nan::GetCurrentEventLoop()`).
pub struct NanEventLoop {
    pub now_ms: u64,
    pub timers: std.ArrayList(NanTimerEntry),
    pub async_handles: std.ArrayList(NanAsyncHandle),
    pub next_id: u64,
    pub ticks: u64,

    pub static fn init(): NanEventLoop {
        return NanEventLoop{
            now_ms: 0,
            timers: .empty,
            async_handles: .empty,
            next_id: 1,
            ticks: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.timers.deinit(allocator);
        _.async_handles.deinit(allocator);
    }

    pub fn setTimeout(*_, allocator: std.mem.Allocator, delay_ms: u64, cb: NanTimerCallbackFn, user_data: usize): !u64 {
        let id = _.next_id;
        _.next_id += 1;
        try _.timers.append(allocator, NanTimerEntry{
            id: id,
            fire_at_ms: _.now_ms + delay_ms,
            repeat_ms: 0,
            callback: cb,
            user_data: user_data,
            active: true,
            refed: true,
            fire_count: 0,
        });
        return id;
    }

    pub fn setInterval(*_, allocator: std.mem.Allocator, interval_ms: u64, cb: NanTimerCallbackFn, user_data: usize): !u64 {
        let id = _.next_id;
        _.next_id += 1;
        let step = if (interval_ms == 0) 1 else interval_ms;
        try _.timers.append(allocator, NanTimerEntry{
            id: id,
            fire_at_ms: _.now_ms + step,
            repeat_ms: step,
            callback: cb,
            user_data: user_data,
            active: true,
            refed: true,
            fire_count: 0,
        });
        return id;
    }

    pub fn stopTimer(*_, id: u64): bool {
        for (i of 0.._.timers.items.len) {
            if (_.timers.items[i].id == id and _.timers.items[i].active) {
                _.timers.items[i].active = false;
                return true;
            }
        }
        return false;
    }

    pub fn createAsyncHandle(*_, allocator: std.mem.Allocator): !u64 {
        let id = _.next_id;
        _.next_id += 1;
        try _.async_handles.append(allocator, NanAsyncHandle.init(id));
        return id;
    }

    pub fn signalAsync(*_, id: u64): bool {
        for (i of 0.._.async_handles.items.len) {
            if (_.async_handles.items[i].id == id) {
                return _.async_handles.items[i].send();
            }
        }
        return false;
    }

    /// Advance virtual clock by `delta_ms` and fire all due timers.
    pub fn advanceAndRun(*_, delta_ms: u64): usize {
        _.now_ms += delta_ms;
        _.ticks += 1;
        let fired: usize = 0;
        for (i of 0.._.timers.items.len) {
            if (_.timers.items[i].active and _.timers.items[i].fire_at_ms <= _.now_ms) {
                let t = _.timers.items[i];
                t.callback(t.id, t.user_data);
                _.timers.items[i].fire_count += 1;
                fired += 1;
                if (t.repeat_ms > 0) {
                    _.timers.items[i].fire_at_ms = _.now_ms + t.repeat_ms;
                } else {
                    _.timers.items[i].active = false;
                }
            }
        }
        return fired;
    }

    pub fn activeRefCount(): usize {
        let n: usize = 0;
        for (t of _.timers.items) {
            if (t.active and t.refed) n += 1;
        }
        for (a of _.async_handles.items) {
            if (!a.closed and a.refed) n += 1;
        }
        return n;
    }
}
