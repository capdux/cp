// Type definitions for CP

export fn bodyErrorFromEncode(e: EncodeError): BodyError;
import { SseError as _SseError } from "./error";
export class Sse {
    event: ([]u8)?,
    data: ([]u8)?,
    id: ([]u8)?,
    retry: u64?,
    fn default(): Sse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): Sse ! AnyErr;
    fn isEvent(): bool;
    fn isMessage(): bool;
    fn withEvent(_: auto, alloc: std.mem.Allocator, value: &[]u8): void ! AnyErr;
    fn withData(_: auto, alloc: std.mem.Allocator, value: &[]u8): void ! AnyErr;
    fn withId(_: auto, alloc: std.mem.Allocator, value: &[]u8): void ! AnyErr;
    fn withRetry(_: auto, retry_ms: u64);
    fn withRetryDurationNs(_: auto, duration_ns: u128);
    fn encode(alloc: std.mem.Allocator): []u8 ! EncodeError;
    fn eql(other: &Sse): bool;
}

export fn encodeSse(alloc: std.mem.Allocator, event: &Sse): []u8 ! EncodeError;
export fn encodeComment(alloc: std.mem.Allocator, comment: &[]u8): []u8 ! AnyErr;
export class KeepAlive {
    owned_bytes: ([]u8)?,
    max_interval_ms: u64,
    fn init(): KeepAlive;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withIntervalMs(_: auto, ms: u64);
    fn intervalMs(): u64;
    fn payload(): &[]u8;
    fn withEvent(_: auto, alloc: std.mem.Allocator, event: &Sse): void ! EncodeError;
    fn withComment(_: auto, alloc: std.mem.Allocator, comment: &[]u8): void ! AnyErr;
}

export class KeepAliveTimer {
    interval_ms: u64,
    next_deadline_ms: u64,
    enabled: bool,
    fn never(): KeepAliveTimer;
    fn init(interval_ms: u64, now_ms: u64): KeepAliveTimer;
    fn reset(_: auto, now_ms: u64);
    fn pollReady(_: auto, now_ms: u64): bool;
}

export class KeepAliveStream {
    keep_alive: KeepAlive,
    timer: KeepAliveTimer,
    fn init(keep_alive: KeepAlive, now_ms: u64): KeepAliveStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn reset(_: auto, now_ms: u64);
    fn pollEvent(_: auto, alloc: std.mem.Allocator, now_ms: u64): ([]u8)? ! AnyErr;
}

export enum PollFrame {
    Pending,
    Data,
    EndOfStream
}

export class SseBody {
    queue: std.ArrayList(Sse),
    read_idx: usize,
    keep_alive: KeepAliveStream?,
    pending_error: BodyError?,
    input_closed: bool,
    finished: bool,
    fn init(): SseBody;
    fn initWithKeepAlive(keep_alive: KeepAlive, now_ms: u64): SseBody;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasKeepAlive(): bool;
    fn isEndStream(): bool;
    fn withKeepAlive(_: auto, alloc: std.mem.Allocator, keep_alive: KeepAlive, now_ms: u64);
    fn pushEvent(_: auto, alloc: std.mem.Allocator, event: Sse): void ! AnyErr;
    fn pushStreamError(_: auto);
    fn closeInput(_: auto);
    fn pollFrame(_: auto, alloc: std.mem.Allocator, now_ms: u64): PollFrame ! BodyError;
}

export class ByteCursor {
    buf: &[]u8,
    pos: usize,
    fn init(bytes: &[]u8): ByteCursor;
    fn hasRemaining(): bool;
    fn chunk(): &[]u8;
    fn advance(_: auto, count: usize);
    fn remaining(): usize;
}

export class Parser {
    event: EventBuilder,
    mode: LineMode,
    pending_line: std.ArrayList(u8),
    skip_leading_lf: bool,
    first_line: bool,
    strict_fields: bool,
    fn init(): Parser;
    fn initStrict(): Parser;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parseBuf(_: auto, alloc: std.mem.Allocator, cursor: &mut ByteCursor): Sse? ! SseError;
    fn parseChunk(_: auto, alloc: std.mem.Allocator, input: &[]u8): ParsedEvent? ! SseError;
    fn consumeCommentLine(_: auto, bytes: &[]u8): &[]u8;
    fn resumeLine(_: auto, alloc: std.mem.Allocator, input: &[]u8): &[]u8 ! SseError;
    fn resumeDataPrefix(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): &[]u8 ! SseError;
    fn bufferLine(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): void ! SseError;
    fn finishBufferedLine(_: auto, alloc: std.mem.Allocator, line: &[]u8): Sse? ! SseError;
    fn parseLine(_: auto, alloc: std.mem.Allocator, raw_line: &[]u8): Sse? ! SseError;
    fn skipIdleBoundary(_: auto, bytes: &[]u8): &[]u8;
    fn advancePastDelimiter(_: auto, bytes: &[]u8, line_end: usize): &[]u8;
}

export class SseByteStream {
    chunks: std.ArrayList([]u8),
    chunk_idx: usize,
    pending_pos: usize,
    parser: Parser,
    input_closed: bool,
    pending_body_err: bool,
    finished: bool,
    fn init(): SseByteStream;
    fn initStrict(): SseByteStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushChunk(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): void ! AnyErr;
    fn pushBodyError(_: auto);
    fn finishInput(_: auto);
    fn isTerminated(): bool;
    fn nextEvent(_: auto, alloc: std.mem.Allocator): Sse? ! SseError;
    fn terminate(_: auto, alloc: std.mem.Allocator);
}

export class SseStream {
    inner: SseByteStream,
    fn init(): SseStream;
    fn initStrict(): SseStream;
    fn fromBytes(alloc: std.mem.Allocator, bytes: &[]u8): SseStream ! AnyErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushChunk(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): void ! AnyErr;
    fn pushBodyError(_: auto);
    fn finishInput(_: auto);
    fn isTerminated(): bool;
    fn nextEvent(_: auto, alloc: std.mem.Allocator): Sse? ! SseError;
}

