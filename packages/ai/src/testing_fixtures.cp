// Deterministic Testing Fixtures: Multi-Turn Tool-Loop Scenario Builder,
// Streaming Fault-Injection Simulator, Provider SSE Fixture Generators
// (OpenAI, Anthropic, Gemini, UI v1), and Golden Snapshot Unified Diff
// (100% pure CP for ai@7.1.1).

import {
    FinishReason,
    LanguageModelUsage,
    ResponseMetadata,
    LanguageModelV2,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamResult,
    LanguageModelV2StreamPart,
    ModelContentPart,
} from "./types.cp";
import {
    MockLanguageModelConfig,
    createMockLanguageModel,
} from "./mock_model.cp";
import {
    appendEscapedJsonString,
    fnv1aHash64,
} from "./util.cp";
const std = @import("std");

// ============================================================================
// Section 1: Scripted Multi-Turn Tool-Loop Scenario Builder
// ============================================================================

pub enum ScenarioStepKind {
    TextResponse,
    ToolCall,
    ReasoningThenText,
    ReasoningThenToolCall,
    StreamedText,
}

pub struct ScenarioStep {
    kind: ScenarioStepKind = .TextResponse,
    response_id: string = "",
    text: string = "",
    reasoning_text: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    tool_input_json: string = "{}",
    finish_reason: FinishReason = .Stop,
    input_tokens: u64 = 32,
    output_tokens: u64 = 16,
    stream_chunks: []const string = [],
    timestamp_ms: i64 = 1700000000000,
}

pub struct BuiltScenarioModel {
    model: LanguageModelV2,
    generate_results: []LanguageModelV2GenerateResult = [],
    stream_results: []LanguageModelV2StreamResult = [],
    owned_content_slices: std.ArrayListUnmanaged([]ModelContentPart) = std.ArrayListUnmanaged([]ModelContentPart).empty,
    owned_stream_slices: std.ArrayListUnmanaged([]LanguageModelV2StreamPart) = std.ArrayListUnmanaged([]LanguageModelV2StreamPart).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (c of _.owned_content_slices.items) { allocator.free(c); }
        _.owned_content_slices.deinit(allocator);
        for (s of _.owned_stream_slices.items) { allocator.free(s); }
        _.owned_stream_slices.deinit(allocator);
        if (_.generate_results.len > 0) { allocator.free(_.generate_results); }
        if (_.stream_results.len > 0) { allocator.free(_.stream_results); }
    }
}

pub struct ScenarioBuilder {
    allocator: std.mem.Allocator,
    provider: string = "mock-scenario",
    model_id: string = "mock-gpt-4o",
    steps: std.ArrayListUnmanaged(ScenarioStep) = std.ArrayListUnmanaged(ScenarioStep).empty,

    pub static fn init(allocator: std.mem.Allocator, provider: string, model_id: string): ScenarioBuilder {
        return ScenarioBuilder{
            allocator: allocator,
            provider: provider,
            model_id: model_id,
        };
    }

    pub fn deinit(*_) {
        _.steps.deinit(_.allocator);
    }

    pub fn stepCount(): usize {
        return _.steps.items.len;
    }

    pub fn addStep(*_, step: ScenarioStep): !void {
        try _.steps.append(_.allocator, step);
    }

    pub fn addTextTurn(*_, text: string, input_tokens: u64, output_tokens: u64): !void {
        try _.steps.append(_.allocator, ScenarioStep{
            kind: .TextResponse,
            text: text,
            finish_reason: .Stop,
            input_tokens: input_tokens,
            output_tokens: output_tokens,
        });
    }

    pub fn addToolCallTurn(
        *_,
        tool_call_id: string,
        tool_name: string,
        tool_input_json: string,
        input_tokens: u64,
        output_tokens: u64
    ): !void {
        try _.steps.append(_.allocator, ScenarioStep{
            kind: .ToolCall,
            tool_call_id: tool_call_id,
            tool_name: tool_name,
            tool_input_json: tool_input_json,
            finish_reason: .ToolCalls,
            input_tokens: input_tokens,
            output_tokens: output_tokens,
        });
    }

    pub fn addReasoningTurn(
        *_,
        reasoning_text: string,
        answer_text: string,
        input_tokens: u64,
        output_tokens: u64
    ): !void {
        try _.steps.append(_.allocator, ScenarioStep{
            kind: .ReasoningThenText,
            reasoning_text: reasoning_text,
            text: answer_text,
            finish_reason: .Stop,
            input_tokens: input_tokens,
            output_tokens: output_tokens,
        });
    }

    pub fn addReasoningToolTurn(
        *_,
        reasoning_text: string,
        tool_call_id: string,
        tool_name: string,
        tool_input_json: string
    ): !void {
        try _.steps.append(_.allocator, ScenarioStep{
            kind: .ReasoningThenToolCall,
            reasoning_text: reasoning_text,
            tool_call_id: tool_call_id,
            tool_name: tool_name,
            tool_input_json: tool_input_json,
            finish_reason: .ToolCalls,
            input_tokens: 64,
            output_tokens: 48,
        });
    }

    pub fn addStreamedTextTurn(*_, chunks: []const string, input_tokens: u64, output_tokens: u64): !void {
        try _.steps.append(_.allocator, ScenarioStep{
            kind: .StreamedText,
            stream_chunks: chunks,
            finish_reason: .Stop,
            input_tokens: input_tokens,
            output_tokens: output_tokens,
        });
    }
}

pub fn buildMockModelFromScenario(
    allocator: std.mem.Allocator,
    builder: *const ScenarioBuilder
): !BuiltScenarioModel {
    let step_count = builder.steps.items.len;
    let gen_results = try allocator.alloc(LanguageModelV2GenerateResult, step_count);
    errdefer allocator.free(gen_results);
    let stream_results = try allocator.alloc(LanguageModelV2StreamResult, step_count);
    errdefer allocator.free(stream_results);

    let owned_content = std.ArrayListUnmanaged([]ModelContentPart).empty;
    errdefer {
        for (c of owned_content.items) { allocator.free(c); }
        owned_content.deinit(allocator);
    }
    let owned_streams = std.ArrayListUnmanaged([]LanguageModelV2StreamPart).empty;
    errdefer {
        for (s of owned_streams.items) { allocator.free(s); }
        owned_streams.deinit(allocator);
    }

    let i: usize = 0;
    while (i < step_count) {
        let step = builder.steps.items[i];
        let resp_meta = ResponseMetadata{
            id: if (step.response_id.len > 0) step.response_id else "scenario-resp",
            timestamp_ms: step.timestamp_ms + @as(i64, @intCast(i * 1000)),
            model_id: builder.model_id,
        };
        let usage = LanguageModelUsage.create(step.input_tokens, step.output_tokens);

        // Build generate content parts
        let c_list = std.ArrayListUnmanaged(ModelContentPart).empty;
        errdefer c_list.deinit(allocator);
        switch (step.kind) {
            .TextResponse => {
                try c_list.append(allocator, ModelContentPart{ kind: .Text, text: step.text });
            },
            .ToolCall => {
                try c_list.append(allocator, ModelContentPart{
                    kind: .ToolCall,
                    tool_call_id: step.tool_call_id,
                    tool_name: step.tool_name,
                    input_json: step.tool_input_json,
                });
            },
            .ReasoningThenText => {
                try c_list.append(allocator, ModelContentPart{ kind: .Reasoning, text: step.reasoning_text });
                try c_list.append(allocator, ModelContentPart{ kind: .Text, text: step.text });
            },
            .ReasoningThenToolCall => {
                try c_list.append(allocator, ModelContentPart{ kind: .Reasoning, text: step.reasoning_text });
                try c_list.append(allocator, ModelContentPart{
                    kind: .ToolCall,
                    tool_call_id: step.tool_call_id,
                    tool_name: step.tool_name,
                    input_json: step.tool_input_json,
                });
            },
            .StreamedText => {
                let first_txt = if (step.stream_chunks.len > 0) step.stream_chunks[0] else step.text;
                try c_list.append(allocator, ModelContentPart{ kind: .Text, text: first_txt });
            },
        }
        let c_slice = try c_list.toOwnedSlice(allocator);
        try owned_content.append(allocator, c_slice);
        gen_results[i] = LanguageModelV2GenerateResult{
            content: c_slice,
            finish_reason: step.finish_reason,
            usage: usage,
            response: resp_meta,
        };

        // Build stream parts
        let s_list = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
        errdefer s_list.deinit(allocator);
        try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .StreamStart });
        try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .ResponseMetadata, response_metadata: resp_meta });

        if (step.reasoning_text.len > 0) {
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningStart, id: "r-0" });
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningDelta, id: "r-0", delta: step.reasoning_text });
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: "r-0" });
        }
        if (step.kind == .StreamedText && step.stream_chunks.len > 0) {
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "t-0" });
            for (ch of step.stream_chunks) {
                try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: "t-0", delta: ch });
            }
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "t-0" });
        } else if (step.text.len > 0) {
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "t-0" });
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: "t-0", delta: step.text });
            try s_list.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "t-0" });
        }
        if (step.tool_name.len > 0) {
            try s_list.append(allocator, LanguageModelV2StreamPart{
                kind: .ToolCall,
                tool_call_id: step.tool_call_id,
                tool_name: step.tool_name,
                input_json: step.tool_input_json,
            });
        }
        try s_list.append(allocator, LanguageModelV2StreamPart{
            kind: .Finish,
            finish_reason: step.finish_reason,
            usage: usage,
        });

        let s_slice = try s_list.toOwnedSlice(allocator);
        try owned_streams.append(allocator, s_slice);
        stream_results[i] = LanguageModelV2StreamResult{
            parts: s_slice,
            response: resp_meta,
        };
        i += 1;
    }

    let model = createMockLanguageModel(MockLanguageModelConfig{
        provider: builder.provider,
        model_id: builder.model_id,
        generate_responses: gen_results,
        stream_responses: stream_results,
    });

    return BuiltScenarioModel{
        model: model,
        generate_results: gen_results,
        stream_results: stream_results,
        owned_content_slices: owned_content,
        owned_stream_slices: owned_streams,
    };
}

// ============================================================================
// Section 2: Streaming Fault-Injection Simulator
// ============================================================================

pub enum FaultKind {
    None,
    MidStreamDisconnect,
    RateLimit429Burst,
    MalformedSseChunk,
    TimeoutDelay,
    DuplicateChunk,
    TruncatedPayload,

    pub fn toString(): string {
        return switch (_) {
            .None => "none",
            .MidStreamDisconnect => "mid-stream-disconnect",
            .RateLimit429Burst => "rate-limit-429-burst",
            .MalformedSseChunk => "malformed-sse-chunk",
            .TimeoutDelay => "timeout-delay",
            .DuplicateChunk => "duplicate-chunk",
            .TruncatedPayload => "truncated-payload",
        };
    }
}

pub struct FaultProfile {
    kind: FaultKind = .None,
    trigger_at_chunk: usize = 2,
    burst_count: u32 = 3,
    retry_after_ms: u64 = 1500,
    delay_ms: u64 = 5000,
    malformed_payload: string = "data: {invalid_json_chunk\n\n",
    truncate_keep_bytes: usize = 8,
}

pub struct FaultInjectionEvent {
    chunk_index: usize = 0,
    kind: FaultKind = .None,
    http_status: u16 = 200,
    retry_after_ms: u64 = 0,
    injected_delay_ms: u64 = 0,
    detail: string = "",
}

pub struct FaultInjectedStream {
    chunks: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    events: std.ArrayListUnmanaged(FaultInjectionEvent) = std.ArrayListUnmanaged(FaultInjectionEvent).empty,
    disconnected: bool = false,
    rate_limited_attempts: u32 = 0,
    total_injected_delay_ms: u64 = 0,
    http_status_override: u16 = 200,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.chunks.deinit(allocator);
        _.events.deinit(allocator);
    }

    pub fn hadFault(): bool {
        return _.events.items.len > 0;
    }
}

pub fn injectStreamFaults(
    allocator: std.mem.Allocator,
    input_chunks: []const string,
    profile: FaultProfile
): !FaultInjectedStream {
    let out = FaultInjectedStream{};
    errdefer out.deinit(allocator);

    if (profile.kind == .RateLimit429Burst) {
        out.http_status_override = 429;
        out.rate_limited_attempts = profile.burst_count;
        let b: u32 = 0;
        while (b < profile.burst_count) {
            out.total_injected_delay_ms += profile.retry_after_ms;
            try out.events.append(allocator, FaultInjectionEvent{
                chunk_index: 0,
                kind: .RateLimit429Burst,
                http_status: 429,
                retry_after_ms: profile.retry_after_ms,
                injected_delay_ms: profile.retry_after_ms,
                detail: "HTTP 429 Too Many Requests simulated burst",
            });
            b += 1;
        }
        return out;
    }

    let i: usize = 0;
    while (i < input_chunks.len) {
        let chunk = input_chunks[i];
        if (i == profile.trigger_at_chunk) {
            switch (profile.kind) {
                .None => {
                    try out.chunks.append(allocator, chunk);
                },
                .MidStreamDisconnect => {
                    out.disconnected = true;
                    try out.events.append(allocator, FaultInjectionEvent{
                        chunk_index: i,
                        kind: .MidStreamDisconnect,
                        http_status: 200,
                        detail: "TCP connection reset mid-stream",
                    });
                    break;
                },
                .MalformedSseChunk => {
                    try out.chunks.append(allocator, profile.malformed_payload);
                    try out.events.append(allocator, FaultInjectionEvent{
                        chunk_index: i,
                        kind: .MalformedSseChunk,
                        http_status: 200,
                        detail: "injected malformed SSE payload",
                    });
                },
                .TimeoutDelay => {
                    out.total_injected_delay_ms += profile.delay_ms;
                    try out.events.append(allocator, FaultInjectionEvent{
                        chunk_index: i,
                        kind: .TimeoutDelay,
                        http_status: 504,
                        injected_delay_ms: profile.delay_ms,
                        detail: "simulated read timeout delay",
                    });
                    try out.chunks.append(allocator, chunk);
                },
                .DuplicateChunk => {
                    try out.chunks.append(allocator, chunk);
                    try out.chunks.append(allocator, chunk);
                    try out.events.append(allocator, FaultInjectionEvent{
                        chunk_index: i,
                        kind: .DuplicateChunk,
                        http_status: 200,
                        detail: "duplicated SSE chunk delivery",
                    });
                },
                .TruncatedPayload => {
                    let keep = @min(profile.truncate_keep_bytes, chunk.len);
                    try out.chunks.append(allocator, chunk[0..keep]);
                    out.disconnected = true;
                    try out.events.append(allocator, FaultInjectionEvent{
                        chunk_index: i,
                        kind: .TruncatedPayload,
                        http_status: 200,
                        detail: "truncated SSE frame mid-JSON",
                    });
                    break;
                },
                .RateLimit429Burst => {},
            }
        } else {
            try out.chunks.append(allocator, chunk);
        }
        i += 1;
    }

    return out;
}

pub fn injectPartStreamFaults(
    allocator: std.mem.Allocator,
    parts: []const LanguageModelV2StreamPart,
    profile: FaultProfile
): ![]LanguageModelV2StreamPart {
    let out = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < parts.len) {
        if (i == profile.trigger_at_chunk && profile.kind == .MidStreamDisconnect) {
            try out.append(allocator, LanguageModelV2StreamPart{
                kind: .Error,
                error_message: "ECONNRESET: mid-stream disconnect injected",
            });
            break;
        }
        if (i == profile.trigger_at_chunk && profile.kind == .TimeoutDelay) {
            try out.append(allocator, LanguageModelV2StreamPart{
                kind: .Error,
                error_message: "ETIMEDOUT: stream idle timeout injected",
            });
            break;
        }
        try out.append(allocator, parts[i]);
        if (i == profile.trigger_at_chunk && profile.kind == .DuplicateChunk) {
            try out.append(allocator, parts[i]);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Section 3: Deterministic Mock SSE Stream Generators
// ============================================================================

pub struct SseFixtureOptions {
    id: string = "chatcmpl-fixture-001",
    model_id: string = "gpt-4o",
    created_sec: i64 = 1700000000,
    text_chunks: []const string = [],
    reasoning_chunks: []const string = [],
    tool_call_id: string = "",
    tool_name: string = "",
    tool_args_chunks: []const string = [],
    input_tokens: u64 = 42,
    output_tokens: u64 = 18,
    finish_reason: string = "stop",
    include_usage: bool = true,
}

pub fn generateOpenAISseFixture(
    allocator: std.mem.Allocator,
    opts: SseFixtureOptions
): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    // Initial role chunk
    try appendOpenAiPrefix(allocator, &out, opts);
    try out.appendSlice(allocator, "{\"role\":\"assistant\",\"content\":\"\"},\"finish_reason\":null}]}\n\n");

    // Text deltas
    for (chunk of opts.text_chunks) {
        try appendOpenAiPrefix(allocator, &out, opts);
        try out.appendSlice(allocator, "{\"content\":");
        try appendEscapedJsonString(allocator, &out, chunk);
        try out.appendSlice(allocator, "},\"finish_reason\":null}]}\n\n");
    }

    // Tool call deltas
    if (opts.tool_name.len > 0) {
        try appendOpenAiPrefix(allocator, &out, opts);
        try out.appendSlice(allocator, "{\"tool_calls\":[{\"index\":0,\"id\":");
        try appendEscapedJsonString(allocator, &out, opts.tool_call_id);
        try out.appendSlice(allocator, ",\"type\":\"function\",\"function\":{\"name\":");
        try appendEscapedJsonString(allocator, &out, opts.tool_name);
        try out.appendSlice(allocator, ",\"arguments\":\"\"}}]},\"finish_reason\":null}]}\n\n");

        for (arg_chunk of opts.tool_args_chunks) {
            try appendOpenAiPrefix(allocator, &out, opts);
            try out.appendSlice(allocator, "{\"tool_calls\":[{\"index\":0,\"function\":{\"arguments\":");
            try appendEscapedJsonString(allocator, &out, arg_chunk);
            try out.appendSlice(allocator, "}}]},\"finish_reason\":null}]}\n\n");
        }
    }

    // Finish chunk
    try appendOpenAiPrefix(allocator, &out, opts);
    try out.appendSlice(allocator, "{},\"finish_reason\":");
    try appendEscapedJsonString(allocator, &out, opts.finish_reason);
    try out.appendSlice(allocator, "}]}\n\n");

    if (opts.include_usage) {
        let u_line = try std.fmt.allocPrint(
            allocator,
            "data: {{\"id\":\"{s}\",\"object\":\"chat.completion.chunk\",\"created\":{d},\"model\":\"{s}\",\"choices\":[],\"usage\":{{\"prompt_tokens\":{d},\"completion_tokens\":{d},\"total_tokens\":{d}}}}}\n\n",
            .{ opts.id, opts.created_sec, opts.model_id, opts.input_tokens, opts.output_tokens, opts.input_tokens + opts.output_tokens }
        );
        defer allocator.free(u_line);
        try out.appendSlice(allocator, u_line);
    }

    try out.appendSlice(allocator, "data: [DONE]\n\n");
    return try out.toOwnedSlice(allocator);
}

fn appendOpenAiPrefix(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    opts: SseFixtureOptions
): !void {
    let pre = try std.fmt.allocPrint(
        allocator,
        "data: {{\"id\":\"{s}\",\"object\":\"chat.completion.chunk\",\"created\":{d},\"model\":\"{s}\",\"choices\":[{{\"index\":0,\"delta\":",
        .{ opts.id, opts.created_sec, opts.model_id }
    );
    defer allocator.free(pre);
    try out.appendSlice(allocator, pre);
}

pub fn generateAnthropicSseFixture(
    allocator: std.mem.Allocator,
    opts: SseFixtureOptions
): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let start_ev = try std.fmt.allocPrint(
        allocator,
        "event: message_start\ndata: {{\"type\":\"message_start\",\"message\":{{\"id\":\"{s}\",\"type\":\"message\",\"role\":\"assistant\",\"model\":\"{s}\",\"content\":[],\"usage\":{{\"input_tokens\":{d},\"output_tokens\":0}}}}}}\n\n",
        .{ opts.id, opts.model_id, opts.input_tokens }
    );
    defer allocator.free(start_ev);
    try out.appendSlice(allocator, start_ev);

    let block_idx: usize = 0;

    // Optional thinking block
    if (opts.reasoning_chunks.len > 0) {
        let bs = try std.fmt.allocPrint(
            allocator,
            "event: content_block_start\ndata: {{\"type\":\"content_block_start\",\"index\":{d},\"content_block\":{{\"type\":\"thinking\",\"thinking\":\"\"}}}}\n\n",
            .{block_idx}
        );
        defer allocator.free(bs);
        try out.appendSlice(allocator, bs);

        for (r of opts.reasoning_chunks) {
            let dp = try std.fmt.allocPrint(
                allocator,
                "event: content_block_delta\ndata: {{\"type\":\"content_block_delta\",\"index\":{d},\"delta\":{{\"type\":\"thinking_delta\",\"thinking\":",
                .{block_idx}
            );
            defer allocator.free(dp);
            try out.appendSlice(allocator, dp);
            try appendEscapedJsonString(allocator, &out, r);
            try out.appendSlice(allocator, "}}}\n\n");
        }
        let be = try std.fmt.allocPrint(allocator, "event: content_block_stop\ndata: {{\"type\":\"content_block_stop\",\"index\":{d}}}\n\n", .{block_idx});
        defer allocator.free(be);
        try out.appendSlice(allocator, be);
        block_idx += 1;
    }

    // Text block
    if (opts.text_chunks.len > 0) {
        let bs = try std.fmt.allocPrint(
            allocator,
            "event: content_block_start\ndata: {{\"type\":\"content_block_start\",\"index\":{d},\"content_block\":{{\"type\":\"text\",\"text\":\"\"}}}}\n\n",
            .{block_idx}
        );
        defer allocator.free(bs);
        try out.appendSlice(allocator, bs);

        for (t of opts.text_chunks) {
            let dp = try std.fmt.allocPrint(
                allocator,
                "event: content_block_delta\ndata: {{\"type\":\"content_block_delta\",\"index\":{d},\"delta\":{{\"type\":\"text_delta\",\"text\":",
                .{block_idx}
            );
            defer allocator.free(dp);
            try out.appendSlice(allocator, dp);
            try appendEscapedJsonString(allocator, &out, t);
            try out.appendSlice(allocator, "}}}\n\n");
        }
        let be = try std.fmt.allocPrint(allocator, "event: content_block_stop\ndata: {{\"type\":\"content_block_stop\",\"index\":{d}}}\n\n", .{block_idx});
        defer allocator.free(be);
        try out.appendSlice(allocator, be);
        block_idx += 1;
    }

    // Tool use block
    if (opts.tool_name.len > 0) {
        let bs = try std.fmt.allocPrint(
            allocator,
            "event: content_block_start\ndata: {{\"type\":\"content_block_start\",\"index\":{d},\"content_block\":{{\"type\":\"tool_use\",\"id\":\"{s}\",\"name\":\"{s}\",\"input\":{{}}}}}}\n\n",
            .{ block_idx, opts.tool_call_id, opts.tool_name }
        );
        defer allocator.free(bs);
        try out.appendSlice(allocator, bs);

        for (a of opts.tool_args_chunks) {
            let dp = try std.fmt.allocPrint(
                allocator,
                "event: content_block_delta\ndata: {{\"type\":\"content_block_delta\",\"index\":{d},\"delta\":{{\"type\":\"input_json_delta\",\"partial_json\":",
                .{block_idx}
            );
            defer allocator.free(dp);
            try out.appendSlice(allocator, dp);
            try appendEscapedJsonString(allocator, &out, a);
            try out.appendSlice(allocator, "}}}\n\n");
        }
        let be = try std.fmt.allocPrint(allocator, "event: content_block_stop\ndata: {{\"type\":\"content_block_stop\",\"index\":{d}}}\n\n", .{block_idx});
        defer allocator.free(be);
        try out.appendSlice(allocator, be);
    }

    let stop_reason = if (opts.tool_name.len > 0) "tool_use" else "end_turn";
    let md = try std.fmt.allocPrint(
        allocator,
        "event: message_delta\ndata: {{\"type\":\"message_delta\",\"delta\":{{\"stop_reason\":\"{s}\"}},\"usage\":{{\"output_tokens\":{d}}}}}\n\nevent: message_stop\ndata: {{\"type\":\"message_stop\"}}\n\n",
        .{ stop_reason, opts.output_tokens }
    );
    defer allocator.free(md);
    try out.appendSlice(allocator, md);
    return try out.toOwnedSlice(allocator);
}

pub fn generateGeminiSseFixture(
    allocator: std.mem.Allocator,
    opts: SseFixtureOptions
): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    for (r of opts.reasoning_chunks) {
        try out.appendSlice(allocator, "data: {\"candidates\":[{\"content\":{\"role\":\"model\",\"parts\":[{\"thought\":true,\"text\":");
        try appendEscapedJsonString(allocator, &out, r);
        try out.appendSlice(allocator, "}]}}]}\n\n");
    }

    let i: usize = 0;
    while (i < opts.text_chunks.len) {
        let is_last = (i + 1 == opts.text_chunks.len) && opts.tool_name.len == 0;
        try out.appendSlice(allocator, "data: {\"candidates\":[{\"content\":{\"role\":\"model\",\"parts\":[{\"text\":");
        try appendEscapedJsonString(allocator, &out, opts.text_chunks[i]);
        if (is_last) {
            let tail = try std.fmt.allocPrint(
                allocator,
                "}}]}},\"finishReason\":\"STOP\"}}],\"usageMetadata\":{{\"promptTokenCount\":{d},\"candidatesTokenCount\":{d},\"totalTokenCount\":{d}}}}}\n\n",
                .{ opts.input_tokens, opts.output_tokens, opts.input_tokens + opts.output_tokens }
            );
            defer allocator.free(tail);
            try out.appendSlice(allocator, tail);
        } else {
            try out.appendSlice(allocator, "}]}}]}\n\n");
        }
        i += 1;
    }

    if (opts.tool_name.len > 0) {
        let joined_args = try joinSlices(allocator, opts.tool_args_chunks);
        defer allocator.free(joined_args);
        let args_json = if (joined_args.len > 0) joined_args else "{}";
        try out.appendSlice(allocator, "data: {\"candidates\":[{\"content\":{\"role\":\"model\",\"parts\":[{\"functionCall\":{\"name\":");
        try appendEscapedJsonString(allocator, &out, opts.tool_name);
        try out.appendSlice(allocator, ",\"args\":");
        try out.appendSlice(allocator, args_json);
        let tail = try std.fmt.allocPrint(
            allocator,
            "}}]}}}},\"finishReason\":\"STOP\"}}],\"usageMetadata\":{{\"promptTokenCount\":{d},\"candidatesTokenCount\":{d},\"totalTokenCount\":{d}}}}}\n\n",
            .{ opts.input_tokens, opts.output_tokens, opts.input_tokens + opts.output_tokens }
        );
        defer allocator.free(tail);
        try out.appendSlice(allocator, tail);
    }

    return try out.toOwnedSlice(allocator);
}

pub fn generateUIV1SseFixture(
    allocator: std.mem.Allocator,
    opts: SseFixtureOptions
): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let start_s = try std.fmt.allocPrint(allocator, "data: {{\"type\":\"start\",\"messageId\":\"{s}\"}}\n\n", .{opts.id});
    defer allocator.free(start_s);
    try out.appendSlice(allocator, start_s);

    if (opts.reasoning_chunks.len > 0) {
        try out.appendSlice(allocator, "data: {\"type\":\"reasoning-start\",\"id\":\"r-0\"}\n\n");
        for (r of opts.reasoning_chunks) {
            try out.appendSlice(allocator, "data: {\"type\":\"reasoning-delta\",\"id\":\"r-0\",\"delta\":");
            try appendEscapedJsonString(allocator, &out, r);
            try out.appendSlice(allocator, "}\n\n");
        }
        try out.appendSlice(allocator, "data: {\"type\":\"reasoning-end\",\"id\":\"r-0\"}\n\n");
    }

    if (opts.text_chunks.len > 0) {
        try out.appendSlice(allocator, "data: {\"type\":\"text-start\",\"id\":\"t-0\"}\n\n");
        for (t of opts.text_chunks) {
            try out.appendSlice(allocator, "data: {\"type\":\"text-delta\",\"id\":\"t-0\",\"delta\":");
            try appendEscapedJsonString(allocator, &out, t);
            try out.appendSlice(allocator, "}\n\n");
        }
        try out.appendSlice(allocator, "data: {\"type\":\"text-end\",\"id\":\"t-0\"}\n\n");
    }

    if (opts.tool_name.len > 0) {
        try out.appendSlice(allocator, "data: {\"type\":\"tool-input-start\",\"toolCallId\":");
        try appendEscapedJsonString(allocator, &out, opts.tool_call_id);
        try out.appendSlice(allocator, ",\"toolName\":");
        try appendEscapedJsonString(allocator, &out, opts.tool_name);
        try out.appendSlice(allocator, "}\n\n");
        for (a of opts.tool_args_chunks) {
            try out.appendSlice(allocator, "data: {\"type\":\"tool-input-delta\",\"toolCallId\":");
            try appendEscapedJsonString(allocator, &out, opts.tool_call_id);
            try out.appendSlice(allocator, ",\"inputTextDelta\":");
            try appendEscapedJsonString(allocator, &out, a);
            try out.appendSlice(allocator, "}\n\n");
        }
        let joined = try joinSlices(allocator, opts.tool_args_chunks);
        defer allocator.free(joined);
        try out.appendSlice(allocator, "data: {\"type\":\"tool-input-available\",\"toolCallId\":");
        try appendEscapedJsonString(allocator, &out, opts.tool_call_id);
        try out.appendSlice(allocator, ",\"toolName\":");
        try appendEscapedJsonString(allocator, &out, opts.tool_name);
        try out.appendSlice(allocator, ",\"input\":");
        try out.appendSlice(allocator, if (joined.len > 0) joined else "{}");
        try out.appendSlice(allocator, "}\n\n");
    }

    let fin = try std.fmt.allocPrint(
        allocator,
        "data: {{\"type\":\"finish\",\"finishReason\":\"{s}\",\"usage\":{{\"inputTokens\":{d},\"outputTokens\":{d}}}}}\n\ndata: [DONE]\n\n",
        .{ opts.finish_reason, opts.input_tokens, opts.output_tokens }
    );
    defer allocator.free(fin);
    try out.appendSlice(allocator, fin);
    return try out.toOwnedSlice(allocator);
}

fn joinSlices(allocator: std.mem.Allocator, parts: []const string): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (p of parts) { try out.appendSlice(allocator, p); }
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Section 4: Golden Snapshot Comparator & Unified Line Diff (LCS + Hunks)
// ============================================================================

pub enum DiffOpKind {
    Equal,
    Delete,
    Insert,
}

pub struct DiffLine {
    op: DiffOpKind = .Equal,
    old_line_no: usize = 0,
    new_line_no: usize = 0,
    text: string = "",
}

pub struct SnapshotCompareOptions {
    ignore_trailing_whitespace: bool = true,
    normalize_crlf: bool = true,
    context_lines: usize = 3,
    old_label: string = "expected",
    new_label: string = "actual",
}

pub struct SnapshotDiff {
    equal: bool = true,
    added_lines: usize = 0,
    removed_lines: usize = 0,
    unchanged_lines: usize = 0,
    similarity_ratio: f64 = 1.0,
    lines: std.ArrayListUnmanaged(DiffLine) = std.ArrayListUnmanaged(DiffLine).empty,
    unified_diff: string = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.lines.deinit(allocator);
        if (_.unified_diff.len > 0) { allocator.free(_.unified_diff); }
    }
}

pub fn compareSnapshots(
    allocator: std.mem.Allocator,
    expected: string,
    actual: string,
    opts: SnapshotCompareOptions
): !SnapshotDiff {
    let diff = SnapshotDiff{};
    errdefer diff.deinit(allocator);

    let a_lines = try splitLinesNormalized(allocator, expected, opts);
    defer allocator.free(a_lines);
    let b_lines = try splitLinesNormalized(allocator, actual, opts);
    defer allocator.free(b_lines);

    let n = a_lines.len;
    let m = b_lines.len;

    // Fast path for identical line sequences
    if (n == m) {
        let all_eq = true;
        let idx: usize = 0;
        while (idx < n) {
            if (!std.mem.eql(u8, a_lines[idx], b_lines[idx])) {
                all_eq = false;
                break;
            }
            idx += 1;
        }
        if (all_eq) {
            diff.equal = true;
            diff.unchanged_lines = n;
            diff.similarity_ratio = 1.0;
            let k: usize = 0;
            while (k < n) {
                try diff.lines.append(allocator, DiffLine{
                    op: .Equal,
                    old_line_no: k + 1,
                    new_line_no: k + 1,
                    text: a_lines[k],
                });
                k += 1;
            }
            return diff;
        }
    }

    // DP LCS table for exact minimal line diff
    let cols = m + 1;
    let dp = try allocator.alloc(u32, (n + 1) * cols);
    defer allocator.free(dp);
    let z: usize = 0;
    while (z < dp.len) { dp[z] = 0; z += 1; }

    let i: usize = n;
    while (i > 0) {
        i -= 1;
        let j: usize = m;
        while (j > 0) {
            j -= 1;
            if (std.mem.eql(u8, a_lines[i], b_lines[j])) {
                dp[i * cols + j] = dp[(i + 1) * cols + (j + 1)] + 1;
            } else {
                let down = dp[(i + 1) * cols + j];
                let right = dp[i * cols + (j + 1)];
                dp[i * cols + j] = if (down >= right) down else right;
            }
        }
    }

    // Backtrack edit script
    let ai: usize = 0;
    let bj: usize = 0;
    while (ai < n || bj < m) {
        if (ai < n && bj < m && std.mem.eql(u8, a_lines[ai], b_lines[bj])) {
            try diff.lines.append(allocator, DiffLine{
                op: .Equal,
                old_line_no: ai + 1,
                new_line_no: bj + 1,
                text: a_lines[ai],
            });
            diff.unchanged_lines += 1;
            ai += 1;
            bj += 1;
        } else if (ai < n && (bj == m || dp[(ai + 1) * cols + bj] >= dp[ai * cols + (bj + 1)])) {
            try diff.lines.append(allocator, DiffLine{
                op: .Delete,
                old_line_no: ai + 1,
                new_line_no: 0,
                text: a_lines[ai],
            });
            diff.removed_lines += 1;
            ai += 1;
        } else {
            try diff.lines.append(allocator, DiffLine{
                op: .Insert,
                old_line_no: 0,
                new_line_no: bj + 1,
                text: b_lines[bj],
            });
            diff.added_lines += 1;
            bj += 1;
        }
    }

    diff.equal = (diff.added_lines == 0 && diff.removed_lines == 0);
    let total_lines = n + m;
    diff.similarity_ratio = if (total_lines == 0) 1.0 else (2.0 * @as(f64, @floatFromInt(diff.unchanged_lines))) / @as(f64, @floatFromInt(total_lines));
    diff.unified_diff = try formatUnifiedDiff(allocator, opts.old_label, opts.new_label, diff.lines.items, opts.context_lines);
    return diff;
}

fn splitLinesNormalized(
    allocator: std.mem.Allocator,
    raw: string,
    opts: SnapshotCompareOptions
): ![]string {
    let list = std.ArrayListUnmanaged(string).empty;
    errdefer list.deinit(allocator);
    if (raw.len == 0) { return try list.toOwnedSlice(allocator); }

    let iter = std.mem.splitScalar(u8, raw, '\n');
    while (line_raw := iter.next()) {
        let line = line_raw;
        if (opts.normalize_crlf && line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0..line.len - 1];
        }
        if (opts.ignore_trailing_whitespace) {
            line = std.mem.trimEnd(u8, line, " \t\r");
        }
        try list.append(allocator, line);
    }
    return try list.toOwnedSlice(allocator);
}

pub fn formatUnifiedDiff(
    allocator: std.mem.Allocator,
    old_label: string,
    new_label: string,
    lines: []const DiffLine,
    context_lines: usize
): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let has_change = false;
    for (ln of lines) {
        if (ln.op != .Equal) { has_change = true; break; }
    }
    if (!has_change) { return try out.toOwnedSlice(allocator); }

    let hdr = try std.fmt.allocPrint(allocator, "--- {s}\n+++ {s}\n", .{ old_label, new_label });
    defer allocator.free(hdr);
    try out.appendSlice(allocator, hdr);

    let idx: usize = 0;
    while (idx < lines.len) {
        if (lines[idx].op == .Equal) {
            idx += 1;
            continue;
        }
        let hunk_start = if (idx > context_lines) idx - context_lines else 0;
        let hunk_end = idx;
        let eq_run: usize = 0;
        while (hunk_end < lines.len) {
            if (lines[hunk_end].op != .Equal) {
                eq_run = 0;
            } else {
                eq_run += 1;
                if (eq_run > context_lines * 2) {
                    hunk_end = hunk_end - context_lines;
                    break;
                }
            }
            hunk_end += 1;
        }
        if (hunk_end > lines.len) { hunk_end = lines.len; }

        let old_start: usize = 0;
        let new_start: usize = 0;
        let old_count: usize = 0;
        let new_count: usize = 0;
        let k = hunk_start;
        while (k < hunk_end) {
            let dl = lines[k];
            if (dl.op != .Insert) {
                if (old_start == 0) { old_start = dl.old_line_no; }
                old_count += 1;
            }
            if (dl.op != .Delete) {
                if (new_start == 0) { new_start = dl.new_line_no; }
                new_count += 1;
            }
            k += 1;
        }
        let h_hdr = try std.fmt.allocPrint(allocator, "@@ -{d},{d} +{d},{d} @@\n", .{ old_start, old_count, new_start, new_count });
        defer allocator.free(h_hdr);
        try out.appendSlice(allocator, h_hdr);

        let p = hunk_start;
        while (p < hunk_end) {
            let dl = lines[p];
            let prefix: u8 = switch (dl.op) {
                .Equal => ' ',
                .Delete => '-',
                .Insert => '+',
            };
            try out.append(allocator, prefix);
            try out.appendSlice(allocator, dl.text);
            try out.append(allocator, '\n');
            p += 1;
        }
        idx = hunk_end;
    }

    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Section 5: Golden Fixture Registry & Deterministic Test Harness Helpers
// ============================================================================

pub struct GoldenEntry {
    name: string = "",
    expected: string = "",
    checksum: u64 = 0,
}

pub struct GoldenCheckResult {
    name: string = "",
    passed: bool = false,
    similarity: f64 = 1.0,
    added_lines: usize = 0,
    removed_lines: usize = 0,
    diff_text: string = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.diff_text.len > 0) { allocator.free(_.diff_text); }
    }
}

pub struct GoldenFixtureRegistry {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(GoldenEntry) = std.ArrayListUnmanaged(GoldenEntry).empty,

    pub static fn init(allocator: std.mem.Allocator): GoldenFixtureRegistry {
        return GoldenFixtureRegistry{ allocator: allocator };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn register(*_, name: string, expected: string): !void {
        let chk = fnv1aHash64(expected);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                _.entries.items[i].expected = expected;
                _.entries.items[i].checksum = chk;
                return;
            }
            i += 1;
        }
        try _.entries.append(_.allocator, GoldenEntry{
            name: name,
            expected: expected,
            checksum: chk,
        });
    }

    pub fn verify(
        name: string,
        actual: string,
        opts: SnapshotCompareOptions
    ): !GoldenCheckResult {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) {
                let diff = try compareSnapshots(_.allocator, e.expected, actual, opts);
                let diff_copy = if (diff.unified_diff.len > 0)
                    try _.allocator.dupe(u8, diff.unified_diff)
                else
                    "";
                let res = GoldenCheckResult{
                    name: name,
                    passed: diff.equal,
                    similarity: diff.similarity_ratio,
                    added_lines: diff.added_lines,
                    removed_lines: diff.removed_lines,
                    diff_text: diff_copy,
                };
                diff.deinit(_.allocator);
                return res;
            }
        }
        return error.GoldenFixtureNotFound;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

pub fn splitSseIntoChunkSlice(allocator: std.mem.Allocator, raw_sse: string): ![]string {
    let chunks = std.ArrayListUnmanaged(string).empty;
    errdefer chunks.deinit(allocator);
    let pos: usize = 0;
    while (pos < raw_sse.len) {
        if (sep := std.mem.indexOfPos(u8, raw_sse, pos, "\n\n")) {
            let end = sep + 2;
            try chunks.append(allocator, raw_sse[pos..end]);
            pos = end;
        } else {
            try chunks.append(allocator, raw_sse[pos..raw_sse.len]);
            break;
        }
    }
    return try chunks.toOwnedSlice(allocator);
}

// ============================================================================
// Section 6: Deterministic Multi-Turn Tool-Loop Harness & Transcript Recorder
// ============================================================================

pub struct MockToolStub {
    tool_name: string = "",
    output_json: string = "{\"ok\":true}",
    should_error: bool = false,
    error_message: string = "mock tool execution failed",
    call_count: usize = 0,
}

pub struct ToolLoopTranscriptEntry {
    step_index: usize = 0,
    tool_call_id: string = "",
    tool_name: string = "",
    input_json: string = "",
    output_json: string = "",
    is_error: bool = false,
}

pub struct ToolLoopRunResult {
    steps_executed: usize = 0,
    tool_calls_executed: usize = 0,
    tool_errors: usize = 0,
    final_text: string = "",
    final_finish_reason: FinishReason = .Stop,
    total_input_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    transcript: std.ArrayListUnmanaged(ToolLoopTranscriptEntry) = std.ArrayListUnmanaged(ToolLoopTranscriptEntry).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.transcript.deinit(allocator);
    }
}

pub struct DeterministicToolLoopHarness {
    allocator: std.mem.Allocator,
    tools: std.ArrayListUnmanaged(MockToolStub) = std.ArrayListUnmanaged(MockToolStub).empty,
    max_steps: usize = 16,

    pub static fn init(allocator: std.mem.Allocator, max_steps: usize): DeterministicToolLoopHarness {
        return DeterministicToolLoopHarness{
            allocator: allocator,
            max_steps: if (max_steps == 0) 16 else max_steps,
        };
    }

    pub fn deinit(*_) {
        _.tools.deinit(_.allocator);
    }

    pub fn registerTool(*_, name: string, output_json: string): !void {
        try _.tools.append(_.allocator, MockToolStub{
            tool_name: name,
            output_json: output_json,
            should_error: false,
        });
    }

    pub fn registerFailingTool(*_, name: string, error_message: string): !void {
        try _.tools.append(_.allocator, MockToolStub{
            tool_name: name,
            should_error: true,
            error_message: error_message,
        });
    }

    pub fn getToolCallCount(name: string): usize {
        for (t of _.tools.items) {
            if (std.mem.eql(u8, t.tool_name, name)) { return t.call_count; }
        }
        return 0;
    }

    pub fn runScenario(*_, builder: *const ScenarioBuilder): !ToolLoopRunResult {
        let built = try buildMockModelFromScenario(_.allocator, builder);
        defer built.deinit(_.allocator);

        let result = ToolLoopRunResult{};
        errdefer result.deinit(_.allocator);

        let step_idx: usize = 0;
        while (step_idx < _.max_steps && step_idx < builder.steps.items.len) {
            let gen = built.generate_results[step_idx];
            result.steps_executed += 1;
            result.total_input_tokens += gen.usage.input_tokens;
            result.total_output_tokens += gen.usage.output_tokens;
            result.final_finish_reason = gen.finish_reason;

            let saw_tool_call = false;
            for (part of gen.content) {
                if (part.kind == .Text && part.text.len > 0) {
                    result.final_text = part.text;
                } else if (part.kind == .ToolCall) {
                    saw_tool_call = true;
                    result.tool_calls_executed += 1;
                    let entry = _.invokeMockTool(step_idx, part.tool_call_id, part.tool_name, part.input_json);
                    if (entry.is_error) { result.tool_errors += 1; }
                    try result.transcript.append(_.allocator, entry);
                }
            }

            step_idx += 1;
            if (!saw_tool_call && gen.finish_reason != .ToolCalls) {
                break;
            }
        }
        return result;
    }

    fn invokeMockTool(
        *_,
        step_idx: usize,
        tool_call_id: string,
        tool_name: string,
        input_json: string
    ): ToolLoopTranscriptEntry {
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].tool_name, tool_name)) {
                _.tools.items[i].call_count += 1;
                if (_.tools.items[i].should_error) {
                    return ToolLoopTranscriptEntry{
                        step_index: step_idx,
                        tool_call_id: tool_call_id,
                        tool_name: tool_name,
                        input_json: input_json,
                        output_json: _.tools.items[i].error_message,
                        is_error: true,
                    };
                }
                return ToolLoopTranscriptEntry{
                    step_index: step_idx,
                    tool_call_id: tool_call_id,
                    tool_name: tool_name,
                    input_json: input_json,
                    output_json: _.tools.items[i].output_json,
                    is_error: false,
                };
            }
            i += 1;
        }
        return ToolLoopTranscriptEntry{
            step_index: step_idx,
            tool_call_id: tool_call_id,
            tool_name: tool_name,
            input_json: input_json,
            output_json: "tool not registered in harness",
            is_error: true,
        };
    }
}

// ============================================================================
// Section 7: SSE Wire-Format Validator, Cross-Provider Matrix & Scrubbing
// ============================================================================

pub struct SseValidationReport {
    valid: bool = true,
    frame_count: usize = 0,
    data_line_count: usize = 0,
    event_line_count: usize = 0,
    done_marker_seen: bool = false,
    malformed_json_frames: usize = 0,
    total_bytes: usize = 0,
}

pub fn validateSseStreamFormat(raw_sse: string): SseValidationReport {
    let report = SseValidationReport{ total_bytes: raw_sse.len };
    if (raw_sse.len == 0) {
        report.valid = false;
        return report;
    }

    let pos: usize = 0;
    while (pos < raw_sse.len) {
        let next_sep = std.mem.indexOfPos(u8, raw_sse, pos, "\n\n");
        let frame: string = "";
        if (sep := next_sep) {
            frame = raw_sse[pos..sep];
            pos = sep + 2;
        } else {
            frame = raw_sse[pos..raw_sse.len];
            pos = raw_sse.len;
        }

        if (frame.len == 0) { continue; }
        report.frame_count += 1;

        let line_iter = std.mem.splitScalar(u8, frame, '\n');
        while (line := line_iter.next()) {
            if (std.mem.startsWith(u8, line, "event:")) {
                report.event_line_count += 1;
            } else if (std.mem.startsWith(u8, line, "data:")) {
                report.data_line_count += 1;
                let payload = std.mem.trim(u8, line[5..], " \t\r");
                if (std.mem.eql(u8, payload, "[DONE]")) {
                    report.done_marker_seen = true;
                } else if (!hasBalancedJsonDelimiters(payload)) {
                    report.malformed_json_frames += 1;
                    report.valid = false;
                }
            }
        }
    }
    if (report.frame_count == 0) { report.valid = false; }
    return report;
}

fn hasBalancedJsonDelimiters(s: string): bool {
    if (s.len < 2) { return false; }
    let brace_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let in_str = false;
    let escaped = false;

    for (c of s) {
        if (in_str) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_str = false;
            }
            continue;
        }
        if (c == '"') {
            in_str = true;
        } else if (c == '{') {
            brace_depth += 1;
        } else if (c == '}') {
            brace_depth -= 1;
            if (brace_depth < 0) { return false; }
        } else if (c == '[') {
            bracket_depth += 1;
        } else if (c == ']') {
            bracket_depth -= 1;
            if (bracket_depth < 0) { return false; }
        }
    }
    return !in_str && brace_depth == 0 && bracket_depth == 0;
}

pub struct ProviderFixtureMatrix {
    openai_sse: string = "",
    anthropic_sse: string = "",
    gemini_sse: string = "",
    ui_v1_sse: string = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.openai_sse.len > 0) { allocator.free(_.openai_sse); }
        if (_.anthropic_sse.len > 0) { allocator.free(_.anthropic_sse); }
        if (_.gemini_sse.len > 0) { allocator.free(_.gemini_sse); }
        if (_.ui_v1_sse.len > 0) { allocator.free(_.ui_v1_sse); }
    }
}

pub fn generateAllProviderFixtures(
    allocator: std.mem.Allocator,
    opts: SseFixtureOptions
): !ProviderFixtureMatrix {
    let m = ProviderFixtureMatrix{};
    errdefer m.deinit(allocator);
    m.openai_sse = try generateOpenAISseFixture(allocator, opts);
    m.anthropic_sse = try generateAnthropicSseFixture(allocator, opts);
    m.gemini_sse = try generateGeminiSseFixture(allocator, opts);
    m.ui_v1_sse = try generateUIV1SseFixture(allocator, opts);
    return m;
}

pub fn normalizeVolatileTokens(allocator: std.mem.Allocator, raw: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < raw.len) {
        // Normalize 13-digit epoch ms timestamps (e.g. 1700000000000)
        if (i + 13 <= raw.len && raw[i] == '1' && isAllDigits(raw[i..i + 13])) {
            let prev_ok = (i == 0) || !tfIsDigit(raw[i - 1]);
            let next_ok = (i + 13 == raw.len) || !tfIsDigit(raw[i + 13]);
            if (prev_ok && next_ok) {
                try out.appendSlice(allocator, "<TIMESTAMP_MS>");
                i += 13;
                continue;
            }
        }
        try out.append(allocator, raw[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn tfIsDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isAllDigits(s: string): bool {
    for (c of s) {
        if (!tfIsDigit(c)) { return false; }
    }
    return s.len > 0;
}
