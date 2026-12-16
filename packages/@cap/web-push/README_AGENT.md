# `@cap/web-push` (Agent Quick Reference)

- **Origin**: Replaces `web-push@3.6.7` (`MIT`); 100% pure CP, zero C/FFI deps, zero `anyopaque`.
- **Import**: `import { MAX_PAYLOAD_BYTES, MAX_TOPIC_LEN, WebPushError, PushUrgency, PushSubscription, VapidDetails, validateVapidSubject, extractOrigin, validatePayloadSize, parseSubscriptionJson, base64UrlEncode, buildVapidJwtUnsigned, buildVapidAuthHeader, buildPushRequestHeaders } from "@cap/web-push";`
- **Subscription**: `parseSubscriptionJson(json): PushSubscription!` (zero-copy; requires `https://` endpoint and non-empty base64url `keys.p256dh`/`keys.auth`); `extractOrigin(endpoint): ([]const u8)!` (`https://host[:port]`).
- **VAPID (RFC 8292)**: `validateVapidSubject(sub)` (`mailto:` or `https://`); `buildVapidJwtUnsigned(alloc, aud, sub, exp_sec)` (`base64url({"typ":"JWT","alg":"ES256"}).base64url({"aud","exp","sub"})`); `buildVapidAuthHeader(alloc, jwt_signed, pub_b64url)` (`vapid t=<jwt>, k=<pub>`).
- **Headers & Guard (RFC 8030/8291)**: `buildPushRequestHeaders(alloc, sub, vapid_auth_header, ttl_sec, urgency, topic, content_encoding)` (CRLF-delimited `TTL`, `Urgency`, optional `Topic`, `Content-Encoding` default `aes128gcm`, optional `Authorization`); `validatePayloadSize(payload)` (`<= 4096` bytes, else `WebPushError.PayloadTooLarge`). Caller frees returned `[]u8` slices.
