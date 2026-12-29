// Origin: Absorbed from CapClaw src/channels/{channelRateLimiter,channelLiveBridge}.cp (MIT)
// Shared zero-FFI cryptographic signature, replay-window, URL-encoding, and IM platform
// metadata primitives for @agent/channel (Feishu, DingTalk, WeCom, Telegram, Slack, Discord,
// GenericWebhook). 100% Pure Safe CP, Zero-FFI, Strict-RAII.

const std = @import("std");
import { Base64Variant, encodeToSlice } from "cap:base64";
import { OwnedBytes, OwnedStr } from "cap:col";

// ============================================================================
// 1. Constants & Error Set
// ============================================================================

pub const SHA256_DIGEST_LEN: usize = 32;
pub const SHA256_HEX_LEN: usize = 64;
pub const SHA256_B64_LEN: usize = 44;
pub const SHA1_DIGEST_LEN: usize = 20;
pub const SHA1_HEX_LEN: usize = 40;

pub const DEFAULT_REPLAY_WINDOW_SEC: i64 = 300;
pub const DEFAULT_REPLAY_WINDOW_MS: i64 = 300_000;
pub const MAX_REPLAY_WINDOW_SEC: i64 = 86_400;
pub const MAX_REPLAY_WINDOW_MS: i64 = 86_400_000;

pub const FEISHU_CHUNK_LIMIT: usize = 4000;
pub const DINGTALK_CHUNK_LIMIT: usize = 4000;
pub const WECOM_CHUNK_LIMIT: usize = 2048;
pub const TELEGRAM_CHUNK_LIMIT: usize = 4096;
pub const SLACK_CHUNK_LIMIT: usize = 3000;
pub const DISCORD_CHUNK_LIMIT: usize = 2000;
pub const GENERIC_WEBHOOK_CHUNK_LIMIT: usize = 16384;

const HEX_LOWER: []const u8 = "0123456789abcdef";
const HEX_UPPER: []const u8 = "0123456789ABCDEF";

pub err ImSignatureError {
    OutOfMemory,
    BufferTooSmall,
    InvalidHex,
    InvalidPercentEncoding,
    InvalidTimestamp,
    ReplayWindowExceeded,
    EmptySecret,
    InvalidQuota,
}

// ============================================================================
// 2. Platform Rate Quota & IM Platform Metadata Enum
// ============================================================================

/// Canonical per-platform outbound rate quota descriptor using exact milli-token
/// rates (`per_chat_refill_milli_per_sec`: 1000 = 1 req/s, 334 = 20 req/min).
pub struct ImRateQuota {
    pub per_chat_refill_milli_per_sec: u32,
    pub per_chat_burst: u32,
    pub per_chat_window_limit: u32,
    pub per_chat_window_ms: i64,
    pub global_refill_milli_per_sec: u32,
    pub global_burst: u32,
    pub min_stream_patch_interval_ms: i64,

    pub fn perChatCapacityMilli(): u64 { return (_.per_chat_burst as u64) * 1_000; }
    pub fn globalCapacityMilli(): u64 { return (_.global_burst as u64) * 1_000; }
    pub fn hasSlidingWindow(): bool { return _.per_chat_window_limit > 0 && _.per_chat_window_ms > 0; }

    pub fn validate(): void!ImSignatureError {
        if (_.per_chat_refill_milli_per_sec == 0 || _.per_chat_burst == 0) return ImSignatureError.InvalidQuota;
        if (_.global_refill_milli_per_sec == 0 || _.global_burst == 0) return ImSignatureError.InvalidQuota;
        if (_.per_chat_window_limit > 0 && _.per_chat_window_ms <= 0) return ImSignatureError.InvalidQuota;
        if (_.min_stream_patch_interval_ms < 0) return ImSignatureError.InvalidQuota;
    }
}

/// Unified IM platform discriminator covering all 6 major IM integrations + generic webhook.
pub enum ImPlatform: u8 {
    Feishu = 0,
    DingTalk = 1,
    WeCom = 2,
    Telegram = 3,
    Slack = 4,
    Discord = 5,
    GenericWebhook = 6,

    fn name(): string {
        return switch (_) {
            .Feishu => "feishu",
            .DingTalk => "dingtalk",
            .WeCom => "wecom",
            .Telegram => "telegram",
            .Slack => "slack",
            .Discord => "discord",
            .GenericWebhook => "generic_webhook",
        };
    }

    /// Canonical lowercase platform name (method-call safe alias for `ImPlatform.name(p)`).
    fn asName(): string { return ImPlatform.name(_); }

    fn toU8(): u8 { return _ as u8; }

    static fn fromName(raw: string): ImPlatform? {
        const clean = trimAscii(raw);
        if (clean.len == 0) return null;
        if (asciiEqlIgnoreCase(clean, "feishu") || asciiEqlIgnoreCase(clean, "lark")) return .Feishu;
        if (asciiEqlIgnoreCase(clean, "dingtalk") || asciiEqlIgnoreCase(clean, "ding")) return .DingTalk;
        if (asciiEqlIgnoreCase(clean, "wecom") || asciiEqlIgnoreCase(clean, "wechat_work") || asciiEqlIgnoreCase(clean, "qywx")) return .WeCom;
        if (asciiEqlIgnoreCase(clean, "telegram") || asciiEqlIgnoreCase(clean, "tg")) return .Telegram;
        if (asciiEqlIgnoreCase(clean, "slack")) return .Slack;
        if (asciiEqlIgnoreCase(clean, "discord")) return .Discord;
        if (asciiEqlIgnoreCase(clean, "generic_webhook") || asciiEqlIgnoreCase(clean, "webhook") || asciiEqlIgnoreCase(clean, "generic")) return .GenericWebhook;
        return null;
    }

    fn defaultChunkLimit(): usize {
        return switch (_) {
            .Feishu => FEISHU_CHUNK_LIMIT,
            .DingTalk => DINGTALK_CHUNK_LIMIT,
            .WeCom => WECOM_CHUNK_LIMIT,
            .Telegram => TELEGRAM_CHUNK_LIMIT,
            .Slack => SLACK_CHUNK_LIMIT,
            .Discord => DISCORD_CHUNK_LIMIT,
            .GenericWebhook => GENERIC_WEBHOOK_CHUNK_LIMIT,
        };
    }

    /// Production default dual-tier rate quota per platform:
    /// - Feishu: 5 req/s per chat & 50/min sliding window; 20 req/s global
    /// - DingTalk: 20 req/min per webhook (sliding window + 334 milli-token/s); 20/min global
    /// - WeCom: 20 req/min per webhook (sliding window + 334 milli-token/s); 20 req/s app global
    /// - Telegram: 1 req/s per chat (burst 3); 30 req/s global (burst 30)
    /// - Slack: 1 req/s per channel (burst 3); 20 req/s global (burst 20)
    /// - Discord: 5 req/5s per channel (sliding window 5/5000ms + burst 5); 50 req/s global
    /// - GenericWebhook: 20 req/s per target (burst 40); 100 req/s global (burst 200)
    fn defaultRateQuota(): ImRateQuota {
        return switch (_) {
            .Feishu => ImRateQuota {
                per_chat_refill_milli_per_sec: 5_000, per_chat_burst: 5,
                per_chat_window_limit: 50, per_chat_window_ms: 60_000,
                global_refill_milli_per_sec: 20_000, global_burst: 40,
                min_stream_patch_interval_ms: 350,
            },
            .DingTalk => ImRateQuota {
                per_chat_refill_milli_per_sec: 334, per_chat_burst: 5,
                per_chat_window_limit: 20, per_chat_window_ms: 60_000,
                global_refill_milli_per_sec: 334, global_burst: 20,
                min_stream_patch_interval_ms: 600,
            },
            .WeCom => ImRateQuota {
                per_chat_refill_milli_per_sec: 334, per_chat_burst: 5,
                per_chat_window_limit: 20, per_chat_window_ms: 60_000,
                global_refill_milli_per_sec: 20_000, global_burst: 40,
                min_stream_patch_interval_ms: 600,
            },
            .Telegram => ImRateQuota {
                per_chat_refill_milli_per_sec: 1_000, per_chat_burst: 3,
                per_chat_window_limit: 0, per_chat_window_ms: 0,
                global_refill_milli_per_sec: 30_000, global_burst: 30,
                min_stream_patch_interval_ms: 1_100,
            },
            .Slack => ImRateQuota {
                per_chat_refill_milli_per_sec: 1_000, per_chat_burst: 3,
                per_chat_window_limit: 0, per_chat_window_ms: 0,
                global_refill_milli_per_sec: 20_000, global_burst: 20,
                min_stream_patch_interval_ms: 1_100,
            },
            .Discord => ImRateQuota {
                per_chat_refill_milli_per_sec: 1_000, per_chat_burst: 5,
                per_chat_window_limit: 5, per_chat_window_ms: 5_000,
                global_refill_milli_per_sec: 50_000, global_burst: 50,
                min_stream_patch_interval_ms: 1_100,
            },
            .GenericWebhook => ImRateQuota {
                per_chat_refill_milli_per_sec: 20_000, per_chat_burst: 40,
                per_chat_window_limit: 0, per_chat_window_ms: 0,
                global_refill_milli_per_sec: 100_000, global_burst: 200,
                min_stream_patch_interval_ms: 500,
            },
        };
    }

    fn defaultStreamPatchIntervalMs(): i64 { return _.defaultRateQuota().min_stream_patch_interval_ms; }

    fn supportsCardPatch(): bool {
        return switch (_) {
            .Feishu, .DingTalk, .Telegram, .Slack, .Discord => true,
            .WeCom, .GenericWebhook => false,
        };
    }

    fn signatureHeaderName(): string {
        return switch (_) {
            .Feishu => "X-Lark-Signature",
            .DingTalk => "sign",
            .WeCom => "msg_signature",
            .Telegram => "X-Telegram-Bot-Api-Secret-Token",
            .Slack => "X-Slack-Signature",
            .Discord => "X-Signature-Ed25519",
            .GenericWebhook => "X-Webhook-Signature-256",
        };
    }
}

// ============================================================================
// 3. Constant-Time Comparison & Replay Window Guards
// ============================================================================

/// Constant-time byte-slice equality check preventing timing side-channels.
pub fn constantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Constant-time case-insensitive hex equality check (rejects non-hex characters).
pub fn constantTimeEqlHexIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len || a.len == 0) return false;
    let diff: u8 = 0;
    let invalid: u8 = 0;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const na = hexNibble(a[i]);
        const nb = hexNibble(b[i]);
        if (na == 0xFF || nb == 0xFF) invalid = 1;
        diff |= na ^ nb;
    }
    return invalid == 0 && diff == 0;
}

/// Validates `|now_sec - ts_sec| <= max_skew_sec` using overflow-free i128 arithmetic.
pub fn isWithinReplayWindow(ts_sec: i64, now_sec: i64, max_skew_sec: i64): bool {
    if (max_skew_sec < 0 || ts_sec <= 0 || now_sec <= 0) return false;
    const diff: i128 = (now_sec as i128) - (ts_sec as i128);
    const abs_diff: i128 = if (diff < 0) -diff else diff;
    return abs_diff <= (max_skew_sec as i128);
}

/// Millisecond variant of `isWithinReplayWindow` (used by DingTalk & high-precision webhooks).
pub fn isWithinReplayWindowMs(ts_ms: i64, now_ms: i64, max_skew_ms: i64): bool {
    if (max_skew_ms < 0 || ts_ms <= 0 || now_ms <= 0) return false;
    const diff: i128 = (now_ms as i128) - (ts_ms as i128);
    const abs_diff: i128 = if (diff < 0) -diff else diff;
    return abs_diff <= (max_skew_ms as i128);
}

pub fn checkReplayWindowSec(ts_sec: i64, now_sec: i64, max_skew_sec: i64): void!ImSignatureError {
    if (ts_sec <= 0 || now_sec <= 0 || max_skew_sec < 0) return ImSignatureError.InvalidTimestamp;
    if (!isWithinReplayWindow(ts_sec, now_sec, max_skew_sec)) return ImSignatureError.ReplayWindowExceeded;
}

pub fn checkReplayWindowMs(ts_ms: i64, now_ms: i64, max_skew_ms: i64): void!ImSignatureError {
    if (ts_ms <= 0 || now_ms <= 0 || max_skew_ms < 0) return ImSignatureError.InvalidTimestamp;
    if (!isWithinReplayWindowMs(ts_ms, now_ms, max_skew_ms)) return ImSignatureError.ReplayWindowExceeded;
}

// ============================================================================
// 4. Zero-FFI Cryptographic Digests & HMACs (std.crypto + cap:base64)
// ============================================================================

pub fn sha256Raw(data: []const u8): [SHA256_DIGEST_LEN]u8 {
    let digest: [SHA256_DIGEST_LEN]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &digest, .{});
    return digest;
}

pub fn sha256HexFixed(data: []const u8): [SHA256_HEX_LEN]u8 {
    return encodeHex32(sha256Raw(data));
}

pub fn sha256Hex(alloc: std.mem.Allocator, data: []const u8): OwnedStr!ImSignatureError {
    const hex = sha256HexFixed(data);
    return OwnedStr.fromSlice(alloc, hex[0..SHA256_HEX_LEN]) catch return ImSignatureError.OutOfMemory;
}

pub fn sha1Raw(data: []const u8): [SHA1_DIGEST_LEN]u8 {
    let digest: [SHA1_DIGEST_LEN]u8 = undefined;
    std.crypto.hash.Sha1.hash(data, &digest, .{});
    return digest;
}

pub fn sha1HexFixed(data: []const u8): [SHA1_HEX_LEN]u8 {
    return encodeHex20(sha1Raw(data));
}

pub fn sha1Hex(alloc: std.mem.Allocator, data: []const u8): OwnedStr!ImSignatureError {
    const hex = sha1HexFixed(data);
    return OwnedStr.fromSlice(alloc, hex[0..SHA1_HEX_LEN]) catch return ImSignatureError.OutOfMemory;
}

pub fn hmacSha256Raw(secret: []const u8, message: []const u8): [SHA256_DIGEST_LEN]u8 {
    let mac: [SHA256_DIGEST_LEN]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, message, secret);
    return mac;
}

pub fn hmacSha256HexFixed(secret: []const u8, message: []const u8): [SHA256_HEX_LEN]u8 {
    return encodeHex32(hmacSha256Raw(secret, message));
}

pub fn hmacSha256Hex(alloc: std.mem.Allocator, secret: []const u8, message: []const u8): OwnedStr!ImSignatureError {
    const hex = hmacSha256HexFixed(secret, message);
    return OwnedStr.fromSlice(alloc, hex[0..SHA256_HEX_LEN]) catch return ImSignatureError.OutOfMemory;
}

pub fn hmacSha256Base64Fixed(secret: []const u8, message: []const u8): [SHA256_B64_LEN]u8 {
    const mac = hmacSha256Raw(secret, message);
    let out: [SHA256_B64_LEN]u8 = undefined;
    * = encodeToSlice(out[0..SHA256_B64_LEN], mac[0..SHA256_DIGEST_LEN], Base64Variant.Standard) catch unreachable;
    return out;
}

pub fn hmacSha256Base64(alloc: std.mem.Allocator, secret: []const u8, message: []const u8): OwnedStr!ImSignatureError {
    const b64 = hmacSha256Base64Fixed(secret, message);
    return OwnedStr.fromSlice(alloc, b64[0..SHA256_B64_LEN]) catch return ImSignatureError.OutOfMemory;
}

pub fn encodeHexLower(bytes: []const u8, out: []u8): ([]const u8)!ImSignatureError {
    const needed = bytes.len * 2;
    if (out.len < needed) return ImSignatureError.BufferTooSmall;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        const b = bytes[i];
        out[i * 2] = HEX_LOWER[(b >> 4) & 0x0F];
        out[i * 2 + 1] = HEX_LOWER[b & 0x0F];
    }
    return out[0..needed];
}

pub fn decodeHexAlloc(alloc: std.mem.Allocator, hex: []const u8): OwnedBytes!ImSignatureError {
    if ((hex.len & 1) != 0) return ImSignatureError.InvalidHex;
    let out = OwnedBytes.init(alloc);
    out.reserve(hex.len / 2) catch return ImSignatureError.OutOfMemory;
    let i: usize = 0;
    while (i < hex.len) : (i += 2) {
        const hi = hexNibble(hex[i]);
        const lo = hexNibble(hex[i + 1]);
        if (hi == 0xFF || lo == 0xFF) return ImSignatureError.InvalidHex;
        out.appendByte((hi << 4) | lo) catch return ImSignatureError.OutOfMemory;
    }
    return out;
}

pub fn normalizeSha256HexFixed(raw: []const u8): ([SHA256_HEX_LEN]u8)? {
    const clean = trimAscii(raw);
    if (clean.len != SHA256_HEX_LEN) return null;
    let out: [SHA256_HEX_LEN]u8 = undefined;
    let i: usize = 0;
    while (i < SHA256_HEX_LEN) : (i += 1) {
        const c = clean[i];
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) out[i] = c;
        else if (c >= 'A' && c <= 'F') out[i] = c + 32;
        else return null;
    }
    return out;
}

// ============================================================================
// 5. RFC 3986 URL Component Encoding (DingTalk Signed Webhooks & Query Params)
// ============================================================================

/// Percent-encodes a URI query component per RFC 3986 (`A-Z a-z 0-9 - _ . ~` unescaped).
pub fn urlEncodeComponent(alloc: std.mem.Allocator, raw: []const u8): OwnedStr!ImSignatureError {
    let out = OwnedStr.init(alloc);
    out.reserve(raw.len) catch return ImSignatureError.OutOfMemory;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        if (isUnreservedUriByte(c)) {
            out.appendByte(c) catch return ImSignatureError.OutOfMemory;
        } else {
            let esc: [3]u8 = ['%', HEX_UPPER[(c >> 4) & 0x0F], HEX_UPPER[c & 0x0F]];
            out.appendSlice(esc[0..3]) catch return ImSignatureError.OutOfMemory;
        }
    }
    return out;
}

/// Decodes an RFC 3986 percent-encoded URI component into an RAII `OwnedStr`.
pub fn urlDecodeComponent(alloc: std.mem.Allocator, encoded: []const u8): OwnedStr!ImSignatureError {
    let out = OwnedStr.init(alloc);
    out.reserve(encoded.len) catch return ImSignatureError.OutOfMemory;
    let i: usize = 0;
    while (i < encoded.len) {
        const c = encoded[i];
        if (c == '%') {
            if (i + 2 >= encoded.len) return ImSignatureError.InvalidPercentEncoding;
            const hi = hexNibble(encoded[i + 1]);
            const lo = hexNibble(encoded[i + 2]);
            if (hi == 0xFF || lo == 0xFF) return ImSignatureError.InvalidPercentEncoding;
            out.appendByte((hi << 4) | lo) catch return ImSignatureError.OutOfMemory;
            i += 3;
        } else {
            out.appendByte(c) catch return ImSignatureError.OutOfMemory;
            i += 1;
        }
    }
    return out;
}

// ============================================================================
// 6. Platform-Specific Webhook Verification & Signing Helpers
// ============================================================================

pub fn verifyHmacSha256Hex(secret: []const u8, message: []const u8, provided_hex: []const u8): bool {
    if (secret.len == 0) return false;
    const expected = hmacSha256HexFixed(secret, message);
    return constantTimeEqlHexIgnoreCase(trimAscii(provided_hex), expected[0..SHA256_HEX_LEN]);
}

pub fn verifyPrefixedHmacSha256Hex(secret: []const u8, message: []const u8, prefix: []const u8, provided: []const u8): bool {
    const clean = trimAscii(provided);
    if (clean.len < prefix.len || !std.mem.eql(u8, clean[0..prefix.len], prefix)) return false;
    return verifyHmacSha256Hex(secret, message, clean[prefix.len..]);
}

pub fn verifyHmacSha256Base64(secret: []const u8, message: []const u8, provided_b64: []const u8): bool {
    if (secret.len == 0) return false;
    const expected = hmacSha256Base64Fixed(secret, message);
    return constantTimeEql(trimAscii(provided_b64), expected[0..SHA256_B64_LEN]);
}

/// Verifies Slack Events/Interactivity `v0=<hmac_sha256("v0:" + ts + ":" + body)>` + replay guard.
pub fn verifySlackSignature(
    signing_secret: []const u8,
    timestamp_sec: i64,
    now_sec: i64,
    raw_body: []const u8,
    provided_sig: []const u8,
    max_skew_sec: i64,
): bool {
    if (signing_secret.len == 0 || !isWithinReplayWindow(timestamp_sec, now_sec, max_skew_sec)) return false;
    const clean = trimAscii(provided_sig);
    if (clean.len != 3 + SHA256_HEX_LEN || !std.mem.eql(u8, clean[0..3], "v0=")) return false;
    let ts_buf: [32]u8 = undefined;
    const ts_str = std.fmt.bufPrint(&ts_buf, "{d}", .{timestamp_sec}) catch return false;
    let h = std.crypto.auth.hmac.sha2.HmacSha256.init(signing_secret);
    h.update("v0:");
    h.update(ts_str);
    h.update(":");
    h.update(raw_body);
    let mac: [SHA256_DIGEST_LEN]u8 = undefined;
    h.final(&mac);
    const expected = encodeHex32(mac);
    return constantTimeEqlHexIgnoreCase(clean[3..], expected[0..SHA256_HEX_LEN]);
}

/// Computes DingTalk `Base64(HMAC-SHA256(secret, "{timestamp_ms}\n{secret}"))`.
pub fn computeDingTalkSignBase64(alloc: std.mem.Allocator, secret: []const u8, timestamp_ms: i64): OwnedStr!ImSignatureError {
    if (secret.len == 0) return ImSignatureError.EmptySecret;
    if (timestamp_ms <= 0) return ImSignatureError.InvalidTimestamp;
    let ts_buf: [32]u8 = undefined;
    const ts_str = std.fmt.bufPrint(&ts_buf, "{d}", .{timestamp_ms}) catch return ImSignatureError.BufferTooSmall;
    let h = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
    h.update(ts_str);
    h.update("\n");
    h.update(secret);
    let mac: [SHA256_DIGEST_LEN]u8 = undefined;
    h.final(&mac);
    let b64: [SHA256_B64_LEN]u8 = undefined;
    * = encodeToSlice(b64[0..SHA256_B64_LEN], mac[0..SHA256_DIGEST_LEN], Base64Variant.Standard) catch unreachable;
    return OwnedStr.fromSlice(alloc, b64[0..SHA256_B64_LEN]) catch return ImSignatureError.OutOfMemory;
}

/// Verifies DingTalk robot signature with millisecond replay-window guard.
pub fn verifyDingTalkSignature(
    secret: []const u8,
    timestamp_ms: i64,
    now_ms: i64,
    provided_sign_b64: []const u8,
    max_skew_ms: i64,
): bool {
    if (secret.len == 0 || !isWithinReplayWindowMs(timestamp_ms, now_ms, max_skew_ms)) return false;
    let ts_buf: [32]u8 = undefined;
    const ts_str = std.fmt.bufPrint(&ts_buf, "{d}", .{timestamp_ms}) catch return false;
    let h = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
    h.update(ts_str);
    h.update("\n");
    h.update(secret);
    let mac: [SHA256_DIGEST_LEN]u8 = undefined;
    h.final(&mac);
    let expected_b64: [SHA256_B64_LEN]u8 = undefined;
    * = encodeToSlice(expected_b64[0..SHA256_B64_LEN], mac[0..SHA256_DIGEST_LEN], Base64Variant.Standard) catch unreachable;
    return constantTimeEql(trimAscii(provided_sign_b64), expected_b64[0..SHA256_B64_LEN]);
}

/// Builds a signed DingTalk webhook query string: `timestamp=<ms>&sign=<urlEncodedBase64>`.
pub fn buildDingTalkSignedQuery(alloc: std.mem.Allocator, secret: []const u8, timestamp_ms: i64): OwnedStr!ImSignatureError {
    let raw_sign = computeDingTalkSignBase64(alloc, secret, timestamp_ms)?;
    let enc_sign = urlEncodeComponent(alloc, raw_sign.asSlice())?;
    let ts_buf: [32]u8 = undefined;
    const ts_str = std.fmt.bufPrint(&ts_buf, "{d}", .{timestamp_ms}) catch return ImSignatureError.BufferTooSmall;
    let out = OwnedStr.init(alloc);
    out.appendSlice("timestamp=") catch return ImSignatureError.OutOfMemory;
    out.appendSlice(ts_str) catch return ImSignatureError.OutOfMemory;
    out.appendSlice("&sign=") catch return ImSignatureError.OutOfMemory;
    out.appendSlice(enc_sign.asSlice()) catch return ImSignatureError.OutOfMemory;
    return out;
}

/// Verifies Feishu/Lark event signature: `hex(SHA-256(timestamp + nonce + encrypt_key + raw_body))`.
pub fn verifyFeishuEventSignature(
    encrypt_key: []const u8,
    timestamp: []const u8,
    nonce: []const u8,
    raw_body: []const u8,
    provided_sig_hex: []const u8,
): bool {
    if (encrypt_key.len == 0 || timestamp.len == 0 || nonce.len == 0) return false;
    let h = std.crypto.hash.sha2.Sha256.init(.{});
    h.update(timestamp);
    h.update(nonce);
    h.update(encrypt_key);
    h.update(raw_body);
    let digest: [SHA256_DIGEST_LEN]u8 = undefined;
    h.final(&digest);
    const expected = encodeHex32(digest);
    return constantTimeEqlHexIgnoreCase(trimAscii(provided_sig_hex), expected[0..SHA256_HEX_LEN]);
}

/// Verifies WeCom SHA-1 callback signature over lexicographically sorted `[token, ts, nonce, encrypt?]`.
pub fn verifyWeComSignature(
    token: []const u8,
    timestamp: []const u8,
    nonce: []const u8,
    encrypt_or_empty: []const u8,
    provided_sig_hex: []const u8,
): bool {
    if (token.len == 0 || timestamp.len == 0 || nonce.len == 0) return false;
    let parts: [4][]const u8 = [token, timestamp, nonce, encrypt_or_empty];
    const count: usize = if (encrypt_or_empty.len > 0) 4 else 3;
    let i: usize = 1;
    while (i < count) : (i += 1) {
        const key = parts[i];
        let j: usize = i;
        while (j > 0 && lexLessThan(key, parts[j - 1])) {
            parts[j] = parts[j - 1];
            j -= 1;
        }
        parts[j] = key;
    }
    let h = std.crypto.hash.Sha1.init(.{});
    let k: usize = 0;
    while (k < count) : (k += 1) h.update(parts[k]);
    let digest: [SHA1_DIGEST_LEN]u8 = undefined;
    h.final(&digest);
    const expected = encodeHex20(digest);
    return constantTimeEqlHexIgnoreCase(trimAscii(provided_sig_hex), expected[0..SHA1_HEX_LEN]);
}

/// Verifies Telegram `X-Telegram-Bot-Api-Secret-Token` header in constant time.
pub fn verifyTelegramSecretToken(expected_secret: []const u8, provided_header: []const u8): bool {
    if (expected_secret.len == 0) return false;
    return constantTimeEql(expected_secret, provided_header);
}

/// Computes lowercase SHA-256 hex digest of a raw webhook secret for at-rest storage.
pub fn computeWebhookSecretSha256(secret: []const u8): [SHA256_HEX_LEN]u8 {
    return sha256HexFixed(secret);
}

/// Verifies a raw or pre-hashed 64-char webhook secret in constant time (`std.crypto.timing_safe.eql`).
pub fn verifyWebhookSecretConstTime(
    provided: []const u8,
    expected_sha256_hex: [SHA256_HEX_LEN]u8,
    is_prehashed: bool,
): bool {
    if (is_prehashed) {
        const norm = normalizeSha256HexFixed(provided) orelse return false;
        return std.crypto.timing_safe.eql([SHA256_HEX_LEN]u8, norm, expected_sha256_hex);
    }
    if (provided.len == 0) return false;
    return std.crypto.timing_safe.eql([SHA256_HEX_LEN]u8, sha256HexFixed(provided), expected_sha256_hex);
}

// ============================================================================
// 7. Internal Zero-Allocation Helpers
// ============================================================================

fn encodeHex32(digest: [SHA256_DIGEST_LEN]u8): [SHA256_HEX_LEN]u8 {
    let out: [SHA256_HEX_LEN]u8 = undefined;
    let i: usize = 0;
    while (i < SHA256_DIGEST_LEN) : (i += 1) {
        const b = digest[i];
        out[i * 2] = HEX_LOWER[(b >> 4) & 0x0F];
        out[i * 2 + 1] = HEX_LOWER[b & 0x0F];
    }
    return out;
}

fn encodeHex20(digest: [SHA1_DIGEST_LEN]u8): [SHA1_HEX_LEN]u8 {
    let out: [SHA1_HEX_LEN]u8 = undefined;
    let i: usize = 0;
    while (i < SHA1_DIGEST_LEN) : (i += 1) {
        const b = digest[i];
        out[i * 2] = HEX_LOWER[(b >> 4) & 0x0F];
        out[i * 2 + 1] = HEX_LOWER[b & 0x0F];
    }
    return out;
}

fn hexNibble(c: u8): u8 {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0xFF;
}

fn isUnreservedUriByte(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.' || c == '~';
}

fn lexLessThan(a: []const u8, b: []const u8): bool {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] != b[i]) return a[i] < b[i];
    }
    return a.len < b.len;
}

fn isAsciiSpace(c: u8): bool { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
fn toLowerAscii(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }

fn trimAscii(raw: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = raw.len;
    while (start < end && isAsciiSpace(raw[start])) start += 1;
    while (end > start && isAsciiSpace(raw[end - 1])) end -= 1;
    return raw[start..end];
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}
