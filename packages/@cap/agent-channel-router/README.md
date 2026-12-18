# `@cap/agent-channel-router`

Pure-CP, zero-FFI multi-tenant AI Agent **omnichannel IM/Web gateway router & session binding engine** with deterministic `~init()` / `deinit()` RAII and zero memory leaks (`DebugAllocator` verified).

## Features

- **Omnichannel Inbound Normalization (`ChannelKind`, `InboundMessageInput`, `NormalizedEnvelope`)**:
  Unifies Telegram, Discord, Slack, WhatsApp, WebChat, Email, and CustomWebhook payloads into a deterministic normalized envelope with zero-allocation slash command parsing (`parseSlashCommand`: `/new`, `/reset`, `/model`, `/stop`, `/status`, custom `/cmd`, plus `@bot` suffix stripping).
- **Multi-Tenant Channel Registry, Pairing & Access Control (`ChannelRouterHub`)**:
  Strict per-tenant isolation with channel registration (`registerChannel`), DM policies (`Open`, `Pairing`, `AllowlistOnly`), sender allowlist/denylist (`allowPeer`, `denyPeer`), deterministic Pairing Code issuance & redemption (`issuePairingCode`, `redeemPairingCode`), and sliding-window `(channel, account_id, message_id)` deduplication (`DuplicateMessage`).
- **Deterministic Sticky Session Routing (`routeInbound`, `rebindSession`, `resetSession`, `lookupSession`)**:
  Deterministically maps `(tenant_id, channel, account_id, peer_id, thread_id) -> agent_session_id` with automatic `/reset` and `/new` session rotation and hot agent rebinding.
- **UTF-8 & Markdown Code-Fence Aware Smart Chunker (`chunkMessageForChannel`, `chunkMessageWithLimit`)**:
  Enforces per-channel byte limits (Telegram `4096B`, Discord `2000B`, Slack `3000B`, WhatsApp `4096B`, WebChat `16384B`, Email `65536B`, Webhook `32768B`), never splits multi-byte UTF-8 codepoints, prefers paragraph/line/space boundaries, and automatically closes/re-opens Markdown ```` ``` ```` code fences with their language tag across chunk boundaries.
- **Outbound Delivery Queue, Exponential Backoff Retry & DLQ**:
  Idempotent enqueueing (`enqueueOutbound`, `enqueueChunkedOutbound`), due-delivery polling (`pollDueDeliveries`), acknowledgement (`ackDelivery`), exponential backoff failure rescheduling (`failDelivery`), automatic Dead-Letter Queue (DLQ) transition, and manual replay (`listDeadLetters`, `replayDeadLetter`, `purgeDeadLetter`).
- **RFC 8878 Zstd (`"CHR1"`) Tamper-Evident State Archive**:
  Full-hub and single-tenant Zstd snapshots (`exportArchive`, `exportTenantArchive`, `importArchive`, `inspectArchiveHeader`) with a 36-byte dual FNV-1a64 self-verifying header, single-bit tamper detection (`ChecksumMismatch`), and atomic restore.

## Quick Start

```cp
const std = @import("std");
import {
    ChannelKind,
    DmPolicy,
    ChannelEndpointConfig,
    InboundMessageInput,
    OutboundMessageInput,
    ChannelRouterHub,
    chunkMessageForChannel,
} from "@cap/agent-channel-router";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    let hub = ChannelRouterHub.init(alloc);
    defer hub.deinit();

    // 1. Register a tenant Telegram bot with Pairing DM policy
    hub.registerChannel(ChannelEndpointConfig {
        tenant_id: "acme",
        channel: .Telegram,
        account_id: "tg-main",
        default_agent_id: "support-agent",
        dm_policy: .Pairing,
        created_at_ms: 1_700_000_000_000,
    })?;

    // 2. Issue and redeem a pairing code for peer "user-42"
    let ticket = hub.issuePairingCode(alloc, "acme", .Telegram, "tg-main", "user-42", 1_700_000_000_000, 900_000)?;
    defer ticket.deinit();
    hub.redeemPairingCode("acme", ticket.code, "user-42", 1_700_000_010_000)?;

    // 3. Route inbound message deterministically to an agent session
    let decision = hub.routeInbound(alloc, InboundMessageInput {
        tenant_id: "acme",
        channel: .Telegram,
        account_id: "tg-main",
        peer_id: "user-42",
        thread_id: "topic-1",
        message_id: "msg-001",
        text: "Hello from Telegram!",
        timestamp_ms: 1_700_000_020_000,
    })?;
    defer decision.deinit();

    // 4. Smart-chunk a long reply for Discord (2000B limit, UTF-8 & ``` fence safe)
    let chunks = chunkMessageForChannel(alloc, .Discord, "Long response...")?;
    defer chunks.deinit();

    // 5. Export tamper-evident Zstd ("CHR1") state snapshot
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```
