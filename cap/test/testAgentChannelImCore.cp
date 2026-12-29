// Standalone end-to-end test suite for @agent/channel IM Core (Track 4):
//   - packages/@agent/channel/src/im/signature.cp
//   - packages/@agent/channel/src/im/rateLimiter.cp
//   - packages/@agent/channel/src/im/liveBridge.cp
// Runs with `std.heap.DebugAllocator(.{})` strict 0-leak check and 0 Strict-RAII violations.

const std = @import("std");
import { OwnedStr } from "cap:col";
import {
    ImPlatform,
    ImRateQuota,
    constantTimeEql,
    constantTimeEqlHexIgnoreCase,
    isWithinReplayWindow,
    isWithinReplayWindowMs,
    sha256Hex,
    sha1Hex,
    hmacSha256Hex,
    hmacSha256Base64,
    urlEncodeComponent,
    urlDecodeComponent,
    verifyHmacSha256Hex,
    verifyHmacSha256Base64,
    verifySlackSignature,
    computeDingTalkSignBase64,
    verifyDingTalkSignature,
    buildDingTalkSignedQuery,
    verifyFeishuEventSignature,
    verifyWeComSignature,
    verifyTelegramSecretToken,
    computeWebhookSecretSha256,
    verifyWebhookSecretConstTime,
} from "../../packages/@agent/channel/src/im/signature.cp";
import {
    ImRateLimiter,
    ImRateLimiterConfig,
    RateLimitDecision,
    CircuitState,
    ThrottleReason,
    parseRetryAfterHeaderMs,
    formatScopeKey,
    DEFAULT_TENANT_ID,
} from "../../packages/@agent/channel/src/im/rateLimiter.cp";
import {
    ImInboundEvent,
    ImOutboundRequest,
    ImTransportResponse,
    ImLiveBridgeConfig,
    ImLiveBridge,
    ImStreamSessionConfig,
    InboundAcceptVerdict,
    OutboundDispatchStatus,
    StreamChunkOutcome,
} from "../../packages/@agent/channel/src/im/liveBridge.cp";

// ============================================================================
// Assertion Helpers
// ============================================================================

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        @panic("testAgentChannelImCore assertion failed");
    }
}

fn assertEqU64(actual: u64, expected: u64, msg: string) {
    if (actual != expected) {
        std.debug.print("ASSERT EQ U64 FAILED ({s}): actual={d} expected={d}\n", .{ msg, actual, expected });
        @panic("testAgentChannelImCore u64 mismatch");
    }
}

fn assertEqI64(actual: i64, expected: i64, msg: string) {
    if (actual != expected) {
        std.debug.print("ASSERT EQ I64 FAILED ({s}): actual={d} expected={d}\n", .{ msg, actual, expected });
        @panic("testAgentChannelImCore i64 mismatch");
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8, msg: string) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT EQ STR FAILED ({s}): actual='{s}' expected='{s}'\n", .{ msg, actual, expected });
        @panic("testAgentChannelImCore str mismatch");
    }
}

// ============================================================================
// Deterministic Zero-FFI Mock Transports for ImLiveBridge Tests
// ============================================================================

let g_mock_calls: u32 = 0;
let g_mock_card_patch_calls: u32 = 0;
let g_mock_non_patch_calls: u32 = 0;
let g_mock_seen_card_mid: bool = false;
let g_mock_seen_done_true: bool = false;
let g_mock_force_ok: bool = false;

fn resetMockCounters() {
    g_mock_calls = 0;
    g_mock_card_patch_calls = 0;
    g_mock_non_patch_calls = 0;
    g_mock_seen_card_mid = false;
    g_mock_seen_done_true = false;
    g_mock_force_ok = false;
}

/// Tag routing:
/// - 1: Always 200 OK (captures card patch flags & assigns `om_card_999` on initial post)
/// - 2: Attempt 1 -> 429 (Retry-After 600ms), Attempt 2 -> 503, Attempt 3+ -> 200 OK
/// - 3: Always 503 unless `g_mock_force_ok` is toggled true (for DLQ replay test)
/// - 4: Always 400 Bad Request (permanent failure, must not retry)
fn mockTransport(tag: usize, req: ImOutboundRequest, alloc: std.mem.Allocator): ImTransportResponse {
    g_mock_calls += 1;
    if (req.is_card_patch) {
        g_mock_card_patch_calls += 1;
        if (std.mem.eql(u8, req.message_id, "om_card_999")) {
            g_mock_seen_card_mid = true;
        }
    } else {
        g_mock_non_patch_calls += 1;
    }
    if (std.mem.indexOf(u8, req.body_json, "\"done\":true") != null) {
        g_mock_seen_done_true = true;
    }

    if (tag == 1) {
        const mid: string = if (!req.is_card_patch) "om_card_999" else req.message_id;
        return ImTransportResponse.initOk(alloc, 200, "{\"ok\":true}", mid) catch unreachable;
    }
    if (tag == 2) {
        if (g_mock_calls == 1) {
            return ImTransportResponse.initError(alloc, 429, "rate_limited", 600) catch unreachable;
        }
        if (g_mock_calls == 2) {
            return ImTransportResponse.initError(alloc, 503, "service_unavailable", 0) catch unreachable;
        }
        return ImTransportResponse.initOk(alloc, 200, "{\"delivered\":true}", "msg_retry_ok") catch unreachable;
    }
    if (tag == 3) {
        if (g_mock_force_ok) {
            return ImTransportResponse.initOk(alloc, 200, "{\"replayed\":true}", "msg_dlq_ok") catch unreachable;
        }
        return ImTransportResponse.initError(alloc, 503, "upstream_down", 0) catch unreachable;
    }
    return ImTransportResponse.initError(alloc, 400, "invalid_payload", 0) catch unreachable;
}

// ============================================================================
// Suite 1: Cryptographic Primitives, Replay Window & Platform Metadata
// ============================================================================

fn testSignatureSuite(alloc: std.mem.Allocator)! {
    // 1. Constant-time comparison
    assertTrue(constantTimeEql("secret-token-123", "secret-token-123"), "ct equal");
    assertTrue(!constantTimeEql("secret-token-123", "secret-token-124"), "ct diff last byte");
    assertTrue(!constantTimeEql("short", "longer"), "ct diff len");
    assertTrue(constantTimeEql("", ""), "ct empty");
    assertTrue(constantTimeEqlHexIgnoreCase("aBcD0123", "abcd0123"), "ct hex ignore case");
    assertTrue(!constantTimeEqlHexIgnoreCase("zzzz", "zzzz"), "ct hex reject non-hex");

    // 2. SHA-256 & SHA-1 NIST / FIPS 180-4 test vectors
    let empty_sha256 = sha256Hex(alloc, "")?;
    assertEqStr(empty_sha256.asSlice(), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "sha256 empty");
    let abc_sha256 = sha256Hex(alloc, "abc")?;
    assertEqStr(abc_sha256.asSlice(), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256 abc");
    let abc_sha1 = sha1Hex(alloc, "abc")?;
    assertEqStr(abc_sha1.asSlice(), "a9993e364706816aba3e25717850c26c9cd0d89d", "sha1 abc");

    // 3. HMAC-SHA256 Hex & Base64 (RFC 4231 Test Case 2)
    let mac_hex = hmacSha256Hex(alloc, "Jefe", "what do ya want for nothing?")?;
    assertEqStr(mac_hex.asSlice(), "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", "hmac-sha256 rfc4231");
    assertTrue(verifyHmacSha256Hex("Jefe", "what do ya want for nothing?", mac_hex.asSlice()), "verify hmac hex");
    assertTrue(!verifyHmacSha256Hex("Wrong", "what do ya want for nothing?", mac_hex.asSlice()), "reject wrong hmac key");

    let mac_b64 = hmacSha256Base64(alloc, "Jefe", "what do ya want for nothing?")?;
    assertEqU64(mac_b64.length() as u64, 44, "hmac base64 len");
    assertEqStr(mac_b64.asSlice(), "W9zBRr9gdU5qBCQmCJV1x1oAPwidJzmDnexYuWTsOEM=", "hmac-sha256 base64 rfc4231");
    assertTrue(verifyHmacSha256Base64("Jefe", "what do ya want for nothing?", mac_b64.asSlice()), "verify hmac b64");

    // 4. URL percent-encoding for DingTalk signed webhooks
    let enc = urlEncodeComponent(alloc, "a+b/c=d e~_.-123")?;
    assertEqStr(enc.asSlice(), "a%2Bb%2Fc%3Dd%20e~_.-123", "url encode component");
    let dec_str = urlDecodeComponent(alloc, enc.asSlice())?;
    assertEqStr(dec_str.asSlice(), "a+b/c=d e~_.-123", "url decode roundtrip");

    // 5. Replay window checks (sec & ms)
    assertTrue(isWithinReplayWindow(1_700_000_000, 1_700_000_250, 300), "replay sec valid past");
    assertTrue(isWithinReplayWindow(1_700_000_250, 1_700_000_000, 300), "replay sec valid future");
    assertTrue(!isWithinReplayWindow(1_700_000_000, 1_700_000_301, 300), "replay sec expired");
    assertTrue(!isWithinReplayWindow(1_700_000_000, 1_700_000_000, -1), "replay negative skew rejected");
    assertTrue(isWithinReplayWindowMs(1_700_000_000_000, 1_700_000_299_999, 300_000), "replay ms valid");
    assertTrue(!isWithinReplayWindowMs(1_700_000_000_000, 1_700_000_300_001, 300_000), "replay ms expired");

    // 6. All 6 Platform Signature Verifiers
    // Slack v0=...
    let slack_mac = hmacSha256Hex(alloc, "slack-secret", "v0:1700000100:{\"type\":\"event\"}")?;
    let slack_sig = OwnedStr.init(alloc);
    slack_sig.appendSlice("v0=") catch unreachable;
    slack_sig.appendSlice(slack_mac.asSlice()) catch unreachable;
    assertTrue(verifySlackSignature("slack-secret", 1_700_000_100, 1_700_000_120, "{\"type\":\"event\"}", slack_sig.asSlice(), 300), "slack valid");
    assertTrue(!verifySlackSignature("slack-secret", 1_700_000_100, 1_700_000_999, "{\"type\":\"event\"}", slack_sig.asSlice(), 300), "slack replay rejected");

    // DingTalk Base64 + Signed Query
    let dt_sign = computeDingTalkSignBase64(alloc, "SEC_ding_secret", 1_700_000_000_000)?;
    assertTrue(verifyDingTalkSignature("SEC_ding_secret", 1_700_000_000_000, 1_700_000_010_000, dt_sign.asSlice(), 60_000), "dingtalk valid");
    let dt_query = buildDingTalkSignedQuery(alloc, "SEC_ding_secret", 1_700_000_000_000)?;
    assertTrue(std.mem.indexOf(u8, dt_query.asSlice(), "timestamp=1700000000000&sign=") != null, "dingtalk signed query");

    // Feishu SHA-256(ts + nonce + encrypt_key + body)
    let fs_sig = sha256Hex(alloc, "1700000100nonce99fs-enc-key{\"evt\":1}")?;
    assertTrue(verifyFeishuEventSignature("fs-enc-key", "1700000100", "nonce99", "{\"evt\":1}", fs_sig.asSlice()), "feishu valid");
    assertTrue(!verifyFeishuEventSignature("fs-enc-key", "1700000100", "nonce99", "{\"evt\":2}", fs_sig.asSlice()), "feishu tampered rejected");

    // WeCom sorted SHA-1 (3-part & 4-part with encrypt)
    // Sorted order of ["wctoken", "1700000100", "abc"] -> "1700000100" < "abc" < "wctoken"
    let wc_sig = sha1Hex(alloc, "1700000100abcwctoken")?;
    assertTrue(verifyWeComSignature("wctoken", "1700000100", "abc", "", wc_sig.asSlice()), "wecom 3-part valid");
    let wc_sig4 = sha1Hex(alloc, "1700000100ENC_BLOBabcwctoken")?;
    assertTrue(verifyWeComSignature("wctoken", "1700000100", "abc", "ENC_BLOB", wc_sig4.asSlice()), "wecom 4-part valid");

    // Telegram secret token & stored SHA-256 webhook secret
    assertTrue(verifyTelegramSecretToken("tg-secret-xyz", "tg-secret-xyz"), "telegram token valid");
    const wh_hash = computeWebhookSecretSha256("raw-webhook-key");
    assertTrue(verifyWebhookSecretConstTime("raw-webhook-key", wh_hash, false), "webhook secret raw");
    assertTrue(verifyWebhookSecretConstTime(wh_hash[0..64], wh_hash, true), "webhook secret prehashed");

    // 7. ImPlatform enum metadata
    assertEqStr(ImPlatform.name(.Feishu), "feishu", "feishu name");
    assertEqStr(ImPlatform.Feishu.asName(), "feishu", "feishu asName");
    assertTrue(ImPlatform.fromName("Lark").? == .Feishu, "lark alias");
    assertTrue(ImPlatform.fromName("qywx").? == .WeCom, "qywx alias");
    assertEqU64(ImPlatform.Discord.defaultChunkLimit() as u64, 2000, "discord chunk limit");
    assertEqU64(ImPlatform.Telegram.defaultChunkLimit() as u64, 4096, "telegram chunk limit");
    assertEqU64(ImPlatform.Feishu.defaultRateQuota().per_chat_window_limit as u64, 50, "feishu 50/min quota");
    assertEqU64(ImPlatform.DingTalk.defaultRateQuota().per_chat_window_limit as u64, 20, "dingtalk 20/min quota");
    assertEqU64(ImPlatform.WeCom.defaultRateQuota().per_chat_window_limit as u64, 20, "wecom 20/min quota");
    assertEqU64(ImPlatform.Discord.defaultRateQuota().per_chat_window_limit as u64, 5, "discord 5/5s quota");
    assertEqI64(ImPlatform.Discord.defaultRateQuota().per_chat_window_ms, 5_000, "discord 5000ms window");
}

// ============================================================================
// Suite 2: Multi-Platform Rate Limiter, 429 Circuit Breaker & LRU Eviction
// ============================================================================

fn testRateLimiterSuite(alloc: std.mem.Allocator)! {
    // 1. Retry-After parser
    assertEqI64(parseRetryAfterHeaderMs("2").?, 2_000, "retry-after 2s");
    assertEqI64(parseRetryAfterHeaderMs("0.5").?, 500, "retry-after 0.5s");
    assertEqI64(parseRetryAfterHeaderMs("1.25").?, 1_250, "retry-after 1.25s");
    assertTrue(parseRetryAfterHeaderMs("invalid") == null, "retry-after invalid");

    let cfg = ImRateLimiterConfig {
        max_buckets: 3,
        circuit_breaker_threshold: 3,
        circuit_base_cooldown_ms: 4_000,
        circuit_max_cooldown_ms: 60_000,
    };
    let rl = ImRateLimiter.initWithConfig(alloc, cfg)?;
    defer rl.deinit();

    const t0: i64 = 1_700_000_000_000;

    // 2. Feishu burst 5 req/s per chat -> 5 allowed, 6th throttled, refills after 200ms
    let i: u32 = 0;
    while (i < 5) : (i += 1) {
        const r = rl.tryAcquire(.Feishu, "oc_chat_1", t0)?;
        assertTrue(r.isAllowed(), "feishu burst allow");
    }
    const r6 = rl.tryAcquire(.Feishu, "oc_chat_1", t0)?;
    assertTrue(r6.decision.isThrottled(), "feishu 6th throttled");
    assertEqI64(r6.retryAfterMs(), 200, "feishu 5/s wait 200ms");
    const r7 = rl.tryAcquire(.Feishu, "oc_chat_1", t0 + 200)?;
    assertTrue(r7.isAllowed(), "feishu refilled after 200ms");

    // 3. Discord sliding window 5 req / 5000ms
    let d: u32 = 0;
    while (d < 5) : (d += 1) {
        const dr = rl.tryAcquire(.Discord, "dc_chan_1", t0)?;
        assertTrue(dr.isAllowed(), "discord 5/5s allow");
    }
    // Even after 2000ms (2 tokens refilled), sliding window (5/5000ms) MUST still throttle!
    const dr_win = rl.tryAcquire(.Discord, "dc_chan_1", t0 + 2_000)?;
    assertTrue(dr_win.decision.isThrottled(), "discord sliding window throttle");
    assertTrue(dr_win.reason == .SlidingWindowFull, "discord reason sliding window");
    assertEqI64(dr_win.retryAfterMs(), 3_000, "discord window remaining 3000ms");
    const dr_ok = rl.tryAcquire(.Discord, "dc_chan_1", t0 + 5_001)?;
    assertTrue(dr_ok.isAllowed(), "discord allowed after 5s window");

    // 4. HTTP 429 Retry-After honor & Circuit Breaker trip after 3 consecutive 429s
    let sk = formatScopeKey(alloc, .Slack, "C_ALERT")?;
    assertEqStr(sk.asSlice(), "slack:C_ALERT", "formatScopeKey");
    rl.recordRetryAfterMs(sk.asSlice(), 1_500, t0)?;
    const s1 = rl.tryAcquire(.Slack, "C_ALERT", t0 + 500)?;
    assertTrue(s1.decision.isThrottled(), "429 backoff throttles");
    assertEqI64(s1.retryAfterMs(), 1_000, "429 remaining 1000ms");

    // 2nd and 3rd consecutive 429 trip CircuitOpen!
    rl.recordRetryAfterMs("slack:C_ALERT", 1_500, t0 + 1_600)?;
    rl.recordRetryAfterMs("slack:C_ALERT", 1_500, t0 + 3_200)?;
    const cb_open = rl.tryAcquire(.Slack, "C_ALERT", t0 + 3_500)?;
    assertTrue(cb_open.decision.isCircuitOpen(), "circuit breaker opened on 3rd 429");
    assertTrue(cb_open.retryAfterMs() >= 3_500, "circuit cooldown honored");

    // After cooldown expires (t0 + 3200 + 4000 = t0 + 7200), half-open probe allowed & success closes circuit
    const cb_probe = rl.tryAcquire(.Slack, "C_ALERT", t0 + 8_500)?;
    assertTrue(cb_probe.isAllowed(), "half-open probe allowed");
    rl.recordSuccess(.Slack, "C_ALERT", t0 + 8_510);
    const snap_opt = rl.peekBucket(DEFAULT_TENANT_ID, .Slack, "C_ALERT", t0 + 8_520)?;
    assertTrue(snap_opt != null, "peek slack bucket");
    assertTrue(snap_opt.?.circuit_state == .Closed, "circuit closed after success");
    assertEqU64(snap_opt.?.consecutive_429s as u64, 0, "429 counter reset");

    // 5. Deterministic LRU eviction under `max_buckets = 3`
    // Currently default tenant has 3 buckets: feishu:oc_chat_1, discord:dc_chan_1, slack:C_ALERT.
    // Touch feishu:oc_chat_1 so discord:dc_chan_1 becomes the least recently used!
    * = rl.tryAcquire(.Feishu, "oc_chat_1", t0 + 9_000)?;
    * = rl.tryAcquire(.Telegram, "tg_chat_new", t0 + 9_100)?;
    const st_default = rl.stats(t0 + 9_100);
    assertEqU64(st_default.active_buckets as u64, 3, "capped at max_buckets=3");
    assertEqU64(st_default.evictions_total, 1, "1 lru eviction recorded");
    assertTrue((rl.peekBucket(DEFAULT_TENANT_ID, .Discord, "dc_chan_1", t0 + 9_100)?) == null, "lru discord bucket evicted");
    assertTrue((rl.peekBucket(DEFAULT_TENANT_ID, .Feishu, "oc_chat_1", t0 + 9_100)?) != null, "recently touched feishu kept");

    // 6. Per-tenant isolation & Telegram global 30 req/s cap
    let tg_cfg = ImRateLimiterConfig { max_buckets: 64 };
    rl.registerTenant("tenant-a", tg_cfg)?;
    rl.registerTenant("tenant-b", tg_cfg)?;
    let chat_i: u32 = 0;
    while (chat_i < 30) : (chat_i += 1) {
        let cid_buf: [32]u8 = undefined;
        const cid = std.fmt.bufPrint(&cid_buf, "tg_chat_{d}", .{chat_i}) catch unreachable;
        const tr = rl.tryAcquireForTenant("tenant-a", .Telegram, cid, 1, t0)?;
        assertTrue(tr.isAllowed(), "telegram global 30/s allow");
    }
    const tg_31 = rl.tryAcquireForTenant("tenant-a", .Telegram, "tg_chat_99", 1, t0)?;
    assertTrue(tg_31.decision.isThrottled(), "telegram 31st global throttled");
    assertTrue(tg_31.reason == .PlatformGlobalEmpty, "telegram global reason");

    // Tenant B is completely isolated and unaffected by Tenant A's exhausted Telegram global quota!
    const tb_ok = rl.tryAcquireForTenant("tenant-b", .Telegram, "tg_chat_99", 1, t0)?;
    assertTrue(tb_ok.isAllowed(), "tenant-b isolated from tenant-a");

    // DingTalk 20 req/min sliding window & WeCom 20 req/min sliding window
    let dt_n: u32 = 0;
    while (dt_n < 20) : (dt_n += 1) {
        const dt_t = t0 + (dt_n as i64) * 3_000;
        assertTrue((rl.tryAcquireForTenant("tenant-b", .DingTalk, "dt_hook_1", 1, dt_t)?).isAllowed(), "dingtalk 20/min allow");
        assertTrue((rl.tryAcquireForTenant("tenant-b", .WeCom, "wc_hook_1", 1, dt_t)?).isAllowed(), "wecom 20/min allow");
    }
    const dt_21 = rl.tryAcquireForTenant("tenant-b", .DingTalk, "dt_hook_1", 1, t0 + 59_500)?;
    assertTrue(dt_21.decision.isThrottled(), "dingtalk 21st within 60s throttled");
    assertTrue(dt_21.reason == .SlidingWindowFull, "dingtalk sliding window reason");
    const wc_21 = rl.tryAcquireForTenant("tenant-b", .WeCom, "wc_hook_1", 1, t0 + 59_500)?;
    assertTrue(wc_21.decision.isThrottled(), "wecom 21st within 60s throttled");

    // clearBackoff & pruneIdleBuckets
    rl.recordTenantRetryAfterMs("tenant-b", .Slack, "C_TEMP", 5_000, t0)?;
    assertTrue(rl.clearBackoff("tenant-b", .Slack, "C_TEMP")?, "clearBackoff returns true");
    const pruned = rl.pruneIdleBuckets("tenant-b", t0 + 120_000)?;
    assertTrue(pruned >= 1, "pruneIdleBuckets evicts idle scopes");

    // JSON telemetry check
    let js = rl.statsJson(alloc, DEFAULT_TENANT_ID, t0 + 9_100)?;
    assertTrue(std.mem.indexOf(u8, js.asSlice(), "\"evictions_total\":1") != null, "statsJson contains evictions_total");
    assertTrue(std.mem.indexOf(u8, js.asSlice(), "\"circuit_trips_total\":1") != null, "statsJson contains circuit_trips_total");
}

// ============================================================================
// Suite 3: ImLiveBridge — Dedup LRU, Retry 429/503, DLQ & Streaming Coalescer
// ============================================================================

fn testLiveBridgeSuite(alloc: std.mem.Allocator)! {
    resetMockCounters();
    let cfg = ImLiveBridgeConfig {
        dedup_max_entries: 4,
        dedup_ttl_ms: 60_000,
        max_retries: 4,
        base_backoff_ms: 250,
        max_backoff_ms: 10_000,
        inline_retry_enabled: true,
    };
    let bridge = ImLiveBridge.initWithConfig(alloc, cfg, mockTransport, 2)?;
    defer bridge.deinit();

    const t0: i64 = 1_700_000_000_000;

    // 1. Inbound Event Dedup + LRU eviction
    const ev1 = ImInboundEvent {
        platform: .Feishu, event_id: "evt_001", chat_id: "oc_group_1",
        sender_id: "ou_alice", sender_name: "Alice", text: "Hello agent",
        is_dm: false, is_mention: true, received_at_ms: t0,
    };
    const in1 = bridge.ingestInbound(ev1)?;
    assertTrue(in1.isAccepted(), "first inbound accepted");
    const in1_dup = bridge.ingestInbound(ev1)?;
    assertTrue(in1_dup.verdict == .DuplicateDropped, "duplicate inbound dropped");

    // Same event_id on a different platform is distinct
    const ev_slack = ImInboundEvent {
        platform: .Slack, event_id: "evt_001", chat_id: "C123",
        sender_id: "U1", text: "hi", received_at_ms: t0 + 10,
    };
    assertTrue((bridge.ingestInbound(ev_slack)?).isAccepted(), "cross-platform event_id distinct");

    // Push 3 more to trigger LRU eviction at dedup_max_entries=4
    * = bridge.ingestInbound(ImInboundEvent { platform: .Feishu, event_id: "evt_002", chat_id: "oc_1", sender_id: "u", text: "a", received_at_ms: t0 + 20 })?;
    * = bridge.ingestInbound(ImInboundEvent { platform: .Feishu, event_id: "evt_003", chat_id: "oc_1", sender_id: "u", text: "b", received_at_ms: t0 + 30 })?;
    * = bridge.ingestInbound(ImInboundEvent { platform: .Feishu, event_id: "evt_004", chat_id: "oc_1", sender_id: "u", text: "c", received_at_ms: t0 + 40 })?;
    assertEqU64(bridge.stats().dedup_cache_size as u64, 4, "dedup capped at 4");
    assertEqU64(bridge.stats().dedup_evictions, 1, "1 dedup LRU eviction");

    // 2. Outbound retry on 429 (Retry-After=600ms) -> 503 (exp backoff 500ms) -> 200 OK
    const req_retry = ImOutboundRequest {
        platform: .Feishu,
        target_url: "https://open.feishu.cn/open-apis/im/v1/messages",
        body_json: "{\"msg\":\"hello\"}",
        idempotency_key: "idem_retry_01",
        chat_id: "oc_group_1",
    };
    let res_retry = bridge.dispatchOutbound(req_retry, t0)?;
    assertTrue(res_retry.status == .Delivered, "delivered after 429 + 503 retries");
    assertEqU64(res_retry.attempts as u64, 3, "3 total attempts");
    assertTrue(res_retry.total_backoff_ms >= 1_100, "honored 600ms Retry-After + 500ms exp backoff");
    assertEqStr(res_retry.assigned_message_id.asSlice(), "msg_retry_ok", "captured assigned_message_id");
    res_retry.deinit();

    // Idempotent repeat must NOT invoke transport again
    const calls_before_dup = g_mock_calls;
    let res_idem = bridge.dispatchOutbound(req_retry, t0 + 2_000)?;
    assertTrue(res_idem.status == .Deduplicated, "idempotent repeat deduplicated");
    assertEqU64(g_mock_calls as u64, calls_before_dup as u64, "transport not called on idempotent hit");
    res_idem.deinit();

    // 3. Exhausted retries -> DLQ -> replayDeadLetter -> processDueRetries delivers!
    resetMockCounters();
    bridge.setTransport(mockTransport, 3);
    let res_dlq = bridge.dispatchOutbound(ImOutboundRequest {
        platform: .DingTalk,
        target_url: "https://oapi.dingtalk.com/robot/send",
        body_json: "{\"msgtype\":\"text\"}",
        idempotency_key: "idem_dlq_01",
        chat_id: "dt_group_1",
    }, t0 + 5_000)?;
    assertTrue(res_dlq.status == .DeadLettered, "exhausted retries dead-lettered");
    const dlq_id = res_dlq.delivery_id;
    res_dlq.deinit();
    assertEqU64(bridge.deadLetterCount() as u64, 1, "1 dead letter stored");

    assertTrue(bridge.replayDeadLetter(dlq_id, t0 + 10_000)?, "replayed dead letter");
    assertEqU64(bridge.deadLetterCount() as u64, 0, "dlq empty after replay");
    assertEqU64(bridge.retryQueueCount() as u64, 1, "retry queue has replayed item");
    g_mock_force_ok = true;
    const processed = bridge.processDueRetries(t0 + 10_000, 8)?;
    assertEqU64(processed as u64, 1, "replayed delivery processed");
    assertEqU64(bridge.retryQueueCount() as u64, 0, "retry queue drained");

    // 4. Permanent 400 error fails immediately in 1 attempt
    resetMockCounters();
    bridge.setTransport(mockTransport, 4);
    let res_perm = bridge.dispatchOutbound(ImOutboundRequest {
        platform: .Telegram,
        target_url: "https://api.telegram.org/bot/sendMessage",
        body_json: "{\"text\":\"bad\"}",
        idempotency_key: "idem_perm_01",
        chat_id: "tg_1",
    }, t0 + 15_000)?;
    assertTrue(res_perm.status == .FailedPermanent, "400 permanent failure");
    assertEqU64(res_perm.attempts as u64, 1, "no wasted retries on 400");
    res_perm.deinit();

    // 5. Streaming Card Update Throttler (20 rapid LLM token chunks every 50ms -> 4 card dispatches!)
    resetMockCounters();
    bridge.setTransport(mockTransport, 1);
    bridge.beginStream(ImStreamSessionConfig {
        stream_id: "strm_llm_42",
        platform: .Feishu,
        chat_id: "oc_stream_chat",
        target_url: "https://open.feishu.cn/open-apis/im/v1/messages",
        min_patch_interval_ms: 350,
    }, t0 + 20_000)?;
    assertEqU64(bridge.activeStreamCount() as u64, 1, "1 active stream");

    let flushed_mid: u32 = 0;
    let buffered_mid: u32 = 0;
    let c: i64 = 0;
    while (c < 20) : (c += 1) {
        const ts = t0 + 20_000 + c * 50;
        const u = bridge.pushStreamChunk("strm_llm_42", "tok ", ts)?;
        if (u.outcome == .Flushed) flushed_mid += 1;
        else if (u.outcome == .Buffered) buffered_mid += 1;
    }
    // Chunks at t=0 (initial flush), t=350 (flush 2), t=700 (flush 3) => 3 mid-stream flushes, 17 buffered!
    assertEqU64(flushed_mid as u64, 3, "3 throttled mid-stream flushes across 950ms");
    assertEqU64(buffered_mid as u64, 17, "17 rapid chunks buffered/coalesced");

    // Finalize stream at t=960ms (only 260ms after last flush, must bypass throttle and emit done:true!)
    const fin = bridge.finishStream("strm_llm_42", "[DONE]", t0 + 20_960)?;
    assertTrue(fin.outcome == .Finalized, "stream finalized");
    assertEqU64(fin.patch_seq as u64, 4, "4 total patches (1 create + 3 updates)");
    assertEqU64(bridge.activeStreamCount() as u64, 0, "stream cleaned up on finish");
    assertEqU64(g_mock_non_patch_calls as u64, 1, "1 initial card post");
    assertEqU64(g_mock_card_patch_calls as u64, 3, "3 subsequent in-place card patches");
    assertTrue(g_mock_seen_card_mid, "subsequent patches targeted captured om_card_999");
    assertTrue(g_mock_seen_done_true, "final patch carried done:true");

    // Verify stats & audit log
    const st = bridge.stats();
    assertEqU64(st.stream_chunks_ingested, 21, "21 stream chunks ingested");
    assertEqU64(st.stream_patches_sent, 4, "4 stream patches sent");
    assertTrue(st.stream_chunks_coalesced >= 15, "at least 15 chunks coalesced");
    assertTrue(bridge.auditLogCount() >= 8, "delivery audit log populated");
    const first_audit = bridge.getAuditEntry(0);
    assertTrue(first_audit != null, "audit entry 0 accessible");

    let bjs = bridge.statsJson(alloc)?;
    assertTrue(std.mem.indexOf(u8, bjs.asSlice(), "\"stream_patches_sent\":4") != null, "bridge statsJson valid");

    // Verify abortStream cleans up cleanly without leaks
    bridge.beginStream(ImStreamSessionConfig {
        stream_id: "strm_abort_me",
        platform: .Slack,
        chat_id: "C_STREAM",
        target_url: "https://slack.com/api/chat.postMessage",
        min_patch_interval_ms: 1_100,
    }, t0 + 21_000)?;
    * = bridge.pushStreamChunk("strm_abort_me", "partial...", t0 + 21_000)?;
    assertTrue(bridge.abortStream("strm_abort_me"), "abortStream succeeds");
    assertEqU64(bridge.activeStreamCount() as u64, 0, "0 active streams after abort");
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    testSignatureSuite(alloc)?;
    testRateLimiterSuite(alloc)?;
    testLiveBridgeSuite(alloc)?;

    if (gpa.deinit() != .ok) {
        @panic("MEMORY LEAK DETECTED in testAgentChannelImCore!");
    }
    std.debug.print("PASS: testAgentChannelImCore (signature + rateLimiter + liveBridge, 0 leaks)\n", .{});
}
