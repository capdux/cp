# `@cap/agent-gateway`

Pure-CP, zero-C/FFI multi-tenant **Agent Channel Gateway & Session Router** with deterministic `~init()` / `deinit()` RAII and zero memory leaks under `std.heap.DebugAllocator`.

## Features

- **Channel Normalization & UTF-8-Safe Chunking**:
  - `ChannelKind` (`Slack`, `Discord`, `Telegram`, `WebChat`, `Webhook`, `Cli`) with real platform byte limits (`Slack` 4000B, `Discord` 2000B, `Telegram` 4096B, `WebChat` 16384B).
  - `InboundEnvelope` and `OutboundEnvelope` unified wire models.
  - `splitForChannel(alloc, channel, text)` guarantees every chunk fits within the platform byte limit and never splits inside a multibyte UTF-8 sequence (CJK, emoji, etc.).
- **Constant-Time Webhook Signature Verification**:
  - `verifyWebhookHmacSha256(secret, payload, expected_hex)` using `std.crypto.auth.hmac.sha2.HmacSha256` and constant-time digest comparison.
  - `verifySlackSignature(secret, timestamp_str, body, sig_v0, now_sec, max_skew_sec)` validating Slack `v0=<hex>` signatures and enforcing replay-window bounds (`ReplayWindowExceeded`).
- **Multi-Tenant Rate Limiting & Sticky Actor Session Routing (`GatewayRouter`)**:
  - Per-tenant fixed-point integer token-bucket rate limiter (`registerTenant`, `RateLimited`).
  - Per-tenant bounded idempotency deduplication ring (`DuplicateEvent`).
  - Sticky `(tenant_id, channel, thread_id) -> actor_slot_id` session affinity with `max_sessions` quota isolation (`SessionLimitReached`) and per-tenant metrics (`getTenantMetrics`).
- **Zstd-Compressed Offline Dead-Letter Queue (`DeadLetterQueue`)**:
  - Uses `cap:pack` (`zstdCompressWithLevel` / `zstdDecompress`) to compress offline `OutboundEnvelope` payloads in-memory for ultra-low RAM multi-tenant Capdux hosting.
  - Supports FIFO per-tenant `drainTenant(alloc, tenant_id)`, `totalRawBytes()`, `totalCompressedBytes()`, and deterministic RAII cleanup.

## Quick Example

```cp
const std = @import("std");
import {
    ChannelKind,
    InboundEnvelope,
    OutboundEnvelope,
    GatewayRouter,
    DeadLetterQueue,
    splitForChannel,
    freeChunks,
    freeEnvelopes,
    verifySlackSignature,
} from "@cap/agent-gateway";

const alloc = std.heap.page_allocator;

let router = GatewayRouter.init(alloc);
defer router.deinit();

router.registerTenant("acme", 10, 20, 64)?;
const decision = router.routeInbound(InboundEnvelope {
    tenant_id: "acme",
    channel: .Slack,
    channel_user_id: "U12345",
    thread_id: "1700000000.000100",
    message_id: "msg-1",
    text: "Deploy v2 to staging",
    timestamp_ms: 1700000000000,
    idempotency_key: "evt-001",
}, 1700000000000)?;
```

## License

MIT
