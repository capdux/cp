// Source: npm/redis-errors@1.2.0 (https://github.com/NodeRedis/redis-errors, MIT) | Upstream LOC: 185 -> CP LOC: 371 (200.5%)

const std = @import("std");

/// Zig error set corresponding to `redis-errors` validation and runtime error classes.
pub const RedisErrorSet = error{
    InvalidBuffer,
    InvalidOffset,
    RedisError,
    ParserError,
    ReplyError,
    AbortError,
    InterruptError,
};

/// Discriminant identifying the concrete Redis error class in the hierarchy:
/// - `RedisError` (base)
///   - `ParserError` (extends `RedisError`)
///   - `ReplyError` (extends `RedisError`)
///   - `AbortError` (extends `RedisError`)
///     - `InterruptError` (extends `AbortError`)
pub enum RedisErrorKind {
    redis_error,
    parser_error,
    reply_error,
    abort_error,
    interrupt_error,
}

/// Default stack trace limit applied to `ParserError` and `ReplyError` in upstream `redis-errors`.
pub const PARSER_STACK_TRACE_LIMIT: usize = 2;

/// Default stack trace limit for general errors.
pub const DEFAULT_STACK_TRACE_LIMIT: usize = 10;

/// Base error class for all Redis errors (`class RedisError extends Error`).
pub struct RedisError {
    /// Human-readable error message.
    pub message: []const u8,
    /// Optional captured stack trace string.
    pub stack: ([]const u8)? = null,
    /// Concrete error kind.
    pub kind: RedisErrorKind = .redis_error,

    /// Constructs a new `RedisError` with `message`.
    pub static fn init(message: []const u8): RedisError {
        return RedisError{
            message: message,
            stack: null,
            kind: .redis_error,
        };
    }

    /// Constructs a new `RedisError` with `message` and an explicit `stack` trace.
    pub static fn initWithStack(message: []const u8, stack: []const u8): RedisError {
        return RedisError{
            message: message,
            stack: stack,
            kind: .redis_error,
        };
    }

    /// Returns the error class name (`"RedisError"`).
    pub fn getName(): []const u8 {
        return switch (_.kind) {
            .redis_error => "RedisError",
            .parser_error => "ParserError",
            .reply_error => "ReplyError",
            .abort_error => "AbortError",
            .interrupt_error => "InterruptError",
        };
    }

    /// Checks whether this error is an instance of `target` in the inheritance chain.
    pub fn isInstanceOf(target: RedisErrorKind): bool {
        if (target == .redis_error) return true;
        if (target == .abort_error) {
            return _.kind == .abort_error || _.kind == .interrupt_error;
        }
        return _.kind == target;
    }

    /// Formats the error as `"<Name>: <message>"` (or `"<Name>"` if message is empty).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let name = _.getName();
        if (_.message.len == 0) {
            return allocator.dupe(u8, name);
        }
        return std.fmt.allocPrint(allocator, "{s}: {s}", .{ name, _.message });
    }
}

/// Protocol parser error (`class ParserError extends RedisError`).
/// Stores the offending protocol `buffer` and byte `offset`.
pub struct ParserError {
    /// Human-readable parser error message.
    pub message: []const u8,
    /// Raw buffer that failed to parse (validated non-empty per upstream `assert(buffer)`).
    pub buffer: []const u8,
    /// Byte offset inside `buffer` where parsing failed.
    pub offset: i64,
    /// Optional captured stack trace string.
    pub stack: ([]const u8)? = null,
    /// Stack trace limit applied at construction (2, matching upstream).
    pub stack_trace_limit: usize = PARSER_STACK_TRACE_LIMIT,

    /// Constructs a validated `ParserError`.
    /// Returns `RedisErrorSet.InvalidBuffer` if `buffer` is empty, or
    /// `RedisErrorSet.InvalidOffset` if `offset < 0`.
    pub static fn init(message: []const u8, buffer: []const u8, offset: i64): !ParserError {
        if (buffer.len == 0) return RedisErrorSet.InvalidBuffer;
        if (offset < 0) return RedisErrorSet.InvalidOffset;
        return ParserError{
            message: message,
            buffer: buffer,
            offset: offset,
            stack: null,
            stack_trace_limit: PARSER_STACK_TRACE_LIMIT,
        };
    }

    /// Returns `"ParserError"`.
    pub fn getName(): []const u8 {
        return "ParserError";
    }

    /// Upcasts this `ParserError` to a `RedisError` view.
    pub fn asRedisError(): RedisError {
        return RedisError{
            message: _.message,
            stack: _.stack,
            kind: .parser_error,
        };
    }

    /// Formats the error as `"ParserError: <message>"`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        if (_.message.len == 0) return allocator.dupe(u8, "ParserError");
        return std.fmt.allocPrint(allocator, "ParserError: {s}", .{_.message});
    }
}

/// Redis server reply error (`class ReplyError extends RedisError`).
/// Represents `-ERR ...` / `-WRONGTYPE ...` error replies returned by Redis.
pub struct ReplyError {
    /// Error message returned by Redis.
    pub message: []const u8,
    /// Optional Redis command name that triggered the error.
    pub command: ([]const u8)? = null,
    /// Optional command arguments.
    pub args: ([]const []const u8)? = null,
    /// Optional captured stack trace string.
    pub stack: ([]const u8)? = null,
    /// Stack trace limit applied at construction (2, matching upstream).
    pub stack_trace_limit: usize = PARSER_STACK_TRACE_LIMIT,

    /// Constructs a new `ReplyError` with `message`.
    pub static fn init(message: []const u8): ReplyError {
        return ReplyError{
            message: message,
            command: null,
            args: null,
            stack: null,
            stack_trace_limit: PARSER_STACK_TRACE_LIMIT,
        };
    }

    /// Returns `"ReplyError"`.
    pub fn getName(): []const u8 {
        return "ReplyError";
    }

    /// Upcasts this `ReplyError` to a `RedisError` view.
    pub fn asRedisError(): RedisError {
        return RedisError{
            message: _.message,
            stack: _.stack,
            kind: .reply_error,
        };
    }

    /// Formats the error as `"ReplyError: <message>"`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        if (_.message.len == 0) return allocator.dupe(u8, "ReplyError");
        return std.fmt.allocPrint(allocator, "ReplyError: {s}", .{_.message});
    }
}

/// Command abort error (`class AbortError extends RedisError`).
/// Emitted when an in-flight command is aborted (e.g., connection closed).
pub struct AbortError {
    /// Human-readable abort message.
    pub message: []const u8,
    /// Optional error code (e.g., `"NR_CLOSED"`).
    pub code: ([]const u8)? = null,
    /// Optional aborted command name.
    pub command: ([]const u8)? = null,
    /// Optional aborted command arguments.
    pub args: ([]const []const u8)? = null,
    /// Optional captured stack trace string.
    pub stack: ([]const u8)? = null,

    /// Constructs a new `AbortError` with `message`.
    pub static fn init(message: []const u8): AbortError {
        return AbortError{
            message: message,
            code: null,
            command: null,
            args: null,
            stack: null,
        };
    }

    /// Returns `"AbortError"`.
    pub fn getName(): []const u8 {
        return "AbortError";
    }

    /// Upcasts this `AbortError` to a `RedisError` view.
    pub fn asRedisError(): RedisError {
        return RedisError{
            message: _.message,
            stack: _.stack,
            kind: .abort_error,
        };
    }

    /// Formats the error as `"AbortError: <message>"`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        if (_.message.len == 0) return allocator.dupe(u8, "AbortError");
        return std.fmt.allocPrint(allocator, "AbortError: {s}", .{_.message});
    }
}

/// Command interrupt error (`class InterruptError extends AbortError`).
/// Emitted when a command is interrupted before receiving a reply.
pub struct InterruptError {
    /// Human-readable interrupt message.
    pub message: []const u8,
    /// Optional error code.
    pub code: ([]const u8)? = null,
    /// Optional interrupted command name.
    pub command: ([]const u8)? = null,
    /// Optional interrupted command arguments.
    pub args: ([]const []const u8)? = null,
    /// Optional originating error message.
    pub origin: ([]const u8)? = null,
    /// Optional captured stack trace string.
    pub stack: ([]const u8)? = null,

    /// Constructs a new `InterruptError` with `message`.
    pub static fn init(message: []const u8): InterruptError {
        return InterruptError{
            message: message,
            code: null,
            command: null,
            args: null,
            stack: null,
        };
    }

    /// Returns `"InterruptError"`.
    pub fn getName(): []const u8 {
        return "InterruptError";
    }

    /// Upcasts this `InterruptError` to an `AbortError` view.
    pub fn asAbortError(): AbortError {
        return AbortError{
            message: _.message,
            code: _.code,
            command: _.command,
            args: _.args,
            stack: _.stack,
        };
    }

    /// Upcasts this `InterruptError` to a `RedisError` view.
    pub fn asRedisError(): RedisError {
        return RedisError{
            message: _.message,
            stack: _.stack,
            kind: .interrupt_error,
        };
    }

    /// Formats the error as `"InterruptError: <message>"`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        if (_.message.len == 0) return allocator.dupe(u8, "InterruptError");
        return std.fmt.allocPrint(allocator, "InterruptError: {s}", .{_.message});
    }
}

/// Polymorphic tagged union covering all 5 `redis-errors` classes.
pub union AnyRedisError {
    redis: RedisError,
    parser: ParserError,
    reply: ReplyError,
    abort: AbortError,
    interrupt: InterruptError,

    /// Returns the concrete error class name.
    pub fn getName(): []const u8 {
        return switch (_.*) {
            .redis => |e| e.getName(),
            .parser => |e| e.getName(),
            .reply => |e| e.getName(),
            .abort => |e| e.getName(),
            .interrupt => |e| e.getName(),
        };
    }

    /// Returns the error message.
    pub fn getMessage(): []const u8 {
        return switch (_.*) {
            .redis => |e| e.message,
            .parser => |e| e.message,
            .reply => |e| e.message,
            .abort => |e| e.message,
            .interrupt => |e| e.message,
        };
    }

    /// Returns `true` for all variants (all 5 classes extend `RedisError`).
    pub fn isRedisError(): bool {
        return true;
    }

    /// Returns `true` for `AbortError` and `InterruptError` (`InterruptError extends AbortError`).
    pub fn isAbortError(): bool {
        return switch (_.*) {
            .abort, .interrupt => true,
            else => false,
        };
    }

    /// Returns `true` only for `ParserError`.
    pub fn isParserError(): bool {
        return switch (_.*) {
            .parser => true,
            else => false,
        };
    }

    /// Returns `true` only for `ReplyError`.
    pub fn isReplyError(): bool {
        return switch (_.*) {
            .reply => true,
            else => false,
        };
    }

    /// Returns `true` only for `InterruptError`.
    pub fn isInterruptError(): bool {
        return switch (_.*) {
            .interrupt => true,
            else => false,
        };
    }

    /// Formats the underlying error as `"<Name>: <message>"`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.*) {
            .redis => |e| e.toString(allocator),
            .parser => |e| e.toString(allocator),
            .reply => |e| e.toString(allocator),
            .abort => |e| e.toString(allocator),
            .interrupt => |e| e.toString(allocator),
        };
    }
}
