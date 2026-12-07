// ResultExt and OptionExt combinators for rancor error strategies
const std = @import("std");
import { BoxedError } from "./boxed_error";
import { Failure, Infallible, Panic, RancorError, Source, Trace, NONE_ERROR_MESSAGE } from "./strategy";

/// Typed fallible result pairing a value `T` with a rancor error strategy `E`.
/// Provides `ResultExt` methods: `intoError`, `intoTrace`, `intoWithTrace`, `trace`, `withTrace`, `alwaysOk`.
pub fn Outcome(comptime T: type, comptime E: type): type {
    return union(enum) {
        const Self = @This();
        ok: T,
        err: E,

        pub static fn fromOk(val: T): Self {
            return Self { .ok = val };
        }

        pub static fn fromErr(e: E): Self {
            return Self { .err = e };
        }

        pub fn isOk(): bool {
            return switch (_) {
                .ok => true,
                .err => false,
            };
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }

        pub fn unwrap(): T {
            return switch (_) {
                .ok => |v| v,
                .err => @panic("called Outcome.unwrap() on an err value"),
            };
        }

        pub fn unwrapErr(): E {
            return switch (_) {
                .ok => @panic("called Outcome.unwrapErr() on an ok value"),
                .err => |e| e,
            };
        }

        /// Safely unwrap a result whose error type is `Infallible` or `Panic` (mirrors `ResultExt::always_ok`).
        pub fn alwaysOk(): T {
            return switch (_) {
                .ok => |v| v,
                .err => unreachable,
            };
        }

        /// Attach a trace message to the error variant if this outcome is `err` (mirrors `ResultExt::trace`).
        pub fn trace(alloc: std.mem.Allocator, trace_text: []const u8): !Self {
            return switch (_) {
                .ok => |v| Self { .ok = v },
                .err => |e| Self { .err = try Trace(E).addTrace(e, alloc, trace_text) },
            };
        }

        /// Lazily compute and attach a trace message only if this outcome is `err` (mirrors `ResultExt::with_trace`).
        pub fn withTrace(
            alloc: std.mem.Allocator,
            ctx: anytype,
            comptime traceFn: fn (@TypeOf(ctx)): []const u8,
        ): !Self {
            return switch (_) {
                .ok => |v| Self { .ok = v },
                .err => |e| {
                    const msg = traceFn(ctx);
                    return Self { .err = try Trace(E).addTrace(e, alloc, msg) };
                },
            };
        }

        /// Convert the error variant into another rancor `Source` type `U` (mirrors `ResultExt::into_error`).
        pub fn intoError(comptime U: type, alloc: std.mem.Allocator): !Outcome(T, U) {
            return switch (_) {
                .ok => |v| Outcome(T, U).fromOk(v),
                .err => |e| {
                    const msg = extractMessage(E, e);
                    return Outcome(T, U).fromErr(try Source(U).new(alloc, msg));
                },
            };
        }

        /// Convert the error variant into `U` and attach `trace_text` (mirrors `ResultExt::into_trace`).
        pub fn intoTrace(
            comptime U: type,
            alloc: std.mem.Allocator,
            trace_text: []const u8,
        ): !Outcome(T, U) {
            return switch (_) {
                .ok => |v| Outcome(T, U).fromOk(v),
                .err => |e| {
                    const msg = extractMessage(E, e);
                    const base = try Source(U).new(alloc, msg);
                    const traced = try Trace(U).addTrace(base, alloc, trace_text);
                    return Outcome(T, U).fromErr(traced);
                },
            };
        }

        /// Convert the error variant into `U` and lazily attach a trace message (mirrors `ResultExt::into_with_trace`).
        pub fn intoWithTrace(
            comptime U: type,
            alloc: std.mem.Allocator,
            ctx: anytype,
            comptime traceFn: fn (@TypeOf(ctx)): []const u8,
        ): !Outcome(T, U) {
            return switch (_) {
                .ok => |v| Outcome(T, U).fromOk(v),
                .err => |e| {
                    const msg = extractMessage(E, e);
                    const base = try Source(U).new(alloc, msg);
                    const traced = try Trace(U).addTrace(base, alloc, traceFn(ctx));
                    return Outcome(T, U).fromErr(traced);
                },
            };
        }

        /// Release error resources if this outcome holds a heap-allocated error.
        pub fn deinitErr(*_, alloc: std.mem.Allocator) {
            switch (_.*) {
                .ok => {},
                .err => |*e| {
                    if (E == BoxedError || E == RancorError || E == Failure) {
                        e.deinit(alloc);
                    }
                },
            }
        }
    };
}

fn extractMessage(comptime E: type, e: E): []const u8 {
    if (E == []const u8) return e;
    if (@typeInfo(E) == .error_set) return @errorName(e);
    if (E == BoxedError || E == RancorError || E == Failure) return e.message();
    return "rancor error";
}

/// Convert an optional `T?` into `Outcome(T, E)` using `NoneError` on `null` (mirrors `OptionExt::into_error`).
pub fn optionIntoError(comptime T: type, comptime E: type, alloc: std.mem.Allocator, opt: T?): !Outcome(T, E) {
    if (v := opt) {
        return Outcome(T, E).fromOk(v);
    }
    return Outcome(T, E).fromErr(try Source(E).new(alloc, NONE_ERROR_MESSAGE));
}

/// Convert an optional `T?` into `Outcome(T, E)` with an additional trace message (mirrors `OptionExt::into_trace`).
pub fn optionIntoTrace(
    comptime T: type,
    comptime E: type,
    alloc: std.mem.Allocator,
    opt: T?,
    trace_text: []const u8,
): !Outcome(T, E) {
    if (v := opt) {
        return Outcome(T, E).fromOk(v);
    }
    const base = try Source(E).new(alloc, NONE_ERROR_MESSAGE);
    const traced = try Trace(E).addTrace(base, alloc, trace_text);
    return Outcome(T, E).fromErr(traced);
}

/// Convert an optional `T?` into `Outcome(T, E)` with a lazy trace callback (mirrors `OptionExt::into_with_trace`).
pub fn optionIntoWithTrace(
    comptime T: type,
    comptime E: type,
    alloc: std.mem.Allocator,
    opt: T?,
    ctx: anytype,
    comptime traceFn: fn (@TypeOf(ctx)): []const u8,
): !Outcome(T, E) {
    if (v := opt) {
        return Outcome(T, E).fromOk(v);
    }
    const base = try Source(E).new(alloc, NONE_ERROR_MESSAGE);
    const traced = try Trace(E).addTrace(base, alloc, traceFn(ctx));
    return Outcome(T, E).fromErr(traced);
}

/// Convenience constructor mirroring the `fail!` macro in Rust `rancor`.
pub fn fail(comptime T: type, comptime E: type, alloc: std.mem.Allocator, msg: []const u8): !Outcome(T, E) {
    return Outcome(T, E).fromErr(try Source(E).new(alloc, msg));
}
