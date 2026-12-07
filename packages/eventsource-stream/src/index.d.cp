// Type definitions for CP

import { FieldPair, RawEventLine, ParsedLine, LineParseResult, parseLine, isLf, isCr, isSpace, isColon, isBom, isNameChar, isAnyChar } from "./parser.cp";
import { Utf8Stream, Utf8StreamError } from "./utf8_stream.cp";
export class Event {
    event: []u8,
    data: []u8,
    id: []u8,
    retry_ms: u64?,
    fn init(allocator: std.mem.Allocator): !Event;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Event;
    fn eql(other: Event): bool;
}

export class EventBuilder {
    event_buf: std.ArrayListUnmanaged(u8),
    data_buf: std.ArrayListUnmanaged(u8),
    id_buf: std.ArrayListUnmanaged(u8),
    retry_ms: u64?,
    is_complete: bool,
    fn init(): EventBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn add(_: auto, allocator: std.mem.Allocator, raw: RawEventLine): !void;
    fn dispatch(_: auto, allocator: std.mem.Allocator): !Event?;
}

export fn parseAsciiDigitsU64(s: &[]u8): u64?;
export class EventStream {
    utf8: Utf8Stream,
    buffer: std.ArrayListUnmanaged(u8),
    builder: EventBuilder,
    state: EventStreamState,
    last_event_id_buf: std.ArrayListUnmanaged(u8),
    fn init(): EventStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setLastEventId(_: auto, allocator: std.mem.Allocator, id: &[]u8): !void;
    fn lastEventId(): &[]u8;
    fn isTerminated(): bool;
    fn pushChunk(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): void ! EventStreamError;
    fn finish(_: auto, allocator: std.mem.Allocator): void ! EventStreamError;
    fn nextEvent(_: auto, allocator: std.mem.Allocator): Event? ! EventStreamError;
    fn collectAll(allocator: std.mem.Allocator, input: &[]u8): []Event ! EventStreamError;
}

