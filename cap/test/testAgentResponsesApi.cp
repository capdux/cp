// Unit & E2E verification for OpenAI Responses API (/v1/responses) support in cap:agent
// Covers request JSON builder, endpoint resolution, SSE streaming lifecycle, error/malformed JSON resilience,
// and DebugAllocator zero-leak RAII verification.

const std = @import("std");
import { test } from "cap:test";
import {
    LlmProviderKind,
    LlmRequestConfig,
    OpenAIResponsesRequest,
    OpenAIResponsesDeltaKind,
    OpenAIResponsesDelta,
    resolveEndpointPath,
    buildOpenAIResponsesRequestBody,
    parseOpenAIResponsesSseEvent,
    buildProviderRequestJson,
    parseSseStreamBytes,
} from "cap:agent";

let g_resp_text_chunks: usize = 0;
let g_resp_tool_chunks: usize = 0;

fn onRespDelta(userdata: usize, delta_text: []const u8, is_tool_call: bool) {
    * = userdata;
    if (delta_text.len > 0) {
        if (is_tool_call) {
            g_resp_tool_chunks += 1;
        } else {
            g_resp_text_chunks += 1;
        }
    }
}

test("1. OpenAI Responses API: request JSON builder, flat tools normalization, reasoning & endpoint resolution", () => {
    let alloc = std.heap.page_allocator;

    // Default endpoint resolution for OpenAIResponses
    let path_buf: [256]u8 = undefined;
    const ep1 = resolveEndpointPath("", LlmProviderKind.OpenAIResponses, "o3-mini", path_buf[0..]) catch unreachable;
    std.debug.assert(std.mem.eql(u8, ep1, "/v1/responses"));

    const ep2 = resolveEndpointPath("/v1", LlmProviderKind.OpenAIResponses, "gpt-5.4", path_buf[0..]) catch unreachable;
    std.debug.assert(std.mem.eql(u8, ep2, "/v1/responses"));

    const ep3 = resolveEndpointPath("/backend-api/codex/responses", LlmProviderKind.OpenAIResponses, "gpt-5.4", path_buf[0..]) catch unreachable;
    std.debug.assert(std.mem.eql(u8, ep3, "/backend-api/codex/responses"));

    // Direct buildOpenAIResponsesRequestBody with flat tool definitions, instructions, reasoning, previous_response_id
    const input_turns =
        "[{\"role\":\"user\",\"content\":\"Inspect lib/agent/httpLlm.cp\"}," ++
        "{\"role\":\"assistant\",\"content\":\"Calling read_file.\"}," ++
        "{\"type\":\"function_call_output\",\"call_id\":\"call_001\",\"output\":\"ok\"}]";

    const flat_tools =
        "[{\"type\":\"function\",\"name\":\"read_file\",\"description\":\"Read a file\",\"parameters\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}}]";

    let body = buildOpenAIResponsesRequestBody(alloc, OpenAIResponsesRequest{
        model: "gpt-5.4",
        instructions: "You are CapCode.\nPrefer zero-copy CP.",
        input_json: input_turns,
        tools_json: flat_tools,
        max_output_tokens: 4096,
        stream: true,
        reasoning_effort: "high",
        previous_response_id: "resp_prev_987",
    }) catch unreachable;
    defer alloc.free(body);

    std.debug.assert(std.mem.indexOf(u8, body, "\"model\":\"gpt-5.4\"") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"instructions\":\"You are CapCode.\\nPrefer zero-copy CP.\"") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"input\":[{\"role\":\"user\"") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"function_call_output\"") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"tools\":[{\"type\":\"function\",\"name\":\"read_file\"") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"stream\":true") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"max_output_tokens\":4096") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"reasoning\":{\"effort\":\"high\"}") != null);
    std.debug.assert(std.mem.indexOf(u8, body, "\"previous_response_id\":\"resp_prev_987\"") != null);
    // Temperature omitted when reasoning_effort is set
    std.debug.assert(std.mem.indexOf(u8, body, "\"temperature\"") == null);

    // Integrated buildProviderRequestJson auto-flattens Chat Completions nested tool format to Responses flat format
    const nested_tools =
        "[{\"type\":\"function\",\"function\":{\"name\":\"exec_shell\",\"description\":\"Run cmd\",\"parameters\":{\"type\":\"object\",\"properties\":{\"cmd\":{\"type\":\"string\"}}}}}]";

    let cfg = LlmRequestConfig{
        base_url: "https://api.openai.com/v1",
        api_key: "oauth-bearer-token-xyz",
        model: "gpt-5.4",
        max_tokens: 2048,
        temperature_x100: 30,
        timeout_ms: 30000,
        provider: LlmProviderKind.OpenAIResponses,
        instructions: "System prompt",
        previous_response_id: "resp_chain_1",
    };
    let unified = buildProviderRequestJson(alloc, cfg, "[{\"role\":\"user\",\"content\":\"hi\"}]", nested_tools) catch unreachable;
    defer alloc.free(unified);

    std.debug.assert(std.mem.indexOf(u8, unified, "\"tools\":[{\"type\":\"function\",\"name\":\"exec_shell\",\"description\":\"Run cmd\"") != null);
    std.debug.assert(std.mem.indexOf(u8, unified, "\"function\":{") == null);
    std.debug.assert(std.mem.indexOf(u8, unified, "\"temperature\":0.30") != null);
    std.debug.assert(std.mem.indexOf(u8, unified, "\"previous_response_id\":\"resp_chain_1\"") != null);
});

test("2. OpenAI Responses API: full SSE streaming lifecycle (created -> reasoning -> text -> function_call -> completed)", () => {
    // Direct event parser verification for every event kind
    let delta = OpenAIResponsesDelta{};

    std.debug.assert(parseOpenAIResponsesSseEvent(
        "response.created",
        "{\"type\":\"response.created\",\"response\":{\"id\":\"resp_live_42\",\"status\":\"in_progress\"}}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.Created);
    std.debug.assert(std.mem.eql(u8, delta.response_id, "resp_live_42"));

    std.debug.assert(parseOpenAIResponsesSseEvent(
        "response.reasoning_summary_text.delta",
        "{\"type\":\"response.reasoning_summary_text.delta\",\"delta\":\"Planning patch...\"}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.ReasoningDelta);
    std.debug.assert(std.mem.eql(u8, delta.text, "Planning patch..."));

    std.debug.assert(parseOpenAIResponsesSseEvent(
        "response.output_text.delta",
        "{\"type\":\"response.output_text.delta\",\"delta\":\"Hello \\\"Codex\\\"\\n\"}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.TextDelta);
    std.debug.assert(std.mem.eql(u8, delta.text, "Hello \"Codex\"\n"));

    std.debug.assert(parseOpenAIResponsesSseEvent(
        "response.output_item.added",
        "{\"type\":\"response.output_item.added\",\"item\":{\"id\":\"fc_1\",\"type\":\"function_call\",\"call_id\":\"call_abc123\",\"name\":\"apply_patch\",\"arguments\":\"\"}}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.ToolCallStart);
    std.debug.assert(std.mem.eql(u8, delta.tool_call_id, "call_abc123"));
    std.debug.assert(std.mem.eql(u8, delta.tool_name, "apply_patch"));

    std.debug.assert(parseOpenAIResponsesSseEvent(
        "response.function_call_arguments.delta",
        "{\"type\":\"response.function_call_arguments.delta\",\"item_id\":\"fc_1\",\"delta\":\"{\\\"path\\\":\\\"a.cp\\\"}\"}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.ToolCallArgsDelta);
    std.debug.assert(std.mem.eql(u8, delta.text, "{\"path\":\"a.cp\"}"));

    std.debug.assert(parseOpenAIResponsesSseEvent(
        "response.completed",
        "{\"type\":\"response.completed\",\"response\":{\"id\":\"resp_live_42\",\"status\":\"completed\",\"usage\":{\"input_tokens\":310,\"output_tokens\":95}}}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.Completed);
    std.debug.assert(delta.input_tokens == 310);
    std.debug.assert(delta.output_tokens == 95);

    // End-to-end streaming SSE byte parser integration via parseSseStreamBytes
    const full_sse =
        "event: response.created\n" ++
        "data: {\"type\":\"response.created\",\"response\":{\"id\":\"resp_stream_777\",\"status\":\"in_progress\"}}\n\n" ++
        "event: response.reasoning_summary_text.delta\n" ++
        "data: {\"type\":\"response.reasoning_summary_text.delta\",\"delta\":\"Checking file...\"}\n\n" ++
        "event: response.output_text.delta\n" ++
        "data: {\"type\":\"response.output_text.delta\",\"delta\":\"Reading \"}\n\n" ++
        "event: response.output_text.delta\n" ++
        "data: {\"type\":\"response.output_text.delta\",\"delta\":\"httpLlm.cp.\"}\n\n" ++
        "event: response.output_item.added\n" ++
        "data: {\"type\":\"response.output_item.added\",\"item\":{\"id\":\"fc_9\",\"type\":\"function_call\",\"call_id\":\"call_read_1\",\"name\":\"read_file\",\"arguments\":\"\"}}\n\n" ++
        "event: response.function_call_arguments.delta\n" ++
        "data: {\"type\":\"response.function_call_arguments.delta\",\"item_id\":\"fc_9\",\"delta\":\"{\\\"path\\\":\\\"lib/agent/\"}\n\n" ++
        "event: response.function_call_arguments.delta\n" ++
        "data: {\"type\":\"response.function_call_arguments.delta\",\"item_id\":\"fc_9\",\"delta\":\"httpLlm.cp\\\"}\"}\n\n" ++
        "event: response.completed\n" ++
        "data: {\"type\":\"response.completed\",\"response\":{\"id\":\"resp_stream_777\",\"status\":\"completed\",\"usage\":{\"input_tokens\":512,\"output_tokens\":128}}}\n\n";

    let out_text: [512]u8 = [0; 512];
    let out_tools: [1024]u8 = [0; 1024];
    g_resp_text_chunks = 0;
    g_resp_tool_chunks = 0;

    let res = parseSseStreamBytes(
        LlmProviderKind.OpenAIResponses,
        full_sse,
        onRespDelta,
        0,
        out_text[0..],
        out_tools[0..],
    ) catch unreachable;

    std.debug.assert(!res.has_error);
    std.debug.assert(std.mem.eql(u8, res.responseId(), "resp_stream_777"));
    std.debug.assert(std.mem.eql(u8, out_text[0..res.text_len], "Reading httpLlm.cp."));
    std.debug.assert(res.tool_call_count == 1);
    std.debug.assert(std.mem.indexOf(u8, out_tools[0..res.tool_calls_len], "\"id\":\"call_read_1\"") != null);
    std.debug.assert(std.mem.indexOf(u8, out_tools[0..res.tool_calls_len], "\"name\":\"read_file\"") != null);
    std.debug.assert(std.mem.indexOf(u8, out_tools[0..res.tool_calls_len], "lib/agent/httpLlm.cp") != null);
    std.debug.assert(res.prompt_tokens == 512);
    std.debug.assert(res.completion_tokens == 128);
    // 1 reasoning delta + 2 text deltas = 3 non-tool callbacks; 1 start + 2 args deltas = 3 tool callbacks
    std.debug.assert(g_resp_text_chunks == 3);
    std.debug.assert(g_resp_tool_chunks == 3);
});

test("3. OpenAI Responses API: error events, response.failed & malformed JSON resilience", () => {
    let delta = OpenAIResponsesDelta{};

    // Standard SSE error event
    std.debug.assert(parseOpenAIResponsesSseEvent(
        "error",
        "{\"type\":\"error\",\"error\":{\"code\":\"rate_limit_exceeded\",\"message\":\"Too many requests\"}}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.Error);
    std.debug.assert(std.mem.eql(u8, delta.error_code, "rate_limit_exceeded"));
    std.debug.assert(std.mem.eql(u8, delta.error_message, "Too many requests"));

    // Type inferred from JSON when event_type is empty
    std.debug.assert(parseOpenAIResponsesSseEvent(
        "",
        "{\"type\":\"response.failed\",\"response\":{\"error\":{\"code\":\"server_error\",\"message\":\"Upstream reset\"}}}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.Error);
    std.debug.assert(std.mem.eql(u8, delta.error_code, "server_error"));
    std.debug.assert(std.mem.eql(u8, delta.error_message, "Upstream reset"));

    // Non-function_call output_item.added is safely ignored
    std.debug.assert(parseOpenAIResponsesSseEvent(
        "response.output_item.added",
        "{\"type\":\"response.output_item.added\",\"item\":{\"id\":\"msg_1\",\"type\":\"message\",\"role\":\"assistant\"}}",
        *delta,
    ));
    std.debug.assert(delta.kind == OpenAIResponsesDeltaKind.Ignore);

    // Malformed / truncated / empty payloads never crash and return false
    std.debug.assert(!parseOpenAIResponsesSseEvent("response.output_text.delta", "", *delta));
    std.debug.assert(!parseOpenAIResponsesSseEvent("response.output_text.delta", "{unterminated", *delta));
    std.debug.assert(!parseOpenAIResponsesSseEvent("response.output_text.delta", "{\"delta\":\"unclosed", *delta));
    std.debug.assert(!parseOpenAIResponsesSseEvent("response.output_text.delta", "{\"no_delta\":123}", *delta));
    std.debug.assert(!parseOpenAIResponsesSseEvent("response.function_call_arguments.delta", "not-json-at-all", *delta));

    // Full SSE stream encountering malformed lines followed by an error event
    const err_sse =
        "event: response.created\n" ++
        "data: {\"type\":\"response.created\",\"response\":{\"id\":\"resp_err_1\"}}\n\n" ++
        "event: response.output_text.delta\n" ++
        "data: {broken_json\n\n" ++
        "event: error\n" ++
        "data: {\"type\":\"error\",\"error\":{\"code\":\"invalid_api_key\",\"message\":\"Token expired\"}}\n\n";

    let out_text: [128]u8 = [0; 128];
    let out_tools: [128]u8 = [0; 128];
    let res = parseSseStreamBytes(
        LlmProviderKind.OpenAIResponses,
        err_sse,
        null,
        0,
        out_text[0..],
        out_tools[0..],
    ) catch unreachable;

    std.debug.assert(res.has_error);
    std.debug.assert(std.mem.eql(u8, res.responseId(), "resp_err_1"));
    std.debug.assert(std.mem.eql(u8, res.errorMessage(), "Token expired"));
});

test("4. OpenAI Responses API: DebugAllocator zero-leak RAII verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer {
        const status = gpa.deinit();
        std.debug.assert(status == .ok);
    }
    const alloc = gpa.allocator();

    let iter: usize = 0;
    while (iter < 32) : (iter += 1) {
        let cfg = LlmRequestConfig{
            base_url: "https://api.openai.com/v1",
            api_key: "oauth-token",
            model: "gpt-5.4",
            max_tokens: 4096,
            provider: LlmProviderKind.OpenAIResponses,
            instructions: "You are a helpful coding agent.",
            reasoning_effort: "medium",
            previous_response_id: "resp_prev_001",
        };
        let req_body = buildProviderRequestJson(
            alloc,
            cfg,
            "[{\"role\":\"user\",\"content\":\"Fix bug\"}]",
            "[{\"type\":\"function\",\"function\":{\"name\":\"read_file\",\"description\":\"Read\",\"parameters\":{\"type\":\"object\"}}}]",
        ) catch unreachable;
        std.debug.assert(req_body.len > 0);
        alloc.free(req_body);

        let direct_body = buildOpenAIResponsesRequestBody(alloc, OpenAIResponsesRequest{
            model: "o3-mini",
            instructions: "Be concise.",
            input_json: "[{\"role\":\"user\",\"content\":\"ping\"}]",
            stream: true,
        }) catch unreachable;
        std.debug.assert(std.mem.indexOf(u8, direct_body, "\"model\":\"o3-mini\"") != null);
        alloc.free(direct_body);

        let out_text: [256]u8 = [0; 256];
        let out_tools: [256]u8 = [0; 256];
        const sse =
            "event: response.created\n" ++
            "data: {\"type\":\"response.created\",\"response\":{\"id\":\"resp_raii\"}}\n\n" ++
            "event: response.output_text.delta\n" ++
            "data: {\"type\":\"response.output_text.delta\",\"delta\":\"pong\"}\n\n" ++
            "event: response.completed\n" ++
            "data: {\"type\":\"response.completed\",\"response\":{\"usage\":{\"input_tokens\":5,\"output_tokens\":1}}}\n\n";
        let res = parseSseStreamBytes(LlmProviderKind.OpenAIResponses, sse, null, 0, out_text[0..], out_tools[0..]) catch unreachable;
        std.debug.assert(std.mem.eql(u8, out_text[0..res.text_len], "pong"));
        std.debug.assert(res.prompt_tokens == 5);
        std.debug.assert(res.completion_tokens == 1);
    }
});
