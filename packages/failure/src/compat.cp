// failure/src/compat.cp — Compatibility wrapper mirroring crates.io/failure@0.1.8 src/compat.rs
const std = @import("std");
import { BufWriter } from "cap:fmt";

/// Default error description matching Rust's `StdError::description` on `Compat<E>`.
pub const COMPAT_DEFAULT_DESCRIPTION: []const u8 = "An error has occurred.";

/// A compatibility wrapper around an error type `E` from `failure`.
/// Allows `Fail` / `Error` types to be passed to interfaces expecting a standard error wrapper.
pub fn Compat(comptime E: type): type {
    return struct {
        error_val: E,

        /// Wraps an error value `err` inside `Compat(E)`.
        pub static fn new(err: E): @This() {
            return @This() { error_val: err };
        }

        /// Unwraps this wrapper into the inner error value.
        pub fn intoInner(): E {
            return _.error_val;
        }

        /// Gets a read-only pointer to the inner error.
        pub fn getRef(*_): *const E {
            return &_.error_val;
        }

        /// Gets a mutable pointer to the inner error.
        pub fn getMut(*_): *E {
            return &_.error_val;
        }

        /// Returns the static compatibility error description.
        pub fn description(): []const u8 {
            return COMPAT_DEFAULT_DESCRIPTION;
        }

        /// Formats the display string of the inner error (delegates to `formatDisplay`).
        pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
            return try _.error_val.formatDisplay(alloc);
        }

        /// Formats the debug string of the inner error (delegates to `formatDebug`).
        pub fn formatDebug(*_, alloc: std.mem.Allocator): ![]u8 {
            return try _.error_val.formatDebug(alloc);
        }

        /// Formats the inner error's display message into a `BufWriter`.
        pub fn formatToBuf(writer: *BufWriter) {
            _.error_val.formatToBuf(writer);
        }

        /// Deinitializes the inner error value.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.error_val.deinit(alloc);
        }
    };
}
