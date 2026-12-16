# `@cap/web-push`

纯 CP 实现的 RFC 8030 / RFC 8291 / RFC 8292 Web Push 与 VAPID 协议库（替代 `web-push` v3.6.7）。

- **零 C/FFI 依赖**：100% 纯 CP，零 `anyopaque`，确定性内存管理。
- **零拷贝订阅解析**：`parseSubscriptionJson` 严格解析并校验 `https://` `endpoint` 与非空 Base64URL `keys.p256dh` / `keys.auth`。
- **RFC 8292 VAPID JWT 与认证头**：`extractOrigin`、`buildVapidJwtUnsigned`（`{"typ":"JWT","alg":"ES256"}` + `{"aud","exp","sub"}`）与 `buildVapidAuthHeader`（`vapid t=<jwt>, k=<pub>`）。
- **RFC 8030 推送请求头与 4KB 载荷校验**：`buildPushRequestHeaders` 输出 `TTL`、`Urgency`、`Topic`、`Content-Encoding`（默认 `aes128gcm`）和 `Authorization`，内置 CRLF 注入防护；`validatePayloadSize` 强制执行 RFC 8291 4096 字节上限。

## 快速上手

```ts
const std = @import("std");
import {
    PushUrgency,
    parseSubscriptionJson,
    extractOrigin,
    buildVapidJwtUnsigned,
    buildVapidAuthHeader,
    buildPushRequestHeaders,
    validatePayloadSize,
} from "@cap/web-push";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let sub = parseSubscriptionJson(sub_json)?;
    let aud = extractOrigin(sub.endpoint)?;
    let unsigned_jwt = buildVapidJwtUnsigned(alloc, aud, "mailto:ops@example.com", 1735689600)?;
    defer alloc.free(unsigned_jwt);

    let auth = buildVapidAuthHeader(alloc, signed_jwt, vapid_pub_b64url)?;
    defer alloc.free(auth);

    validatePayloadSize(payload)?;
    let headers = buildPushRequestHeaders(alloc, sub, auth, 3600, PushUrgency.High, "alerts", "aes128gcm")?;
    defer alloc.free(headers);
}
```

## 许可证

MIT
