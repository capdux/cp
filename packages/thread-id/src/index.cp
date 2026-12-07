// Source: crates.io/thread-id@5.1.0 (https://github.com/ruuda/thread-id, MIT OR Apache-2.0) | Upstream LOC: 115 -> CP LOC: 125 (108.7%)

// Thread-ID -- Get a unique thread ID
// Copyright 2016 Ruud van Asseldonk
//
// Licensed under either the Apache License, Version 2.0, or the MIT license, at
// your option. A copy of both licenses has been included in the root of the
// repository.

//! Thread-ID: get a unique ID for the current thread.
//!
//! For diagnostics and debugging it can often be useful to get an ID that is
//! different for every thread. This package provides that functionality.
//!
//! # Example
//!
//! ```cp
//! import { get } from "thread-id";
//!
//! const main_tid = get();
//! ```

const std = @import("std");
const builtin = @import("builtin");

/// Platform backend used to obtain the current thread identifier.
pub enum ThreadIdBackend {
    /// POSIX pthread_self / native OS thread ID via `std.Thread.getCurrentId()`.
    Posix,
    /// Apple Darwin (`macos` / `ios` / `tvos` / `watchos`) thread ID.
    Darwin,
    /// Windows `GetCurrentThreadId`.
    Windows,
    /// Single-threaded WebAssembly (always returns `0`).
    WasmSingleThreaded,
    /// Atomic thread-local counter fallback (SGX / Wasm with atomics).
    AtomicFallback,
}

/// Returns which platform backend is active on the current target.
pub fn activeBackend() -> ThreadIdBackend {
    if (builtin.os.tag == .windows) {
        return ThreadIdBackend.Windows;
    }
    if (builtin.os.tag == .macos or builtin.os.tag == .ios or builtin.os.tag == .tvos or builtin.os.tag == .watchos) {
        return ThreadIdBackend.Darwin;
    }
    if (builtin.cpu.arch == .wasm32 and builtin.os.tag == .freestanding) {
        if (builtin.single_threaded) {
            return ThreadIdBackend.WasmSingleThreaded;
        }
        return ThreadIdBackend.AtomicFallback;
    }
    return ThreadIdBackend.Posix;
}

/// Returns a number that is unique to the calling thread.
///
/// Calling this function twice from the same thread will return the same
/// number. Calling this function from a different thread will return a
/// different number.
pub fn get() -> usize {
    return getInternal();
}

/// Internal platform-dispatched implementation of `get()`.
///
/// Mirrors the upstream `get_internal()` cfg-dispatched branches:
/// - Unix (non-Apple): `pthread_self()` / `std.Thread.getCurrentId()`
/// - Apple (macOS/iOS/tvOS/watchOS): `pthread_threadid_np` / `std.Thread.getCurrentId()`
/// - Windows: `GetCurrentThreadId()` / `std.Thread.getCurrentId()`
/// - Wasm32 without atomics: returns `0`
/// - SGX / Wasm32 with atomics: thread-local ID assigned from a global atomic counter
fn getInternal() -> usize {
    if (builtin.cpu.arch == .wasm32 and builtin.os.tag == .freestanding) {
        if (builtin.single_threaded) {
            return 0;
        }
        return getAtomicFallback();
    }
    return @as(usize, @intCast(std.Thread.getCurrentId()));
}

/// Global atomic counter for the SGX / Wasm-with-atomics fallback path.
let g_atomic_counter: std.atomic.Value(usize) = std.atomic.Value(usize).init(1);

/// Thread-local cached ID for the atomic fallback path (0 = uninitialized).
threadlocal let tls_atomic_id: usize = 0;

/// Returns a unique thread ID using a global atomic counter cached in thread-local storage.
///
/// Used on targets without a native OS thread ID primitive (such as SGX or
/// WebAssembly with atomics), and exposed for deterministic testing.
pub fn getAtomicFallback() -> usize {
    if (tls_atomic_id == 0) {
        tls_atomic_id = g_atomic_counter.fetchAdd(1, .monotonic);
    }
    return tls_atomic_id;
}

/// Returns `true` if two thread IDs represent the same thread.
pub fn isSameThread(lhs: usize, rhs: usize) -> bool {
    return lhs == rhs;
}

/// Wrapper struct representing a thread identifier value.
pub struct ThreadId {
    /// Raw numeric thread identifier.
    pub value: usize,

    /// Captures the current thread's unique identifier.
    pub static fn current() -> ThreadId {
        return ThreadId { value: get() };
    }

    /// Returns the raw `usize` thread identifier.
    pub fn asUsize() -> usize {
        return _.value;
    }

    /// Returns `true` if `self` equals `other`.
    pub fn eql(other: ThreadId) -> bool {
        return _.value == other.value;
    }
}
