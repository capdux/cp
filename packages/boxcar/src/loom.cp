// Atomic primitives and memory-ordering helpers mirroring crates.io/boxcar@0.2.14 src/loom.rs
const std = @import("std");

/// Memory ordering aliases mirroring `core::sync::atomic::Ordering`.
pub const Ordering = std.builtin.AtomicOrder;

/// Thin wrapper around `std.atomic.Value(usize)` providing upstream `AtomicMut` semantics.
pub struct AtomicUsize {
    inner: std.atomic.Value(usize),

    pub static fn new(val: usize) -> AtomicUsize {
        return AtomicUsize {
            inner: std.atomic.Value(usize).init(val),
        };
    }

    pub fn load(order: Ordering) -> usize {
        return _.inner.load(order);
    }

    pub fn store(*_, val: usize, order: Ordering) {
        _.inner.store(val, order);
    }

    pub fn fetchAdd(*_, delta: usize, order: Ordering) -> usize {
        return _.inner.fetchAdd(delta, order);
    }

    pub fn fetchSub(*_, delta: usize, order: Ordering) -> usize {
        return _.inner.fetchSub(delta, order);
    }

    pub fn swap(*_, val: usize, order: Ordering) -> usize {
        return _.inner.swap(val, order);
    }

    pub fn compareExchange(*_, expected: usize, new_val: usize, success: Ordering, failure: Ordering) -> usize? {
        return _.inner.cmpxchgStrong(expected, new_val, success, failure);
    }

    pub fn compareExchangeWeak(*_, expected: usize, new_val: usize, success: Ordering, failure: Ordering) -> usize? {
        return _.inner.cmpxchgWeak(expected, new_val, success, failure);
    }

    /// Read under exclusive mutable access (mirrors upstream `AtomicMut::read_mut`).
    pub fn readMut(*_) -> usize {
        return _.inner.load(.monotonic);
    }

    /// Write under exclusive mutable access (mirrors upstream `AtomicMut::write_mut`).
    pub fn writeMut(*_, val: usize) {
        _.inner.store(val, .monotonic);
    }
}

/// Thin wrapper around `std.atomic.Value(bool)` providing upstream `AtomicMut` semantics.
pub struct AtomicBool {
    inner: std.atomic.Value(bool),

    pub static fn new(val: bool) -> AtomicBool {
        return AtomicBool {
            inner: std.atomic.Value(bool).init(val),
        };
    }

    pub fn load(order: Ordering) -> bool {
        return _.inner.load(order);
    }

    pub fn store(*_, val: bool, order: Ordering) {
        _.inner.store(val, order);
    }

    pub fn swap(*_, val: bool, order: Ordering) -> bool {
        return _.inner.swap(val, order);
    }

    pub fn readMut(*_) -> bool {
        return _.inner.load(.monotonic);
    }

    pub fn writeMut(*_, val: bool) {
        _.inner.store(val, .monotonic);
    }
}

/// Generic atomic optional pointer wrapper mirroring `loom::atomic::AtomicPtr<T>`.
pub fn AtomicPtr(comptime T: type) -> type {
    return struct {
        const Self = @This();
        inner: std.atomic.Value(([*]T)?),

        pub static fn new(ptr: ([*]T)?) -> Self {
            return Self {
                inner: std.atomic.Value(([*]T)?).init(ptr),
            };
        }

        pub static fn nullPtr() -> Self {
            return Self.new(null);
        }

        pub fn load(order: Ordering) -> ([*]T)? {
            return _.inner.load(order);
        }

        pub fn store(*_, ptr: ([*]T)?, order: Ordering) {
            _.inner.store(ptr, order);
        }

        pub fn swap(*_, ptr: ([*]T)?, order: Ordering) -> ([*]T)? {
            return _.inner.swap(ptr, order);
        }

        pub fn compareExchange(*_, expected: ([*]T)?, new_ptr: ([*]T)?, success: Ordering, failure: Ordering) -> (([*]T)?)? {
            return _.inner.cmpxchgStrong(expected, new_ptr, success, failure);
        }

        pub fn readMut(*_) -> ([*]T)? {
            return _.inner.load(.monotonic);
        }

        pub fn writeMut(*_, ptr: ([*]T)?) {
            _.inner.store(ptr, .monotonic);
        }

        pub fn isNull() -> bool {
            return _.inner.load(.acquire) == null;
        }
    };
}

/// CPU spin-loop pause hint for lock-free retry loops.
pub fn spinLoopHint() {
    std.atomic.spinLoopHint();
}
