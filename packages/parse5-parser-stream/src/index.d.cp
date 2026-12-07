// Type definitions for CP

export class ParserStreamOptions {
    fragment_context: (&[]u8)?,
    scripting_enabled: bool,
}

export enum HtmlTokenKind {
    StartTag,
    EndTag,
    Text
}

export class HtmlToken {
    kind: HtmlTokenKind,
    data: []u8,
}

export class ParserStream {
    options: ParserStreamOptions,
    tokens: std.ArrayList(HtmlToken),
    pending_html_insertions: std.ArrayList([]u8),
    buffer: std.ArrayList(u8),
    paused: bool,
    stopped: bool,
    last_chunk_written: bool,
    ended: bool,
    script_events: usize,
    fn init(options: ParserStreamOptions): ParserStream;
    fn getFragmentStream(fragment_context: &[]u8): ParserStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn documentWrite(_: auto, allocator: std.mem.Allocator, html: &[]u8): !void;
    fn resumeParsing(_: auto, allocator: std.mem.Allocator): !void;
    fn flushCharacters(_: auto, allocator: std.mem.Allocator): !void;
    fn write(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn end(_: auto, allocator: std.mem.Allocator, final_chunk: &[]u8): !void;
    fn drainBuffer(_: auto, allocator: std.mem.Allocator): !void;
}

