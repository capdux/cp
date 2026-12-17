// End-to-end test suite for @cap/agent-sse
// (WHATWG SSE wire codec, typed Agent event JSON builders, multi-tenant Last-Event-ID replay bus,
//  and deterministic DebugAllocator zero-leak RAII verification)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    DEFAULT_MAX_EVENT_BYTES,
    DEFAULT_RING_CAPACITY,
    SseError,
    SseEvent,
    OwnedSseEvent,
    encodeSseFrame,
    encodeHeartbeatFrame,
    SseStreamDecoder,
    AgentEventKind,
    agentEventKindToString,
    agentEventKindFromString,
    escapeJsonString,
    buildSessionUpdatedJson,
    buildMessagePartDeltaJson,
    buildToolCallJson,
    buildToolResultJson,
    buildPermissionAskedJson,
    buildHarnessPhaseChangedJson,
    buildErrorOccurredJson,
    parseLastEventId,
    ReplayedEvent,
    ReplayBatch,
    TenantEventBus,
} from "@cap/agent-sse";

test("1. @cap/agent-sse — encodeSseFrame (multi-line, id, event, retry, heartbeat) + SseStreamDecoder (byte-by-byte, CRLF, comments, DoS guard)", () => {
    const alloc = std.heap.page_allocator;

    expect_eq(DEFAULT_MAX_EVENT_BYTES, (1024 * 1024) as usize);
    expect_eq(DEFAULT_RING_CAPACITY, 256 as usize);
    expect(std.mem.eql(u8, encodeHeartbeatFrame(), ": keepalive\n\n")).toBe(true);

    // 1a. Multi-line data + id + event + retry encoding
    const frame = encodeSseFrame(alloc, SseEvent {
        id: "42",
        event: "message.part.delta",
        data: "line1\nline2\r\nline3",
        retry_ms: 3000,
    })?;
    defer alloc.free(frame);

    const expected_frame = "id: 42\nevent: message.part.delta\nretry: 3000\ndata: line1\ndata: line2\ndata: line3\n\n";
    expect(std.mem.eql(u8, frame, expected_frame)).toBe(true);

    // 1b. Byte-by-byte incremental decoding of heartbeat + encoded frame
    let decoder = SseStreamDecoder.init(alloc);
    defer decoder.deinit();

    const hb = encodeHeartbeatFrame();
    let i: usize = 0;
    let total_decoded: usize = 0;
    while (i < hb.len) {
        total_decoded += decoder.feed(hb[i..i + 1])?;
        i += 1;
    }
    expect_eq(total_decoded, 0 as usize);
    expect_eq(decoder.pendingCount(), 0 as usize);

    i = 0;
    while (i < frame.len) {
        total_decoded += decoder.feed(frame[i..i + 1])?;
        i += 1;
    }
    expect_eq(total_decoded, 1 as usize);
    expect_eq(decoder.pendingCount(), 1 as usize);
    expect(std.mem.eql(u8, decoder.lastEventId(), "42")).toBe(true);
    expect_eq(decoder.retryMs(), 3000 as u64);

    const ev1_opt = decoder.nextEvent();
    expect(ev1_opt != null).toBe(true);
    let ev1 = ev1_opt.?;
    defer ev1.deinit(alloc);
    expect(std.mem.eql(u8, ev1.id, "42")).toBe(true);
    expect(std.mem.eql(u8, ev1.event, "message.part.delta")).toBe(true);
    expect(std.mem.eql(u8, ev1.data, "line1\nline2\nline3")).toBe(true);
    expect_eq(ev1.retry_ms, 3000 as u64);

    // 1c. Split CRLF across chunk boundaries + standalone CR + comments + default "message" event + persistent id
    const c1 = ": comment header\r";
    const c2 = "\nid: 99\r\ndata: hello\r";
    const c3 = "\ndata: world\r\r";
    expect_eq(decoder.feed(c1)?, 0 as usize);
    expect_eq(decoder.feed(c2)?, 0 as usize);
    expect_eq(decoder.feed(c3)?, 1 as usize);

    const ev2_opt = decoder.nextEvent();
    expect(ev2_opt != null).toBe(true);
    let ev2 = ev2_opt.?;
    defer ev2.deinit(alloc);
    expect(std.mem.eql(u8, ev2.id, "99")).toBe(true);
    expect(std.mem.eql(u8, ev2.event, "message")).toBe(true);
    expect(std.mem.eql(u8, ev2.data, "hello\nworld")).toBe(true);

    // NUL byte in id: must be ignored per WHATWG spec (retaining "99")
    expect_eq(decoder.feed("id: bad\x00id\ndata: ok\n\n")?, 1 as usize);
    let ev3 = decoder.nextEvent().?;
    defer ev3.deinit(alloc);
    expect(std.mem.eql(u8, ev3.id, "99")).toBe(true);
    expect(std.mem.eql(u8, ev3.data, "ok")).toBe(true);

    // 1d. Max-event-size DoS guard rejects oversized event and recovers cleanly
    let guarded = SseStreamDecoder.initWithLimit(alloc, 32)?;
    defer guarded.deinit();

    let hit_limit = false;
    let _res = guarded.feed("data: 0123456789012345678901234567890123456789\n\n") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "EventTooLarge")) {
            hit_limit = true;
        }
        0 as usize
    };
    expect(hit_limit).toBe(true);

    // Decoder remains usable for valid small frames after DoS rejection
    expect_eq(guarded.feed("data: small\n\n")?, 1 as usize);
    let ev4 = guarded.nextEvent().?;
    defer ev4.deinit(alloc);
    expect(std.mem.eql(u8, ev4.data, "small")).toBe(true);
});

test("2. @cap/agent-sse — Typed Agent event JSON payload builders & RFC 8259 escaping", () => {
    const alloc = std.heap.page_allocator;

    // 2a. AgentEventKind <-> string mapping
    expect(std.mem.eql(u8, agentEventKindToString(AgentEventKind.SessionUpdated), "session.updated")).toBe(true);
    expect(std.mem.eql(u8, agentEventKindToString(AgentEventKind.MessagePartDelta), "message.part.delta")).toBe(true);
    expect(std.mem.eql(u8, agentEventKindToString(AgentEventKind.ToolCall), "tool.call")).toBe(true);
    expect(std.mem.eql(u8, agentEventKindToString(AgentEventKind.ToolResult), "tool.result")).toBe(true);
    expect(std.mem.eql(u8, agentEventKindToString(AgentEventKind.PermissionAsked), "permission.asked")).toBe(true);
    expect(std.mem.eql(u8, agentEventKindToString(AgentEventKind.HarnessPhaseChanged), "harness.phase.changed")).toBe(true);
    expect(std.mem.eql(u8, agentEventKindToString(AgentEventKind.ErrorOccurred), "error.occurred")).toBe(true);

    expect(agentEventKindFromString("tool.call").? == AgentEventKind.ToolCall).toBe(true);
    expect(agentEventKindFromString("harness.phase.changed").? == AgentEventKind.HarnessPhaseChanged).toBe(true);
    expect(agentEventKindFromString("unknown.event") == null).toBe(true);

    // 2b. RFC 8259 escaping: quotes, backslash, control chars
    const esc = escapeJsonString(alloc, "a\"b\\c\nd\re\tf\x08g\x0ch\x01")?;
    defer alloc.free(esc);
    expect(std.mem.eql(u8, esc, "a\\\"b\\\\c\\nd\\re\\tf\\bg\\fh\\u0001")).toBe(true);

    // 2c. All 7 typed builders
    const j1 = buildSessionUpdatedJson(alloc, "s1", "running", "Fix \"SSE\" bug", 1700000000123)?;
    defer alloc.free(j1);
    expect(std.mem.eql(u8, j1, "{\"type\":\"session.updated\",\"sessionId\":\"s1\",\"status\":\"running\",\"title\":\"Fix \\\"SSE\\\" bug\",\"updatedAtMs\":1700000000123}")).toBe(true);

    const j2 = buildMessagePartDeltaJson(alloc, "s1", "m1", 2, "Hello\nWorld", false)?;
    defer alloc.free(j2);
    expect(std.mem.eql(u8, j2, "{\"type\":\"message.part.delta\",\"sessionId\":\"s1\",\"messageId\":\"m1\",\"partIndex\":2,\"delta\":\"Hello\\nWorld\",\"finished\":false}")).toBe(true);

    const j3 = buildToolCallJson(alloc, "s1", "tc_1", "read_file", "{\"path\":\"src/index.cp\"}")?;
    defer alloc.free(j3);
    expect(std.mem.eql(u8, j3, "{\"type\":\"tool.call\",\"sessionId\":\"s1\",\"callId\":\"tc_1\",\"toolName\":\"read_file\",\"args\":{\"path\":\"src/index.cp\"}}")).toBe(true);

    const j3_empty = buildToolCallJson(alloc, "s1", "tc_2", "pwd", "")?;
    defer alloc.free(j3_empty);
    expect(std.mem.eql(u8, j3_empty, "{\"type\":\"tool.call\",\"sessionId\":\"s1\",\"callId\":\"tc_2\",\"toolName\":\"pwd\",\"args\":{}}")).toBe(true);

    const j4 = buildToolResultJson(alloc, "s1", "tc_1", "read_file", true, "ok\t123", 15)?;
    defer alloc.free(j4);
    expect(std.mem.eql(u8, j4, "{\"type\":\"tool.result\",\"sessionId\":\"s1\",\"callId\":\"tc_1\",\"toolName\":\"read_file\",\"ok\":true,\"output\":\"ok\\t123\",\"durationMs\":15}")).toBe(true);

    const j5 = buildPermissionAskedJson(alloc, "s1", "perm_9", "bash", "/etc/hosts", "needs read")?;
    defer alloc.free(j5);
    expect(std.mem.eql(u8, j5, "{\"type\":\"permission.asked\",\"sessionId\":\"s1\",\"requestId\":\"perm_9\",\"toolName\":\"bash\",\"resource\":\"/etc/hosts\",\"reason\":\"needs read\"}")).toBe(true);

    const j6 = buildHarnessPhaseChangedJson(alloc, "s1", "planning", "executing", "step 1")?;
    defer alloc.free(j6);
    expect(std.mem.eql(u8, j6, "{\"type\":\"harness.phase.changed\",\"sessionId\":\"s1\",\"fromPhase\":\"planning\",\"toPhase\":\"executing\",\"detail\":\"step 1\"}")).toBe(true);

    const j7 = buildErrorOccurredJson(alloc, "s1", "E_RATE_LIMIT", "retry in 5s", true)?;
    defer alloc.free(j7);
    expect(std.mem.eql(u8, j7, "{\"type\":\"error.occurred\",\"sessionId\":\"s1\",\"code\":\"E_RATE_LIMIT\",\"message\":\"retry in 5s\",\"recoverable\":true}")).toBe(true);
});

test("3. @cap/agent-sse — TenantEventBus publish, Last-Event-ID reconnect replay & ring-buffer wraparound", () => {
    const alloc = std.heap.page_allocator;

    // Small ring capacity of 4 to thoroughly exercise wraparound
    let bus = TenantEventBus.initWithConfig(alloc, 4, 2000)?;
    defer bus.deinit();

    // Publish 6 events -> IDs 1..6; ring retains [3, 4, 5, 6]
    let seq: u64 = 1;
    while (seq <= 6) {
        const payload = buildMessagePartDeltaJson(alloc, "sess_a", "msg_1", seq as u32, "tok", seq == 6)?;
        defer alloc.free(payload);
        const assigned = bus.publishAgentEvent("tenant_alpha", "sess_a", AgentEventKind.MessagePartDelta, payload)?;
        expect_eq(assigned, seq);
        seq += 1;
    }

    expect_eq(bus.tenantCount(), 1 as usize);
    expect_eq(bus.tenantBufferedCount("tenant_alpha"), 4 as usize);
    expect_eq(bus.tenantLatestEventId("tenant_alpha"), 6 as u64);

    // Replay from Last-Event-ID = 0 -> gets all 4 retained events [3, 4, 5, 6] in strict order
    let all_batch = bus.replaySince(alloc, "tenant_alpha", "", 0)?;
    defer all_batch.deinit();
    expect_eq(all_batch.len(), 4 as usize);
    expect_eq(all_batch.items()[0].event_id, 3 as u64);
    expect_eq(all_batch.items()[1].event_id, 4 as u64);
    expect_eq(all_batch.items()[2].event_id, 5 as u64);
    expect_eq(all_batch.items()[3].event_id, 6 as u64);

    // Replay from Last-Event-ID header "4" -> gets [5, 6]
    let missed = bus.replaySinceHeader(alloc, "tenant_alpha", "", "4")?;
    defer missed.deinit();
    expect_eq(missed.len(), 2 as usize);
    expect_eq(missed.items()[0].event_id, 5 as u64);
    expect_eq(missed.items()[1].event_id, 6 as u64);

    // Feed pre-encoded SSE wire frames from ReplayBatch directly into SseStreamDecoder
    let decoder = SseStreamDecoder.init(alloc);
    defer decoder.deinit();
    expect_eq(decoder.feed(missed.items()[0].sse_frame)?, 1 as usize);
    expect_eq(decoder.feed(missed.items()[1].sse_frame)?, 1 as usize);

    let replayed_ev1 = decoder.nextEvent().?;
    defer replayed_ev1.deinit(alloc);
    expect(std.mem.eql(u8, replayed_ev1.id, "5")).toBe(true);
    expect(std.mem.eql(u8, replayed_ev1.event, "message.part.delta")).toBe(true);
    expect_eq(replayed_ev1.retry_ms, 2000 as u64);
    expect(std.mem.indexOf(u8, replayed_ev1.data, "\"partIndex\":5") != null).toBe(true);

    let replayed_ev2 = decoder.nextEvent().?;
    defer replayed_ev2.deinit(alloc);
    expect(std.mem.eql(u8, replayed_ev2.id, "6")).toBe(true);
    expect(std.mem.indexOf(u8, replayed_ev2.data, "\"finished\":true") != null).toBe(true);

    // Invalid Last-Event-ID header returns InvalidEventId
    let bad_id = false;
    let _parsed = parseLastEventId("not-a-number") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidEventId")) {
            bad_id = true;
        }
        0 as u64
    };
    expect(bad_id).toBe(true);
});

test("4. @cap/agent-sse — Strict cross-tenant isolation, session_id_filter & evictTenant", () => {
    const alloc = std.heap.page_allocator;
    let bus = TenantEventBus.init(alloc);
    defer bus.deinit();

    // Tenant A publishes to sess_1 and sess_2
    const a1 = bus.publish("tenant_a", "sess_1", "session.updated", "{\"tenant\":\"a\",\"s\":1}")?;
    const a2 = bus.publish("tenant_a", "sess_2", "tool.call", "{\"tenant\":\"a\",\"s\":2}")?;
    const a3 = bus.publish("tenant_a", "sess_1", "tool.result", "{\"tenant\":\"a\",\"s\":3}")?;
    expect_eq(a1, 1 as u64);
    expect_eq(a2, 2 as u64);
    expect_eq(a3, 3 as u64);

    // Tenant B has its own independent sequence counter starting at 1
    const b1 = bus.publish("tenant_b", "sess_1", "session.updated", "{\"tenant\":\"b\",\"secret\":true}")?;
    expect_eq(b1, 1 as u64);
    expect_eq(bus.tenantCount(), 2 as usize);

    // Tenant A replay with session_id_filter="sess_1" sees ONLY Tenant A's sess_1 events (IDs 1 and 3)
    let a_s1 = bus.replaySince(alloc, "tenant_a", "sess_1", 0)?;
    defer a_s1.deinit();
    expect_eq(a_s1.len(), 2 as usize);
    expect_eq(a_s1.items()[0].event_id, 1 as u64);
    expect_eq(a_s1.items()[1].event_id, 3 as u64);
    expect(std.mem.eql(u8, a_s1.items()[0].tenant_id, "tenant_a")).toBe(true);
    expect(std.mem.indexOf(u8, a_s1.items()[0].data_json, "secret") == null).toBe(true);

    // Tenant B sees ONLY Tenant B's event (ID 1)
    let b_all = bus.replaySince(alloc, "tenant_b", "", 0)?;
    defer b_all.deinit();
    expect_eq(b_all.len(), 1 as usize);
    expect(std.mem.eql(u8, b_all.items()[0].tenant_id, "tenant_b")).toBe(true);
    expect(std.mem.indexOf(u8, b_all.items()[0].data_json, "secret") != null).toBe(true);

    // Unknown tenant C receives 0 events (zero cross-tenant leakage)
    let c_all = bus.replaySince(alloc, "tenant_c", "", 0)?;
    defer c_all.deinit();
    expect_eq(c_all.len(), 0 as usize);

    // Evict Tenant B
    expect(bus.evictTenant("tenant_b")).toBe(true);
    expect(bus.evictTenant("tenant_b")).toBe(false);
    expect_eq(bus.tenantCount(), 1 as usize);
    expect_eq(bus.tenantBufferedCount("tenant_b"), 0 as usize);

    let b_after = bus.replaySince(alloc, "tenant_b", "", 0)?;
    defer b_after.deinit();
    expect_eq(b_after.len(), 0 as usize);

    // Tenant A remains completely unaffected
    expect_eq(bus.tenantBufferedCount("tenant_a"), 3 as usize);
});

test("5. @cap/agent-sse — Zero-leak DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    {
        const alloc: std.mem.Allocator = gpa.allocator();

        // Exercise TenantEventBus with wraparound + eviction + implicit ~init() at scope exit
        let bus = TenantEventBus.initWithConfig(alloc, 3, 1500)?;

        let k: u64 = 0;
        while (k < 10) {
            const j = buildToolResultJson(alloc, "s_raii", "c1", "exec", true, "line1\nline2", k * 10)?;
            defer alloc.free(j);
            const _id = bus.publishAgentEvent("t_live", "s_raii", AgentEventKind.ToolResult, j)?;
            k += 1;
        }
        const _evict_id = bus.publish("t_temp", "s_tmp", "error.occurred", "{\"err\":true}")?;
        expect(bus.evictTenant("t_temp")).toBe(true);

        // ReplayBatch relies on automatic ~init() at scope exit
        let batch = bus.replaySince(alloc, "t_live", "s_raii", 7)?;
        expect_eq(batch.len(), 3 as usize);

        // SseStreamDecoder parses all replayed frames, leaving one queued event to test ~init() queue cleanup
        let decoder = SseStreamDecoder.init(alloc);
        let idx: usize = 0;
        while (idx < batch.len()) {
            const _n = decoder.feed(batch.items()[idx].sse_frame)?;
            idx += 1;
        }
        expect_eq(decoder.pendingCount(), 3 as usize);

        // Pop 1 event manually and leave 2 events for deterministic ~init() cleanup
        let first = decoder.nextEvent().?;
        first.deinit(alloc);
        expect_eq(decoder.pendingCount(), 2 as usize);

        // Verify explicit deinit() is idempotent when followed by automatic ~init() at scope exit
        decoder.deinit();
        batch.deinit();
        bus.deinit();
    }
    expect(gpa.deinit() == .ok).toBe(true);
});
