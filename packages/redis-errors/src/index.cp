// Source: npm/redis-errors@1.2.0 (https://github.com/NodeRedis/redis-errors, MIT) | Upstream LOC: 185 -> CP LOC: 168 (90.8%)
const std = @import("std");

pub const RedisErrorSet = error{
    InvalidBuffer, InvalidOffset, RedisError, ParserError, ReplyError, AbortError, InterruptError,
};

pub enum RedisErrorKind { redis_error, parser_error, reply_error, abort_error, interrupt_error }

pub const PARSER_STACK_TRACE_LIMIT: usize = 2;
pub const DEFAULT_STACK_TRACE_LIMIT: usize = 10;

fn formatError(allocator: std.mem.Allocator, name: []const u8, msg: []const u8): ![]u8 {
    return if (msg.len == 0) unsafe { allocator.dupe(u8, name) } else std.fmt.allocPrint(allocator, "{s}: {s}", .{ name, msg });
}

pub struct RedisError {
    pub message: []const u8,
    pub stack: ([]const u8)? = null,
    pub kind: RedisErrorKind = .redis_error,

    pub static fn init(message: []const u8): RedisError { return RedisError{ message: message }; }
    pub static fn initWithStack(message: []const u8, stack: []const u8): RedisError {
        return RedisError{ message: message, stack: stack };
    }
    pub fn getName(): []const u8 {
        return switch (_.kind) {
            .redis_error => "RedisError",
            .parser_error => "ParserError",
            .reply_error => "ReplyError",
            .abort_error => "AbortError",
            .interrupt_error => "InterruptError",
        };
    }
    pub fn isInstanceOf(target: RedisErrorKind): bool {
        if (target == .redis_error) return true;
        if (target == .abort_error) return _.kind == .abort_error || _.kind == .interrupt_error;
        return _.kind == target;
    }
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return formatError(allocator, _.getName(), _.message);
    }
}

pub struct ParserError {
    pub message: []const u8,
    pub buffer: []const u8,
    pub offset: i64,
    pub stack: ([]const u8)? = null,
    pub stack_trace_limit: usize = PARSER_STACK_TRACE_LIMIT,

    pub static fn init(message: []const u8, buffer: []const u8, offset: i64): !ParserError {
        if (buffer.len == 0) return RedisErrorSet.InvalidBuffer;
        if (offset < 0) return RedisErrorSet.InvalidOffset;
        return ParserError{ message: message, buffer: buffer, offset: offset };
    }
    pub fn getName(): []const u8 { return "ParserError"; }
    pub fn asRedisError(): RedisError {
        return RedisError{ message: _.message, stack: _.stack, kind: .parser_error };
    }
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return formatError(allocator, "ParserError", _.message);
    }
}

pub struct ReplyError {
    pub message: []const u8,
    pub command: ([]const u8)? = null,
    pub args: ([]const []const u8)? = null,
    pub stack: ([]const u8)? = null,
    pub stack_trace_limit: usize = PARSER_STACK_TRACE_LIMIT,

    pub static fn init(message: []const u8): ReplyError { return ReplyError{ message: message }; }
    pub fn getName(): []const u8 { return "ReplyError"; }
    pub fn asRedisError(): RedisError {
        return RedisError{ message: _.message, stack: _.stack, kind: .reply_error };
    }
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return formatError(allocator, "ReplyError", _.message);
    }
}

pub struct AbortError {
    pub message: []const u8,
    pub code: ([]const u8)? = null,
    pub command: ([]const u8)? = null,
    pub args: ([]const []const u8)? = null,
    pub stack: ([]const u8)? = null,

    pub static fn init(message: []const u8): AbortError { return AbortError{ message: message }; }
    pub fn getName(): []const u8 { return "AbortError"; }
    pub fn asRedisError(): RedisError {
        return RedisError{ message: _.message, stack: _.stack, kind: .abort_error };
    }
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return formatError(allocator, "AbortError", _.message);
    }
}

pub struct InterruptError {
    pub message: []const u8,
    pub code: ([]const u8)? = null,
    pub command: ([]const u8)? = null,
    pub args: ([]const []const u8)? = null,
    pub origin: ([]const u8)? = null,
    pub stack: ([]const u8)? = null,

    pub static fn init(message: []const u8): InterruptError { return InterruptError{ message: message }; }
    pub fn getName(): []const u8 { return "InterruptError"; }
    pub fn asAbortError(): AbortError {
        return AbortError{ message: _.message, code: _.code, command: _.command, args: _.args, stack: _.stack };
    }
    pub fn asRedisError(): RedisError {
        return RedisError{ message: _.message, stack: _.stack, kind: .interrupt_error };
    }
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return formatError(allocator, "InterruptError", _.message);
    }
}

pub const AnyRedisError = union(enum) {
    redis: RedisError,
    parser: ParserError,
    reply: ReplyError,
    abort: AbortError,
    interrupt: InterruptError,

    pub fn getName(): []const u8 {
        return switch (_) {
            .redis => |e| e.getName(),
            .parser => |e| e.getName(),
            .reply => |e| e.getName(),
            .abort => |e| e.getName(),
            .interrupt => |e| e.getName(),
        };
    }
    pub fn getMessage(): []const u8 {
        return switch (_) {
            .redis => |e| e.message,
            .parser => |e| e.message,
            .reply => |e| e.message,
            .abort => |e| e.message,
            .interrupt => |e| e.message,
        };
    }
    pub fn isRedisError(): bool { return true; }
    pub fn isAbortError(): bool {
        return switch (_) { .abort, .interrupt => true, else => false };
    }
    pub fn isParserError(): bool {
        return switch (_) { .parser => true, else => false };
    }
    pub fn isReplyError(): bool {
        return switch (_) { .reply => true, else => false };
    }
    pub fn isInterruptError(): bool {
        return switch (_) { .interrupt => true, else => false };
    }
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .redis => |e| e.toString(allocator),
            .parser => |e| e.toString(allocator),
            .reply => |e| e.toString(allocator),
            .abort => |e| e.toString(allocator),
            .interrupt => |e| e.toString(allocator),
        };
    }
};
