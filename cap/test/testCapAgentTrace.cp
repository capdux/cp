// End-to-end test suite for @cap/agent-trace
// Covers:
// 1. W3C traceparent parse/format round-trip + invalid/all-zero rejection + CSPRNG ID generation
// 2. Nested AgentRun -> LlmChat -> ToolCall parent-child span hierarchy & duration/usage accounting
// 3. redactSecrets masking OpenAI sk-, Bearer, GitHub ghp_, Google AIza, Slack xoxb- tokens
// 4. exportOtlpJson valid JSON structure with gen_ai.system, gen_ai.request.model, gen_ai.usage.*
// 5. Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    AGENT_TRACE_VERSION,
    TRACEPARENT_LEN,
    TRACE_FLAG_SAMPLED,
    AgentTraceError,
    TraceId,
    SpanId,
    TraceParent,
    GenAiSpanKind,
    GenAiSpan,
    AgentTracer,
    generateTraceId,
    generateSpanId,
    parseTraceParent,
    formatTraceParent,
    formatTraceParentBuf,
    redactSecrets,
} from "@cap/agent-trace";

test("1. @cap/agent-trace — W3C traceparent parse/format round-trip, rejection & CSPRNG IDs", () => {
    const alloc = std.heap.page_allocator;
    expect(std.mem.eql(u8, AGENT_TRACE_VERSION, "1.0.0")).toBe(true);
    expect_eq(TRACEPARENT_LEN, 55 as usize);

    // Valid round-trip
    const valid_hdr = "00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01";
    const tp = parseTraceParent(valid_hdr)?;
    expect_eq(tp.version, 0 as u8);
    expect_eq(tp.trace_flags, TRACE_FLAG_SAMPLED);
    expect(tp.isSampled()).toBe(true);
    expect(tp.trace_id.isZero()).toBe(false);
    expect(tp.span_id.isZero()).toBe(false);

    const formatted = formatTraceParent(alloc, tp)?;
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, valid_hdr)).toBe(true);

    let stack_buf: [55]u8 = undefined;
    const stack_fmt = formatTraceParentBuf(tp, &stack_buf)?;
    expect(std.mem.eql(u8, stack_fmt, valid_hdr)).toBe(true);

    // Unsampled flag (00)
    const unsampled = parseTraceParent("00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-00")?;
    expect(unsampled.isSampled()).toBe(false);

    // Reject all-zero trace_id
    let rejected_zero_tid = false;
    * = parseTraceParent("00-00000000000000000000000000000000-00f067aa0ba902b7-01") catch |e| {
        if (e == AgentTraceError.AllZeroId) {
            rejected_zero_tid = true;
        }
    };
    expect(rejected_zero_tid).toBe(true);

    // Reject all-zero span_id
    let rejected_zero_sid = false;
    * = parseTraceParent("00-4bf92f3577b34da6a3ce929d0e0e4736-0000000000000000-01") catch |e| {
        if (e == AgentTraceError.AllZeroId) {
            rejected_zero_sid = true;
        }
    };
    expect(rejected_zero_sid).toBe(true);

    // Reject invalid version (01 and ff)
    let rejected_ver = false;
    * = parseTraceParent("ff-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01") catch |e| {
        if (e == AgentTraceError.InvalidVersion) {
            rejected_ver = true;
        }
    };
    expect(rejected_ver).toBe(true);

    // Reject uppercase hex (W3C Trace Context requires lowercase hex)
    let rejected_upper = false;
    * = parseTraceParent("00-4BF92F3577B34DA6A3CE929D0E0E4736-00f067aa0ba902b7-01") catch |e| {
        if (e == AgentTraceError.InvalidHex) {
            rejected_upper = true;
        }
    };
    expect(rejected_upper).toBe(true);

    // Reject malformed length / delimiters / non-hex
    let rejected_len = false;
    * = parseTraceParent("00-4bf92f3577b34da6-00f067aa0ba902b7-01") catch |e| {
        if (e == AgentTraceError.InvalidTraceParent) {
            rejected_len = true;
        }
    };
    expect(rejected_len).toBe(true);

    let rejected_hex = false;
    * = parseTraceParent("00-4bf92f3577b34da6a3ce929d0e0e473z-00f067aa0ba902b7-01") catch |e| {
        if (e == AgentTraceError.InvalidHex) {
            rejected_hex = true;
        }
    };
    expect(rejected_hex).toBe(true);

    // CSPRNG ID generation: non-zero & distinct
    const tid1 = generateTraceId();
    const tid2 = generateTraceId();
    expect(tid1.isZero()).toBe(false);
    expect(tid2.isZero()).toBe(false);
    expect(tid1.eql(tid2)).toBe(false);

    const sid1 = generateSpanId();
    const sid2 = generateSpanId();
    expect(sid1.isZero()).toBe(false);
    expect(sid2.isZero()).toBe(false);
    expect(sid1.eql(sid2)).toBe(false);

    // Round-trip generated TraceParent
    const gen_tp = TraceParent {
        version: 0,
        trace_id: tid1,
        span_id: sid1,
        trace_flags: TRACE_FLAG_SAMPLED,
    };
    const gen_hdr = formatTraceParent(alloc, gen_tp)?;
    defer alloc.free(gen_hdr);
    const parsed_gen = parseTraceParent(gen_hdr)?;
    expect(parsed_gen.eql(gen_tp)).toBe(true);
});

test("2. @cap/agent-trace — Nested AgentRun -> LlmChat -> ToolCall hierarchy & usage accounting", () => {
    const alloc = std.heap.page_allocator;
    const incoming = "00-11112222333344445555666677778888-aaaabbbbccccdddd-01";
    const incoming_tp = parseTraceParent(incoming)?;

    let tracer = AgentTracer.initFromTraceParent(alloc, "agent-orchestrator", "tenant-acme", incoming)?;
    defer tracer.deinit();

    // Root span: AgentRun (parent = incoming span from traceparent)
    const root_idx = tracer.startSpan("agent.solve_issue", GenAiSpanKind.AgentRun, incoming_tp.span_id, 1000)?;
    const root_span_id = tracer.spanAt(root_idx).?.span_id;

    // Child 1: LlmChat
    const llm_idx = tracer.startSpan("chat claude-sonnet-4", GenAiSpanKind.LlmChat, root_span_id, 1020)?;
    const llm_span_id = tracer.spanAt(llm_idx).?.span_id;
    tracer.setLlmUsage(llm_idx, "anthropic", "claude-sonnet-4-20250514", 1250, 420, 8900)?;
    tracer.endSpan(llm_idx, 1620, true, "")?;

    // Child 2 (nested under LlmChat): ToolCall
    const tool_idx = tracer.startSpan("tool.read_file", GenAiSpanKind.ToolCall, llm_span_id, 1630)?;
    tracer.setToolInfo(tool_idx, "read_file", "path=src/main.cp lines=1..120")?;
    tracer.endSpan(tool_idx, 1685, true, "")?;

    // Child 3 (second LlmChat under AgentRun)
    const llm2_idx = tracer.startSpan("chat gpt-4.1", GenAiSpanKind.LlmChat, root_span_id, 1700)?;
    tracer.setLlmUsage(llm2_idx, "openai", "gpt-4.1", 800, 180, 4100)?;
    tracer.endSpan(llm2_idx, 2100, true, "")?;

    // Finish root span
    tracer.endSpan(root_idx, 2150, true, "")?;

    expect_eq(tracer.spanCount(), 4 as usize);
    expect(tracer.spanAt(99) == null).toBe(true);

    const s_root = tracer.spanAt(root_idx).?;
    const s_llm = tracer.spanAt(llm_idx).?;
    const s_tool = tracer.spanAt(tool_idx).?;

    // Verify trace_id continuity & parent-child linkage
    expect(s_root.trace_id.eql(incoming_tp.trace_id)).toBe(true);
    expect(s_root.parent_span_id.eql(incoming_tp.span_id)).toBe(true);
    expect(s_llm.trace_id.eql(incoming_tp.trace_id)).toBe(true);
    expect(s_llm.parent_span_id.eql(s_root.span_id)).toBe(true);
    expect(s_tool.parent_span_id.eql(s_llm.span_id)).toBe(true);

    // Verify durations
    expect_eq(s_root.durationMs(), 1150 as u64);
    expect_eq(s_llm.durationMs(), 600 as u64);
    expect_eq(s_tool.durationMs(), 55 as u64);

    // Verify token & cost accounting
    expect_eq(s_llm.totalTokens(), 1670 as u64);
    expect_eq(tracer.totalInputTokens(), 2050 as u64);
    expect_eq(tracer.totalOutputTokens(), 600 as u64);
    expect_eq(tracer.totalTokens(), 2650 as u64);
    expect_eq(tracer.totalCostMicroUsd(), 13000 as u64);

    // Verify downstream W3C traceparent propagation from tool span
    const out_tp = tracer.traceParentForSpan(tool_idx, true)?;
    expect(out_tp.trace_id.eql(incoming_tp.trace_id)).toBe(true);
    expect(out_tp.span_id.eql(s_tool.span_id)).toBe(true);
    expect(out_tp.isSampled()).toBe(true);

    // Verify all GenAiSpanKind operation names
    expect(std.mem.eql(u8, GenAiSpanKind.AgentRun.genAiOperationName(), "invoke_agent")).toBe(true);
    expect(std.mem.eql(u8, GenAiSpanKind.LlmChat.genAiOperationName(), "chat")).toBe(true);
    expect(std.mem.eql(u8, GenAiSpanKind.ToolCall.genAiOperationName(), "execute_tool")).toBe(true);
    expect(std.mem.eql(u8, GenAiSpanKind.Retrieval.genAiOperationName(), "retrieval")).toBe(true);
    expect(std.mem.eql(u8, GenAiSpanKind.HarnessPhase.genAiOperationName(), "harness_phase")).toBe(true);
    expect(std.mem.eql(u8, GenAiSpanKind.Handoff.genAiOperationName(), "handoff")).toBe(true);
});

test("3. @cap/agent-trace — redactSecrets masks OpenAI sk-, Bearer, GitHub ghp_, Google AIza & Slack xoxb-", () => {
    const alloc = std.heap.page_allocator;

    const raw =
        "openai=sk-proj-AbCdEf0123456789xyz " ++
        "auth='Bearer eyJhbGciOiJIUzI1NiJ9.payload.sig' " ++
        "lower='bearer tok_secret_987654' " ++
        "gh=ghp_1234567890abcdefABCDEF123456 " ++
        "gcp=AIzaSyD-ExampleKey1234567890 " ++
        "slack=xoxb-1234567890-abcdef123456 " ++
        "safe=ask-me-about-something";

    const redacted = redactSecrets(alloc, raw)?;
    defer alloc.free(redacted);

    // Every secret must be completely absent
    expect(std.mem.indexOf(u8, redacted, "sk-proj-AbCdEf") == null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "eyJhbGciOiJIUzI1NiJ9") == null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "tok_secret_987654") == null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "ghp_1234567890") == null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "AIzaSyD-Example") == null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "xoxb-1234567890") == null).toBe(true);

    // Every redaction placeholder must be present
    expect(std.mem.indexOf(u8, redacted, "openai=[REDACTED:sk]") != null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "auth='Bearer [REDACTED]'") != null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "lower='Bearer [REDACTED]'") != null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "gh=[REDACTED:ghp]") != null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "gcp=[REDACTED:AIza]") != null).toBe(true);
    expect(std.mem.indexOf(u8, redacted, "slack=[REDACTED:xoxb]") != null).toBe(true);

    // Word-boundary check: "ask-me-about-something" must NOT be corrupted
    expect(std.mem.indexOf(u8, redacted, "safe=ask-me-about-something") != null).toBe(true);
});

test("4. @cap/agent-trace — exportOtlpJson emits valid OTLP/HTTP JSON with gen_ai.* attributes & redaction", () => {
    const alloc = std.heap.page_allocator;
    let tracer = AgentTracer.init(alloc, "cap-agent-runtime", "tenant-42")?;
    defer tracer.deinit();

    const root_idx = tracer.startSpan("agent.run", GenAiSpanKind.AgentRun, SpanId.zero(), 1700000000000)?;
    const root_sid = tracer.spanAt(root_idx).?.span_id;

    const llm_idx = tracer.startSpan("llm.chat", GenAiSpanKind.LlmChat, root_sid, 1700000000050)?;
    tracer.setLlmUsage(llm_idx, "openai", "gpt-4.1-mini", 512, 128, 2400)?;
    tracer.endSpan(llm_idx, 1700000000450, true, "")?;

    const tool_idx = tracer.startSpan("tool.fetch_repo", GenAiSpanKind.ToolCall, root_sid, 1700000000460)?;
    tracer.setToolInfo(tool_idx, "github_fetch", "Authorization: Bearer super_secret_jwt_999 key=ghp_00112233445566778899")?;
    tracer.endSpan(tool_idx, 1700000000600, false, "401 unauthorized with sk-live-9988776655443322")?;

    tracer.endSpan(root_idx, 1700000000700, true, "")?;

    const otlp_json = tracer.exportOtlpJson(alloc)?;
    defer alloc.free(otlp_json);

    // 1. Must parse as 100% valid JSON using Zig std.json
    const parsed = std.json.parseFromSlice(std.json.Value, alloc, otlp_json, .{}) catch {
        expect(false).toBe(true);
        return;
    };
    defer parsed.deinit();
    expect(parsed.value == .object).toBe(true);
    expect(parsed.value.object.get("resourceSpans") != null).toBe(true);

    // 2. Verify OTel GenAI Semantic Convention attributes & resource metadata
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"service.name\",\"value\":{\"stringValue\":\"cap-agent-runtime\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"tenant.id\",\"value\":{\"stringValue\":\"tenant-42\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"gen_ai.system\",\"value\":{\"stringValue\":\"openai\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"gen_ai.request.model\",\"value\":{\"stringValue\":\"gpt-4.1-mini\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"gen_ai.usage.input_tokens\",\"value\":{\"intValue\":\"512\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"gen_ai.usage.output_tokens\",\"value\":{\"intValue\":\"128\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"gen_ai.usage.cost_micro_usd\",\"value\":{\"intValue\":\"2400\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"key\":\"gen_ai.tool.name\",\"value\":{\"stringValue\":\"github_fetch\"}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"status\":{\"code\":1}") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "\"status\":{\"code\":2,\"message\":\"401 unauthorized with [REDACTED:sk]\"}") != null).toBe(true);

    // 3. Verify secrets were redacted before serialization
    expect(std.mem.indexOf(u8, otlp_json, "super_secret_jwt_999") == null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "ghp_00112233445566778899") == null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "sk-live-9988776655443322") == null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "Bearer [REDACTED]") != null).toBe(true);
    expect(std.mem.indexOf(u8, otlp_json, "[REDACTED:ghp]") != null).toBe(true);
});

test("5. @cap/agent-trace — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` without explicit `deinit()`
        let auto_tracer = AgentTracer.init(alloc, "raii-auto-svc", "tenant-raii")?;
        const s0 = auto_tracer.startSpan("agent.auto", GenAiSpanKind.AgentRun, SpanId.zero(), 100)?;
        const s0_id = auto_tracer.spanAt(s0).?.span_id;
        const s1 = auto_tracer.startSpan("llm.auto", GenAiSpanKind.LlmChat, s0_id, 110)?;
        auto_tracer.setLlmUsage(s1, "anthropic", "claude-sonnet-4", 300, 90, 1500)?;
        auto_tracer.setToolInfo(s1, "search", "q=\"raii\"\nkey=AIzaSyRAII1234567890")?;
        auto_tracer.endSpan(s1, 250, true, "")?;
        auto_tracer.endSpan(s0, 300, true, "")?;

        const json_out = auto_tracer.exportOtlpJson(alloc)?;
        expect(std.mem.indexOf(u8, json_out, "[REDACTED:AIza]") != null).toBe(true);
        alloc.free(json_out);

        const redacted = auto_tracer.redactSecrets(alloc, "slack=xoxb-11112222-33334444")?;
        expect(std.mem.eql(u8, redacted, "slack=[REDACTED:xoxb]")).toBe(true);
        alloc.free(redacted);

        // 5b. Explicit `defer deinit()` + double-deinit idempotency
        let manual_tracer = AgentTracer.init(alloc, "raii-manual-svc", "tenant-manual")?;
        defer manual_tracer.deinit();

        const m0 = manual_tracer.startSpan("handoff.worker", GenAiSpanKind.Handoff, SpanId.zero(), 500)?;
        manual_tracer.endSpan(m0, 550, false, "timeout")?;

        const tp = manual_tracer.traceParentForSpan(m0, true)?;
        const tp_str = formatTraceParent(alloc, tp)?;
        alloc.free(tp_str);

        // 5c. Error paths leak zero bytes
        let bad_idx = false;
        * = manual_tracer.endSpan(999, 600, true, "unused") catch |e| {
            if (e == AgentTraceError.InvalidSpanIndex) {
                bad_idx = true;
            }
        };
        expect(bad_idx).toBe(true);

        let bad_tid = false;
        * = AgentTracer.initWithTraceId(alloc, "bad", "bad", TraceId.zero()) catch |e| {
            if (e == AgentTraceError.AllZeroId) {
                bad_tid = true;
            }
        };
        expect(bad_tid).toBe(true);

        // Manual double-deinit idempotency check
        manual_tracer.deinit();
        manual_tracer.deinit();
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
