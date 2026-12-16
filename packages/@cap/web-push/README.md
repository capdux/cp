# `@cap/web-push`

Pure-CP RFC 8030 / RFC 8291 / RFC 8292 Web Push & VAPID protocol library (replaces `web-push` v3.6.7).

- **Zero native/C dependencies**: 100% pure CP, zero `anyopaque`, zero heap leaks.
- **Zero-copy subscription parser**: `parseSubscriptionJson` strictly parses and validates `https://` `endpoint` and base64url `keys.p256dh` / `keys.auth` without allocating.
- **RFC 8292 VAPID JWT & Authorization**: `extractOrigin`, `buildVapidJwtUnsigned`, and `buildVapidAuthHeader` generate spec-compliant `ES256` JWT signing inputs and `vapid t=<jwt>, k=<pub>` headers.
- **RFC 8030 Push headers & RFC 8291 payload guard**: `buildPushRequestHeaders` formats `TTL`, `Urgency`, optional `Topic`, `Content-Encoding` (default `aes128gcm`), and `Authorization`, with CRLF-injection protection; `validatePayloadSize` enforces the 4096-byte ceiling.

## Quick Start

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

    // Sign `unsigned_jwt` with ES256 and append `.signature_b64url`, then:
    let auth = buildVapidAuthHeader(alloc, signed_jwt, vapid_pub_b64url)?;
    defer alloc.free(auth);

    validatePayloadSize(payload)?;
    let headers = buildPushRequestHeaders(alloc, sub, auth, 3600, PushUrgency.High, "alerts", "aes128gcm")?;
    defer alloc.free(headers);
}
```

## API

- `MAX_PAYLOAD_BYTES` (`4096`), `MAX_TOPIC_LEN` (`32`)
- `WebPushError` — `InvalidEndpoint | InvalidSubscription | InvalidVapidSubject | InvalidTtl | PayloadTooLarge | CryptoFailed | OutOfMemory`
- `PushUrgency` — `VeryLow | Low | Normal | High` (`.asHeaderValue()`)
- `PushSubscription` — `endpoint`, `p256dh_b64url`, `auth_b64url`
- `VapidDetails` — `subject`, `public_key_b64url`, `private_key_b64url`, `expiration_sec`
- `validateVapidSubject(subject): bool`
- `extractOrigin(endpoint): ([]const u8)!`
- `validatePayloadSize(payload): void!`
- `parseSubscriptionJson(json): PushSubscription!`
- `base64UrlEncode(alloc, data): ([]u8)!`
- `buildVapidJwtUnsigned(alloc, audience, subject, exp_sec): ([]u8)!`
- `buildVapidAuthHeader(alloc, jwt_signed, public_key_b64url): ([]u8)!`
- `buildPushRequestHeaders(alloc, sub, vapid_auth_header, ttl_sec, urgency, topic, content_encoding): ([]u8)!`

## License

MIT (Inspired by [web-push](https://github.com/web-push-libs/web-push))
