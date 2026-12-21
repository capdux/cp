// failure/src/result_ext.cp — Fallible<T>, ContextResult<T>, CompatResult<T>, and ResultExt helpers
// Mirrors crates.io/failure@0.1.8 src/result_ext.rs and `pub type Fallible<T> = Result<T, Error>`.
const std = @import("std");
import { FailureError } from "./error.cp";
import { StringContext } from "./context.cp";
import { Compat } from "./compat.cp";
import { errMsg, formatErr } from "./error_message.cp";

/// Error set raised when unwrapping a `Fallible`, `ContextResult`, or `CompatResult` in the wrong state.
pub err ResultExtError {
    UnwrapOnErr,
    UnwrapErrOnOk,
}

/// Result holding either a value `T` or a `StringContext`.
pub fn ContextResult(comptime T: type): type {
    return union(enum) {
        ok: T,
        err: StringContext,

        pub static fn fromOk(val: T): @This() {
            return .{ .ok = val };
        }

        pub static fn fromErr(ctx: StringContext): @This() {
            return .{ .err = ctx };
        }

        pub fn isOk(): bool {
            return switch (_) { .ok => true, .err => false };
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }

        pub fn unwrap(): !T {
            return switch (_) { .ok => |v| v, .err => ResultExtError.UnwrapOnErr };
        }

        pub fn unwrapOr(default_val: T): T {
            return switch (_) { .ok => |v| v, .err => default_val };
        }

        pub fn unwrapErr(): !StringContext {
            return switch (_) { .ok => ResultExtError.UnwrapErrOnOk, .err => |e| e };
        }

        /// Converts `ContextResult(T)` back into `Fallible(T)` by wrapping the `StringContext` in an `Error`.
        pub fn intoFallible(*_, alloc: std.mem.Allocator): !Fallible(T) {
            switch (_.*) {
                .ok => |v| return Fallible(T).fromOk(v),
                .err => |*ctx| {
                    const e = try FailureError.fromContext(alloc, ctx);
                    ctx.deinit(alloc);
                    return Fallible(T).fromErr(e);
                },
            }
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            switch (_.*) {
                .ok => {},
                .err => |*e| e.deinit(alloc),
            }
        }
    };
}

/// Result holding either a value `T` or a `Compat(Error)`.
pub fn CompatResult(comptime T: type): type {
    return union(enum) {
        ok: T,
        err: Compat(FailureError),

        pub static fn fromOk(val: T): @This() {
            return .{ .ok = val };
        }

        pub static fn fromErr(c: Compat(FailureError)): @This() {
            return .{ .err = c };
        }

        pub fn isOk(): bool {
            return switch (_) { .ok => true, .err => false };
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }

        pub fn unwrap(): !T {
            return switch (_) { .ok => |v| v, .err => ResultExtError.UnwrapOnErr };
        }

        pub fn unwrapErr(): !Compat(FailureError) {
            return switch (_) { .ok => ResultExtError.UnwrapErrOnOk, .err => |e| e };
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            switch (_.*) {
                .ok => {},
                .err => |*e| e.deinit(alloc),
            }
        }
    };
}

/// Common result type with `failure::Error`, mirroring `pub type Fallible<T> = Result<T, Error>`.
/// Includes `ResultExt` methods: `context`, `withContext`, `compat`, and `map`.
pub fn Fallible(comptime T: type): type {
    return union(enum) {
        ok: T,
        err: FailureError,

        pub static fn fromOk(val: T): @This() {
            return .{ .ok = val };
        }

        pub static fn fromErr(e: FailureError): @This() {
            return .{ .err = e };
        }

        pub static fn bail(alloc: std.mem.Allocator, msg: []const u8): !@This() {
            return @This().fromErr(try errMsg(alloc, msg));
        }

        pub static fn bailFmt(alloc: std.mem.Allocator, comptime fmt: []const u8, args: anytype): !@This() {
            return @This().fromErr(try formatErr(alloc, fmt, args));
        }

        pub fn isOk(): bool {
            return switch (_) { .ok => true, .err => false };
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }

        pub fn unwrap(): !T {
            return switch (_) { .ok => |v| v, .err => ResultExtError.UnwrapOnErr };
        }

        pub fn unwrapOr(default_val: T): T {
            return switch (_) { .ok => |v| v, .err => default_val };
        }

        pub fn unwrapErr(): !FailureError {
            return switch (_) { .ok => ResultExtError.UnwrapErrOnOk, .err => |e| e };
        }

        /// Mirrors `ResultExt::context`: wraps the error in a `StringContext` with `ctx_msg`.
        pub fn context(*_, alloc: std.mem.Allocator, ctx_msg: []const u8): !ContextResult(T) {
            switch (_.*) {
                .ok => |v| return ContextResult(T).fromOk(v),
                .err => |*e| {
                    const ctx = try e.context(alloc, ctx_msg);
                    e.deinit(alloc);
                    return ContextResult(T).fromErr(ctx);
                },
            }
        }

        /// Mirrors `ResultExt::with_context`: lazily computes the context string from `&Error`.
        pub fn withContext(
            *_,
            alloc: std.mem.Allocator,
            f: fn (std.mem.Allocator, *const FailureError) anyerror![]u8,
        ): !ContextResult(T) {
            switch (_.*) {
                .ok => |v| return ContextResult(T).fromOk(v),
                .err => |*e| {
                    const ctx_msg = try f(alloc, e);
                    defer { unsafe { alloc.free(ctx_msg); } }
                    const ctx = try e.context(alloc, ctx_msg);
                    e.deinit(alloc);
                    return ContextResult(T).fromErr(ctx);
                },
            }
        }

        /// Mirrors `ResultExt::compat`: wraps the `Error` in `Compat(Error)`.
        pub fn compat(): CompatResult(T) {
            return switch (_) {
                .ok => |v| CompatResult(T).fromOk(v),
                .err => |e| CompatResult(T).fromErr(Compat(FailureError).new(e)),
            };
        }

        /// Maps the `Ok` value using `op`, preserving any `Error`.
        pub fn map(comptime U: type, op: fn (T) U): Fallible(U) {
            return switch (_) {
                .ok => |v| Fallible(U).fromOk(op(v)),
                .err => |e| Fallible(U).fromErr(e),
            };
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            switch (_.*) {
                .ok => {},
                .err => |*e| e.deinit(alloc),
            }
        }
    };
}

/// Convenience helper: returns `Fallible(void).fromOk({})` if `cond` is true, else `Fallible(void).bail(msg)`.
pub fn ensureFallible(alloc: std.mem.Allocator, cond: bool, msg: []const u8): !Fallible(void) {
    if (cond) return Fallible(void).fromOk(std.mem.zeroes(void));
    return try Fallible(void).bail(alloc, msg);
}
