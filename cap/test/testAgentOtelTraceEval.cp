// Origin: Pure-CP Agent Ecosystem Pillar 4 Test Suite | Created: 2026-12-26
// Strict-RAII Zero-Leak Test Suite for:
//   - @agent/telemetry: W3C TraceContext (`traceparent`) & OTel GenAI v1.30+ OTLP/JSON batch export
//   - @agent/replay: Production failure trace redaction & minimal Eval regression fixture export

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    OtelGenAiError,
    W3cTraceContext,
    GenAiOperation,
    OtelSpanStatus,
    OtelGenAiSpan,
    OtelGenAiBatchExporter,
    parseTraceparent,
    formatTraceparent,
    OTEL_GEN_AI_SCHEMA_URL,
} from "@agent/telemetry";
import {
    TraceToEvalError,
    ProdTraceTurn,
    TraceToEvalConfig,
    EvalRegressionFixture,
    redactSensitiveText,
    redactSensitiveTextWithCount,
    extractEvalFixtureFromTrace,
} from "@agent/replay";

fn containsSlice(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn checkExtractErr(
    alloc: std.mem.Allocator,
    trace_id: []const u8,
    domain: []const u8,
    turns: []const ProdTraceTurn,
    cfg: TraceToEvalConfig,
    expected: anyerror,
): bool {
    const fx = extractEvalFixtureFromTrace(alloc, trace_id, domain, turns, cfg) catch |e| {
        return e == expected;
    };
    * = fx.turnCount();
    return false;
}

// ============================================================================
// Test 1: W3C TraceContext (`traceparent`) Round-Trip & Strict Validation
// ============================================================================
test("otelGenAi: W3C traceparent round-trip and strict zero/malformed rejection", () => {
    const alloc = std.testing.allocator;

    const valid_hdr = "00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01";
    const parsed = parseTraceparent(valid_hdr)?;
    expect_eq(parsed.version, @as(u8, 0));
    expect_eq(parsed.trace_flags, @as(u8, 0x01));
    expect_true(parsed.isSampled());
    expect_true(std.mem.eql(u8, parsed.traceIdSlice(), "4bf92f3577b34da6a3ce929d0e0e4736"));
    expect_true(std.mem.eql(u8, parsed.spanIdSlice(), "00f067aa0ba902b7"));

    const formatted: OwnedBytes = parsed.formatTraceparent(alloc)?;
    expect_true(std.mem.eql(u8, formatted.asSlice(), valid_hdr));

    const formatted_fn: OwnedBytes = formatTraceparent(alloc, parsed)?;
    expect_true(std.mem.eql(u8, formatted_fn.asSlice(), valid_hdr));

    // OWS trimming and unsampled flag (00)
    const unsampled = parseTraceparent("  00-abcdef0123456789abcdef0123456789-1234567890abcdef-00\t")?;
    expect_eq(unsampled.isSampled(), false);
    expect_eq(unsampled.trace_flags, @as(u8, 0x00));

    // Reject all-zero trace_id
    let got_zero_tid = false;
    * = parseTraceparent("00-00000000000000000000000000000000-00f067aa0ba902b7-01") catch |e| blk: {
        if (e == OtelGenAiError.ZeroTraceId) got_zero_tid = true;
        break :blk parsed;
    };
    expect_true(got_zero_tid);

    // Reject all-zero span_id
    let got_zero_sid = false;
    * = parseTraceparent("00-4bf92f3577b34da6a3ce929d0e0e4736-0000000000000000-01") catch |e| blk: {
        if (e == OtelGenAiError.ZeroSpanId) got_zero_sid = true;
        break :blk parsed;
    };
    expect_true(got_zero_sid);

    // Reject unsupported version (01 and ff)
    let got_bad_ver = false;
    * = parseTraceparent("01-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01") catch |e| blk: {
        if (e == OtelGenAiError.UnsupportedTraceVersion) got_bad_ver = true;
        break :blk parsed;
    };
    expect_true(got_bad_ver);

    // Reject uppercase hex (W3C TraceContext requires lowercase hex)
    let got_upper_err = false;
    * = parseTraceparent("00-4BF92F3577B34DA6A3CE929D0E0E4736-00f067aa0ba902b7-01") catch |e| blk: {
        if (e == OtelGenAiError.InvalidTraceId) got_upper_err = true;
        break :blk parsed;
    };
    expect_true(got_upper_err);

    // Reject wrong length / malformed delimiter
    let got_malformed = false;
    * = parseTraceparent("00-short-span-01") catch |e| blk: {
        if (e == OtelGenAiError.InvalidTraceparent) got_malformed = true;
        break :blk parsed;
    };
    expect_true(got_malformed);
});

// ============================================================================
// Test 2: OTel GenAI v1.30+ Spans & OTLP/JSON Batch Export
// ============================================================================
test("otelGenAi: OtelGenAiBatchExporter exports OTLP/JSON resourceSpans with GenAI v1.30 attributes", () => {
    const alloc = std.testing.allocator;

    expect_true(std.mem.eql(u8, GenAiOperation.Chat.asOtelName(), "chat"));
    expect_true(std.mem.eql(u8, GenAiOperation.Embeddings.asOtelName(), "embeddings"));
    expect_true(std.mem.eql(u8, GenAiOperation.ExecuteTool.asOtelName(), "execute_tool"));
    expect_true(std.mem.eql(u8, GenAiOperation.InvokeAgent.asOtelName(), "invoke_agent"));
    expect_true(std.mem.eql(u8, GenAiOperation.CreateAgent.asOtelName(), "create_agent"));

    const root_ctx = parseTraceparent("00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01")?;
    let exporter = OtelGenAiBatchExporter.init(alloc);

    // Span 1: Chat LLM call bound via W3C TraceContext
    exporter.addSpanWithContext(root_ctx, "", OtelGenAiSpan {
        system: "openai",
        operation: .Chat,
        request_model: "gpt-4o-mini",
        response_model: "gpt-4o-mini-2024-07-18",
        input_tokens: 1240,
        output_tokens: 318,
        finish_reasons: "tool_calls, stop",
        agent_name: "ops-triage",
        agent_id: "agt-007",
        start_time_unix_nano: 1735000000000000000,
        end_time_unix_nano: 1735000001250000000,
        status: .Ok,
    })?;

    // Span 2: Tool execution child span with error
    exporter.addSpan(OtelGenAiSpan {
        trace_id: root_ctx.traceIdSlice(),
        span_id: "1122334455667788",
        parent_span_id: root_ctx.spanIdSlice(),
        system: "cap-runtime",
        operation: .ExecuteTool,
        tool_name: "db_query",
        tool_call_id: "call_987",
        error_type: "TimeoutError",
        start_time_unix_nano: 1735000001300000000,
        end_time_unix_nano: 1735000006300000000,
        status: .Error,
        status_message: "query timed out after \"5s\"",
    })?;

    expect_eq(exporter.count(), @as(usize, 2));

    const payload: OwnedBytes = exporter.exportOtlpJson(alloc, "cap-agent-gateway", "2.4.0")?;
    const json = payload.asSlice();

    // OTLP/JSON envelope & resource/scope metadata
    expect_true(containsSlice(json, "\"resourceSpans\":["));
    expect_true(containsSlice(json, "\"key\":\"service.name\",\"value\":{\"stringValue\":\"cap-agent-gateway\"}"));
    expect_true(containsSlice(json, "\"key\":\"service.version\",\"value\":{\"stringValue\":\"2.4.0\"}"));
    expect_true(containsSlice(json, OTEL_GEN_AI_SCHEMA_URL));

    // GenAI v1.30+ semantic attributes on Span 1
    expect_true(containsSlice(json, "\"traceId\":\"4bf92f3577b34da6a3ce929d0e0e4736\""));
    expect_true(containsSlice(json, "\"spanId\":\"00f067aa0ba902b7\""));
    expect_true(containsSlice(json, "\"name\":\"chat gpt-4o-mini\""));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.operation.name\",\"value\":{\"stringValue\":\"chat\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.system\",\"value\":{\"stringValue\":\"openai\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.request.model\",\"value\":{\"stringValue\":\"gpt-4o-mini\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.response.model\",\"value\":{\"stringValue\":\"gpt-4o-mini-2024-07-18\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.usage.input_tokens\",\"value\":{\"intValue\":\"1240\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.usage.output_tokens\",\"value\":{\"intValue\":\"318\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.response.finish_reasons\",\"value\":{\"arrayValue\":{\"values\":[{\"stringValue\":\"tool_calls\"},{\"stringValue\":\"stop\"}]}}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.agent.name\",\"value\":{\"stringValue\":\"ops-triage\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.agent.id\",\"value\":{\"stringValue\":\"agt-007\"}"));

    // GenAI v1.30+ tool + error attributes on Span 2
    expect_true(containsSlice(json, "\"parentSpanId\":\"00f067aa0ba902b7\""));
    expect_true(containsSlice(json, "\"name\":\"execute_tool db_query\""));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.operation.name\",\"value\":{\"stringValue\":\"execute_tool\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.tool.name\",\"value\":{\"stringValue\":\"db_query\"}"));
    expect_true(containsSlice(json, "\"key\":\"gen_ai.tool.call.id\",\"value\":{\"stringValue\":\"call_987\"}"));
    expect_true(containsSlice(json, "\"key\":\"error.type\",\"value\":{\"stringValue\":\"TimeoutError\"}"));
    expect_true(containsSlice(json, "\"status\":{\"code\":2,\"message\":\"query timed out after \\\"5s\\\"\"}"));

    // Clear and verify zero leaks on reuse
    exporter.clear();
    expect_true(exporter.isEmpty());
});

// ============================================================================
// Test 3: Deterministic Credential & PII Redactor
// ============================================================================
test("traceToEval: redactSensitiveText scrubs Bearer, sk-key, ghp, AKIA, email and kv secrets", () => {
    const alloc = std.testing.allocator;

    const raw =
        "Authorization: Bearer eyJhbGciOiJIUzI1NiJ9.secretPayload.sig123 | " ++
        "openai=sk-proj-AbCdEf0123456789xyz | " ++
        "gh=ghp_1234567890abcdefABCD | " ++
        "aws=AKIAIOSFODNN7EXAMPLE | " ++
        "contact alice.ops+prod@corp.example.com | " ++
        "url?api_key=live_key_998877&password=SuperSecret!42 | " ++
        "{\"secret\": \"top-secret-value\"}";

    const res = redactSensitiveTextWithCount(alloc, raw)?;
    const clean = res.text.asSlice();

    expect_eq(res.redacted_count, @as(u32, 8));
    expect_true(containsSlice(clean, "Bearer [REDACTED_BEARER]"));
    expect_true(containsSlice(clean, "[REDACTED_API_KEY]"));
    expect_true(containsSlice(clean, "[REDACTED_GH_TOKEN]"));
    expect_true(containsSlice(clean, "[REDACTED_AWS_KEY]"));
    expect_true(containsSlice(clean, "[REDACTED_EMAIL]"));
    expect_true(containsSlice(clean, "api_key=[REDACTED_SECRET]"));
    expect_true(containsSlice(clean, "password=[REDACTED_SECRET]"));
    expect_true(containsSlice(clean, "\"secret\": \"[REDACTED_SECRET]\""));

    // Assert zero leakage of any original secret or email
    expect_eq(containsSlice(clean, "secretPayload"), false);
    expect_eq(containsSlice(clean, "AbCdEf0123456789xyz"), false);
    expect_eq(containsSlice(clean, "ghp_1234567890"), false);
    expect_eq(containsSlice(clean, "AKIAIOSFODNN7EXAMPLE"), false);
    expect_eq(containsSlice(clean, "alice.ops+prod@corp.example.com"), false);
    expect_eq(containsSlice(clean, "live_key_998877"), false);
    expect_eq(containsSlice(clean, "SuperSecret!42"), false);
    expect_eq(containsSlice(clean, "top-secret-value"), false);

    // Idempotency: re-running redactor on already redacted text produces 0 new redactions
    const second = redactSensitiveTextWithCount(alloc, clean)?;
    expect_eq(second.redacted_count, @as(u32, 0));
    expect_true(std.mem.eql(u8, second.text.asSlice(), clean));

    // Direct `redactSensitiveText` convenience wrapper parity
    const direct: OwnedBytes = redactSensitiveText(alloc, "Mail bob@acme.io with Bearer tok_987654")?;
    expect_true(std.mem.eql(u8, direct.asSlice(), "Mail [REDACTED_EMAIL] with Bearer [REDACTED_BEARER]"));
});

// ============================================================================
// Test 4: Production Failure Trace -> Minimal Redacted Eval JSON Fixture
// ============================================================================
test("traceToEval: extractEvalFixtureFromTrace slices failure window, redacts secrets, truncates & exports Eval JSON", () => {
    const alloc = std.testing.allocator;

    const turns: [7]ProdTraceTurn = [
        ProdTraceTurn { turn_index: 0, role: "system", content: "You are a billing assistant." },
        ProdTraceTurn { turn_index: 1, role: "user", content: "Old irrelevant turn with secret sk-old0123456789abcdef" },
        ProdTraceTurn { turn_index: 2, role: "assistant", content: "Earlier response" },
        ProdTraceTurn { turn_index: 3, role: "user", content: "Charge customer jane.doe@payments.io using Bearer eyJ_live_token_abc123" },
        ProdTraceTurn {
            turn_index: 4,
            role: "assistant",
            content: "Calling payment_api with configured key",
            tool_name: "payment_api",
            tool_args: "{\"api_key\": \"sk-live-9876543210abcdef\", \"amount\": 4200}",
        },
        ProdTraceTurn {
            turn_index: 5,
            role: "tool",
            content: "Tool execution failed on upstream gateway",
            tool_name: "payment_api",
            tool_args: "endpoint=https://pay.internal?password=dbPass999&retry=1",
            tool_output: "HTTP 504 Gateway Timeout: upstream request timed out after 30000ms while waiting for ledger confirmation token=00000000000000000000000000000000",
            is_error: true,
            error_code: "UPSTREAM_504",
        },
        ProdTraceTurn { turn_index: 6, role: "assistant", content: "Post-failure turn that must be excluded" },
    ];

    const cfg = TraceToEvalConfig {
        context_window_before: 2,
        max_field_bytes: 96,
        redact_secrets: true,
    };

    const fixture = extractEvalFixtureFromTrace(
        alloc,
        "4bf92f3577b34da6a3ce929d0e0e4736",
        "billing",
        turns[0..],
        cfg,
    )?;

    // Window [5 - 2 .. 5] = turns 3, 4, 5 (3 turns total)
    expect_eq(fixture.failing_turn_index, @as(u32, 5));
    expect_eq(fixture.turnCount(), @as(usize, 3));
    expect_true(fixture.redacted_count >= 4);
    expect_true(std.mem.eql(u8, fixture.fixture_id.asSlice(), "eval-billing-4bf92f3577b34da6a3ce929d0e0e4736-t5"));
    expect_true(std.mem.eql(u8, fixture.error_code.asSlice(), "UPSTREAM_504"));
    expect_true(std.mem.eql(u8, fixture.expected_guard_assertion.asSlice(), "prevent_error:UPSTREAM_504@tool:payment_api"));

    if (t0 := fixture.turnAt(0)) {
        expect_eq(t0.turn_index, @as(u32, 3));
        expect_true(containsSlice(t0.content, "[REDACTED_EMAIL]"));
        expect_true(containsSlice(t0.content, "[REDACTED_BEARER]"));
    } else {
        expect_true(false);
    }

    if (t2 := fixture.turnAt(2)) {
        expect_eq(t2.turn_index, @as(u32, 5));
        expect_true(t2.is_error);
        expect_true(t2.tool_output.len <= 96);
        expect_true(containsSlice(t2.tool_output, "..."));
    } else {
        expect_true(false);
    }

    const eval_json_buf: OwnedBytes = fixture.toEvalJson(alloc)?;
    const eval_json = eval_json_buf.asSlice();

    expect_true(containsSlice(eval_json, "\"schema_version\":\"agent.eval.fixture.v1\""));
    expect_true(containsSlice(eval_json, "\"fixture_id\":\"eval-billing-4bf92f3577b34da6a3ce929d0e0e4736-t5\""));
    expect_true(containsSlice(eval_json, "\"failing_turn_index\":5"));
    expect_true(containsSlice(eval_json, "\"error_code\":\"UPSTREAM_504\""));
    expect_true(containsSlice(eval_json, "\"expected_guard_assertion\":\"prevent_error:UPSTREAM_504@tool:payment_api\""));
    expect_true(containsSlice(eval_json, "\"minimized_turns\":["));

    // Verify excluded turns & secrets never appear in exported Eval JSON
    expect_eq(containsSlice(eval_json, "Old irrelevant turn"), false);
    expect_eq(containsSlice(eval_json, "Post-failure turn"), false);
    expect_eq(containsSlice(eval_json, "jane.doe@payments.io"), false);
    expect_eq(containsSlice(eval_json, "eyJ_live_token_abc123"), false);
    expect_eq(containsSlice(eval_json, "sk-live-9876543210abcdef"), false);
    expect_eq(containsSlice(eval_json, "dbPass999"), false);
});

// ============================================================================
// Test 5: Boundary & Error Guards
// ============================================================================
test("otelGenAi & traceToEval: boundary error guards and zero-leak cleanup on error paths", () => {
    const alloc = std.testing.allocator;

    // 1. OtelGenAiBatchExporter rejects end_time < start_time
    let exporter = OtelGenAiBatchExporter.init(alloc);
    let got_time_err = false;
    exporter.addSpan(OtelGenAiSpan {
        operation: .Chat,
        start_time_unix_nano: 2000,
        end_time_unix_nano: 1000,
    }) catch |e| {
        if (e == OtelGenAiError.InvalidSpanTimeRange) got_time_err = true;
    };
    expect_true(got_time_err);
    expect_eq(exporter.count(), @as(usize, 0));

    // 2. extractEvalFixtureFromTrace rejects traces with no failing turn
    const ok_turns: [2]ProdTraceTurn = [
        ProdTraceTurn { turn_index: 0, role: "user", content: "hello" },
        ProdTraceTurn { turn_index: 1, role: "assistant", content: "hi there" },
    ];
    expect_true(checkExtractErr(
        alloc,
        "trace-ok-1",
        "chat",
        ok_turns[0..],
        TraceToEvalConfig {},
        TraceToEvalError.NoFailingTurnFound,
    ));

    // 3. Empty trace_id rejected
    expect_true(checkExtractErr(
        alloc,
        "",
        "chat",
        ok_turns[0..],
        TraceToEvalConfig {},
        TraceToEvalError.EmptyTraceId,
    ));
});
