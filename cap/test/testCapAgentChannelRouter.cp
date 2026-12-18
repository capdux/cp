// Comprehensive end-to-end test suite for @cap/agent-channel-router
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-tenant channel registration, DM Pairing code issue/redeem/expiry, allowlist/denylist
//      access control & strict cross-tenant isolation
//   2. Deterministic sticky session routing, `/reset` & `/new` session rotation, slash command
//      parsing (`/model`, `/stop`, `/status`, `@bot` suffix), hot rebinding & sliding-window dedup
//   3. UTF-8 Chinese + Markdown ``` code-fence aware smart chunking (Discord 2000B & Telegram 4096B
//      limits, valid UTF-8 boundaries, automatic fence closing & language-tag reopening)
//   4. Outbound delivery queue, idempotency, exponential backoff retry, max-attempts DLQ transition
//      & manual `replayDeadLetter` recovery
//   5. RFC 8878 Zstd ("CHR1") archive compression, single-bit tamper detection (`ChecksumMismatch`),
//      tenant-scoped export, cross-instance lossless restore & real compression ratio output

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    CHR_MAGIC,
    CHR_HEADER_SIZE,
    TELEGRAM_MAX_BYTES,
    DISCORD_MAX_BYTES,
    SLACK_MAX_BYTES,
    WHATSAPP_MAX_BYTES,
    ChannelRouterError,
    ChannelKind,
    DmPolicy,
    SlashCommandKind,
    RouteAction,
    DeliveryStatus,
    ChannelRouterConfig,
    ChannelEndpointConfig,
    InboundMessageInput,
    OutboundMessageInput,
    ChannelRouterHub,
    parseSlashCommand,
    chunkMessageForChannel,
    inspectArchiveHeader,
} from "@cap/agent-channel-router";

// ============================================================================
// Scenario 1: Multi-Tenant Channel Registration, Pairing, Allowlist & Isolation
// ============================================================================

test("1. @cap/agent-channel-router — Multi-tenant channels, Pairing codes, allowlist/denylist & isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = ChannelRouterHub.init(alloc);
        defer hub.deinit();

        const t0: i64 = 1_700_000_000_000;

        // Tenant A: Telegram with Pairing policy
        hub.registerChannel(ChannelEndpointConfig {
            tenant_id: "tenant-alpha",
            channel: .Telegram,
            account_id: "tg-bot-1",
            default_agent_id: "agent-alpha-support",
            dm_policy: .Pairing,
            created_at_ms: t0,
        })?;

        // Tenant B: Discord with AllowlistOnly policy (same channel/account namespace isolated by tenant)
        hub.registerChannel(ChannelEndpointConfig {
            tenant_id: "tenant-beta",
            channel: .Discord,
            account_id: "dc-bot-1",
            default_agent_id: "agent-beta-dev",
            dm_policy: .AllowlistOnly,
            created_at_ms: t0,
        })?;

        // Unpaired DM to Tenant A must return PairingRequired
        const unpaired_res = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "tenant-alpha",
            channel: .Telegram,
            account_id: "tg-bot-1",
            peer_id: "peer-alice",
            message_id: "tg-m1",
            text: "Hello!",
            is_direct_message: true,
            timestamp_ms: t0 + 1_000,
        });
        expect(unpaired_res == ChannelRouterError.PairingRequired);

        // Issue a short-lived pairing code and verify expiry guard
        let expired_ticket = hub.issuePairingCode(alloc, "tenant-alpha", .Telegram, "tg-bot-1", "peer-alice", t0 + 2_000, 5_000)?;
        defer expired_ticket.deinit();
        expect_eq(expired_ticket.code.len, 9);
        expect_eq(expired_ticket.code[4], '-');

        const exp_err = hub.redeemPairingCode("tenant-alpha", expired_ticket.code, "peer-alice", t0 + 10_000);
        expect(exp_err == ChannelRouterError.PairingCodeExpired);

        // Issue valid pairing code for peer-alice
        let valid_ticket = hub.issuePairingCode(alloc, "tenant-alpha", .Telegram, "tg-bot-1", "peer-alice", t0 + 11_000, 60_000)?;
        defer valid_ticket.deinit();

        // Cross-tenant redemption must fail with PairingCodeNotFound
        const cross_err = hub.redeemPairingCode("tenant-beta", valid_ticket.code, "peer-alice", t0 + 12_000);
        expect(cross_err == ChannelRouterError.PairingCodeNotFound);

        // Wrong peer redeeming peer-bound code must fail with AccessDenied
        const wrong_peer_err = hub.redeemPairingCode("tenant-alpha", valid_ticket.code, "peer-mallory", t0 + 12_000);
        expect(wrong_peer_err == ChannelRouterError.AccessDenied);

        // Valid peer redeems code -> automatically allowlisted
        hub.redeemPairingCode("tenant-alpha", valid_ticket.code, "peer-alice", t0 + 13_000)?;
        expect(hub.isPeerAllowed("tenant-alpha", .Telegram, "tg-bot-1", "peer-alice"));
        expect(!hub.isPeerAllowed("tenant-beta", .Discord, "dc-bot-1", "peer-alice"));

        // Re-redeeming same code must fail with PairingCodeAlreadyUsed
        const reuse_err = hub.redeemPairingCode("tenant-alpha", valid_ticket.code, "peer-alice", t0 + 14_000);
        expect(reuse_err == ChannelRouterError.PairingCodeAlreadyUsed);

        // Now peer-alice routes cleanly on Tenant A
        let d_alice = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "tenant-alpha",
            channel: .Telegram,
            account_id: "tg-bot-1",
            peer_id: "peer-alice",
            message_id: "tg-m2",
            text: "Now paired!",
            is_direct_message: true,
            timestamp_ms: t0 + 15_000,
        })?;
        defer d_alice.deinit();
        expect(d_alice.is_new_session);
        expect(std.mem.eql(u8, d_alice.agent_id, "agent-alpha-support"));

        // Tenant B AllowlistOnly blocks unknown peer, allows allowlisted peer, blocks denied peer
        const deny_b = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "tenant-beta",
            channel: .Discord,
            account_id: "dc-bot-1",
            peer_id: "peer-bob",
            message_id: "dc-m1",
            text: "Hi",
            is_direct_message: true,
            timestamp_ms: t0 + 20_000,
        });
        expect(deny_b == ChannelRouterError.AccessDenied);

        hub.allowPeer("tenant-beta", .Discord, "dc-bot-1", "peer-bob", t0 + 21_000)?;
        let d_bob = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "tenant-beta",
            channel: .Discord,
            account_id: "dc-bot-1",
            peer_id: "peer-bob",
            message_id: "dc-m2",
            text: "Allowed now",
            is_direct_message: true,
            timestamp_ms: t0 + 22_000,
        })?;
        defer d_bob.deinit();
        expect(std.mem.eql(u8, d_bob.agent_id, "agent-beta-dev"));

        hub.denyPeer("tenant-beta", .Discord, "dc-bot-1", "peer-bob", t0 + 23_000)?;
        const blocked = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "tenant-beta",
            channel: .Discord,
            account_id: "dc-bot-1",
            peer_id: "peer-bob",
            message_id: "dc-m3",
            text: "Blocked now",
            is_direct_message: true,
            timestamp_ms: t0 + 24_000,
        });
        expect(blocked == ChannelRouterError.SenderBlocked);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Sticky Session Routing, Slash Commands, Rotation & Sliding Dedup
// ============================================================================

test("2. @cap/agent-channel-router — Sticky sessions, /reset rotation, slash commands & dedup window", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Unit checks on zero-allocation slash command parser
        const c1 = parseSlashCommand("  /model@my_bot   claude-sonnet-4  ");
        expect(c1.kind == .Model);
        expect(std.mem.eql(u8, c1.name, "model"));
        expect(std.mem.eql(u8, c1.args, "claude-sonnet-4"));

        const c2 = parseSlashCommand("/STOP");
        expect(c2.kind == .Stop);

        const c3 = parseSlashCommand("/status verbose");
        expect(c3.kind == .Status);
        expect(std.mem.eql(u8, c3.args, "verbose"));

        const c4 = parseSlashCommand("normal message /reset not at start");
        expect(c4.kind == .None);

        let cfg = ChannelRouterConfig {};
        cfg.dedup_ttl_ms = 10_000;
        let hub = ChannelRouterHub.initWithConfig(alloc, cfg)?;
        defer hub.deinit();

        const t0: i64 = 1_700_100_000_000;
        hub.registerChannel(ChannelEndpointConfig {
            tenant_id: "acme",
            channel: .Slack,
            account_id: "slack-eng",
            default_agent_id: "coder-agent",
            dm_policy: .Open,
            created_at_ms: t0,
        })?;

        // First message creates deterministic session gen=1
        let d1 = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "acme",
            channel: .Slack,
            account_id: "slack-eng",
            peer_id: "U100",
            thread_id: "T-42",
            message_id: "evt-001",
            text: "Build the payment module",
            timestamp_ms: t0 + 1_000,
        })?;
        defer d1.deinit();
        expect(d1.is_new_session);
        expect(!d1.session_rotated);
        expect_eq(d1.generation, 1);
        expect(d1.action == .DeliverToAgent);

        // Duplicate webhook retry with same message_id within dedup TTL must be rejected
        const dup_err = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "acme",
            channel: .Slack,
            account_id: "slack-eng",
            peer_id: "U100",
            thread_id: "T-42",
            message_id: "evt-001",
            text: "Build the payment module",
            timestamp_ms: t0 + 3_000,
        });
        expect(dup_err == ChannelRouterError.DuplicateMessage);

        // Second distinct message in same thread sticks to exact same agent_session_id
        let d2 = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "acme",
            channel: .Slack,
            account_id: "slack-eng",
            peer_id: "U100",
            thread_id: "T-42",
            message_id: "evt-002",
            text: "/model gpt-5-codex",
            timestamp_ms: t0 + 4_000,
        })?;
        defer d2.deinit();
        expect(!d2.is_new_session);
        expect(d2.action == .ModelSwitch);
        expect(std.mem.eql(u8, d2.agent_session_id, d1.agent_session_id));
        expect(std.mem.eql(u8, d2.envelope.command_args, "gpt-5-codex"));

        // Different thread_id gets a completely distinct sticky session
        let d_other_thread = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "acme",
            channel: .Slack,
            account_id: "slack-eng",
            peer_id: "U100",
            thread_id: "T-99",
            message_id: "evt-003",
            text: "Separate thread",
            timestamp_ms: t0 + 5_000,
        })?;
        defer d_other_thread.deinit();
        expect(d_other_thread.is_new_session);
        expect(!std.mem.eql(u8, d_other_thread.agent_session_id, d1.agent_session_id));

        // `/reset` rotates session in T-42 to generation 2 and records previous_session_id
        let d_reset = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "acme",
            channel: .Slack,
            account_id: "slack-eng",
            peer_id: "U100",
            thread_id: "T-42",
            message_id: "evt-004",
            text: "/reset",
            timestamp_ms: t0 + 6_000,
        })?;
        defer d_reset.deinit();
        expect(d_reset.action == .SessionReset);
        expect(d_reset.session_rotated);
        expect_eq(d_reset.generation, 2);
        expect(std.mem.eql(u8, d_reset.previous_session_id, d1.agent_session_id));
        expect(!std.mem.eql(u8, d_reset.agent_session_id, d1.agent_session_id));

        // Hot rebind T-42 to a migrated session & specialized agent
        hub.rebindSession("acme", .Slack, "slack-eng", "U100", "T-42", "sess_migrated_hot_99", "senior-architect", t0 + 7_000)?;
        expect(hub.hasSession("acme", .Slack, "slack-eng", "U100", "T-42"));
        let snap = hub.lookupSession(alloc, "acme", .Slack, "slack-eng", "U100", "T-42")?;
        defer snap.deinit();
        expect(std.mem.eql(u8, snap.agent_session_id, "sess_migrated_hot_99"));
        expect(std.mem.eql(u8, snap.agent_id, "senior-architect"));

        // After dedup TTL expires (> 10s), evt-001 is evicted from window and accepted again
        let d_after_ttl = hub.routeInbound(alloc, InboundMessageInput {
            tenant_id: "acme",
            channel: .Slack,
            account_id: "slack-eng",
            peer_id: "U100",
            thread_id: "T-42",
            message_id: "evt-001",
            text: "Fresh message after TTL",
            timestamp_ms: t0 + 20_000,
        })?;
        defer d_after_ttl.deinit();
        expect(std.mem.eql(u8, d_after_ttl.agent_session_id, "sess_migrated_hot_99"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: UTF-8 Chinese + Markdown Code-Fence Aware Smart Chunking
// ============================================================================

test("3. @cap/agent-channel-router — UTF-8 Chinese & Markdown ``` code-fence aware chunking", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Build a rich Chinese + Markdown ```zig code-block payload (~5,400 bytes)
        let doc: std.ArrayListUnmanaged(u8) = .empty;
        defer doc.deinit(alloc);

        doc.appendSlice(alloc, "你好，这是全渠道智能分块引擎的中文压力测试段落，包含多字节汉字与标点符号。\n\n") catch unreachable;
        doc.appendSlice(alloc, "```zig\n") catch unreachable;
        let line_no: usize = 0;
        while (line_no < 65) {
            const line = std.fmt.allocPrint(
                alloc,
                "const item_{d}: usize = {d}; // 中文注释：验证跨块切分时不截断 UTF-8 且自动闭合续开围栏\n",
                .{ line_no, line_no * 100 },
            ) catch unreachable;
            defer alloc.free(line);
            doc.appendSlice(alloc, line) catch unreachable;
            line_no += 1;
        }
        doc.appendSlice(alloc, "```\n\n总结段落：所有分块均应满足渠道字节上限并保持完整 UTF-8 编码。") catch unreachable;

        expect(doc.items.len > TELEGRAM_MAX_BYTES);
        expect(std.unicode.utf8ValidateSlice(doc.items));

        // 1. Discord (2000B hard limit)
        let dc_chunks = chunkMessageForChannel(alloc, .Discord, doc.items)?;
        defer dc_chunks.deinit();
        expect(dc_chunks.count() >= 3);

        let saw_reopened_zig_fence = false;
        let i: usize = 0;
        while (i < dc_chunks.count()) {
            const c = dc_chunks.at(i);
            expect(c.len > 0);
            expect(c.len <= DISCORD_MAX_BYTES);
            expect(std.unicode.utf8ValidateSlice(c));

            // Every chunk must have balanced ``` fence markers (even number of occurrences)
            let fence_count: usize = 0;
            let p: usize = 0;
            while (p + 3 <= c.len) {
                if (c[p] == '`' && c[p + 1] == '`' && c[p + 2] == '`') {
                    fence_count += 1;
                    p += 3;
                } else {
                    p += 1;
                }
            }
            expect_eq(fence_count % 2, 0);

            if (i > 0 && std.mem.startsWith(u8, c, "```zig\n")) {
                saw_reopened_zig_fence = true;
            }
            i += 1;
        }
        expect(saw_reopened_zig_fence);

        // 2. Telegram (4096B hard limit)
        let tg_chunks = chunkMessageForChannel(alloc, .Telegram, doc.items)?;
        defer tg_chunks.deinit();
        expect(tg_chunks.count() >= 2);
        expect(tg_chunks.count() < dc_chunks.count());

        i = 0;
        while (i < tg_chunks.count()) {
            const c = tg_chunks.at(i);
            expect(c.len <= TELEGRAM_MAX_BYTES);
            expect(std.unicode.utf8ValidateSlice(c));
            i += 1;
        }

        // Verify channel defaults
        expect_eq(ChannelKind.Slack.defaultMaxChunkBytes(), SLACK_MAX_BYTES);
        expect_eq(ChannelKind.WhatsApp.defaultMaxChunkBytes(), WHATSAPP_MAX_BYTES);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Outbound Queue, Exponential Backoff Retry, DLQ & Manual Replay
// ============================================================================

test("4. @cap/agent-channel-router — Outbound retry backoff, DLQ transition & replayDeadLetter", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let cfg = ChannelRouterConfig {};
        cfg.max_delivery_attempts = 3;
        cfg.base_retry_backoff_ms = 1_000;
        cfg.max_retry_backoff_ms = 10_000;

        let hub = ChannelRouterHub.initWithConfig(alloc, cfg)?;
        defer hub.deinit();

        const t0: i64 = 1_700_200_000_000;
        hub.registerChannel(ChannelEndpointConfig {
            tenant_id: "acme",
            channel: .WhatsApp,
            account_id: "wa-biz-1",
            default_agent_id: "ops-agent",
            dm_policy: .Open,
            created_at_ms: t0,
        })?;

        // Enqueue outbound message (idempotent on duplicate delivery_id)
        const enq1 = hub.enqueueOutbound(OutboundMessageInput {
            tenant_id: "acme",
            delivery_id: "dlv-001",
            channel: .WhatsApp,
            account_id: "wa-biz-1",
            peer_id: "+15550001111",
            agent_session_id: "sess_wa_1",
            payload: "Your deployment succeeded!",
            now_ms: t0,
        })?;
        expect(enq1);

        const enq_dup = hub.enqueueOutbound(OutboundMessageInput {
            tenant_id: "acme",
            delivery_id: "dlv-001",
            channel: .WhatsApp,
            account_id: "wa-biz-1",
            peer_id: "+15550001111",
            agent_session_id: "sess_wa_1",
            payload: "Duplicate should be ignored",
            now_ms: t0,
        })?;
        expect(!enq_dup);

        // Attempt 1 -> fail -> backoff 1000ms (next = t0 + 1000)
        {
            let b1 = hub.pollDueDeliveries(alloc, "acme", t0, 10)?;
            defer b1.deinit();
            expect_eq(b1.count(), 1);
            expect_eq(b1.at(0).attempt_count, 1);
            expect(b1.at(0).status == .InFlight);
        }
        const f1 = hub.failDelivery("acme", "dlv-001", "HTTP 503 upstream", t0 + 100)?;
        expect(!f1.moved_to_dlq);
        expect_eq(f1.attempt_count, 1);
        expect_eq(f1.next_attempt_at_ms, t0 + 1_100);

        // Polling before backoff expires returns 0 items
        {
            let b_early = hub.pollDueDeliveries(alloc, "acme", t0 + 500, 10)?;
            defer b_early.deinit();
            expect_eq(b_early.count(), 0);
        }

        // Attempt 2 -> fail -> backoff 2000ms (next = t0 + 1200 + 2000 = t0 + 3200)
        {
            let b2 = hub.pollDueDeliveries(alloc, "acme", t0 + 1_200, 10)?;
            defer b2.deinit();
            expect_eq(b2.count(), 1);
            expect_eq(b2.at(0).attempt_count, 2);
        }
        const f2 = hub.failDelivery("acme", "dlv-001", "HTTP 429 rate limited", t0 + 1_200)?;
        expect(!f2.moved_to_dlq);
        expect_eq(f2.next_attempt_at_ms, t0 + 3_200);

        // Attempt 3 (max_attempts = 3) -> fail -> moves to DLQ!
        {
            let b3 = hub.pollDueDeliveries(alloc, "acme", t0 + 3_500, 10)?;
            defer b3.deinit();
            expect_eq(b3.count(), 1);
            expect_eq(b3.at(0).attempt_count, 3);
        }
        const f3 = hub.failDelivery("acme", "dlv-001", "HTTP 504 gateway timeout", t0 + 3_500)?;
        expect(f3.moved_to_dlq);
        expect_eq(f3.attempt_count, 3);

        // Inspect DLQ
        {
            let dlq = hub.listDeadLetters(alloc, "acme")?;
            defer dlq.deinit();
            expect_eq(dlq.count(), 1);
            expect(std.mem.eql(u8, dlq.at(0).delivery_id, "dlv-001"));
            expect(dlq.at(0).status == .DeadLettered);
            expect(std.mem.eql(u8, dlq.at(0).last_error, "HTTP 504 gateway timeout"));
        }

        // Replay from DLQ -> poll -> ackDelivery succeeds!
        hub.replayDeadLetter("acme", "dlv-001", t0 + 10_000)?;
        {
            let dlq_after = hub.listDeadLetters(alloc, "acme")?;
            defer dlq_after.deinit();
            expect_eq(dlq_after.count(), 0);
        }
        {
            let b_replay = hub.pollDueDeliveries(alloc, "acme", t0 + 10_000, 10)?;
            defer b_replay.deinit();
            expect_eq(b_replay.count(), 1);
            expect_eq(b_replay.at(0).attempt_count, 1);
            expect(std.mem.eql(u8, b_replay.at(0).delivery_id, "dlv-001"));
        }
        hub.ackDelivery("acme", "dlv-001", t0 + 10_100)?;

        const st = hub.stats();
        expect_eq(st.outbound_delivered_count, 1);
        expect_eq(st.dlq_count, 0);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("CHR1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-channel-router — CHR1 Zstd archive, single-bit tamper & lossless cold restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let src = ChannelRouterHub.init(alloc);
        defer src.deinit();

        const t0: i64 = 1_700_300_000_000;

        // Populate 2 tenants with multiple channels, pairing/allowlist rules, sessions & outbound/DLQ
        src.registerChannel(ChannelEndpointConfig {
            tenant_id: "tenant-enterprise",
            channel: .Telegram,
            account_id: "tg-ent",
            default_agent_id: "ent-assistant",
            dm_policy: .Pairing,
            created_at_ms: t0,
        })?;
        src.registerChannel(ChannelEndpointConfig {
            tenant_id: "tenant-enterprise",
            channel: .Slack,
            account_id: "slack-ent",
            default_agent_id: "ent-coder",
            dm_policy: .Open,
            created_at_ms: t0,
        })?;
        src.registerChannel(ChannelEndpointConfig {
            tenant_id: "tenant-startup",
            channel: .WebChat,
            account_id: "web-widget",
            default_agent_id: "startup-bot",
            dm_policy: .Open,
            created_at_ms: t0,
        })?;

        // Populate 16 sessions & outbound items to demonstrate real Zstd compression
        let idx: usize = 0;
        while (idx < 16) {
            const peer = std.fmt.allocPrint(alloc, "enterprise-peer-{d:0>3}", .{idx}) catch unreachable;
            defer alloc.free(peer);
            const mid = std.fmt.allocPrint(alloc, "msg-ent-{d:0>3}", .{idx}) catch unreachable;
            defer alloc.free(mid);
            const did = std.fmt.allocPrint(alloc, "dlv-ent-{d:0>3}", .{idx}) catch unreachable;
            defer alloc.free(did);

            src.allowPeer("tenant-enterprise", .Telegram, "tg-ent", peer, t0 + @as(i64, @intCast(idx)))?;
            let decision = src.routeInbound(alloc, InboundMessageInput {
                tenant_id: "tenant-enterprise",
                channel: .Telegram,
                account_id: "tg-ent",
                peer_id: peer,
                thread_id: "general",
                message_id: mid,
                text: "Please check quarterly status report",
                timestamp_ms: t0 + 1_000 + @as(i64, @intCast(idx * 10)),
            })?;
            defer decision.deinit();

            const enq = src.enqueueOutbound(OutboundMessageInput {
                tenant_id: "tenant-enterprise",
                delivery_id: did,
                channel: .Telegram,
                account_id: "tg-ent",
                peer_id: peer,
                thread_id: "general",
                agent_session_id: decision.agent_session_id,
                payload: "Quarterly status report: all multi-tenant AI Agent channels operational.",
                now_ms: t0 + 2_000,
            })?;
            expect(enq);
            idx += 1;
        }

        let st_dec = src.routeInbound(alloc, InboundMessageInput {
            tenant_id: "tenant-startup",
            channel: .WebChat,
            account_id: "web-widget",
            peer_id: "visitor-77",
            message_id: "web-001",
            text: "Hello WebChat!",
            timestamp_ms: t0 + 3_000,
        })?;
        defer st_dec.deinit();

        const src_stats = src.stats();
        expect_eq(src_stats.tenant_count, 2);
        expect_eq(src_stats.channel_count, 3);
        expect_eq(src_stats.session_count, 17);
        expect_eq(src_stats.outbound_pending_count, 16);

        // Export full Zstd ("CHR1") archive
        const archive = src.exportArchive(alloc)?;
        defer alloc.free(archive);
        expect(archive.len > CHR_HEADER_SIZE);
        expect(std.mem.eql(u8, archive[0..4], CHR_MAGIC));

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.tenant_count, 2);
        expect_eq(hdr.session_count, 17);
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_pct: f64 = (@as(f64, @floatFromInt(archive.len)) / @as(f64, @floatFromInt(hdr.raw_size))) * 100.0;
        std.debug.print(
            "[CHR1 Zstd Archive] raw={d}B, compressed_payload={d}B, total_frame={d}B ({d:.2}% of raw, saved {d:.2}%)\n",
            .{ hdr.raw_size, hdr.compressed_size, archive.len, ratio_pct, 100.0 - ratio_pct },
        );

        // Single-bit tamper detection must return ChecksumMismatch
        let tampered = alloc.alloc(u8, archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[CHR_HEADER_SIZE + (hdr.compressed_size / 2)] ^= 0x01;

        const tamper_hdr = inspectArchiveHeader(tampered);
        expect(tamper_hdr == ChannelRouterError.ChecksumMismatch);

        // Cold restore into brand-new ChannelRouterHub instance
        let dst = ChannelRouterHub.init(alloc);
        defer dst.deinit();

        const tamper_import = dst.importArchive(tampered);
        expect(tamper_import == ChannelRouterError.ChecksumMismatch);
        expect_eq(dst.stats().tenant_count, 0);

        const report = dst.importArchive(archive)?;
        expect_eq(report.tenants_restored, 2);
        expect_eq(report.channels_restored, 3);
        expect_eq(report.sessions_restored, 17);
        expect_eq(report.access_rules_restored, 16);
        expect_eq(report.outbound_restored, 16);

        // Verify restored allowlist, session binding, dedup & outbound queue are lossless
        expect(dst.isPeerAllowed("tenant-enterprise", .Telegram, "tg-ent", "enterprise-peer-005"));
        expect(dst.hasSession("tenant-startup", .WebChat, "web-widget", "visitor-77", ""));
        let dst_snap = dst.lookupSession(alloc, "tenant-startup", .WebChat, "web-widget", "visitor-77", "")?;
        defer dst_snap.deinit();
        expect(std.mem.eql(u8, dst_snap.agent_session_id, st_dec.agent_session_id));

        // Duplicate message from before archive is still blocked after cold restore!
        const dup_after_restore = dst.routeInbound(alloc, InboundMessageInput {
            tenant_id: "tenant-startup",
            channel: .WebChat,
            account_id: "web-widget",
            peer_id: "visitor-77",
            message_id: "web-001",
            text: "Replayed after restart",
            timestamp_ms: t0 + 4_000,
        });
        expect(dup_after_restore == ChannelRouterError.DuplicateMessage);

        // Single-tenant export & isolated restore
        const t_archive = src.exportTenantArchive(alloc, "tenant-startup")?;
        defer alloc.free(t_archive);
        const t_hdr = inspectArchiveHeader(t_archive)?;
        expect_eq(t_hdr.tenant_count, 1);
        expect_eq(t_hdr.session_count, 1);

        let isolated = ChannelRouterHub.init(alloc);
        defer isolated.deinit();
        const t_rep = isolated.importArchive(t_archive)?;
        expect_eq(t_rep.tenants_restored, 1);
        expect_eq(t_rep.sessions_restored, 1);
        expect_eq(isolated.stats().tenant_count, 1);
    }

    expect(gpa.deinit() == .ok);
});
