// Source: crates.io/pollster@1.0.3 (https://github.com/zesterer/pollster, MIT OR Apache-2.0) | Upstream LOC: 142 -> CP LOC: 157 (110.6%)
//
// Synchronously block the current thread until a future completes.
// Uses a speculative initial poll fast path and futex-backed thread parking on the slow path.

const std = @import("std");
import { Futex } from "cap:sync/futex";

/// Result of polling a future once, mirroring Rust `core::task::Poll<T>`.
pub fn Poll(comptime T: type): type {
    return union(enum) {
        ready: T,
        pending: void,

        /// Returns `true` if the poll result is `ready`.
        pub fn isReady(): bool {
            return switch (_) {
                .ready => true,
                .pending => false,
            };
        }

        /// Returns `true` if the poll result is `pending`.
        pub fn isPending(): bool {
            return !_.isReady();
        }
    };
}

/// Thread-parking signal shared between the blocking caller and any `Waker` clones.
///
/// Cache-line aligned to avoid false sharing across threads.
pub struct Signal {
    /// Futex word: `0` means not notified (parkable), `1` means notified.
    state: std.atomic.Value(u32) align(64) = std.atomic.Value(u32).init(0),
    /// Tracks whether the blocking thread has entered the slow path and may be parked.
    thread_is_set: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),

    /// Create a fresh, un-notified signal.
    pub static fn init(): Signal {
        return Signal{};
    }

    /// Wake the associated thread by reference, matching `Signal::wake_by_ref`.
    ///
    /// Unparking only occurs if the signal was not already notified, ensuring
    /// redundant wakes avoid syscalls while never losing a wake token.
    pub fn wakeByRef(*_) {
        if (_.state.swap(1, .seq_cst) == 0) {
            if (_.thread_is_set.load(.seq_cst)) {
                Futex.wake(&_.state, 1);
            }
        }
    }

    /// Wake the associated thread, matching `Signal::wake`.
    pub fn wake(*_) {
        _.wakeByRef();
    }

    /// Park the current thread until `wake` / `wakeByRef` sets the notification flag.
    ///
    /// Loops to guard against spurious futex wakeups.
    pub fn park(*_) {
        while (_.state.swap(0, .seq_cst) == 0) {
            Futex.wait(&_.state, 0, null) catch {};
        }
    }
}

/// Handle used by asynchronous tasks to notify the `blockOn` executor that a future
/// can make progress.
pub struct Waker {
    signal: *Signal,

    /// Create a `Waker` backed by a `Signal`.
    pub static fn fromSignal(sig: *Signal): Waker {
        return Waker{ .signal = sig };
    }

    /// Wake the task by value.
    pub fn wake() {
        _.signal.wake();
    }

    /// Wake the task without consuming the waker.
    pub fn wakeByRef() {
        _.signal.wakeByRef();
    }

    /// Clone this waker handle (cheap pointer copy).
    pub fn clone(): Waker {
        return Waker{ .signal = _.signal };
    }

    /// Returns `true` if two wakers refer to the same underlying `Signal`.
    pub fn willWake(other: Waker): bool {
        return _.signal == other.signal;
    }
}

/// Execution context passed to `Future.poll`, mirroring Rust `core::task::Context`.
pub struct Context {
    waker_ref: Waker,

    /// Construct a `Context` from a `Waker`.
    pub static fn fromWaker(w: Waker): Context {
        return Context{ .waker_ref = w };
    }

    /// Access the `Waker` associated with this polling context.
    pub fn waker(): Waker {
        return _.waker_ref;
    }
}

/// Helper future that resolves immediately with a precomputed value on the first poll.
pub fn Ready(comptime T: type): type {
    return struct {
        value: T,

        pub static fn init(value: T): @This() {
            return @This(){ .value = value };
        }

        pub fn poll(*_, cx: *Context): Poll(T) {
            * = cx;
            return .{ .ready = _.value };
        }
    };
}

/// Block the current thread until `fut` resolves to `Poll(T).ready`.
///
/// Performs a speculative initial poll to avoid slow-path setup for immediately ready
/// futures, then parks via `Signal` on each `pending` result until woken.
pub fn blockOn(comptime T: type, fut_ptr: anytype): T {
    let sig = Signal.init();
    const waker = Waker.fromSignal(&sig);
    let context = Context.fromWaker(waker);

    // Speculative initial poll fast path.
    switch (fut_ptr.poll(&context)) {
        .ready => |item| return item,
        .pending => {},
    }

    // Slow path: mark thread as parkable before polling again.
    sig.thread_is_set.store(true, .seq_cst);

    while (true) {
        switch (fut_ptr.poll(&context)) {
            .pending => sig.park(),
            .ready => |item| return item,
        }
    }
}
