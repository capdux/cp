// Source: npm/parse5-parser-stream@8.1.1 (https://github.com/inikulin/parse5, MIT) | Upstream LOC: 106 -> CP LOC: 124 (117.0%)
// Streaming HTML parser with fragment context, flushCharacters(), and script pause/resume documentWrite.

const std = @import("std");

pub struct ParserStreamOptions {
    pub fragment_context: ([]const u8)? = null;
    pub scripting_enabled: bool = true;
}

pub enum HtmlTokenKind { StartTag, EndTag, Text }

pub struct HtmlToken {
    pub kind: HtmlTokenKind;
    pub data: []u8;
}

pub struct ParserStream {
    pub options: ParserStreamOptions;
    pub tokens: std.ArrayList(HtmlToken);
    pub pending_html_insertions: std.ArrayList([]u8);
    pub buffer: std.ArrayList(u8);
    pub paused: bool;
    pub stopped: bool;
    pub last_chunk_written: bool;
    pub ended: bool;
    pub script_events: usize;

    pub static fn init(options: ParserStreamOptions): ParserStream {
        return ParserStream{
            options: options,
            tokens: std.ArrayList(HtmlToken).empty,
            pending_html_insertions: std.ArrayList([]u8).empty,
            buffer: std.ArrayList(u8).empty,
            paused: false,
            stopped: false,
            last_chunk_written: false,
            ended: false,
            script_events: 0,
        };
    }

    pub static fn getFragmentStream(fragment_context: []const u8): ParserStream {
        return ParserStream.init(ParserStreamOptions{ fragment_context: fragment_context });
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (t of _.tokens.items) unsafe { allocator.free(t.data); }
        _.tokens.deinit(allocator);
        for (s of _.pending_html_insertions.items) unsafe { allocator.free(s); }
        _.pending_html_insertions.deinit(allocator);
        _.buffer.deinit(allocator);
    }

    pub fn documentWrite(*_, allocator: std.mem.Allocator, html: []const u8): !void {
        if (!_.stopped) try _.pending_html_insertions.append(allocator, try unsafe { allocator.dupe(u8, html) });
    }

    pub fn resumeParsing(*_, allocator: std.mem.Allocator): !void {
        _.paused = false;
        while (_.pending_html_insertions.items.len > 0) {
            const idx = _.pending_html_insertions.items.len - 1;
            const html = _.pending_html_insertions.items[idx];
            _.pending_html_insertions.items.len = idx;
            defer { unsafe { allocator.free(html); } }
            try _.buffer.appendSlice(allocator, html);
            try _.drainBuffer(allocator);
        }
    }

    pub fn flushCharacters(*_, allocator: std.mem.Allocator): !void {
        if (_.buffer.items.len == 0) return;
        if (std.mem.indexOfScalar(u8, _.buffer.items, '<') == null) {
            try _.tokens.append(allocator, HtmlToken{ kind: HtmlTokenKind.Text, data: try unsafe { allocator.dupe(u8, _.buffer.items) } });
            _.buffer.clearRetainingCapacity();
        }
    }

    pub fn write(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.ended) return error.StreamAlreadyEnded;
        try _.buffer.appendSlice(allocator, chunk);
        if (!_.paused) try _.drainBuffer(allocator);
    }

    pub fn end(*_, allocator: std.mem.Allocator, final_chunk: []const u8): !void {
        _.last_chunk_written = true;
        if (final_chunk.len > 0) try _.buffer.appendSlice(allocator, final_chunk);
        try _.drainBuffer(allocator);
        if (_.buffer.items.len > 0) {
            try _.tokens.append(allocator, HtmlToken{ kind: HtmlTokenKind.Text, data: try unsafe { allocator.dupe(u8, _.buffer.items) } });
            _.buffer.clearRetainingCapacity();
        }
        _.ended = true;
    }

    fn drainBuffer(*_, allocator: std.mem.Allocator): !void {
        let pos: usize = 0;
        const data = _.buffer.items;
        while (pos < data.len) {
            if (data[pos] == '<') {
                const close = std.mem.indexOfScalarPos(u8, data, pos + 1, '>') orelse break;
                const inner = data[pos + 1 .. close];
                const is_end = inner.len > 0 && inner[0] == '/';
                const tag = if (is_end) inner[1..] else inner;
                try _.tokens.append(allocator, HtmlToken{ kind: if (is_end) HtmlTokenKind.EndTag else HtmlTokenKind.StartTag, data: try unsafe { allocator.dupe(u8, tag) } });
                if (is_end && std.mem.eql(u8, tag, "script")) {
                    _.script_events += 1;
                    if (_.options.scripting_enabled) _.paused = true;
                }
                pos = close + 1;
                if (_.paused) break;
            } else {
                const next_lt = std.mem.indexOfScalarPos(u8, data, pos, '<') orelse break;
                try _.tokens.append(allocator, HtmlToken{ kind: HtmlTokenKind.Text, data: try unsafe { allocator.dupe(u8, data[pos..next_lt]) } });
                pos = next_lt;
            }
        }
        if (pos > 0) {
            const rem = data.len - pos;
            for (i of 0..rem) _.buffer.items[i] = _.buffer.items[pos + @as(usize, @intCast(i))];
            _.buffer.items.len = rem;
        }
    }
}
