// packages/epaint/src/mutex.cp — Interior-mutability Mutex & RwLock wrappers (epaint::mutex)
const std = @import("std");

/// Default deadlock detection threshold in seconds (mirrors upstream `DEADLOCK_DURATION`).
pub const DEADLOCK_DURATION_SECS: u64 = 10;

/// Guard returned by `Mutex.lock()`. Call `unlock()` (or `defer guard.unlock()`) when done.
pub struct MutexGuard<T> {
    mutex: *std.Thread.Mutex,
    value: *T,

    /// Access the protected value mutably.
    pub fn get(): *T {
        return _.value;
    }

    /// Release the underlying mutex lock.
    pub fn unlock() {
        _.mutex.unlock();
    }
}

/// Thin wrapper around a thread-safe mutual exclusion lock tailored for epaint internals.
pub struct Mutex<T> {
    inner: std.Thread.Mutex = .{},
    data: T,

    /// Create a new `Mutex` wrapping `val`.
    pub static fn new(val: T): Mutex<T> {
        return Mutex<T>{
            inner: .{},
            data: val,
        };
    }

    /// Acquire the lock and return a guard providing mutable access to the inner data.
    pub fn lock(*_): MutexGuard<T> {
        _.inner.lock();
        return MutexGuard<T>{
            mutex: &_.inner,
            value: &_.data,
        };
    }

    /// Try to acquire the lock without blocking.
    pub fn tryLock(*_): MutexGuard<T>? {
        if (!_.inner.tryLock()) {
            return null;
        }
        return MutexGuard<T>{
            mutex: &_.inner,
            value: &_.data,
        };
    }

    /// Consume the mutex and return the inner value.
    pub fn intoInner(): T {
        return _.data;
    }
}

/// Read guard returned by `RwLock.read()`. Call `unlock()` when done.
pub struct RwLockReadGuard<T> {
    rwlock: *std.Thread.RwLock,
    value: *const T,

    /// Access the protected value (read-only).
    pub fn get(): *const T {
        return _.value;
    }

    /// Release the shared read lock.
    pub fn unlock() {
        _.rwlock.unlockShared();
    }
}

/// Write guard returned by `RwLock.write()`. Call `unlock()` when done.
pub struct RwLockWriteGuard<T> {
    rwlock: *std.Thread.RwLock,
    value: *T,

    /// Access the protected value (mutable).
    pub fn get(): *T {
        return _.value;
    }

    /// Release the exclusive write lock.
    pub fn unlock() {
        _.rwlock.unlock();
    }
}

/// Thin wrapper around a thread-safe reader-writer lock tailored for epaint internals.
pub struct RwLock<T> {
    inner: std.Thread.RwLock = .{},
    data: T,

    /// Create a new `RwLock` wrapping `val`.
    pub static fn new(val: T): RwLock<T> {
        return RwLock<T>{
            inner: .{},
            data: val,
        };
    }

    /// Acquire shared read access to the protected data.
    pub fn read(*_): RwLockReadGuard<T> {
        _.inner.lockShared();
        return RwLockReadGuard<T>{
            rwlock: &_.inner,
            value: &_.data,
        };
    }

    /// Try to acquire shared read access without blocking.
    pub fn tryRead(*_): RwLockReadGuard<T>? {
        if (!_.inner.tryLockShared()) {
            return null;
        }
        return RwLockReadGuard<T>{
            rwlock: &_.inner,
            value: &_.data,
        };
    }

    /// Acquire exclusive write access to the protected data.
    pub fn write(*_): RwLockWriteGuard<T> {
        _.inner.lock();
        return RwLockWriteGuard<T>{
            rwlock: &_.inner,
            value: &_.data,
        };
    }

    /// Try to acquire exclusive write access without blocking.
    pub fn tryWrite(*_): RwLockWriteGuard<T>? {
        if (!_.inner.tryLock()) {
            return null;
        }
        return RwLockWriteGuard<T>{
            rwlock: &_.inner,
            value: &_.data,
        };
    }

    /// Consume the lock and return the inner value.
    pub fn intoInner(): T {
        return _.data;
    }
}
