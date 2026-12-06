// Type definitions for CP

export enum RedisErrorKind {
    redis_error,
    parser_error,
    reply_error,
    abort_error,
    interrupt_error
}

export class RedisError {
    message: &[]u8,
    stack: (&[]u8)?,
    kind: RedisErrorKind,
    fn init(message: &[]u8): RedisError;
    fn initWithStack(message: &[]u8, stack: &[]u8): RedisError;
    fn getName(): &[]u8;
    fn isInstanceOf(target: RedisErrorKind): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class ParserError {
    message: &[]u8,
    buffer: &[]u8,
    offset: i64,
    stack: (&[]u8)?,
    stack_trace_limit: usize,
    fn init(message: &[]u8, buffer: &[]u8, offset: i64): !ParserError;
    fn getName(): &[]u8;
    fn asRedisError(): RedisError;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class ReplyError {
    message: &[]u8,
    command: (&[]u8)?,
    args: (&[]&[]u8)?,
    stack: (&[]u8)?,
    stack_trace_limit: usize,
    fn init(message: &[]u8): ReplyError;
    fn getName(): &[]u8;
    fn asRedisError(): RedisError;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class AbortError {
    message: &[]u8,
    code: (&[]u8)?,
    command: (&[]u8)?,
    args: (&[]&[]u8)?,
    stack: (&[]u8)?,
    fn init(message: &[]u8): AbortError;
    fn getName(): &[]u8;
    fn asRedisError(): RedisError;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class InterruptError {
    message: &[]u8,
    code: (&[]u8)?,
    command: (&[]u8)?,
    args: (&[]&[]u8)?,
    origin: (&[]u8)?,
    stack: (&[]u8)?,
    fn init(message: &[]u8): InterruptError;
    fn getName(): &[]u8;
    fn asAbortError(): AbortError;
    fn asRedisError(): RedisError;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export union AnyRedisError {
    redis: RedisError,
    parser: ParserError,
    reply: ReplyError,
    abort: AbortError,
    interrupt: InterruptError,
    fn getName(): &[]u8;
    fn getMessage(): &[]u8;
    fn isRedisError(): bool;
    fn isAbortError(): bool;
    fn isParserError(): bool;
    fn isReplyError(): bool;
    fn isInterruptError(): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

