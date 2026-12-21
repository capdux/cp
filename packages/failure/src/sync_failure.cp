// failure/src/sync_failure.cp — Thread-safe mutex wrapper mirroring crates.io/failure@0.1.8 src/sync_failure.rs
const std = @import("std");
import { BufWriter } from "cap:fmt";
import { FailNode, typeIdOf } from "./fail.cp";
import { FailureError } from "./error.cp";

/// Lightweight atomic lock for `SyncFailure(T)` (Zig 0.17 compatible, zero OS dependencies).
pub struct SyncLock {
    state: std.atomic.Value(u32),

    pub static fn init(): SyncLock {
        return SyncLock { state: std.atomic.Value(u32).init(0) };
    }

    pub fn tryLock(*_): bool {
        return _.state.swap(1, .acquire) == 0;
    }

    pub fn lock(*_) {
        while (_.state.swap(1, .acquire) != 0) {
            std.atomic.spinLoopHint();
        }
    }

    pub fn unlock(*_) {
        _.state.store(0, .release);
    }
}

/// Generic `SyncFailure(T)` wrapping an error value `T` in a `SyncLock`
/// so non-Sync errors can be safely formatted and inspected across threads.
/// Mirrors `failure::SyncFailure<T>`.
pub fn SyncFailure(comptime T: type): type {
    return struct {
        mutex: SyncLock,
        inner: T,

        /// Wraps `err` in a thread-safe `SyncFailure(T)`.
        pub static fn new(err: T): @This() {
            return @This() { mutex: SyncLock.init(), inner: err };
        }

        /// Acquires the lock, formats the inner error's Display string, and releases the lock.
        pub fn formatDisplay(*_, alloc: std.mem.Allocator): ![]u8 {
            _.mutex.lock();
            defer _.mutex.unlock();
            return try _.inner.formatDisplay(alloc);
        }

        /// Acquires the lock, formats the inner error's Debug string, and releases the lock.
        pub fn formatDebug(*_, alloc: std.mem.Allocator): ![]u8 {
            _.mutex.lock();
            defer _.mutex.unlock();
            return try _.inner.formatDebug(alloc);
        }

        /// Acquires the lock and formats the inner error's display string into a `BufWriter`.
        pub fn formatToBuf(*_, writer: *BufWriter) {
            _.mutex.lock();
            defer _.mutex.unlock();
            _.inner.formatToBuf(writer);
        }

        /// Acquires the lock and executes a read-only inspection callback on `&inner`.
        pub fn withInner(*_, comptime R: type, f: fn (*const T) R): R {
            _.mutex.lock();
            defer _.mutex.unlock();
            return f(&_.inner);
        }

        /// Consumes and returns the inner value.
        pub fn intoInner(): T {
            return _.inner;
        }

        /// Converts this `SyncFailure` into a `FailNode` snapshot under the mutex.
        pub fn toFailNode(*_, alloc: std.mem.Allocator): !*FailNode {
            const disp = try _.formatDisplay(alloc);
            defer { unsafe { alloc.free(disp); } }
            const dbg = try _.formatDebug(alloc);
            defer { unsafe { alloc.free(dbg); } }
            return try FailNode.init(alloc, typeIdOf(@This()), @typeName(@This()), disp, dbg);
        }

        /// Converts this `SyncFailure` into a `failure::Error` snapshot under the mutex.
        pub fn toError(*_, alloc: std.mem.Allocator): !FailureError {
            let node = try _.toFailNode(alloc);
            errdefer node.destroy(alloc);
            return try FailureError.fromFailNode(alloc, node);
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.mutex.lock();
            defer _.mutex.unlock();
            _.inner.deinit(alloc);
        }
    };
}

/// Concrete `SyncFailure` wrapping a `failure::Error` for thread-safe error sharing.
pub type SyncError = SyncFailure(FailureError);
