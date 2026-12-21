// Shims for ControlPlane when chaos mode is disabled.
// Enables unconditional use of the type and its methods throughout Cranelift.

const std = @import("std");

/// A zero-sized shim for ControlPlane when chaos mode is disabled.
pub struct ZeroSizedControlPlane {
    pub static fn default(): ZeroSizedControlPlane {
        return ZeroSizedControlPlane {};
    }

    /// Creates a default zero-sized control plane without consuming any bytes.
    pub static fn fromBytes(bytes: []const u8): ZeroSizedControlPlane {
        * = bytes;
        return ZeroSizedControlPlane {};
    }

    /// Set the fuel limit. No-op when chaos mode is disabled.
    pub fn setFuel(*_, fuel: u8) {
        * = _;
        * = fuel;
    }

    /// Returns a pseudo-random boolean. Always returns `false` when chaos mode is disabled.
    pub fn getDecision(*_): bool {
        * = _;
        return false;
    }

    /// Returns an arbitrary value. Always returns the zero/default value when chaos mode is disabled.
    pub fn getArbitrary(*_, comptime T: type): T {
        * = _;
        return std.mem.zeroes(T);
    }

    /// Shuffles the items in the slice. No-op when chaos mode is disabled.
    pub fn shuffle(*_, comptime T: type, slice: []T) {
        * = _;
        * = slice;
    }

    /// Returns a copy of the items in unchanged order when chaos mode is disabled.
    pub fn shuffled(*_, comptime T: type, alloc: std.mem.Allocator, items: []const T): ![]T {
        * = _;
        return unsafe { alloc.dupe(T, items) };
    }

    /// No-op cleanup for API parity with `ChaosControlPlane`.
    pub fn deinit(*_) {
        * = _;
    }
}
