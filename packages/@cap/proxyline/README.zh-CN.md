# `@cap/proxyline`

纯 CP 实现的零信任 LLM 出口白名单、边缘端密钥占位符注入、RFC 9110 HTTP `CONNECT` 隧道（BYO-Proxy Tier 4），以及 CapClaw User-Edge Relay WebSocket JSON 线协议（替代 `@openclaw/proxyline`）。

- **零 C/外部依赖**：100% 纯 CP 实现，零 `anyopaque`，64 槽定长内联白名单表（免堆分配）。
- **零信任 LLM 出口白名单**：`AllowlistPolicy` 内置官方 LLM 主机（`api.openai.com`、`api.anthropic.com`、`generativelanguage.googleapis.com`、`api.deepseek.com`、`openrouter.ai`、`localhost`、`127.0.0.1`），支持大小写不敏感精确匹配与点边界子域匹配，拒绝 SSRF 元数据 IP、后缀/用户信息伪造及控制字符。
- **边缘端零信任密钥替换**：`injectLocalSecret` 在用户边缘设备出口前将 `{{LOCAL_OAUTH_TOKEN}}` / `{{LOCAL_API_KEY}}` 占位符替换为真实凭证，服务端全程不接触明文 OAuth Token，并阻断 CR/LF 头部注入。
- **RFC 9110 HTTP CONNECT 隧道**：`buildHttpConnectRequest` 与 `parseHttpConnectResponseStatus` 提供标准代理隧道握手与状态码解析（如 `200` / `407`）。
- **User-Edge Relay 线协议**：`encodeRelayFrameJson` 与零拷贝 `decodeRelayFrameJson` 实现服务端与 `capclaw-relay` 边缘节点间的紧凑 JSON 帧编解码（`LlmFetch`、`SseChunk`、`FetchDone`、`FetchError`、`Heartbeat`、`RegisterEdge`）。

## 快速上手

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

## 核心 API

- `ProxyError`：`HostNotAllowed` / `InvalidUrl` / `InvalidFrame` / `TokenPlaceholderNotFound` / `ConnectFormatError` / `OutOfMemory`
- `AllowlistPolicy`：`init()` / `initStrictCloud()` / `initEmpty()` / `addHost(host)` / `isHostAllowed(host)` / `enforceHost(host)` / `extractAndCheckUrl(url)`
- `injectLocalSecret(alloc, header_value, placeholder, real_secret): ([]u8)!`
- `buildHttpConnectRequest(alloc, target_host, target_port, proxy_auth_b64): ([]u8)!`
- `parseHttpConnectResponseStatus(resp): u16!`
- `RelayFrameKind`：`LlmFetch` / `SseChunk` / `FetchDone` / `FetchError` / `Heartbeat` / `RegisterEdge`
- `relayFrameKindToStr(kind)` / `parseRelayFrameKind(s)`
- `RelayFrame`：`kind`、`request_id`、`tenant_id`、`url`、`method`、`payload`、`status_code`
- `encodeRelayFrameJson(alloc, frame): ([]u8)!`
- `decodeRelayFrameJson(json): RelayFrame!`

## 许可证

MIT（对标 `@openclaw/proxyline@0.4.3`）
