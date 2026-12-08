// Source: crates.io/local-waker@0.1.5 (https://github.com/actix/actix-net/tree/main/local-waker, MIT OR Apache-2.0) | Upstream LOC: 89 -> CP LOC: 101 (113.5%)
// A synchronization primitive for thread-local task wakeup.

/// Function pointer type invoked when a Waker wakes its associated task.
pub type WakeFn = *const fn(ctx: usize) void;

/// A lightweight task wakeup handle (equivalent to Rust's `core::task::Waker`).
/// Stores an opaque context identifier and a wakeup callback function pointer.
pub struct Waker {
    ctx: usize,
    wake_fn: WakeFn,

    /// Construct a new `Waker` from an opaque context value and callback.
    pub static fn init(ctx: usize, wake_fn: WakeFn): Waker {
        return Waker { ctx: ctx, wake_fn: wake_fn };
    }

    /// Construct a no-op `Waker` whose `wake` does nothing.
    pub static fn noop(): Waker {
        return Waker { ctx: 0, wake_fn: noopWake };
    }

    /// Trigger the wakeup callback, consuming this waker logically.
    pub fn wake() {
        _.wake_fn(_.ctx);
    }

    /// Trigger the wakeup callback by reference.
    pub fn wakeByRef() {
        _.wake_fn(_.ctx);
    }

    /// Returns `true` if `other` would wake the same task (matching callback and context).
    pub fn willWake(other: Waker): bool {
        return _.ctx == other.ctx && _.wake_fn == other.wake_fn;
    }

    /// Clone this waker handle.
    pub fn clone(): Waker {
        return Waker { ctx: _.ctx, wake_fn: _.wake_fn };
    }
}

fn noopWake(_ctx: usize) {}

/// A synchronization primitive for thread-local task wakeup.
/// Consumers call `register` before checking the result of a computation and producers
/// call `wake` after producing the computation. Calling `wake` before `register` is a
/// no-op, and a single `LocalWaker` may be reused for any number of cycles.
pub struct LocalWaker {
    waker: Waker?,

    /// Creates a new, empty `LocalWaker`.
    pub static fn init(): LocalWaker {
        return LocalWaker { waker: null };
    }

    /// Creates a default (empty) `LocalWaker`.
    pub static fn default(): LocalWaker {
        return LocalWaker.init();
    }

    /// Registers the waker to be notified on calls to `wake`.
    /// Returns `true` if a waker was already registered before this call.
    pub fn register(*_, waker: Waker): bool {
        let registered = false;
        if (prev := _.waker) {
            if (waker.willWake(prev)) {
                return true;
            }
            registered = true;
        }
        _.waker = waker.clone();
        return registered;
    }

    /// Calls `wake` on the last `Waker` passed to `register`.
    /// If `register` has not been called yet, this does nothing.
    pub fn wake(*_) {
        if (w := _.take()) {
            w.wake();
        }
    }

    /// Returns the last `Waker` passed to `register`, leaving this `LocalWaker` empty.
    pub fn take(*_): Waker? {
        const prev = _.waker;
        _.waker = null;
        return prev;
    }

    /// Returns `true` if a waker is currently registered.
    pub fn isRegistered(): bool {
        return _.waker != null;
    }

    /// Debug label matching upstream `fmt::Debug` (`"LocalWaker"`).
    pub fn debugName(): []const u8 {
        return "LocalWaker";
    }
}
