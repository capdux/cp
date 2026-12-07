// packages/oneshot/src/waker.cp
// Thread parker and async task waker abstraction backed by `cap:sync` Futex.
// Mirrors `oneshot/src/waker.rs` and `oneshot/src/thread.rs`.

const std = @import("std");
import { Futex, Deadline } from "cap:sync/futex";

/// Type-erased callback signature for async task wakers.
pub type WakeFn = *const fn (*anyopaque) void;

/// A lightweight, copyable async task waker handle (ctx pointer + wake function pointer).
pub struct TaskWaker {
    ctx: *anyopaque,
    wake_fn: WakeFn,

    /// Create a `TaskWaker` from an opaque context pointer and wake callback.
    pub static fn init(ctx: *anyopaque, wake_fn: WakeFn): TaskWaker {
        return TaskWaker{
            .ctx = ctx,
            .wake_fn = wake_fn,
        };
    }

    /// Invoke the registered wake callback to schedule the waiting task.
    pub fn wake() {
        _.wake_fn(_.ctx);
    }

    /// Compare two `TaskWaker` instances for pointer identity (mirrors `Waker::will_wake`).
    pub fn willWake(other: TaskWaker): bool {
        return _.ctx == other.ctx and _.wake_fn == other.wake_fn;
    }
}

/// Simple atomic-flag waker helper useful for async poll loops and tests.
pub struct FlagWaker {
    woken: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),
    wake_count: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),

    pub static fn init(): FlagWaker {
        return FlagWaker{};
    }

    fn wakeCallback(raw: *anyopaque) {
        let self_ptr: *FlagWaker = unsafe { @ptrCast(@alignCast(raw)) };
        self_ptr.woken.store(1, .release);
        * = self_ptr.wake_count.fetchAdd(1, .acq_rel);
        Futex.wake(&self_ptr.woken, 1);
    }

    /// Build a `TaskWaker` that sets this `FlagWaker` when triggered.
    pub fn asTaskWaker(*_): TaskWaker {
        const raw: *anyopaque = unsafe { @ptrCast(_) };
        return TaskWaker.init(raw, &wakeCallback);
    }

    /// Return true if `wake()` has been called since construction or last `reset()`.
    pub fn isWoken(): bool {
        return _.woken.load(.acquire) != 0;
    }

    /// Return total number of times this waker has been triggered.
    pub fn count(): u32 {
        return _.wake_count.load(.acquire);
    }

    /// Reset the woken flag to 0 (retaining cumulative `wake_count`).
    pub fn reset(*_) {
        _.woken.store(0, .release);
    }

    /// Block until this `FlagWaker` is woken or `timeout_ns` elapses.
    pub fn wait(*_, timeout_ns: u64?): bool {
        if (_.woken.load(.acquire) != 0) return true;
        Futex.wait(&_.woken, 0, timeout_ns) catch {};
        return _.woken.load(.acquire) != 0;
    }
}

/// Futex-backed single-waiter thread parker (mirrors `std::thread::Thread::unpark` + `park_timeout`).
pub struct ThreadParker {
    /// 0 = parked/not-notified, 1 = notified/unparked.
    flag: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),

    pub static fn init(): ThreadParker {
        return ThreadParker{};
    }

    /// Reset notification flag before entering a wait cycle.
    pub fn reset(*_) {
        _.flag.store(0, .release);
    }

    /// Wake the parked thread (safe to call before or after `park` / `parkTimeout`).
    pub fn unpark(*_) {
        const prev = _.flag.swap(1, .acq_rel);
        if (prev == 0) {
            Futex.wake(&_.flag, 1);
        }
    }

    /// Check whether an unpark token is already available.
    pub fn isUnparked(): bool {
        return _.flag.load(.acquire) != 0;
    }

    /// Park the current thread indefinitely until `unpark()` is called.
    pub fn park(*_) {
        while (_.flag.load(.acquire) == 0) {
            Futex.waitForever(&_.flag, 0);
        }
    }

    /// Park the current thread until `unpark()` is called or `timeout_ns` nanoseconds elapse.
    /// Returns true if unparked, false if timed out.
    pub fn parkTimeout(*_, timeout_ns: u64): bool {
        if (_.flag.load(.acquire) != 0) return true;
        if (timeout_ns == 0) return false;

        const start_ns = monotonicNowNs();
        const deadline_ns = start_ns +| timeout_ns;

        while (_.flag.load(.acquire) == 0) {
            const now_ns = monotonicNowNs();
            if (now_ns >= deadline_ns) {
                return _.flag.load(.acquire) != 0;
            }
            const rem = deadline_ns - now_ns;
            Futex.wait(&_.flag, 0, rem) catch {
                // Timed out; re-check flag once more in case of race.
                return _.flag.load(.acquire) != 0;
            };
        }
        return true;
    }

    /// Park until an absolute monotonic deadline in nanoseconds (`recv_deadline`).
    pub fn parkDeadline(*_, deadline_ns: u64): bool {
        if (_.flag.load(.acquire) != 0) return true;
        const now_ns = monotonicNowNs();
        if (now_ns >= deadline_ns) return false;
        return _.parkTimeout(deadline_ns - now_ns);
    }
}

/// Polymorphic receiver waker stored inside `Channel(T)` while a receiver is waiting.
/// Mirrors `oneshot::waker::ReceiverWaker`.
pub union(enum) ReceiverWaker {
    /// No waker registered.
    none: void,
    /// Blocking OS thread parked on a `ThreadParker` Futex.
    thread: *ThreadParker,
    /// Async task waker callback.
    task: TaskWaker,

    /// Construct a `ReceiverWaker` for a parked OS thread.
    pub static fn fromThread(parker: *ThreadParker): ReceiverWaker {
        return ReceiverWaker{ .thread = parker };
    }

    /// Construct a `ReceiverWaker` for an async task waker.
    pub static fn fromTask(waker: TaskWaker): ReceiverWaker {
        return ReceiverWaker{ .task = waker };
    }

    /// Construct an empty `ReceiverWaker`.
    pub static fn empty(): ReceiverWaker {
        return ReceiverWaker{ .none = {} };
    }

    /// Return true if a waker is present.
    pub fn isSet(): bool {
        return switch (_) {
            .none => false,
            else => true,
        };
    }

    /// Unpark the waiting thread or wake the waiting async task (`ReceiverWaker::unpark`).
    pub fn unpark() {
        switch (_) {
            .none => {},
            .thread => |p| p.unpark(),
            .task => |t| t.wake(),
        }
    }
}

/// Monotonic clock helper returning nanoseconds since an arbitrary fixed epoch.
/// Used for `recvTimeout` and `recvDeadline` deadline calculations.
pub fn monotonicNowNs(): u64 {
    zig {
        var ts: std.os.linux.timespec = undefined;
        const rc = std.os.linux.clock_gettime(.MONOTONIC, &ts);
        if (std.os.linux.errno(rc) != .SUCCESS) return 0;
        const sec: u64 = if (ts.sec > 0) @intCast(ts.sec) else 0;
        const nsec: u64 = if (ts.nsec > 0) @intCast(ts.nsec) else 0;
        return sec *| std.time.ns_per_s +| nsec;
    }
}

/// Convert milliseconds to nanoseconds safely with saturation.
pub fn millisToNs(ms: u64): u64 {
    return ms *| std.time.ns_per_ms;
}

/// Convert microseconds to nanoseconds safely with saturation.
pub fn microsToNs(us: u64): u64 {
    return us *| std.time.ns_per_us;
}

/// Convert seconds to nanoseconds safely with saturation.
pub fn secsToNs(secs: u64): u64 {
    return secs *| std.time.ns_per_s;
}

/// Compute a monotonic deadline `timeout_ns` nanoseconds in the future.
pub fn deadlineAfterNs(timeout_ns: u64): u64 {
    return monotonicNowNs() +| timeout_ns;
}

/// Check if a `cap:sync` `Deadline` has already expired.
pub fn isDeadlineExpired(d: *Deadline): bool {
    return d.isExpired();
}
