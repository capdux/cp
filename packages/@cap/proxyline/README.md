# `@cap/proxyline`

Pure-CP zero-trust LLM egress allowlist, edge secret placeholder injection, RFC 9110 HTTP `CONNECT` tunneling (BYO-Proxy Tier 4), and CapClaw User-Edge Relay WebSocket JSON wire protocol (replaces `@openclaw/proxyline`).

- **Zero native/C dependencies**: 100% pure CP, zero `anyopaque`, fixed inline allowlist table (zero heap allocation).
- **Zero-trust LLM egress allowlist**: `AllowlistPolicy` permits official LLM hosts (`api.openai.com`, `api.anthropic.com`, `generativelanguage.googleapis.com`, `api.deepseek.com`, `openrouter.ai`, `localhost`, `127.0.0.1`) with case-insensitive exact or dot-bounded subdomain matching while rejecting SSRF metadata IPs, suffix/userinfo spoofing, and control characters.
- **Zero-trust edge secret injection**: `injectLocalSecret` replaces `{{LOCAL_OAUTH_TOKEN}}` / `{{LOCAL_API_KEY}}` placeholders on the user's edge device immediately before egress so servers never see plaintext user credentials.
- **RFC 9110 HTTP CONNECT tunneling**: `buildHttpConnectRequest` and `parseHttpConnectResponseStatus` implement standard HTTP proxy tunneling for BYO-Proxy Tier 4.
- **User-Edge Relay wire protocol**: `encodeRelayFrameJson` and zero-copy `decodeRelayFrameJson` serialize compact JSON frames (`LlmFetch`, `SseChunk`, `FetchDone`, `FetchError`, `Heartbeat`, `RegisterEdge`) between Capdux/CapClaw servers and edge `capclaw-relay` nodes.

## Quick Start

```ts
const std = @import("std");
import {
    AllowlistPolicy,
    injectLocalSecret,
    buildHttpConnectRequest,
    parseHttpConnectResponseStatus,
    RelayFrameKind,
    RelayFrame,
    encodeRelayFrameJson,
    decodeRelayFrameJson,
} from "@cap/proxyline";

pub fn main(): void! {
    const alloc = std.heap.page_allocator;
    const policy = AllowlistPolicy.init();
    const host = policy.extractAndCheckUrl("https://api.openai.com/v1/chat/completions")?;

    const auth = injectLocalSecret(alloc, "Bearer {{LOCAL_OAUTH_TOKEN}}", "{{LOCAL_OAUTH_TOKEN}}", "edge_secret")?;
    defer alloc.free(auth);

    const connect_req = buildHttpConnectRequest(alloc, host, 443, "")?;
    defer alloc.free(connect_req);
    const status = parseHttpConnectResponseStatus("HTTP/1.1 200 Connection Established\r\n\r\n")?;

    const frame_json = encodeRelayFrameJson(alloc, RelayFrame {
        kind: RelayFrameKind.LlmFetch,
        request_id: "req_1",
        tenant_id: "tenant_a",
        url: "https://api.openai.com/v1/chat/completions",
        method: "POST",
        status_code: status,
    })?;
    defer alloc.free(frame_json);
    const decoded = decodeRelayFrameJson(frame_json)?;
    * = decoded;
}
```

## API

- `ProxyError` — `HostNotAllowed | InvalidUrl | InvalidFrame | TokenPlaceholderNotFound | ConnectFormatError | OutOfMemory`
- `AllowlistPolicy` — `init()` / `initStrictCloud()` / `initEmpty()` / `addHost(host)` / `isHostAllowed(host)` / `enforceHost(host)` / `extractAndCheckUrl(url)`
- `injectLocalSecret(alloc, header_value, placeholder, real_secret): ([]u8)!`
- `buildHttpConnectRequest(alloc, target_host, target_port, proxy_auth_b64): ([]u8)!`
- `parseHttpConnectResponseStatus(resp): u16!`
- `RelayFrameKind` — `LlmFetch | SseChunk | FetchDone | FetchError | Heartbeat | RegisterEdge`
- `relayFrameKindToStr(kind)` / `parseRelayFrameKind(s)`
- `RelayFrame` — `kind`, `request_id`, `tenant_id`, `url`, `method`, `payload`, `status_code`
- `encodeRelayFrameJson(alloc, frame): ([]u8)!`
- `decodeRelayFrameJson(json): RelayFrame!`

## License

MIT (Replaces `@openclaw/proxyline@0.4.3`)
