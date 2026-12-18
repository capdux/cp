# `@cap/agent-webhook-sink`

Pure-CP, zero-FFI, deterministic `~init()` / `deinit()` RAII multi-tenant outbound webhook delivery engine with strict SSRF protection, HMAC-SHA256 replay-resistant signing, wildcard fan-out, exponential backoff, circuit breaking, and RFC 8878 Zstd (`"WHK1"`) dead-letter archiving.

## Core Capabilities

1. **Strict Outbound SSRF Firewall (`validateWebhookUrl` / `UrlValidationOptions`)**
   - Enforces `https://` by default (optional `allow_insecure_http_for_test` flag for local test harnesses).
   - Blocks embedded credentials (`user:pass@host`), control/whitespace characters, numeric IP obfuscation, `localhost` / `*.localhost` / `*.local` / `*.internal`, private/reserved IPv4 CIDRs (`0.0.0.0/8`, `10.0.0.0/8`, `100.64.0.0/10`, `127.0.0.0/8`, `169.254.0.0/16` including cloud metadata `169.254.169.254`, `172.16.0.0/12`, `192.168.0.0/16`, `224.0.0.0/4`), and private/link-local/loopback/IPv4-mapped IPv6 literals (`[::]`, `[::1]`, `[fe80::/10]`, `[fc00::/7]`, `[ff00::/8]`, `[::ffff:127.0.0.1]`).
2. **HMAC-SHA256 Replay-Resistant Signing & Constant-Time Verification (`signWebhookPayload` / `verifyWebhookSignature`)**
   - Uses `std.crypto.auth.hmac.sha2.HmacSha256` to emit standard `t=<epoch_sec>,v1=<hex_sig>` headers over `"<epoch_sec>.<payload>"`.
   - Enforces configurable timestamp skew (`max_skew_sec`) and branchless constant-time 64-byte hex digest verification.
3. **Multi-Tenant Subscription Routing, Exponential Backoff & Circuit Breaker (`WebhookSinkHub`)**
   - Strictly isolates endpoints, delivery queues, and dead letters by `tenant_id`.
   - Supports exact event matching and trailing-wildcard prefix subscriptions (`"agent.*"`, `"*"`).
   - `enqueueEvent` fans out to all matching `Active` endpoints; `claimDueDeliveries` claims due work with fresh HMAC-SHA256 headers; `recordDeliverySuccess` resets failure streaks; `recordDeliveryFailure` computes capped exponential backoff (`base_delay_ms * 2^(attempt-1)`) with deterministic FNV-1a jitter, moves exhausted deliveries to `DeadLetter`, and opens the circuit breaker (`EndpointStatus.CircuitOpen`) at `circuit_breaker_threshold`.
4. **RFC 8878 Zstd (`"WHK1"`) Tenant Archive & Dead-Letter Replay (`exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader` / `replayDeadLetters`)**
   - Wraps a 36-byte `"WHK1"` dual FNV-1a self-verifying frame compressed via `cap:pack`, losslessly restoring tenant endpoints and dead letters across hub instances and replaying dead letters back into active delivery.

## Quick Example

```cp
import {
    WebhookSinkHub,
    EndpointConfig,
    verifyWebhookSignature,
} from "@cap/agent-webhook-sink";

let hub = WebhookSinkHub.init(alloc);
defer hub.deinit();

const filters: []const []const u8 = &.{ "agent.*" };
hub.registerEndpoint(EndpointConfig {
    endpoint_id: "ep-prod",
    tenant_id: "tenant-acme",
    url: "https://hooks.example.com/v1/agent-events",
    secret: "whsec_super_secret_key",
    event_filters: filters,
})?;

* = hub.enqueueEvent("tenant-acme", "agent.run.completed", "{\"ok\":true}", 1_700_000_000_000)?;
let batch = hub.claimDueDeliveries(alloc, 1_700_000_000_000, 10)?;
defer batch.deinit();

verifyWebhookSignature(
    "whsec_super_secret_key",
    batch.items.items[0].payload,
    batch.items.items[0].signature_header,
    1_700_000_000,
    300,
)?;
hub.recordDeliverySuccess(batch.items.items[0].delivery_id, 1_700_000_000_100)?;
```

## Testing

```bash
cap test -m cap/test/testCapAgentWebhookSink.cp
```
