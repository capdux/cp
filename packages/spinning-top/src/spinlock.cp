// Atomic Spinlock (Mutex) implementation based on `spinning_top::spinlock`.
// Uses `std.atomic.Value(bool)` with Acquire/Release memory ordering and
// test-and-test-and-set (TTAS) loop with pluggable relax strategy.

const std = @import("std");
import { Spin, Backoff } from "./relax.cp";

/// Raw mutual exclusion spinlock backed by an atomic boolean flag.
pub fn RawSpinlock(comptime R: type): type {
    return struct {
        locked: std.atomic.Value(bool),

        pub static fn init(): @This() {
            return @This(){
                .locked = std.atomic.Value(bool).init(false),
            };
        }

        /// Weak CAS acquisition for use inside spin loops (may spuriously fail).
        pub fn tryLockWeak(*_): bool {
            return _.locked.cmpxchgWeak(false, true, .acquire, .monotonic) == null;
        }

        /// Strong CAS acquisition: returns true if the lock was acquired, false if already held.
        pub fn tryLock(*_): bool {
            return _.locked.cmpxchgStrong(false, true, .acquire, .monotonic) == null;
        }

        /// Acquires the spinlock, spinning with relax strategy `R` until acquired.
        pub fn lock(*_) {
            let relaxer = R.init();
            while (true) {
                if (_.tryLockWeak()) {
                    return;
                }
                // Wait until the lock looks unlocked before attempting CAS again
                // to minimize exclusive cache-line invalidations across cores.
                while (_.isLocked()) {
                    relaxer.relax();
                }
            }
        }

        /// Releases the spinlock with Release ordering.
        pub fn unlock(*_) {
            _.locked.store(false, .release);
        }

        /// Returns true if the spinlock currently appears to be held (Monotonic load).
        pub fn isLocked(): bool {
            return _.locked.load(.monotonic);
        }
    };
}

/// A mapped guard referencing a projected sub-value `U` while holding a `RawSpinlock(R)`.
pub fn MappedSpinlockGuard(comptime R: type, comptime U: type): type {
    return struct {
        raw: *RawSpinlock(R),
        data: *U,
        held: bool,

        pub fn get(): *const U {
            return _.data;
        }

        pub fn getMut(*_): *U {
            return _.data;
        }

        pub fn set(*_, value: U) {
            _.data.* = value;
        }

        pub fn unlock(*_) {
            if (_.held) {
                _.held = false;
                _.raw.unlock();
            }
        }

        pub fn isHeld(): bool {
            return _.held;
        }
    };
}

/// Mutual exclusion (Mutex) wrapper protecting a value of type `T` with `RawSpinlock(R)`.
pub fn SpinlockWith(comptime R: type, comptime T: type): type {
    const Raw = RawSpinlock(R);

    return struct {
        const Self = @This();

        raw: Raw,
        data: T,

        /// Guard that provides exclusive access to the protected data and unlocks on `unlock()`.
        pub struct Guard {
            lock_ptr: *Self,
            held: bool,

            /// Returns a read-only pointer to the protected value.
            pub fn get(): *const T {
                return &_.lock_ptr.data;
            }

            /// Returns a mutable pointer to the protected value.
            pub fn getMut(*_): *T {
                return &_.lock_ptr.data;
            }

            /// Reads a copy of the protected value.
            pub fn load(): T {
                return _.lock_ptr.data;
            }

            /// Overwrites the protected value.
            pub fn store(*_, value: T) {
                _.lock_ptr.data = value;
            }

            /// Releases the spinlock (idempotent; safe to call via `defer guard.unlock()`).
            pub fn unlock(*_) {
                if (_.held) {
                    _.held = false;
                    _.lock_ptr.raw.unlock();
                }
            }

            /// Returns true if this guard still holds the underlying lock.
            pub fn isHeld(): bool {
                return _.held;
            }

            /// Transfers lock ownership into a `MappedSpinlockGuard` pointing at `projected`.
            pub fn map(*_, comptime U: type, projected: *U): MappedSpinlockGuard(R, U) {
                _.held = false;
                return MappedSpinlockGuard(R, U){
                    .raw = &_.lock_ptr.raw,
                    .data = projected,
                    .held = true,
                };
            }
        }

        /// Creates a new unlocked spinlock wrapping `value`.
        pub static fn init(value: T): Self {
            return Self{
                .raw = Raw.init(),
                .data = value,
            };
        }

        /// Acquires the spinlock, blocking via spin-wait until available, and returns a `Guard`.
        pub fn lock(*_): Guard {
            _.raw.lock();
            return Guard{
                .lock_ptr = _,
                .held = true,
            };
        }

        /// Attempts to acquire the spinlock without blocking; returns `null` if already locked.
        pub fn tryLock(*_): Guard? {
            if (_.raw.tryLock()) {
                return Guard{
                    .lock_ptr = _,
                    .held = true,
                };
            }
            return null;
        }

        /// Returns true if the spinlock is currently locked.
        pub fn isLocked(): bool {
            return _.raw.isLocked();
        }

        /// Returns a mutable pointer to the underlying data without locking
        /// (caller must guarantee exclusive access to the `Spinlock` itself).
        pub fn getMut(*_): *T {
            return &_.data;
        }

        /// Consumes the spinlock and returns the inner value.
        pub fn intoInner(): T {
            return _.data;
        }

        /// Runs `callback` while holding the spinlock, guaranteeing unlock afterwards.
        pub fn withLock(*_, callback: *const fn (*T) void) {
            let g = _.lock();
            defer g.unlock();
            callback(g.getMut());
        }

        /// Force-unlocks the spinlock without holding a guard (use only for recovery).
        pub fn forceUnlock(*_) {
            _.raw.unlock();
        }
    };
}

/// Mutual exclusion spinlock using rapid `Spin` relaxation.
pub fn Spinlock(comptime T: type): type {
    return SpinlockWith(Spin, T);
}

/// Mutual exclusion spinlock using exponential `Backoff` relaxation.
pub fn BackoffSpinlock(comptime T: type): type {
    return SpinlockWith(Backoff, T);
}
