// Text Stream Parts, SmoothStream Chunking Transform & Text Stream Responses
// (1:1 port of ai@7.1.1 src/generate-text/smooth-stream.ts & src/text-stream/*).

import { strEq } from "cap:ascii";
import {
    FinishReason,
    LanguageModelUsage,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
    Source,
    GeneratedFile,
} from "./types.cp";
import { ToolCall, ToolResult, ToolApprovalRequest } from "./tool.cp";
import { HeaderPair } from "./util.cp";
const std = @import("std");

pub enum TextStreamPartKind {
    Start,
    StartStep,
    TextStart,
    TextDelta,
    TextEnd,
    ReasoningStart,
    ReasoningDelta,
    ReasoningEnd,
    ToolInputStart,
    ToolInputDelta,
    ToolInputEnd,
    ToolCall,
    ToolResult,
    ToolApprovalRequest,
    Source,
    File,
    FinishStep,
    Finish,
    Error,
    Abort,
    Raw,
}

pub fn textStreamPartKindName(kind: TextStreamPartKind): string {
    switch (kind) {
        .Start => return "start",
        .StartStep => return "start-step",
        .TextStart => return "text-start",
        .TextDelta => return "text-delta",
        .TextEnd => return "text-end",
        .ReasoningStart => return "reasoning-start",
        .ReasoningDelta => return "reasoning-delta",
        .ReasoningEnd => return "reasoning-end",
        .ToolInputStart => return "tool-input-start",
        .ToolInputDelta => return "tool-input-delta",
        .ToolInputEnd => return "tool-input-end",
        .ToolCall => return "tool-call",
        .ToolResult => return "tool-result",
        .ToolApprovalRequest => return "tool-approval-request",
        .Source => return "source",
        .File => return "file",
        .FinishStep => return "finish-step",
        .Finish => return "finish",
        .Error => return "error",
        .Abort => return "abort",
        .Raw => return "raw",
    }
}

pub struct TextStreamPart {
    kind: TextStreamPartKind = .TextDelta,
    id: string = "",
    text: string = "",
    tool_call: ToolCall? = null,
    tool_result: ToolResult? = null,
    approval_request: ToolApprovalRequest? = null,
    source: Source? = null,
    file: GeneratedFile? = null,
    finish_reason: FinishReason = .Unknown,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    total_usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    response: ResponseMetadata? = null,
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    error_message: string = "",
    raw_value: string = "",

    pub static fn textDelta(id: string, delta: string): TextStreamPart {
        return TextStreamPart{ kind: .TextDelta, id: id, text: delta };
    }

    pub static fn reasoningDelta(id: string, delta: string): TextStreamPart {
        return TextStreamPart{ kind: .ReasoningDelta, id: id, text: delta };
    }

    pub static fn finishStep(reason: FinishReason, usage: LanguageModelUsage): TextStreamPart {
        return TextStreamPart{ kind: .FinishStep, finish_reason: reason, usage: usage };
    }

    pub static fn finish(reason: FinishReason, total_usage: LanguageModelUsage): TextStreamPart {
        return TextStreamPart{ kind: .Finish, finish_reason: reason, total_usage: total_usage };
    }

    pub static fn errPart(message: string): TextStreamPart {
        return TextStreamPart{ kind: .Error, error_message: message };
    }
}

// ============================================================================
// SmoothStream Chunking Transform (word / line / sentence / char)
// ============================================================================

pub enum SmoothChunkingMode {
    Word,
    Line,
    Sentence,
    Char,
}

pub struct SmoothStreamOptions {
    chunking: SmoothChunkingMode = .Word,
    delay_in_ms: u64 = 10,
}

pub struct SmoothStream {
    mode: SmoothChunkingMode = .Word,
    delay_in_ms: u64 = 10,
    buffer: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    output: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,

    pub static fn init(opts: SmoothStreamOptions): SmoothStream {
        return SmoothStream{
            mode: opts.chunking,
            delay_in_ms: opts.delay_in_ms,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buffer.deinit(allocator);
        for (c of _.output.items) {
            allocator.free(c);
        }
        _.output.deinit(allocator);
    }

    pub fn push(*_, allocator: std.mem.Allocator, delta: string)! {
        if (delta.len == 0) return;
        try _.buffer.appendSlice(allocator, delta);
        try _.extractReadyChunks(allocator);
    }

    pub fn flush(*_, allocator: std.mem.Allocator)! {
        if (_.buffer.items.len > 0) {
            let rem = try allocator.dupe(u8, _.buffer.items);
            try _.output.append(allocator, rem);
            _.buffer.clearRetainingCapacity();
        }
    }

    fn extractReadyChunks(*_, allocator: std.mem.Allocator)! {
        while (_.buffer.items.len > 0) {
            let cut = findChunkBoundary(_.buffer.items, _.mode);
            if (cut == null) break;
            let n = cut.?;
            if (n == 0) break;
            let chunk = try allocator.dupe(u8, _.buffer.items[0..n]);
            try _.output.append(allocator, chunk);
            // Shift remaining bytes
            let rem_len = _.buffer.items.len - n;
            if (rem_len > 0) {
                std.mem.copyForwards(u8, _.buffer.items[0..rem_len], _.buffer.items[n..]);
            }
            _.buffer.items.len = rem_len;
        }
    }

    pub fn chunks(): []const string {
        return _.output.items;
    }

    pub static fn transformParts(
        allocator: std.mem.Allocator,
        opts: SmoothStreamOptions,
        parts: []const TextStreamPart
    ): ![]TextStreamPart {
        let smoother = SmoothStream.init(opts);
        defer smoother.buffer.deinit(allocator);
        defer smoother.output.deinit(allocator);

        let out = std.ArrayListUnmanaged(TextStreamPart).empty;
        errdefer out.deinit(allocator);

        let current_id: string = "";
        for (p of parts) {
            if (p.kind == .TextDelta) {
                current_id = p.id;
                let prev_count = smoother.output.items.len;
                try smoother.push(allocator, p.text);
                let i = prev_count;
                while (i < smoother.output.items.len) {
                    try out.append(allocator, TextStreamPart.textDelta(current_id, smoother.output.items[i]));
                    i += 1;
                }
            } else {
                let prev_count = smoother.output.items.len;
                try smoother.flush(allocator);
                let i = prev_count;
                while (i < smoother.output.items.len) {
                    try out.append(allocator, TextStreamPart.textDelta(current_id, smoother.output.items[i]));
                    i += 1;
                }
                try out.append(allocator, p);
            }
        }
        let prev_count = smoother.output.items.len;
        try smoother.flush(allocator);
        let i = prev_count;
        while (i < smoother.output.items.len) {
            try out.append(allocator, TextStreamPart.textDelta(current_id, smoother.output.items[i]));
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

fn findChunkBoundary(buf: string, mode: SmoothChunkingMode): usize? {
    if (buf.len == 0) return null;
    switch (mode) {
        .Char => {
            let seq_len = std.unicode.utf8ByteSequenceLength(buf[0]) catch 1;
            if (buf.len >= seq_len) return seq_len;
            return null;
        },
        .Line => {
            let i: usize = 0;
            while (i < buf.len) {
                if (buf[i] == '\n') return i + 1;
                i += 1;
            }
            return null;
        },
        .Sentence => {
            let i: usize = 0;
            while (i < buf.len) {
                let c = buf[i];
                if (c == '.' || c == '!' || c == '?') {
                    if (i + 1 < buf.len && (buf[i + 1] == ' ' || buf[i + 1] == '\n' || buf[i + 1] == '\r')) {
                        return i + 2;
                    }
                }
                if (c == '\n') return i + 1;
                i += 1;
            }
            return null;
        },
        .Word => {
            // Emit word + trailing whitespace, or single CJK character
            let i: usize = 0;
            let seen_non_ws: bool = false;
            while (i < buf.len) {
                let c = buf[i];
                if (c >= 0xE0) {
                    // Multi-byte CJK/Unicode character: split cleanly per codepoint
                    let seq_len = std.unicode.utf8ByteSequenceLength(c) catch 1;
                    if (seen_non_ws) return i;
                    if (i + seq_len <= buf.len) return i + seq_len;
                    return null;
                }
                let is_ws = (c == ' ' || c == '\t' || c == '\n' || c == '\r');
                if (!is_ws) {
                    seen_non_ws = true;
                } else if (seen_non_ws) {
                    // Include trailing space(s) with this word
                    let end = i + 1;
                    while (end < buf.len && (buf[end] == ' ' || buf[end] == '\t')) {
                        end += 1;
                    }
                    return end;
                }
                i += 1;
            }
            return null;
        },
    }
}

// ============================================================================
// Stream Collectors & Text Stream HTTP Response
// ============================================================================

pub fn collectTextFromStreamParts(allocator: std.mem.Allocator, parts: []const TextStreamPart): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    for (p of parts) {
        if (p.kind == .TextDelta) {
            try buf.appendSlice(allocator, p.text);
        }
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn collectReasoningFromStreamParts(allocator: std.mem.Allocator, parts: []const TextStreamPart): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    for (p of parts) {
        if (p.kind == .ReasoningDelta) {
            try buf.appendSlice(allocator, p.text);
        }
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn filterTextDeltas(allocator: std.mem.Allocator, parts: []const TextStreamPart): ![]string {
    let out = std.ArrayListUnmanaged(string).empty;
    errdefer out.deinit(allocator);
    for (p of parts) {
        if (p.kind == .TextDelta && p.text.len > 0) {
            try out.append(allocator, p.text);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub struct TextStreamResponse {
    status: u16 = 200,
    headers: []const HeaderPair = [],
    body: string = "",
}

pub fn createTextStreamResponse(
    allocator: std.mem.Allocator,
    parts: []const TextStreamPart,
    status: u16
): !TextStreamResponse {
    let body = try collectTextFromStreamParts(allocator, parts);
    let headers = try allocator.alloc(HeaderPair, 2);
    headers[0] = HeaderPair{ name: "content-type", value: "text/plain; charset=utf-8" };
    headers[1] = HeaderPair{ name: "cache-control", value: "no-cache" };
    return TextStreamResponse{
        status: if (status == 0) 200 else status,
        headers: headers,
        body: body,
    };
}
