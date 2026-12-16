// End-to-end test suite for @cap/web-push (RFC 8030 / 8291 / 8292 Web Push & VAPID)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MAX_PAYLOAD_BYTES,
    WebPushError,
    PushUrgency,
    PushSubscription,
    VapidDetails,
    validateVapidSubject,
    extractOrigin,
    validatePayloadSize,
    parseSubscriptionJson,
    base64UrlEncode,
    buildVapidJwtUnsigned,
    buildVapidAuthHeader,
    buildPushRequestHeaders,
} from "@cap/web-push";

test("1. @cap/web-push — parseSubscriptionJson parses valid subscription and rejects invalid inputs", () => {
    const valid_json =
        "{\"endpoint\":\"https://fcm.googleapis.com/fcm/send/abc123\",\"expirationTime\":null,\"keys\":{\"p256dh\":\"BNcRdreALRFXTkOOUHK1EtK2wtaz5Ry4YfYCA_0QTpQtUbVlUls0VJXg7A8u-Ts1XbjhazAkj7I99e8QcYP7DkM\",\"auth\":\"tBHItJI5svbpez7KI4CCXg\"}}";
    const sub = parseSubscriptionJson(valid_json)?;
    expect(std.mem.eql(u8, sub.endpoint, "https://fcm.googleapis.com/fcm/send/abc123")).toBe(true);
    expect(std.mem.eql(u8, sub.p256dh_b64url, "BNcRdreALRFXTkOOUHK1EtK2wtaz5Ry4YfYCA_0QTpQtUbVlUls0VJXg7A8u-Ts1XbjhazAkj7I99e8QcYP7DkM")).toBe(true);
    expect(std.mem.eql(u8, sub.auth_b64url, "tBHItJI5svbpez7KI4CCXg")).toBe(true);

    // Reject non-https endpoint
    let rejected_http = false;
    let _e1 = parseSubscriptionJson("{\"endpoint\":\"http://push.example.com/1\",\"keys\":{\"p256dh\":\"abc\",\"auth\":\"def\"}}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidEndpoint")) {
            rejected_http = true;
        }
        PushSubscription {}
    };
    expect(rejected_http).toBe(true);

    // Reject missing keys.auth
    let rejected_keys = false;
    let _e2 = parseSubscriptionJson("{\"endpoint\":\"https://push.example.com/1\",\"keys\":{\"p256dh\":\"abc\"}}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidSubscription")) {
            rejected_keys = true;
        }
        PushSubscription {}
    };
    expect(rejected_keys).toBe(true);

    // Reject empty keys.p256dh
    let rejected_empty = false;
    let _e3 = parseSubscriptionJson("{\"endpoint\":\"https://push.example.com/1\",\"keys\":{\"p256dh\":\"\",\"auth\":\"def\"}}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidSubscription")) {
            rejected_empty = true;
        }
        PushSubscription {}
    };
    expect(rejected_empty).toBe(true);

    // Reject malformed JSON
    let rejected_bad_json = false;
    let _e4 = parseSubscriptionJson("{invalid") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidSubscription")) {
            rejected_bad_json = true;
        }
        PushSubscription {}
    };
    expect(rejected_bad_json).toBe(true);
});

test("2. @cap/web-push — extractOrigin extracts https origin with or without port and rejects invalid URLs", () => {
    const o1 = extractOrigin("https://fcm.googleapis.com/fcm/send/token123?foo=bar")?;
    expect(std.mem.eql(u8, o1, "https://fcm.googleapis.com")).toBe(true);

    const o2 = extractOrigin("https://updates.push.services.mozilla.com:8443/wpush/v2/xyz")?;
    expect(std.mem.eql(u8, o2, "https://updates.push.services.mozilla.com:8443")).toBe(true);

    const o3 = extractOrigin("https://push.example.org")?;
    expect(std.mem.eql(u8, o3, "https://push.example.org")).toBe(true);

    let bad_origin = false;
    let _e = extractOrigin("http://insecure.example.org/push") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidEndpoint")) {
            bad_origin = true;
        }
        ""
    };
    expect(bad_origin).toBe(true);
});

test("3. @cap/web-push — buildVapidJwtUnsigned and buildVapidAuthHeader follow RFC 8292", () => {
    let alloc = std.heap.page_allocator;

    expect(validateVapidSubject("mailto:admin@example.com")).toBe(true);
    expect(validateVapidSubject("https://example.com")).toBe(true);
    expect(validateVapidSubject("http://example.com")).toBe(false);
    expect(validateVapidSubject("mailto:invalid")).toBe(false);

    const unsigned = buildVapidJwtUnsigned(
        alloc,
        "https://fcm.googleapis.com",
        "mailto:ops@example.com",
        1735689600,
    )?;
    defer alloc.free(unsigned);

    // Header {"typ":"JWT","alg":"ES256"} in unpadded Base64URL:
    const expected_header = "eyJ0eXAiOiJKV1QiLCJhbGciOiJFUzI1NiJ9";
    // Payload {"aud":"https://fcm.googleapis.com","exp":1735689600,"sub":"mailto:ops@example.com"}
    const expected_payload_json = "{\"aud\":\"https://fcm.googleapis.com\",\"exp\":1735689600,\"sub\":\"mailto:ops@example.com\"}";
    const expected_payload_b64 = base64UrlEncode(alloc, expected_payload_json)?;
    defer alloc.free(expected_payload_b64);

    const dot_idx = std.mem.indexOfScalar(u8, unsigned, '.') orelse 0;
    expect_eq(dot_idx, expected_header.len);
    expect(std.mem.eql(u8, unsigned[0..dot_idx], expected_header)).toBe(true);
    expect(std.mem.eql(u8, unsigned[(dot_idx + 1)..unsigned.len], expected_payload_b64)).toBe(true);

    // Reject invalid VAPID subject
    let bad_sub = false;
    let _es = buildVapidJwtUnsigned(alloc, "https://fcm.googleapis.com", "ftp://bad", 1735689600) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidVapidSubject")) {
            bad_sub = true;
        }
        alloc.alloc(u8, 0) catch unreachable
    };
    expect(bad_sub).toBe(true);

    // Authorization header formatting
    const auth = buildVapidAuthHeader(alloc, "hdr.pay.sig123", "BPubKey_Base64Url-99")?;
    defer alloc.free(auth);
    expect(std.mem.eql(u8, auth, "vapid t=hdr.pay.sig123, k=BPubKey_Base64Url-99")).toBe(true);

    // Struct initialization check for VapidDetails
    const vd = VapidDetails {
        subject: "mailto:ops@example.com",
        public_key_b64url: "BPubKey_Base64Url-99",
        private_key_b64url: "PrivKey_Base64Url-00",
        expiration_sec: 1735689600,
    };
    expect_eq(vd.expiration_sec, 1735689600 as i64);
});

test("4. @cap/web-push — buildPushRequestHeaders formats RFC 8030 headers and validates TTL/Topic", () => {
    let alloc = std.heap.page_allocator;
    const sub = PushSubscription {
        endpoint: "https://fcm.googleapis.com/fcm/send/abc",
        p256dh_b64url: "BNcRdreALRFXTkOOUHK1EtK2wtaz5Ry4YfYCA_0QTpQ",
        auth_b64url: "tBHItJI5svbpez7KI4CCXg",
    };

    const headers = buildPushRequestHeaders(
        alloc,
        sub,
        "vapid t=a.b.c, k=PUBKEY",
        86400,
        PushUrgency.High,
        "sync_topic-1",
        "",
    )?;
    defer alloc.free(headers);

    const expected =
        "TTL: 86400\r\n" ++
        "Urgency: high\r\n" ++
        "Topic: sync_topic-1\r\n" ++
        "Content-Encoding: aes128gcm\r\n" ++
        "Authorization: vapid t=a.b.c, k=PUBKEY\r\n";
    expect(std.mem.eql(u8, headers, expected)).toBe(true);

    // Omitting Topic and Authorization
    const minimal = buildPushRequestHeaders(
        alloc,
        sub,
        "",
        0,
        PushUrgency.VeryLow,
        "",
        "aesgcm",
    )?;
    defer alloc.free(minimal);
    const expected_min =
        "TTL: 0\r\n" ++
        "Urgency: very-low\r\n" ++
        "Content-Encoding: aesgcm\r\n";
    expect(std.mem.eql(u8, minimal, expected_min)).toBe(true);

    // Reject negative TTL
    let bad_ttl = false;
    let _et = buildPushRequestHeaders(alloc, sub, "", -1, PushUrgency.Normal, "", "") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidTtl")) {
            bad_ttl = true;
        }
        alloc.alloc(u8, 0) catch unreachable
    };
    expect(bad_ttl).toBe(true);
});

test("5. @cap/web-push — validatePayloadSize enforces RFC 8291 4096-byte ceiling", () => {
    let ok_buf: [4096]u8 = undefined;
    let i: usize = 0;
    while (i < ok_buf.len) {
        ok_buf[i] = 'a';
        i += 1;
    }
    expect_eq(MAX_PAYLOAD_BYTES, 4096 as usize);
    validatePayloadSize(&ok_buf)?;

    let too_big: [4097]u8 = undefined;
    let j: usize = 0;
    while (j < too_big.len) {
        too_big[j] = 'b';
        j += 1;
    }
    let rejected = false;
    validatePayloadSize(&too_big) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "PayloadTooLarge")) {
            rejected = true;
        }
    };
    expect(rejected).toBe(true);
});
