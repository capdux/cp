// Stream Orchestrator: TTFT/TPOT Metrics, Stream Ring Buffer, Stream Recorder/Replayer,
// Tool-Stream Delta Assembler, and Stream Multiplexer
// (1:1 port of ai@7.1.1 src/generate-text/execute-tools-from-stream.ts,
// invoke-tool-callbacks-from-stream.ts, is-output-chunk.ts).

import { ManagedVec, OwnedBytes } from "cap:col";
import { strEq } from "cap:ascii";
import { JSONValue, FinishReason, LanguageModelUsage, parseJson } from "./types.cp";
import { TextStreamPart, TextStreamPartKind, textStreamPartKindName } from "./text_stream.cp";
import { ToolCall, ToolResult } from "./tool.cp";
import { currentTimeMs, appendEscapedJsonString } from "./util.cp";
const std = @import("std");

// ============================================================================
// Output Chunk Classification (is-output-chunk.ts)
// ============================================================================

pub fn isOutputStreamChunk(part: TextStreamPart): bool {
    switch (part.kind) {
        .TextDelta, .ReasoningDelta, .File, .Source, .ToolCall, .ToolResult => return true,
        else => return false,
    }
}

pub fn isTextOrReasoningChunk(part: TextStreamPart): bool {
    return part.kind == .TextDelta || part.kind == .ReasoningDelta;
}

pub fn isTerminalStreamChunk(part: TextStreamPart): bool {
    return part.kind == .Finish || part.kind == .Error || part.kind == .Abort;
}

// ============================================================================
// Stream Latency Metrics (TTFT, Inter-Token Latency, Throughput)
// ============================================================================

pub struct StreamLatencyTracker {
    started_at_ms: i64 = 0,
    first_token_at_ms: i64? = null,
    last_token_at_ms: i64 = 0,
    finished_at_ms: i64? = null,
    text_chunk_count: usize = 0,
    reasoning_chunk_count: usize = 0,
    total_text_bytes: usize = 0,
    total_reasoning_bytes: usize = 0,
    tool_call_count: usize = 0,
    max_inter_chunk_ms: i64 = 0,

    pub static fn start(): StreamLatencyTracker {
        let now = currentTimeMs();
        return StreamLatencyTracker{
            started_at_ms: now,
            last_token_at_ms: now,
        };
    }

    pub fn observePart(*_, part: TextStreamPart, now_ms: i64) {
        let ts = if (now_ms > 0) now_ms else currentTimeMs();
        switch (part.kind) {
            .TextDelta => {
                if (_.first_token_at_ms == null) {
                    _.first_token_at_ms = ts;
                } else {
                    let gap = ts - _.last_token_at_ms;
                    if (gap > _.max_inter_chunk_ms) _.max_inter_chunk_ms = gap;
                }
                _.last_token_at_ms = ts;
                _.text_chunk_count += 1;
                _.total_text_bytes += part.text.len;
            },
            .ReasoningDelta => {
                if (_.first_token_at_ms == null) {
                    _.first_token_at_ms = ts;
                }
                _.last_token_at_ms = ts;
                _.reasoning_chunk_count += 1;
                _.total_reasoning_bytes += part.text.len;
            },
            .ToolCall => {
                _.tool_call_count += 1;
            },
            .Finish, .Abort, .Error => {
                _.finished_at_ms = ts;
            },
            else => {},
        }
    }

    pub fn timeToFirstTokenMs(): i64? {
        if (ft := _.first_token_at_ms) {
            return ft - _.started_at_ms;
        }
        return null;
    }

    pub fn totalDurationMs(): i64 {
        let end = _.finished_at_ms orelse currentTimeMs();
        return end - _.started_at_ms;
    }

    pub fn averageInterChunkMs(): f64 {
        if (_.text_chunk_count <= 1) return 0.0;
        let ft = _.first_token_at_ms orelse _.started_at_ms;
        let span = _.last_token_at_ms - ft;
        return @as(f64, @floatFromInt(span)) / @as(f64, @floatFromInt(_.text_chunk_count - 1));
    }

    pub fn bytesPerSecond(): f64 {
        let dur = _.totalDurationMs();
        if (dur <= 0) return 0.0;
        return (@as(f64, @floatFromInt(_.total_text_bytes + _.total_reasoning_bytes)) * 1000.0) / @as(f64, @floatFromInt(dur));
    }
}

// ============================================================================
// Tool Input Stream Delta Assembler
// ============================================================================

pub struct PendingToolInput {
    tool_call_id: string,
    tool_name: string,
    args_buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    completed: bool = false,
}

pub struct ToolStreamAssembler {
    entries: ManagedVec<PendingToolInput> = ManagedVec<PendingToolInput>.init(std.heap.page_allocator),

    pub static fn init(): ToolStreamAssembler {
        return ToolStreamAssembler{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        for (e of _.entries.items) {
            let mut_e = e;
            mut_e.args_buf.deinit();
        }
        _.entries.deinit();
    }

    pub fn startToolInput(*_, allocator: std.mem.Allocator, tool_call_id: string, tool_name: string)! {
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(PendingToolInput{
            tool_call_id: tool_call_id,
            tool_name: tool_name,
            args_buf: OwnedBytes.init(allocator),
        });
    }

    pub fn appendDelta(*_, allocator: std.mem.Allocator, tool_call_id: string, delta: string)! {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].tool_call_id, tool_call_id)) {
                if (_.entries.items[i].args_buf.buf.len == 0) _.entries.items[i].args_buf.alloc = allocator;
                try _.entries.items[i].args_buf.appendSlice(delta);
                return;
            }
            i += 1;
        }
    }

    pub fn finishToolInput(*_, allocator: std.mem.Allocator, tool_call_id: string): !ToolCall? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].tool_call_id, tool_call_id)) {
                _.entries.items[i].completed = true;
                let raw = try unsafe { allocator.dupe(u8, _.entries.items[i].args_buf.items) };
                let parsed = parseJson(allocator, if (raw.len > 0) raw else "{}") catch JSONValue.nil();
                return ToolCall{
                    tool_call_id: _.entries.items[i].tool_call_id,
                    tool_name: _.entries.items[i].tool_name,
                    input: parsed,
                    raw_input: raw,
                };
            }
            i += 1;
        }
        return null;
    }

    pub fn activeCount(): usize {
        let c: usize = 0;
        for (e of _.entries.items) {
            if (!e.completed) c += 1;
        }
        return c;
    }
}

// ============================================================================
// Bounded Backpressure Stream Buffer & Stream Recorder / Replayer
// ============================================================================

pub struct StreamPartBuffer {
    parts: ManagedVec<TextStreamPart> = ManagedVec<TextStreamPart>.init(std.heap.page_allocator),
    max_capacity: usize = 4096,
    dropped_count: usize = 0,
    read_cursor: usize = 0,

    pub static fn init(max_capacity: usize): StreamPartBuffer {
        return StreamPartBuffer{
            max_capacity: if (max_capacity == 0) 4096 else max_capacity,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.parts.deinit();
    }

    pub fn push(*_, allocator: std.mem.Allocator, part: TextStreamPart)! {
        if (_.parts.items.len >= _.max_capacity) {
            * = _.parts.orderedRemove(0);
            if (_.read_cursor > 0) _.read_cursor -= 1;
            _.dropped_count += 1;
        }
        if (_.parts.buf.len == 0) _.parts.alloc = allocator;
        try _.parts.push(part);
    }

    pub fn next(*_): TextStreamPart? {
        if (_.read_cursor >= _.parts.items.len) return null;
        let item = _.parts.items[_.read_cursor];
        _.read_cursor += 1;
        return item;
    }

    pub fn peek(): TextStreamPart? {
        if (_.read_cursor >= _.parts.items.len) return null;
        return _.parts.items[_.read_cursor];
    }

    pub fn resetCursor(*_) {
        _.read_cursor = 0;
    }

    pub fn len(): usize {
        return _.parts.items.len;
    }

    pub fn remaining(): usize {
        if (_.read_cursor >= _.parts.items.len) return 0;
        return _.parts.items.len - _.read_cursor;
    }
}

pub struct RecordedStreamFrame {
    offset_ms: i64 = 0,
    part: TextStreamPart = TextStreamPart{},
}

pub struct StreamRecorder {
    started_at_ms: i64 = 0,
    frames: ManagedVec<RecordedStreamFrame> = ManagedVec<RecordedStreamFrame>.init(std.heap.page_allocator),

    pub static fn start(): StreamRecorder {
        return StreamRecorder{ started_at_ms: currentTimeMs() };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.frames.deinit();
    }

    pub fn record(*_, allocator: std.mem.Allocator, part: TextStreamPart)! {
        if (_.frames.buf.len == 0) _.frames.alloc = allocator;
        try _.frames.push(RecordedStreamFrame{
            offset_ms: currentTimeMs() - _.started_at_ms,
            part: part,
        });
    }

    pub fn toJson(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);
        try buf.appendByte('[');
        let i: usize = 0;
        while (i < _.frames.items.len) {
            if (i > 0) try buf.appendByte(',');
            let f = _.frames.items[i];
            let head = try std.fmt.allocPrint(allocator, "{{\"offsetMs\":{d},\"type\":", .{f.offset_ms});
            defer { unsafe { allocator.free(head); } }
            try buf.appendSlice(head);
            try appendEscapedJsonOwned(&buf, textStreamPartKindName(f.part.kind));
            if (f.part.text.len > 0) {
                try buf.appendSlice(",\"text\":");
                try appendEscapedJsonOwned(&buf, f.part.text);
            }
            try buf.appendByte('}');
            i += 1;
        }
        try buf.appendByte(']');
        return try buf.toOwnedSlice();
    }

    pub fn frameCount(): usize {
        return _.frames.items.len;
    }
}

fn appendEscapedJsonOwned(buf: *OwnedBytes, s: string)! {
    try buf.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice("\\\""),
            '\\' => try buf.appendSlice("\\\\"),
            '\n' => try buf.appendSlice("\\n"),
            '\r' => try buf.appendSlice("\\r"),
            '\t' => try buf.appendSlice("\\t"),
            0x08 => try buf.appendSlice("\\b"),
            0x0C => try buf.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    try buf.appendFmt("\\u{x:0>4}", .{@as(u16, c)});
                } else {
                    try buf.appendByte(c);
                }
            },
        }
    }
    try buf.appendByte('"');
}

pub fn mergeTextStreams(
    allocator: std.mem.Allocator,
    stream_a: []const TextStreamPart,
    stream_b: []const TextStreamPart
): ![]TextStreamPart {
    let out = try unsafe { allocator.alloc(TextStreamPart, stream_a.len + stream_b.len) };
    let pos: usize = 0;
    for (p of stream_a) {
        out[pos] = p;
        pos += 1;
    }
    for (p of stream_b) {
        out[pos] = p;
        pos += 1;
    }
    return out;
}
