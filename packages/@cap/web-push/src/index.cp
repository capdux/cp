// Source: web-push@3.6.7 (MIT)
// @cap/web-push — Pure-CP RFC 8030 / RFC 8291 / RFC 8292 Web Push & VAPID protocol library.
// Zero native/C dependencies, zero anyopaque, strict validation and CRLF-injection protection.

const std = @import("std");

/// Maximum encrypted/unencrypted Web Push payload size per RFC 8291 §4 (4096 bytes).
pub const MAX_PAYLOAD_BYTES: usize = 4096;

/// Maximum length of an RFC 8030 §5.4 `Topic` header value (32 URL-safe Base64 octets).
pub const MAX_TOPIC_LEN: usize = 32;

pub err WebPushError {
    InvalidEndpoint,
    InvalidSubscription,
    InvalidVapidSubject,
    InvalidTtl,
    PayloadTooLarge,
    CryptoFailed,
    OutOfMemory,
}

/// RFC 8030 §5.3 Push Message Urgency levels.
pub enum PushUrgency {
    VeryLow,
    Low,
    Normal,
    High,

    pub fn asHeaderValue(): []const u8 {
        return switch (_) {
            PushUrgency.VeryLow => "very-low",
            PushUrgency.Low => "low",
            PushUrgency.Normal => "normal",
            PushUrgency.High => "high",
        };
    }
}

/// Zero-copy representation of a Web Push `PushSubscription`.
/// String slices borrow directly from the input JSON buffer when returned by `parseSubscriptionJson`.
pub struct PushSubscription {
    endpoint: []const u8 = "",
    p256dh_b64url: []const u8 = "",
    auth_b64url: []const u8 = "",
}

/// VAPID identification and key material (RFC 8292).
pub struct VapidDetails {
    subject: []const u8 = "",
    public_key_b64url: []const u8 = "",
    private_key_b64url: []const u8 = "",
    expiration_sec: i64 = 0,
}

// ============================================================================
// Internal Character / Validation Helpers
// ============================================================================

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn isBase64UrlChar(c: u8): bool {
    return (c >= 'A' && c <= 'Z') ||
        (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '=';
}

fn isValidBase64Url(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < s.len) {
        if (!isBase64UrlChar(s[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn hasControlOrCrlf(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c < 0x20 || c == 0x7f) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn isValidHttpsUrl(url: []const u8): bool {
    const prefix = "https://";
    if (url.len <= prefix.len) {
        return false;
    }
    if (!std.mem.eql(u8, url[0..prefix.len], prefix)) {
        return false;
    }
    let i: usize = prefix.len;
    let host_len: usize = 0;
    while (i < url.len) {
        let c = url[i];
        if (c <= 0x20 || c >= 0x7f) {
            return false;
        }
        if (c == '/' || c == '?' || c == '#') {
            break;
        }
        host_len += 1;
        i += 1;
    }
    if (host_len == 0) {
        return false;
    }
    // Verify remaining URL bytes contain no whitespace or control characters.
    while (i < url.len) {
        let c = url[i];
        if (c <= 0x20 || c >= 0x7f) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validate a VAPID `sub` claim per RFC 8292 §2.1 (`mailto:<addr>` or `https://<origin>`).
pub fn validateVapidSubject(subject: []const u8): bool {
    if (subject.len == 0 || hasControlOrCrlf(subject)) {
        return false;
    }
    const mailto = "mailto:";
    if (subject.len > mailto.len && std.mem.eql(u8, subject[0..mailto.len], mailto)) {
        let addr = subject[mailto.len..subject.len];
        let has_at = false;
        let i: usize = 0;
        while (i < addr.len) {
            let c = addr[i];
            if (c <= 0x20 || c >= 0x7f) {
                return false;
            }
            if (c == '@') {
                if (i == 0 || i + 1 >= addr.len) {
                    return false;
                }
                has_at = true;
            }
            i += 1;
        }
        return has_at;
    }
    return isValidHttpsUrl(subject);
}

// ============================================================================
// Origin Extraction & Payload Size Validation
// ============================================================================

/// Extract the RFC 8292 VAPID `aud` origin (`https://<host>[:<port>]`) from a Push endpoint URL.
/// Rejects non-HTTPS endpoints or endpoints with empty host / control characters.
pub fn extractOrigin(endpoint: []const u8): ([]const u8)! {
    if (!isValidHttpsUrl(endpoint)) {
        return WebPushError.InvalidEndpoint;
    }
    const prefix_len: usize = 8; // "https://".len
    let i: usize = prefix_len;
    while (i < endpoint.len) {
        let c = endpoint[i];
        if (c == '/' || c == '?' || c == '#') {
            break;
        }
        i += 1;
    }
    if (i <= prefix_len) {
        return WebPushError.InvalidEndpoint;
    }
    return endpoint[0..i];
}

/// Validate that a push payload does not exceed the RFC 8291 4096-byte limit.
pub fn validatePayloadSize(payload: []const u8): void! {
    if (payload.len > MAX_PAYLOAD_BYTES) {
        return WebPushError.PayloadTooLarge;
    }
}

// ============================================================================
// Zero-Copy Subscription JSON Parser
// ============================================================================

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isJsonWs(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(): u8? {
        if (_.pos < _.src.len) {
            return _.src[_.pos];
        }
        return null;
    }

    fn parseStringSlice(*_): ([]const u8)! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return WebPushError.InvalidSubscription;
        }
        _.pos += 1;
        let start = _.pos;
        while (_.pos < _.src.len) {
            let c = _.src[_.pos];
            if (c == '"') {
                let slice = _.src[start.._.pos];
                _.pos += 1;
                return slice;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) {
                    return WebPushError.InvalidSubscription;
                }
                let esc = _.src[_.pos];
                if (esc == 'u') {
                    if (_.pos + 4 >= _.src.len) {
                        return WebPushError.InvalidSubscription;
                    }
                    let k: usize = 1;
                    while (k <= 4) {
                        if (!isHexDigit(_.src[_.pos + k])) {
                            return WebPushError.InvalidSubscription;
                        }
                        k += 1;
                    }
                    _.pos += 5;
                } else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                    _.pos += 1;
                } else {
                    return WebPushError.InvalidSubscription;
                }
                continue;
            }
            if (c < 0x20) {
                return WebPushError.InvalidSubscription;
            }
            _.pos += 1;
        }
        return WebPushError.InvalidSubscription;
    }

    fn skipValue(*_, depth: usize): void! {
        if (depth > 32) {
            return WebPushError.InvalidSubscription;
        }
        _.skipWs();
        let ch_opt = _.peek();
        if (ch_opt == null) {
            return WebPushError.InvalidSubscription;
        }
        let c = ch_opt.?;
        if (c == '"') {
            let _s = _.parseStringSlice()?;
            return;
        }
        if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                let _k = _.parseStringSlice()?;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ':') {
                    return WebPushError.InvalidSubscription;
                }
                _.pos += 1;
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return WebPushError.InvalidSubscription;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                }
                return WebPushError.InvalidSubscription;
            }
        }
        if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return WebPushError.InvalidSubscription;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                }
                return WebPushError.InvalidSubscription;
            }
        }
        if (c == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 4)], "true")) {
                _.pos += 4;
                return;
            }
            return WebPushError.InvalidSubscription;
        }
        if (c == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 5)], "false")) {
                _.pos += 5;
                return;
            }
            return WebPushError.InvalidSubscription;
        }
        if (c == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 4)], "null")) {
                _.pos += 4;
                return;
            }
            return WebPushError.InvalidSubscription;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            if (_.src[_.pos] == '-') {
                _.pos += 1;
            }
            let digits: usize = 0;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
                digits += 1;
            }
            if (digits == 0) {
                return WebPushError.InvalidSubscription;
            }
            if (_.pos < _.src.len && _.src[_.pos] == '.') {
                _.pos += 1;
                let frac: usize = 0;
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                    frac += 1;
                }
                if (frac == 0) {
                    return WebPushError.InvalidSubscription;
                }
            }
            if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
                _.pos += 1;
                if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                    _.pos += 1;
                }
                let exp_d: usize = 0;
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                    exp_d += 1;
                }
                if (exp_d == 0) {
                    return WebPushError.InvalidSubscription;
                }
            }
            return;
        }
        return WebPushError.InvalidSubscription;
    }
}

fn parseKeysObject(cur: *JsonCursor, sub: *PushSubscription): void! {
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return WebPushError.InvalidSubscription;
    }
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return;
    }
    while (true) {
        let key = cur.parseStringSlice()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return WebPushError.InvalidSubscription;
        }
        cur.pos += 1;
        cur.skipWs();
        if (std.mem.eql(u8, key, "p256dh")) {
            sub.p256dh_b64url = cur.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "auth")) {
            sub.auth_b64url = cur.parseStringSlice()?;
        } else {
            cur.skipValue(1)?;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return WebPushError.InvalidSubscription;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            return;
        }
        return WebPushError.InvalidSubscription;
    }
}

/// Parse and validate a Web Push `PushSubscription` JSON payload.
/// Requires an `https://` `endpoint` and non-empty base64url `keys.p256dh` & `keys.auth`.
pub fn parseSubscriptionJson(json: []const u8): PushSubscription! {
    let cur = JsonCursor { src: json, pos: 0 };
    let sub = PushSubscription {};
    let has_endpoint = false;
    let has_keys = false;

    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return WebPushError.InvalidSubscription;
    }
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return WebPushError.InvalidSubscription;
    }

    while (true) {
        let key = cur.parseStringSlice()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return WebPushError.InvalidSubscription;
        }
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "endpoint")) {
            sub.endpoint = cur.parseStringSlice()?;
            has_endpoint = true;
        } else if (std.mem.eql(u8, key, "keys")) {
            parseKeysObject(&cur, &sub)?;
            has_keys = true;
        } else {
            cur.skipValue(0)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return WebPushError.InvalidSubscription;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return WebPushError.InvalidSubscription;
    }

    cur.skipWs();
    if (cur.pos != cur.src.len) {
        return WebPushError.InvalidSubscription;
    }

    if (!has_endpoint) {
        return WebPushError.InvalidEndpoint;
    }
    if (!isValidHttpsUrl(sub.endpoint)) {
        return WebPushError.InvalidEndpoint;
    }
    if (!has_keys || !isValidBase64Url(sub.p256dh_b64url) || !isValidBase64Url(sub.auth_b64url)) {
        return WebPushError.InvalidSubscription;
    }

    return sub;
}

// ============================================================================
// RFC 4648 Base64URL Encoding (Unpadded) & JSON String Escaping
// ============================================================================

const B64URL_ALPHABET: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

/// Encode raw bytes as unpadded RFC 4648 Base64URL. Caller owns returned slice.
pub fn base64UrlEncode(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    let full_groups = data.len / 3;
    let rem = data.len % 3;
    let out_len = full_groups * 4 + (if (rem == 0) 0 as usize else if (rem == 1) 2 as usize else 3 as usize);
    let out = alloc.alloc(u8, out_len) catch return WebPushError.OutOfMemory;

    let i: usize = 0;
    let o: usize = 0;
    while (i + 3 <= data.len) {
        let b0 = data[i] as u32;
        let b1 = data[i + 1] as u32;
        let b2 = data[i + 2] as u32;
        let triple = (b0 << 16) | (b1 << 8) | b2;
        out[o] = B64URL_ALPHABET[((triple >> 18) & 0x3F) as usize];
        out[o + 1] = B64URL_ALPHABET[((triple >> 12) & 0x3F) as usize];
        out[o + 2] = B64URL_ALPHABET[((triple >> 6) & 0x3F) as usize];
        out[o + 3] = B64URL_ALPHABET[(triple & 0x3F) as usize];
        i += 3;
        o += 4;
    }
    if (rem == 1) {
        let b0 = data[i] as u32;
        out[o] = B64URL_ALPHABET[((b0 >> 2) & 0x3F) as usize];
        out[o + 1] = B64URL_ALPHABET[((b0 & 0x03) << 4) as usize];
    } else if (rem == 2) {
        let b0 = data[i] as u32;
        let b1 = data[i + 1] as u32;
        let pair = (b0 << 8) | b1;
        out[o] = B64URL_ALPHABET[((pair >> 10) & 0x3F) as usize];
        out[o + 1] = B64URL_ALPHABET[((pair >> 4) & 0x3F) as usize];
        out[o + 2] = B64URL_ALPHABET[((pair & 0x0F) << 2) as usize];
    }
    return out;
}

fn appendSlice(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    buf.appendSlice(alloc, s) catch return WebPushError.OutOfMemory;
}

fn appendByte(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, b: u8): void! {
    buf.append(alloc, b) catch return WebPushError.OutOfMemory;
}

fn appendJsonEscaped(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    const hex = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == '"') {
            appendSlice(buf, alloc, "\\\"")?;
        } else if (c == '\\') {
            appendSlice(buf, alloc, "\\\\")?;
        } else if (c == '\n') {
            appendSlice(buf, alloc, "\\n")?;
        } else if (c == '\r') {
            appendSlice(buf, alloc, "\\r")?;
        } else if (c == '\t') {
            appendSlice(buf, alloc, "\\t")?;
        } else if (c < 0x20) {
            appendSlice(buf, alloc, "\\u00")?;
            appendByte(buf, alloc, hex[((c >> 4) & 0x0F) as usize])?;
            appendByte(buf, alloc, hex[(c & 0x0F) as usize])?;
        } else {
            appendByte(buf, alloc, c)?;
        }
        i += 1;
    }
}

fn appendI64(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): void! {
    let tmp: [32]u8 = undefined;
    let formatted = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return WebPushError.OutOfMemory;
    appendSlice(buf, alloc, formatted)?;
}

// ============================================================================
// RFC 8292 VAPID JWT & Authorization Header Builders
// ============================================================================

/// Build the unsigned RFC 8292 VAPID JWT signing input:
/// `base64url({"typ":"JWT","alg":"ES256"}) + "." + base64url({"aud":...,"exp":...,"sub":...})`.
/// Caller owns the returned `[]u8` slice.
pub fn buildVapidJwtUnsigned(
    alloc: std.mem.Allocator,
    audience: []const u8,
    subject: []const u8,
    exp_sec: i64,
): ([]u8)! {
    if (!isValidHttpsUrl(audience)) {
        return WebPushError.InvalidEndpoint;
    }
    if (!validateVapidSubject(subject)) {
        return WebPushError.InvalidVapidSubject;
    }
    if (exp_sec <= 0) {
        return WebPushError.InvalidTtl;
    }

    const header_json = "{\"typ\":\"JWT\",\"alg\":\"ES256\"}";
    let header_b64 = base64UrlEncode(alloc, header_json)?;
    defer alloc.free(header_b64);

    let payload_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    defer payload_buf.deinit(alloc);

    appendSlice(&payload_buf, alloc, "{\"aud\":\"")?;
    appendJsonEscaped(&payload_buf, alloc, audience)?;
    appendSlice(&payload_buf, alloc, "\",\"exp\":")?;
    appendI64(&payload_buf, alloc, exp_sec)?;
    appendSlice(&payload_buf, alloc, ",\"sub\":\"")?;
    appendJsonEscaped(&payload_buf, alloc, subject)?;
    appendSlice(&payload_buf, alloc, "\"}")?;

    let payload_b64 = base64UrlEncode(alloc, payload_buf.items)?;
    defer alloc.free(payload_b64);

    let total_len = header_b64.len + 1 + payload_b64.len;
    let out = alloc.alloc(u8, total_len) catch return WebPushError.OutOfMemory;
    @memcpy(out[0..header_b64.len], header_b64);
    out[header_b64.len] = '.';
    @memcpy(out[(header_b64.len + 1)..total_len], payload_b64);
    return out;
}

/// Format an RFC 8292 §3.1 `Authorization` header value: `vapid t=<jwt>, k=<pub>`.
/// Caller owns the returned `[]u8` slice.
pub fn buildVapidAuthHeader(
    alloc: std.mem.Allocator,
    jwt_signed: []const u8,
    public_key_b64url: []const u8,
): ([]u8)! {
    if (jwt_signed.len == 0 || hasControlOrCrlf(jwt_signed)) {
        return WebPushError.CryptoFailed;
    }
    if (!isValidBase64Url(public_key_b64url)) {
        return WebPushError.CryptoFailed;
    }

    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);

    appendSlice(&buf, alloc, "vapid t=")?;
    appendSlice(&buf, alloc, jwt_signed)?;
    appendSlice(&buf, alloc, ", k=")?;
    appendSlice(&buf, alloc, public_key_b64url)?;

    return buf.toOwnedSlice(alloc) catch return WebPushError.OutOfMemory;
}

// ============================================================================
// RFC 8030 Push Request Headers Builder
// ============================================================================

/// Build standard RFC 8030 / RFC 8291 / RFC 8292 HTTP request headers for a Web Push message:
/// - `TTL: <ttl_sec>`
/// - `Urgency: <very-low|low|normal|high>`
/// - `Topic: <topic>` (omitted if `topic` is empty)
/// - `Content-Encoding: <content_encoding>` (defaults to `aes128gcm` if empty)
/// - `Authorization: <vapid_auth_header>` (omitted if empty)
/// Caller owns the returned CRLF-delimited `[]u8` header block.
pub fn buildPushRequestHeaders(
    alloc: std.mem.Allocator,
    sub: PushSubscription,
    vapid_auth_header: []const u8,
    ttl_sec: i64,
    urgency: PushUrgency,
    topic: []const u8,
    content_encoding: []const u8,
): ([]u8)! {
    if (!isValidHttpsUrl(sub.endpoint)) {
        return WebPushError.InvalidEndpoint;
    }
    if (!isValidBase64Url(sub.p256dh_b64url) || !isValidBase64Url(sub.auth_b64url)) {
        return WebPushError.InvalidSubscription;
    }
    if (ttl_sec < 0) {
        return WebPushError.InvalidTtl;
    }
    if (topic.len > MAX_TOPIC_LEN || (topic.len > 0 && !isValidBase64Url(topic))) {
        return WebPushError.InvalidSubscription;
    }
    if (hasControlOrCrlf(vapid_auth_header) || hasControlOrCrlf(content_encoding)) {
        return WebPushError.InvalidSubscription;
    }

    let enc = if (content_encoding.len > 0) content_encoding else "aes128gcm";

    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);

    appendSlice(&buf, alloc, "TTL: ")?;
    appendI64(&buf, alloc, ttl_sec)?;
    appendSlice(&buf, alloc, "\r\n")?;

    appendSlice(&buf, alloc, "Urgency: ")?;
    appendSlice(&buf, alloc, urgency.asHeaderValue())?;
    appendSlice(&buf, alloc, "\r\n")?;

    if (topic.len > 0) {
        appendSlice(&buf, alloc, "Topic: ")?;
        appendSlice(&buf, alloc, topic)?;
        appendSlice(&buf, alloc, "\r\n")?;
    }

    appendSlice(&buf, alloc, "Content-Encoding: ")?;
    appendSlice(&buf, alloc, enc)?;
    appendSlice(&buf, alloc, "\r\n")?;

    if (vapid_auth_header.len > 0) {
        appendSlice(&buf, alloc, "Authorization: ")?;
        appendSlice(&buf, alloc, vapid_auth_header)?;
        appendSlice(&buf, alloc, "\r\n")?;
    }

    return buf.toOwnedSlice(alloc) catch return WebPushError.OutOfMemory;
}
