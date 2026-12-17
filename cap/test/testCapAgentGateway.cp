// End-to-end test suite for @cap/agent-gateway
// Covers:
//   1. Channel UTF-8-safe chunking across Slack/Discord/Telegram/WebChat limits (CJK + emoji boundaries)
//   2. Constant-time HMAC-SHA256 & Slack v0= webhook signature verification + replay-window rejection
//   3. Multi-tenant sticky routing, idempotency deduplication, token-bucket rate limiting & max_sessions isolation
//   4. Zstd-compressed offline dead-letter queue round-trip & compression ratio verification
//   5. Zero-leak std.heap.DebugAllocator(.{}) RAII (~init() / deinit()) verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SLACK_MAX_BYTES,
    DISCORD_MAX_BYTES,
    TELEGRAM_MAX_BYTES,
    WEBCHAT_MAX_BYTES,
    GatewayError,
    ChannelKind,
    InboundEnvelope,
    OutboundEnvelope,
    RouteDecision,
    TenantMetrics,
    GatewayRouter,
    DeadLetterQueue,
    splitForChannel,
    freeChunks,
    freeEnvelopes,
    computeHmacSha256Hex,
    verifyWebhookHmacSha256,
    computeSlackSignatureV0,
    verifySlackSignature,
} from "@cap/agent-gateway";

fn buildRepeatedPattern(alloc: std.mem.Allocator, unit: []const u8, reps: usize): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    let i: usize = 0;
    while (i < reps) {
        buf.appendSlice(alloc, unit) catch return GatewayError.OutOfMemory;
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return GatewayError.OutOfMemory;
}

fn concatChunks(alloc: std.mem.Allocator, chunks: [][]u8): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < chunks.len) {
        out.appendSlice(alloc, chunks[i]) catch return GatewayError.OutOfMemory;
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return GatewayError.OutOfMemory;
}

test("1. @cap/agent-gateway — Channel UTF-8-safe chunking across Slack/Discord/Telegram/WebChat (CJK & emoji boundaries)", () => {
    const alloc = std.heap.page_allocator;

    expect_eq(ChannelKind.Slack.maxMessageBytes(), SLACK_MAX_BYTES);
    expect_eq(ChannelKind.Discord.maxMessageBytes(), DISCORD_MAX_BYTES);
    expect_eq(ChannelKind.Telegram.maxMessageBytes(), TELEGRAM_MAX_BYTES);
    expect_eq(ChannelKind.WebChat.maxMessageBytes(), WEBCHAT_MAX_BYTES);

    // Build a 10,000+ byte UTF-8 payload mixing ASCII, 3-byte CJK ("你好世界" = 12B),
    // and 4-byte emoji ("🚀🤖" = 8B) so every 2000B / 4000B / 4096B boundary lands mid-sequence.
    // Unit length: 3 + 12 + 8 + 1 = 24 bytes; 430 reps = 10,320 bytes.
    const unit = "AI:你好世界🚀🤖\n";
    const big_text = buildRepeatedPattern(alloc, unit, 430)?;
    defer alloc.free(big_text);
    expect(std.unicode.utf8ValidateSlice(big_text)).toBe(true);

    // Discord (2000B limit): 10320B -> at least 6 chunks, all <= 2000B, all valid UTF-8
    const discord_chunks = splitForChannel(alloc, .Discord, big_text)?;
    defer freeChunks(alloc, discord_chunks);
    expect(discord_chunks.len >= 6).toBe(true);
    let di: usize = 0;
    while (di < discord_chunks.len) {
        expect(discord_chunks[di].len > 0).toBe(true);
        expect(discord_chunks[di].len <= DISCORD_MAX_BYTES).toBe(true);
        expect(std.unicode.utf8ValidateSlice(discord_chunks[di])).toBe(true);
        di += 1;
    }
    const discord_rejoined = concatChunks(alloc, discord_chunks)?;
    defer alloc.free(discord_rejoined);
    expect(std.mem.eql(u8, discord_rejoined, big_text)).toBe(true);

    // Slack (4000B limit): 10320B -> 3 chunks, all <= 4000B, all valid UTF-8
    const slack_chunks = splitForChannel(alloc, .Slack, big_text)?;
    defer freeChunks(alloc, slack_chunks);
    expect_eq(slack_chunks.len, 3 as usize);
    let si: usize = 0;
    while (si < slack_chunks.len) {
        expect(slack_chunks[si].len <= SLACK_MAX_BYTES).toBe(true);
        expect(std.unicode.utf8ValidateSlice(slack_chunks[si])).toBe(true);
        si += 1;
    }
    const slack_rejoined = concatChunks(alloc, slack_chunks)?;
    defer alloc.free(slack_rejoined);
    expect(std.mem.eql(u8, slack_rejoined, big_text)).toBe(true);

    // Telegram (4096B limit): 10320B -> 3 chunks, all <= 4096B, all valid UTF-8
    const tg_chunks = splitForChannel(alloc, .Telegram, big_text)?;
    defer freeChunks(alloc, tg_chunks);
    expect_eq(tg_chunks.len, 3 as usize);
    let ti: usize = 0;
    while (ti < tg_chunks.len) {
        expect(tg_chunks[ti].len <= TELEGRAM_MAX_BYTES).toBe(true);
        expect(std.unicode.utf8ValidateSlice(tg_chunks[ti])).toBe(true);
        ti += 1;
    }
    const tg_rejoined = concatChunks(alloc, tg_chunks)?;
    defer alloc.free(tg_rejoined);
    expect(std.mem.eql(u8, tg_rejoined, big_text)).toBe(true);

    // WebChat (16384B limit): 10320B fits in 1 single chunk
    const wc_chunks = splitForChannel(alloc, .WebChat, big_text)?;
    defer freeChunks(alloc, wc_chunks);
    expect_eq(wc_chunks.len, 1 as usize);
    expect(std.mem.eql(u8, wc_chunks[0], big_text)).toBe(true);
});

test("2. @cap/agent-gateway — Constant-time HMAC-SHA256 & Slack v0= signature verification + replay window", () => {
    const secret = "whsec_capdux_prod_9f8e7d6c5b4a";
    const payload = "{\"event\":\"message\",\"tenant\":\"acme\",\"text\":\"deploy\"}";

    // Generic webhook HMAC-SHA256 verification
    const sig_hex = computeHmacSha256Hex(secret, payload);
    expect(verifyWebhookHmacSha256(secret, payload, sig_hex[0..])).toBe(true);

    // Uppercase hex must also pass
    let upper_hex: [64]u8 = sig_hex;
    let i: usize = 0;
    while (i < 64) {
        if (upper_hex[i] >= 'a' && upper_hex[i] <= 'f') {
            upper_hex[i] = upper_hex[i] - 'a' + 'A';
        }
        i += 1;
    }
    expect(verifyWebhookHmacSha256(secret, payload, upper_hex[0..])).toBe(true);

    // Tampered payload, wrong secret, flipped digest bit, or wrong length must fail
    expect(verifyWebhookHmacSha256(secret, "{\"event\":\"tampered\"}", sig_hex[0..])).toBe(false);
    expect(verifyWebhookHmacSha256("wrong_secret", payload, sig_hex[0..])).toBe(false);
    let flipped: [64]u8 = sig_hex;
    flipped[63] = if (flipped[63] == '0') '1' else '0';
    expect(verifyWebhookHmacSha256(secret, payload, flipped[0..])).toBe(false);
    expect(verifyWebhookHmacSha256(secret, payload, "deadbeef")).toBe(false);

    // Slack v0=<hex> verification with replay-window check (300s skew)
    const slack_secret = "8f742231b10e8888abcd99yyyzzz85a5";
    const ts_str = "1700000500";
    const slack_body = "token=xyzz0WbapA4vBCDEFasx0q6G&team_id=T1DC2JH3J&text=hello";
    const slack_sig = computeSlackSignatureV0(slack_secret, ts_str, slack_body);

    // Valid within replay window (now = ts + 120s <= 300s)
    verifySlackSignature(slack_secret, ts_str, slack_body, slack_sig[0..], 1700000620, 300)?;

    // Stale replay outside window (now = ts + 301s > 300s) -> ReplayWindowExceeded
    let replay_rejected = false;
    verifySlackSignature(slack_secret, ts_str, slack_body, slack_sig[0..], 1700000801, 300) catch |e| {
        if (e == GatewayError.ReplayWindowExceeded) {
            replay_rejected = true;
        }
    };
    expect(replay_rejected).toBe(true);

    // Future-skewed timestamp outside window (now = ts - 305s) -> ReplayWindowExceeded
    let future_rejected = false;
    verifySlackSignature(slack_secret, ts_str, slack_body, slack_sig[0..], 1700000195, 300) catch |e| {
        if (e == GatewayError.ReplayWindowExceeded) {
            future_rejected = true;
        }
    };
    expect(future_rejected).toBe(true);

    // Invalid Slack signature -> InvalidSignature
    let bad_sig = slack_sig;
    bad_sig[10] = if (bad_sig[10] == 'a') 'b' else 'a';
    let sig_rejected = false;
    verifySlackSignature(slack_secret, ts_str, slack_body, bad_sig[0..], 1700000510, 300) catch |e| {
        if (e == GatewayError.InvalidSignature) {
            sig_rejected = true;
        }
    };
    expect(sig_rejected).toBe(true);
});

test("3. @cap/agent-gateway — Multi-tenant sticky routing, idempotency dedup, token-bucket rate limit & max_sessions", () => {
    const alloc = std.heap.page_allocator;
    let router = GatewayRouter.init(alloc);
    defer router.deinit();

    // Tenant A: 2 req/sec, burst 3, max 2 concurrent sticky sessions
    router.registerTenant("tenant_a", 2, 3, 2)?;
    // Tenant B: 10 req/sec, burst 5, max 4 concurrent sticky sessions (isolated from A)
    router.registerTenant("tenant_b", 10, 5, 4)?;
    expect_eq(router.tenantCount(), 2 as usize);

    // 1. First event on (tenant_a, Slack, thread-1) creates sticky session slot
    const d1 = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_a",
        channel: .Slack,
        channel_user_id: "U1",
        thread_id: "thread-1",
        message_id: "m1",
        text: "hello",
        timestamp_ms: 10_000,
        idempotency_key: "idem-1",
    }, 10_000)?;
    expect(d1.is_new_session).toBe(true);
    expect_eq(d1.remaining_tokens, 2 as u64);

    // 2. Duplicate idempotency_key is rejected without consuming session slots
    let dup_err = false;
    * = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_a",
        channel: .Slack,
        channel_user_id: "U1",
        thread_id: "thread-1",
        message_id: "m1-retry",
        text: "hello",
        timestamp_ms: 10_050,
        idempotency_key: "idem-1",
    }, 10_050) catch |e| {
        if (e == GatewayError.DuplicateEvent) {
            dup_err = true;
        }
    };
    expect(dup_err).toBe(true);

    // 3. Follow-up on same (tenant_a, Slack, thread-1) with new key routes to SAME sticky actor_slot_id
    const d2 = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_a",
        channel: .Slack,
        channel_user_id: "U1",
        thread_id: "thread-1",
        message_id: "m2",
        text: "follow up",
        timestamp_ms: 10_100,
        idempotency_key: "idem-2",
    }, 10_100)?;
    expect(d2.is_new_session).toBe(false);
    expect_eq(d2.actor_slot_id, d1.actor_slot_id);
    expect_eq(d2.remaining_tokens, 1 as u64);

    // 4. New thread on tenant_a allocates 2nd sticky session (fills burst=3 -> 0 tokens left)
    const d3 = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_a",
        channel: .Discord,
        channel_user_id: "D9",
        thread_id: "thread-2",
        message_id: "m3",
        text: "second thread",
        timestamp_ms: 10_150,
        idempotency_key: "idem-3",
    }, 10_150)?;
    expect(d3.is_new_session).toBe(true);
    expect(d3.actor_slot_id != d1.actor_slot_id).toBe(true);
    expect_eq(d3.remaining_tokens, 0 as u64);

    // 5. Immediate 4th event on tenant_a is RateLimited
    let rl_err = false;
    * = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_a",
        channel: .Slack,
        channel_user_id: "U1",
        thread_id: "thread-1",
        message_id: "m4",
        text: "too fast",
        timestamp_ms: 10_160,
        idempotency_key: "idem-4",
    }, 10_160) catch |e| {
        if (e == GatewayError.RateLimited) {
            rl_err = true;
        }
    };
    expect(rl_err).toBe(true);

    // 6. Meanwhile tenant_b is completely unaffected by tenant_a's rate limit!
    const db1 = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_b",
        channel: .Slack,
        channel_user_id: "UB1",
        thread_id: "thread-1",
        message_id: "mb1",
        text: "tenant b isolated",
        timestamp_ms: 10_160,
        idempotency_key: "idem-1", // same key in different tenant is allowed!
    }, 10_160)?;
    expect(db1.is_new_session).toBe(true);
    expect(db1.actor_slot_id != d1.actor_slot_id).toBe(true);

    // 7. Advance time by 1000ms -> tenant_a refills 2 tokens; try opening 3rd session -> SessionLimitReached
    let sess_limit_err = false;
    * = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_a",
        channel: .Telegram,
        channel_user_id: "TG7",
        thread_id: "thread-3",
        message_id: "m5",
        text: "third session",
        timestamp_ms: 11_160,
        idempotency_key: "idem-5",
    }, 11_160) catch |e| {
        if (e == GatewayError.SessionLimitReached) {
            sess_limit_err = true;
        }
    };
    expect(sess_limit_err).toBe(true);

    // Release thread-2 on tenant_a and retry thread-3 -> succeeds
    expect(router.releaseSession("tenant_a", .Discord, "thread-2")).toBe(true);
    const d4 = router.routeInbound(InboundEnvelope {
        tenant_id: "tenant_a",
        channel: .Telegram,
        channel_user_id: "TG7",
        thread_id: "thread-3",
        message_id: "m5",
        text: "third session now fits",
        timestamp_ms: 11_170,
        idempotency_key: "idem-5",
    }, 11_170)?;
    expect(d4.is_new_session).toBe(true);

    // Verify per-tenant metrics
    const ma = router.getTenantMetrics("tenant_a")?;
    expect_eq(ma.routed_count, 4 as u64);
    expect_eq(ma.rate_limited_count, 1 as u64);
    expect_eq(ma.duplicate_count, 1 as u64);
    expect_eq(ma.session_rejected_count, 1 as u64);
    expect_eq(ma.active_sessions, 2 as usize);
});

test("4. @cap/agent-gateway — Zstd-compressed offline DeadLetterQueue round-trip & compression ratio", () => {
    const alloc = std.heap.page_allocator;
    let dlq = DeadLetterQueue.init(alloc);
    defer dlq.deinit();

    // Realistic structured agent response payload (~2.4 KB each)
    const unit = "{\"step\":\"tool_result\",\"tool\":\"deploy_service\",\"status\":\"ok\",\"region\":\"us-east-1\",\"msg\":\"Deployment healthy and traffic shifted\"}\n";
    const rich_text = buildRepeatedPattern(alloc, unit, 18)?;
    defer alloc.free(rich_text);

    // Enqueue 4 offline envelopes for tenant_alpha and 2 for tenant_beta
    let i: u32 = 0;
    while (i < 4) {
        dlq.enqueue(OutboundEnvelope {
            tenant_id: "tenant_alpha",
            channel: .Slack,
            thread_id: "th-alpha-01",
            reply_to_id: "msg-alpha",
            text: rich_text,
            chunks_total: 4,
            chunk_index: i,
        })?;
        i += 1;
    }

    dlq.enqueue(OutboundEnvelope {
        tenant_id: "tenant_beta",
        channel: .Telegram,
        thread_id: "th-beta-99",
        reply_to_id: "msg-beta-1",
        text: rich_text,
        chunks_total: 2,
        chunk_index: 0,
    })?;
    dlq.enqueue(OutboundEnvelope {
        tenant_id: "tenant_beta",
        channel: .Discord,
        thread_id: "th-beta-99",
        reply_to_id: "msg-beta-2",
        text: "Final summary: 部署完成 🚀",
        chunks_total: 2,
        chunk_index: 1,
    })?;

    expect_eq(dlq.count(), 6 as usize);
    expect_eq(dlq.countForTenant("tenant_alpha"), 4 as usize);
    expect_eq(dlq.countForTenant("tenant_beta"), 2 as usize);

    const raw_bytes = dlq.totalRawBytes();
    const comp_bytes = dlq.totalCompressedBytes();
    expect(raw_bytes > 10_000).toBe(true);
    expect(comp_bytes > 0).toBe(true);
    // Zstd level 3 must achieve strong compression (> 5x on structured agent responses)
    expect(comp_bytes * 5 < raw_bytes).toBe(true);
    std.debug.print(
        "[DLQ Zstd] raw={}B compressed={}B ratio={d:.2}x\n",
        .{ raw_bytes, comp_bytes, (raw_bytes as f64) / (comp_bytes as f64) },
    );

    // Drain tenant_alpha in FIFO order; tenant_beta must remain intact
    const alpha_drained = dlq.drainTenant(alloc, "tenant_alpha")?;
    defer freeEnvelopes(alloc, alpha_drained);
    expect_eq(alpha_drained.len, 4 as usize);
    let ai: u32 = 0;
    while (ai < 4) {
        expect(std.mem.eql(u8, alpha_drained[ai].tenant_id, "tenant_alpha")).toBe(true);
        expect(alpha_drained[ai].channel == .Slack).toBe(true);
        expect(std.mem.eql(u8, alpha_drained[ai].thread_id, "th-alpha-01")).toBe(true);
        expect(std.mem.eql(u8, alpha_drained[ai].reply_to_id, "msg-alpha")).toBe(true);
        expect(std.mem.eql(u8, alpha_drained[ai].text, rich_text)).toBe(true);
        expect_eq(alpha_drained[ai].chunks_total, 4 as u32);
        expect_eq(alpha_drained[ai].chunk_index, ai);
        ai += 1;
    }

    expect_eq(dlq.count(), 2 as usize);
    expect_eq(dlq.countForTenant("tenant_alpha"), 0 as usize);
    expect_eq(dlq.countForTenant("tenant_beta"), 2 as usize);

    // Drain tenant_beta and verify queue becomes completely empty (0 raw / 0 compressed bytes)
    const beta_drained = dlq.drainTenant(alloc, "tenant_beta")?;
    defer freeEnvelopes(alloc, beta_drained);
    expect_eq(beta_drained.len, 2 as usize);
    expect(beta_drained[0].channel == .Telegram).toBe(true);
    expect(beta_drained[1].channel == .Discord).toBe(true);
    expect(std.mem.eql(u8, beta_drained[1].text, "Final summary: 部署完成 🚀")).toBe(true);

    expect_eq(dlq.count(), 0 as usize);
    expect_eq(dlq.totalRawBytes(), 0 as usize);
    expect_eq(dlq.totalCompressedBytes(), 0 as usize);
});

test("5. @cap/agent-gateway — Zero-leak std.heap.DebugAllocator(.{}) RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` on GatewayRouter without explicit deinit()
        let auto_router = GatewayRouter.init(alloc);
        auto_router.registerTenant("raii_t1", 5, 10, 4)?;
        * = auto_router.routeInbound(InboundEnvelope {
            tenant_id: "raii_t1",
            channel: .WebChat,
            channel_user_id: "u1",
            thread_id: "th-1",
            message_id: "m1",
            text: "ping",
            timestamp_ms: 1000,
            idempotency_key: "k1",
        }, 1000)?;
        * = auto_router.routeInbound(InboundEnvelope {
            tenant_id: "raii_t1",
            channel: .Cli,
            channel_user_id: "u2",
            thread_id: "th-2",
            message_id: "m2",
            text: "pong",
            timestamp_ms: 1001,
            idempotency_key: "k2",
        }, 1001)?;
        expect(auto_router.releaseSession("raii_t1", .Cli, "th-2")).toBe(true);

        // 5b. Explicit defer deinit() + automatic ~init() idempotency on DeadLetterQueue
        let dlq = DeadLetterQueue.initWithLevel(alloc, 3);
        defer dlq.deinit();
        dlq.enqueue(OutboundEnvelope {
            tenant_id: "raii_t1",
            channel: .Webhook,
            thread_id: "th-1",
            reply_to_id: "m1",
            text: "Offline payload for RAII verification — 你好 🌍",
            chunks_total: 1,
            chunk_index: 0,
        })?;
        const drained = dlq.drainTenant(alloc, "raii_t1")?;
        freeEnvelopes(alloc, drained);

        // Enqueue one more left un-drained so ~init()/deinit() must free remaining compressed entries
        dlq.enqueue(OutboundEnvelope {
            tenant_id: "raii_t1",
            channel: .Slack,
            thread_id: "th-leftover",
            reply_to_id: "m-leftover",
            text: "Leftover entry freed deterministically on scope exit",
            chunks_total: 1,
            chunk_index: 0,
        })?;

        // 5c. splitForChannel + freeChunks under DebugAllocator
        const chunks = splitForChannel(alloc, .Discord, "short UTF-8 测试 🚀")?;
        freeChunks(alloc, chunks);

        // 5d. Error paths must leak zero bytes
        let empty_tid_err = false;
        auto_router.registerTenant("", 1, 1, 1) catch |e| {
            if (e == GatewayError.EmptyTenantId) empty_tid_err = true;
        };
        expect(empty_tid_err).toBe(true);

        let missing_tid_err = false;
        * = auto_router.routeInbound(InboundEnvelope {
            tenant_id: "unknown_tenant",
            channel: .Slack,
            thread_id: "x",
            idempotency_key: "kx",
        }, 2000) catch |e| {
            if (e == GatewayError.TenantNotFound) missing_tid_err = true;
        };
        expect(missing_tid_err).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
