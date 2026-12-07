// Source: crates.io/better_scoped_tls@2.0.0 (https://github.com/swc-project/swc.git, Apache-2.0) | Upstream LOC: 83 -> CP LOC: 85 (102.4%)
// Scoped thread-local storage with descriptive diagnostics when accessed outside `set`.

const std = @import("std");

/// Wrapper for a scoped thread-local key with module path and name metadata for clear diagnostics.
pub fn ScopedKey(comptime T: type, comptime module_path: []const u8, comptime key_name: []const u8): type {
    return struct {
        pub const MODULE_PATH: []const u8 = module_path;
        pub const NAME: []const u8 = key_name;

        threadlocal var slot: (*const T)? = null;

        /// Return true if a value is currently bound in this thread's dynamic scope.
        pub static fn isSet(): bool {
            return slot != null;
        }

        /// Return the currently bound pointer, or `null` if not set.
        pub static fn tryGet(): (*const T)? {
            return slot;
        }

        /// Bind `value` for the duration of `body()` and restore the previous binding on exit.
        pub static fn set(value: *const T, comptime R: type, body: *const fn (): R): R {
            const prev = slot;
            slot = value;
            defer slot = prev;
            return body();
        }

        /// Bind `value` for the duration of a context-carrying callback `body(ctx)`.
        pub static fn setWithCtx(
            value: *const T,
            comptime Ctx: type,
            comptime R: type,
            ctx: Ctx,
            body: *const fn (Ctx): R,
        ): R {
            const prev = slot;
            slot = value;
            defer slot = prev;
            return body(ctx);
        }

        /// Bind `value` for the duration of a fallible callback `body()`.
        pub static fn setTry(value: *const T, comptime R: type, body: *const fn (): !R): !R {
            const prev = slot;
            slot = value;
            defer slot = prev;
            return body();
        }

        /// Access the currently bound value, returning `error.ScopedKeyNotSet` if unset.
        pub static fn tryWith(comptime R: type, body: *const fn (*const T): R): !R {
            const ptr = slot orelse return error.ScopedKeyNotSet;
            return body(ptr);
        }

        /// Access the currently bound value with context, returning `error.ScopedKeyNotSet` if unset.
        pub static fn tryWithCtx(
            comptime Ctx: type,
            comptime R: type,
            ctx: Ctx,
            body: *const fn (Ctx, *const T): R,
        ): !R {
            const ptr = slot orelse return error.ScopedKeyNotSet;
            return body(ctx, ptr);
        }

        /// Access the currently bound value, panicking with module_path::name if unset.
        pub static fn with(comptime R: type, body: *const fn (*const T): R): R {
            const ptr = slot orelse std.debug.panic(
                "You should perform this operation in the closure passed to `set` of {s}::{s}",
                .{ MODULE_PATH, NAME },
            );
            return body(ptr);
        }

        /// Format the diagnostic message for an unset access of this key.
        pub static fn unsetMessage(): []const u8 {
            return "You should perform this operation in the closure passed to `set` of " ++ MODULE_PATH ++ "::" ++ NAME;
        }
    };
}
