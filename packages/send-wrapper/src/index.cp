// Source: crates.io/send_wrapper@0.6.0 (https://github.com/thk1/send_wrapper, MIT/Apache-2.0) | Upstream LOC: 350 -> CP LOC: 391 (111.7%)
// Thread-ID checked SendWrapper<T> allowing non-Send values to move across threads
// as long as access and drop occur only on the creating thread.

const std = @import("std");

export { PollTag, Poll, SizeHint, SendWrapperFuture, SendWrapperStream } from "./futures.cp";

pub type ThreadId = u64;

pub const DEREF_ERROR: []const u8 = "Dereferenced SendWrapper<T> variable from a thread different to the one it has been created with.";
pub const POLL_ERROR: []const u8 = "Polling SendWrapper<T> variable from a thread different to the one it has been created with.";
pub const DROP_ERROR: []const u8 = "Dropped SendWrapper<T> variable from a thread different to the one it has been created with.";
pub const TAKEN_ERROR: []const u8 = "Accessed SendWrapper<T> variable after its inner value was already taken.";

pub err SendWrapperError {
    WrongThreadDeref,
    WrongThreadPoll,
    WrongThreadDrop,
    AlreadyTaken,
}

/// Returns the OS thread identifier of the calling thread.
pub fn currentThreadId(): ThreadId {
    return @intCast(std.Thread.getCurrentId());
}

/// Cold panic helper invoked when dereferencing from the wrong thread.
pub fn invalidDeref(): noreturn {
    @panic(DEREF_ERROR);
}

/// Cold panic helper invoked when polling from the wrong thread.
pub fn invalidPoll(): noreturn {
    @panic(POLL_ERROR);
}

/// Cold panic helper invoked when dropping a non-trivial value from the wrong thread.
pub fn invalidDrop(): noreturn {
    @panic(DROP_ERROR);
}

/// Cold panic helper invoked when accessing an already-taken wrapper.
pub fn invalidTaken(): noreturn {
    @panic(TAKEN_ERROR);
}

/// Returns true if type `T` defines a non-trivial `deinit` destructor method.
pub fn needsDrop(comptime T: type): bool {
    const info = @typeInfo(T);
    switch (info) {
        .@"struct", .@"union", .@"enum", .@"opaque" => {
            return @hasDecl(T, "deinit");
        },
        else => return false,
    }
}

/// A wrapper which allows moving non-Send types between threads, as long as the
/// contained value is only accessed and dropped from within the original thread.
pub struct SendWrapper<T> {
    pub data: T;
    pub thread_id: ThreadId;
    pub taken: bool = false;

    /// Create a `SendWrapper<T>` wrapping `val`, bound to the current thread.
    pub static fn new(val: T): SendWrapper<T> {
        return SendWrapper<T> {
            data: val,
            thread_id: currentThreadId(),
            taken: false,
        };
    }

    /// Create a `SendWrapper<T>` explicitly bound to `tid`.
    pub static fn newWithThreadId(val: T, tid: ThreadId): SendWrapper<T> {
        return SendWrapper<T> {
            data: val,
            thread_id: tid,
            taken: false,
        };
    }

    /// Returns `true` if the value can be safely accessed from the current thread.
    pub fn valid(): bool {
        return _.thread_id == currentThreadId();
    }

    /// Returns `true` if the contained value has already been moved out via `take`.
    pub fn isTaken(): bool {
        return _.taken;
    }

    /// Returns the thread ID that created this wrapper.
    pub fn threadId(): ThreadId {
        return _.thread_id;
    }

    /// Asserts that the current thread matches the creating thread for deref.
    pub fn assertValidForDeref() {
        if (!_.valid()) {
            invalidDeref();
        }
        if (_.taken) {
            invalidTaken();
        }
    }

    /// Asserts that the current thread matches the creating thread for polling.
    pub fn assertValidForPoll() {
        if (!_.valid()) {
            invalidPoll();
        }
        if (_.taken) {
            invalidTaken();
        }
    }

    /// Returns a const pointer to the contained value, panicking on wrong thread.
    pub fn deref(*_): *const T {
        _.assertValidForDeref();
        return &_.data;
    }

    /// Returns a mutable pointer to the contained value, panicking on wrong thread.
    pub fn derefMut(*_): *T {
        _.assertValidForDeref();
        return &_.data;
    }

    /// Non-panicking const dereference returning `SendWrapperError`.
    pub fn tryDeref(*_): (*const T) ! SendWrapperError {
        if (!_.valid()) {
            return SendWrapperError.WrongThreadDeref;
        }
        if (_.taken) {
            return SendWrapperError.AlreadyTaken;
        }
        return &_.data;
    }

    /// Non-panicking mutable dereference returning `SendWrapperError`.
    pub fn tryDerefMut(*_): (*T) ! SendWrapperError {
        if (!_.valid()) {
            return SendWrapperError.WrongThreadDeref;
        }
        if (_.taken) {
            return SendWrapperError.AlreadyTaken;
        }
        return &_.data;
    }

    /// Takes ownership of the contained value out of the wrapper.
    /// Panics if called from a different thread or if already taken.
    pub fn take(*_): T {
        _.assertValidForDeref();
        _.taken = true;
        return _.data;
    }

    /// Non-panicking `take` returning `SendWrapperError` on wrong thread or already taken.
    pub fn tryTake(*_): T ! SendWrapperError {
        if (!_.valid()) {
            return SendWrapperError.WrongThreadDeref;
        }
        if (_.taken) {
            return SendWrapperError.AlreadyTaken;
        }
        _.taken = true;
        return _.data;
    }

    /// Returns a cloned `SendWrapper<T>` on the current thread, panicking on wrong thread.
    pub fn clone(): SendWrapper<T> {
        _.assertValidForDeref();
        return SendWrapper<T>.new(_.data);
    }

    /// Non-panicking `clone` returning `SendWrapperError` on wrong thread.
    pub fn tryClone(): SendWrapper<T> ! SendWrapperError {
        if (!_.valid()) {
            return SendWrapperError.WrongThreadDeref;
        }
        if (_.taken) {
            return SendWrapperError.AlreadyTaken;
        }
        return SendWrapper<T>.new(_.data);
    }

    /// Drops the contained value if not already taken.
    /// Trivial types (without `deinit`) can be safely dropped from any thread.
    /// Non-trivial types panic if dropped from a different thread.
    pub fn deinit(*_) {
        if (_.taken) {
            return;
        }
        if (!needsDrop(T) || _.valid()) {
            _.taken = true;
            if (comptime needsDrop(T)) {
                _.data.deinit();
            }
        } else {
            invalidDrop();
        }
    }

    /// Non-panicking drop that returns `SendWrapperError.WrongThreadDrop` on mismatch.
    pub fn tryDeinit(*_): void ! SendWrapperError {
        if (_.taken) {
            return;
        }
        if (!needsDrop(T) || _.valid()) {
            _.taken = true;
            if (comptime needsDrop(T)) {
                _.data.deinit();
            }
            return;
        }
        return SendWrapperError.WrongThreadDrop;
    }

    /// Drops the contained value using a custom destructor callback.
    pub fn dropWith(*_, comptime destructor: fn (*T) void) {
        if (_.taken) {
            return;
        }
        if (!_.valid()) {
            invalidDrop();
        }
        _.taken = true;
        destructor(&_.data);
    }

    /// Non-panicking drop with a custom destructor callback.
    pub fn tryDropWith(*_, comptime destructor: fn (*T) void): !SendWrapperError {
        if (_.taken) {
            return;
        }
        if (!_.valid()) {
            return SendWrapperError.WrongThreadDrop;
        }
        _.taken = true;
        destructor(&_.data);
    }
}
