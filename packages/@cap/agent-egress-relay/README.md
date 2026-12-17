# `@cap/agent-egress-relay`

Pure-CP, zero-C/FFI multi-tenant **BYO-Edge LLM Egress Relay & Anti-Ban Control Plane** with ChaCha20-Poly1305 AEAD binary tunnel framing, deterministic `~init()` / `deinit()` RAII, and zero memory leaks under `std.heap.DebugAllocator`.

## Why This Exists

When 10,000+ multi-tenant CapClaw/CapCode Agents run on a single Capdux server, routing all LLM API traffic through one datacenter IP triggers upstream IP bans and account blocks. `@cap/agent-egress-relay` lets each tenant bring their own residential or enterprise egress edge (`HomeRouter`, `DesktopDaemon`, `BrowserExtension`, `MobileCompanion`, or `ByoProxy`) over an end-to-end encrypted reverse tunnel.

## Features

- **Authenticated Binary Tunnel Framing (`encodeEncryptedFrame` / `decodeEncryptedFrame`)**:
  - Compact `"CRLY"` (`0x43524C59`) wire frame with 34-byte big-endian header (`magic`, `version`, `kind`, `stream_id`, `seq`, `nonce`, `payload_len`) and 16-byte Poly1305 authentication tag.
  - Uses `std.crypto.aead.chacha_poly.ChaCha20Poly1305` with the entire 34-byte header bound as AAD so user OAuth Bearer tokens and LLM prompts remain end-to-end encrypted across any intermediate relay, and any header/ciphertext bit-flip is rejected with `RelayError.AuthFailed`.
  - Supports `HttpRequest`, `SseChunk`, `SseDone`, `Heartbeat`, `Error`, and `Cancel` frames.
- **Multi-Tenant Egress Control Plane (`EgressRelayHub`)**:
  - Strict tenant isolation: tenant A can never observe or route through tenant B's edge nodes.
  - EWMA latency & health scoring (`0.3 * sample + 0.7 * prev`) via `heartbeat` and `recordSuccess`.
  - Tiered automatic failover: healthy `EdgeNode` (preferring matching `region` + lowest EWMA latency + available `active_streams < max_streams`) -> `TenantByoProxy` -> `DirectFallback` (or `RelayError.NoAvailableRoute` in strict edge-only mode).
  - 3-strike per-node circuit breaker with configurable cooldown window (`recordFailure` / `recordSuccess`), stale heartbeat eviction (`evictStaleNodes`), node revocation with `secureZero` secret wiping (`revokeNode`), and full tenant teardown (`evictTenant`).
- **Zstd-Compressed Relay Audit Logs (`exportAuditZstd` / `importAuditZstd`)**:
  - Encodes routing decisions (`tenant_id`, `node_id`, `decision`, `latency_ms`, `timestamp_ms`) into compact `"CRA1"` binary frames and compresses via `cap:pack` (`zstdCompressWithLevel` / `zstdDecompress`).

## Quick Example

```cp
const std = @import("std");
import {
    EgressRelayHub,
    EdgeKind,
    RelayFrameKind,
    encodeEncryptedFrame,
    decodeEncryptedFrame,
} from "@cap/agent-egress-relay";

const alloc = std.heap.page_allocator;
let hub = EgressRelayHub.init(alloc);
defer hub.deinit();

const key: [32]u8 = @splat(0x42);
hub.registerNode("tenant-acme", "home-gw-1", .HomeRouter, "us-west", key, 8, 1_000)?;
hub.heartbeat("tenant-acme", "home-gw-1", 18.5, 1_500)?;

const route = hub.selectRoute("tenant-acme", "us-west", 2_000, false)?;
const nonce: [12]u8 = @splat(0x01);
const frame = encodeEncryptedFrame(alloc, key, .HttpRequest, 1, 0, nonce, "{\"model\":\"claude-sonnet-4\"}")?;
defer alloc.free(frame);

let decoded = decodeEncryptedFrame(alloc, key, frame)?;
defer decoded.deinit(alloc);
hub.recordSuccess("tenant-acme", route.node_id, 21.0, 2_021)?;
```

## License

MIT
