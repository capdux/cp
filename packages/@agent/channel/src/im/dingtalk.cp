// Origin: Absorbed from DeerFlow 2.0 dingtalk.py (MIT, bytedance/deer-flow)
// DingTalk (钉钉) Pure-CP Zero-FFI Production IM Adapter:
//   - DingTalkConfig (client_id/app_key, client_secret/app_secret, webhook_url/secret, robot_code, card_template_id)
//   - DingTalkSigner (HMAC-SHA256 + Base64 + RFC 3986 URL-encode, constant-time verify, ±3600s replay window)
//   - DingTalkInboundParser (Stream/Robot JSON callbacks, DM=1/Group=2, text/richText/picture/audio/file,
//     @mention stripping, slash commands, markdown adaptation, TTL dedup ring, send ACK validator)
//   - DingTalkOutboundBuilder (Webhook/sessionWebhook text/markdown/actionCard/feedCard, Robot OpenAPI,
//     AI Card streaming createAndDeliver/streaming/status payloads, UTF-8 & code-fence aware chunking)
//   - DingTalkTokenCache (OAuth2 accessToken lifecycle & secure zeroing)

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { hmacSha256Raw, constantTimeEql, secureZeroBytes } from "cap:crypto";
import { Base64Variant, encodeToSlice } from "cap:base64";
import { PercentEncoding } from "cap:url";
import { simdIndexOfJsonEscape } from "cap:json";

// ============================================================================
// 1. Constants, Errors & Enums
// ============================================================================

pub const DINGTALK_API_BASE: string = "https://api.dingtalk.com";
pub const DINGTALK_OAPI_BASE: string = "https://oapi.dingtalk.com";
pub const DINGTALK_TOKEN_PATH: string = "/v1.0/oauth2/accessToken";
pub const DINGTALK_P2P_SEND_PATH: string = "/v1.0/robot/oToMessages/batchSend";
pub const DINGTALK_GROUP_SEND_PATH: string = "/v1.0/robot/groupMessages/send";
pub const DINGTALK_CARD_CREATE_PATH: string = "/v1.0/card/instances/createAndDeliver";
pub const DINGTALK_CARD_STREAM_PATH: string = "/v1.0/card/streaming";
pub const DINGTALK_CARD_UPDATE_PATH: string = "/v1.0/card/instances";
pub const DINGTALK_FILE_DOWNLOAD_PATH: string = "/v1.0/robot/messageFiles/download";

/// Official DingTalk callback replay window: ±1 hour (±3,600,000 ms).
pub const DINGTALK_REPLAY_WINDOW_MS: i64 = 3_600_000;
pub const DINGTALK_TOKEN_DEFAULT_TTL_SEC: i64 = 7_200;
pub const DINGTALK_TOKEN_REFRESH_MARGIN_SEC: i64 = 300;
pub const DINGTALK_MAX_TEXT_BYTES: usize = 20_000;
pub const DINGTALK_MAX_MARKDOWN_BYTES: usize = 20_000;
pub const DINGTALK_MAX_UPLOAD_SIZE_BYTES: usize = 20 * 1024 * 1024;
pub const DINGTALK_MAX_INBOUND_FILE_BYTES: usize = 50 * 1024 * 1024;
pub const DINGTALK_MAX_PAYLOAD_BYTES: usize = 512 * 1024;
pub const DINGTALK_MAX_CHUNK_BATCH: usize = 10;
pub const DINGTALK_DEDUP_CAPACITY: usize = 256;

const DINGTALK_TRUNCATION_MARKER: string = "\n\n... (truncated)";
const DINGTALK_HMAC_DIGEST_LEN: usize = 32;
const DINGTALK_B64_SIG_LEN: usize = 44;

pub err DingTalkError {
    OutOfMemory, InvalidConfig, InvalidSecret, InvalidTimestamp, TimestampExpired,
    InvalidSignature, InvalidJson, MissingField, UnsupportedMsgType, InvalidTarget,
    InvalidChunkLimit, MessageTooLong, TokenExpired, TokenInvalid, CardTrackNotFound,
    DuplicateMessage, NotAllowed, ApiRejected,
}

pub enum DingTalkConversationType: u8 {
    DirectMessage = 1,
    Group = 2,

    pub fn code(): string { return switch (_) { .DirectMessage => "1", .Group => "2" }; }
    pub fn isGroup(): bool { return _ == .Group; }
    pub static fn fromRaw(raw: string): DingTalkConversationType {
        const t = trimAscii(raw);
        return if (std.mem.eql(u8, t, "2") or std.mem.eql(u8, t, "group")) .Group else .DirectMessage;
    }
}

pub enum DingTalkMsgType: u8 {
    Text, RichText, Picture, Audio, File, Video, Unknown,

    pub fn asStr(): string {
        return switch (_) {
            .Text => "text", .RichText => "richText", .Picture => "picture",
            .Audio => "audio", .File => "file", .Video => "video", .Unknown => "unknown",
        };
    }

    pub static fn fromStr(raw: string): DingTalkMsgType {
        if (std.mem.eql(u8, raw, "text")) return .Text;
        if (std.mem.eql(u8, raw, "richText")) return .RichText;
        if (std.mem.eql(u8, raw, "picture")) return .Picture;
        if (std.mem.eql(u8, raw, "audio")) return .Audio;
        if (std.mem.eql(u8, raw, "file")) return .File;
        if (std.mem.eql(u8, raw, "video")) return .Video;
        return .Unknown;
    }
}

pub enum DingTalkBtnOrientation: u8 {
    Vertical = 0,
    Horizontal = 1,
    pub fn code(): string { return switch (_) { .Vertical => "0", .Horizontal => "1" }; }
}

/// Official DingTalk AI Card `flowStatus` codes: PROCESSING(1), INPUTING(2), FINISHED(3), FAILED(5).
pub enum DingTalkCardFlowStatus: u8 {
    Processing = 1, Inputing = 2, Finished = 3, Failed = 5,

    pub fn code(): string {
        return switch (_) { .Processing => "1", .Inputing => "2", .Finished => "3", .Failed => "5" };
    }
    pub fn asName(): string {
        return switch (_) { .Processing => "PROCESSING", .Inputing => "INPUTING", .Finished => "FINISHED", .Failed => "FAILED" };
    }
    pub fn isTerminal(): bool { return _ == .Finished or _ == .Failed; }
}

// ============================================================================
// 2. Compact String, SIMD JSON Escape & Safe JSON Scanner Helpers
// ============================================================================

fn trimAscii(s: string): string {
    let a: usize = 0;
    while (a < s.len and (s[a] == ' ' or s[a] == '\t' or s[a] == '\r' or s[a] == '\n')) : (a += 1) {}
    let b: usize = s.len;
    while (b > a and (s[b - 1] == ' ' or s[b - 1] == '\t' or s[b - 1] == '\r' or s[b - 1] == '\n')) : (b -= 1) {}
    return s[a..b];
}

fn hasControlChar(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] < 0x20 or s[i] == 0x7F) return true; }
    return false;
}

fn pushStr(out: *OwnedBytes, s: string): void!DingTalkError {
    out.appendSlice(s) catch return DingTalkError.OutOfMemory;
}

fn pushByte(out: *OwnedBytes, b: u8): void!DingTalkError {
    out.appendByte(b) catch return DingTalkError.OutOfMemory;
}

fn cloneOwnedStr(alloc: std.mem.Allocator, s: string): OwnedStr!DingTalkError {
    return OwnedBytes.fromSlice(alloc, s) catch return DingTalkError.OutOfMemory;
}

fn setOwnedStr(target: *OwnedStr, s: string): void!DingTalkError {
    target.clearRetainingCapacity();
    pushStr(target, s)?;
}

fn zeroAndClearSecret(secret: *OwnedStr) {
    if (secret.len > 0) secureZeroBytes(secret.asMutSlice());
    secret.clearRetainingCapacity();
}

fn hexDigitLower(n: u8): u8 { return "0123456789abcdef"[(n & 0x0F) as usize]; }

fn hexVal(c: u8): u8 {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return 0xFF;
}

/// Appends RFC 8259 JSON-escaped content (without quotes) via 16-lane SIMD scanning.
fn appendJsonEscaped(out: *OwnedBytes, src: string): void!DingTalkError {
    let i: usize = 0;
    while (i < src.len) {
        const rem = src[i..];
        if (hit := simdIndexOfJsonEscape(rem)) {
            if (hit > 0) { pushStr(out, rem[0..hit])?; i += hit; }
            const c = src[i];
            if (c == '"') { pushStr(out, "\\\"")?; }
            else if (c == '\\') { pushStr(out, "\\\\")?; }
            else if (c == '\b') { pushStr(out, "\\b")?; }
            else if (c == 0x0C) { pushStr(out, "\\f")?; }
            else if (c == '\n') { pushStr(out, "\\n")?; }
            else if (c == '\r') { pushStr(out, "\\r")?; }
            else if (c == '\t') { pushStr(out, "\\t")?; }
            else {
                const esc: [6]u8 = ['\\', 'u', '0', '0', hexDigitLower((c >> 4) & 0x0F), hexDigitLower(c & 0x0F)];
                pushStr(out, esc[0..6])?;
            }
            i += 1;
        } else { pushStr(out, rem)?; break; }
    }
}

fn appendJsonQuoted(out: *OwnedBytes, src: string): void!DingTalkError {
    pushByte(out, '"')?;
    appendJsonEscaped(out, src)?;
    pushByte(out, '"')?;
}

fn jsonKvStr(out: *OwnedBytes, prefix: string, val: string): void!DingTalkError {
    pushStr(out, prefix)?;
    appendJsonQuoted(out, val)?;
}

fn appendJsonStringArray(out: *OwnedBytes, items: []const string): void!DingTalkError {
    pushByte(out, '[')?;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0) pushByte(out, ',')?;
        appendJsonQuoted(out, items[i])?;
    }
    pushByte(out, ']')?;
}

fn skipJsonWs(src: string, pos_in: usize): usize {
    let p = pos_in;
    while (p < src.len and (src[p] == ' ' or src[p] == '\t' or src[p] == '\r' or src[p] == '\n')) : (p += 1) {}
    return p;
}

fn scanJsonStringEnd(src: string, open_quote: usize): usize? {
    if (open_quote >= src.len or src[open_quote] != '"') return null;
    let p = open_quote + 1;
    while (p < src.len) {
        if (src[p] == '\\') { if (p + 1 >= src.len) return null; p += 2; continue; }
        if (src[p] == '"') return p + 1;
        p += 1;
    }
    return null;
}

fn scanJsonValueEnd(src: string, pos_in: usize): usize? {
    const start = skipJsonWs(src, pos_in);
    if (start >= src.len) return null;
    const c = src[start];
    if (c == '"') return scanJsonStringEnd(src, start);
    if (c == '{' or c == '[') {
        let depth: usize = 0;
        let p = start;
        while (p < src.len) {
            const ch = src[p];
            if (ch == '"') { p = scanJsonStringEnd(src, p) ?? return null; continue; }
            if (ch == '{' or ch == '[') { depth += 1; if (depth > 32) return null; }
            else if (ch == '}' or ch == ']') { if (depth == 0) return null; depth -= 1; if (depth == 0) return p + 1; }
            p += 1;
        }
        return null;
    }
    let p = start;
    while (p < src.len) {
        const ch = src[p];
        if (ch == ',' or ch == '}' or ch == ']' or ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n') break;
        p += 1;
    }
    return if (p == start) null else p;
}

fn unescapeJsonBody(raw_body: string, out: *OwnedBytes): void!DingTalkError {
    let i: usize = 0;
    while (i < raw_body.len) {
        if (raw_body[i] != '\\') { pushByte(out, raw_body[i])?; i += 1; continue; }
        if (i + 1 >= raw_body.len) return DingTalkError.InvalidJson;
        const next = raw_body[i + 1];
        if (next == '"' or next == '\\' or next == '/') { pushByte(out, next)?; i += 2; }
        else if (next == 'n') { pushByte(out, '\n')?; i += 2; }
        else if (next == 'r') { pushByte(out, '\r')?; i += 2; }
        else if (next == 't') { pushByte(out, '\t')?; i += 2; }
        else if (next == 'b') { pushByte(out, '\b')?; i += 2; }
        else if (next == 'f') { pushByte(out, 0x0C)?; i += 2; }
        else if (next == 'u') {
            if (i + 6 > raw_body.len) return DingTalkError.InvalidJson;
            const d0 = hexVal(raw_body[i + 2]);
            const d1 = hexVal(raw_body[i + 3]);
            const d2 = hexVal(raw_body[i + 4]);
            const d3 = hexVal(raw_body[i + 5]);
            if (d0 == 0xFF or d1 == 0xFF or d2 == 0xFF or d3 == 0xFF) return DingTalkError.InvalidJson;
            const cp: u21 = ((d0 as u21) << 12) | ((d1 as u21) << 8) | ((d2 as u21) << 4) | (d3 as u21);
            let utf8_buf: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(cp, &utf8_buf) catch { pushByte(out, '?')?; i += 6; continue; };
            pushStr(out, utf8_buf[0..n])?;
            i += 6;
        } else { return DingTalkError.InvalidJson; }
    }
}

fn findJsonObjectField(obj_json: string, key: string): string? {
    let p = skipJsonWs(obj_json, 0);
    if (p >= obj_json.len or obj_json[p] != '{') return null;
    p += 1;
    while (p < obj_json.len) {
        p = skipJsonWs(obj_json, p);
        if (p >= obj_json.len or obj_json[p] == '}') return null;
        if (obj_json[p] == ',') { p += 1; continue; }
        if (obj_json[p] != '"') return null;
        const key_end = scanJsonStringEnd(obj_json, p) ?? return null;
        const raw_key = obj_json[p + 1 .. key_end - 1];
        p = skipJsonWs(obj_json, key_end);
        if (p >= obj_json.len or obj_json[p] != ':') return null;
        p = skipJsonWs(obj_json, p + 1);
        const val_end = scanJsonValueEnd(obj_json, p) ?? return null;
        if (std.mem.eql(u8, raw_key, key)) return obj_json[p..val_end];
        p = val_end;
    }
    return null;
}

fn extractJsonStringAlloc(alloc: std.mem.Allocator, obj_json: string, key: string): (OwnedStr?)!DingTalkError {
    const raw = findJsonObjectField(obj_json, key) ?? return null;
    if (raw.len < 2 or raw[0] != '"' or raw[raw.len - 1] != '"') return null;
    let out = OwnedBytes.init(alloc);
    unescapeJsonBody(raw[1 .. raw.len - 1], &out)?;
    return out;
}

fn extractJsonStrOrEmpty(alloc: std.mem.Allocator, obj_json: string, key: string): OwnedStr!DingTalkError {
    return (extractJsonStringAlloc(alloc, obj_json, key)?) ?? OwnedBytes.init(alloc);
}

fn extractJsonRawStringOrScalar(alloc: std.mem.Allocator, obj_json: string, key: string): (OwnedStr?)!DingTalkError {
    const raw = findJsonObjectField(obj_json, key) ?? return null;
    if (raw.len >= 2 and raw[0] == '"' and raw[raw.len - 1] == '"') {
        let out = OwnedBytes.init(alloc);
        unescapeJsonBody(raw[1 .. raw.len - 1], &out)?;
        return out;
    }
    if (std.mem.eql(u8, raw, "null")) return null;
    return cloneOwnedStr(alloc, raw)?;
}

fn extractJsonInt(obj_json: string, key: string): i64? {
    const raw = findJsonObjectField(obj_json, key) ?? return null;
    const t = trimAscii(raw);
    if (t.len == 0) return null;
    if (t.len >= 2 and t[0] == '"' and t[t.len - 1] == '"') {
        return std.fmt.parseInt(i64, t[1 .. t.len - 1], 10) catch return null;
    }
    return std.fmt.parseInt(i64, t, 10) catch return null;
}

fn extractJsonBool(obj_json: string, key: string): bool? {
    const raw = findJsonObjectField(obj_json, key) ?? return null;
    const t = trimAscii(raw);
    if (std.mem.eql(u8, t, "true")) return true;
    if (std.mem.eql(u8, t, "false")) return false;
    return null;
}

fn jsonStringArrayContains(arr_json: string, needle: string): bool {
    let p = skipJsonWs(arr_json, 0);
    if (p >= arr_json.len or arr_json[p] != '[') return false;
    p += 1;
    while (p < arr_json.len) {
        p = skipJsonWs(arr_json, p);
        if (p >= arr_json.len or arr_json[p] == ']') return false;
        if (arr_json[p] == ',') { p += 1; continue; }
        const val_end = scanJsonValueEnd(arr_json, p) ?? return false;
        const elem = arr_json[p..val_end];
        if (elem.len >= 2 and elem[0] == '"' and elem[elem.len - 1] == '"' and std.mem.eql(u8, elem[1 .. elem.len - 1], needle)) {
            return true;
        }
        p = val_end;
    }
    return false;
}

// ============================================================================
// 3. DingTalkConfig (Strict-RAII Configuration Container)
// ============================================================================

pub struct DingTalkConfig {
    alloc: std.mem.Allocator,
    released: bool,
    pub client_id: OwnedStr,
    pub client_secret: OwnedStr,
    pub webhook_url: OwnedStr,
    pub webhook_secret: OwnedStr,
    pub robot_code: OwnedStr,
    pub card_template_id: OwnedStr,
    pub api_base: OwnedStr,
    pub replay_window_ms: i64,
    pub token_refresh_margin_sec: i64,
    pub allowed_users: ManagedVec<OwnedStr>,

    pub static fn init(alloc: std.mem.Allocator): DingTalkConfig!DingTalkError {
        let base = cloneOwnedStr(alloc, DINGTALK_API_BASE)?;
        return DingTalkConfig{
            alloc: alloc, released: false,
            client_id: OwnedBytes.init(alloc), client_secret: OwnedBytes.init(alloc),
            webhook_url: OwnedBytes.init(alloc), webhook_secret: OwnedBytes.init(alloc),
            robot_code: OwnedBytes.init(alloc), card_template_id: OwnedBytes.init(alloc),
            api_base: move base, replay_window_ms: DINGTALK_REPLAY_WINDOW_MS,
            token_refresh_margin_sec: DINGTALK_TOKEN_REFRESH_MARGIN_SEC,
            allowed_users: ManagedVec<OwnedStr>.init(alloc),
        };
    }

    pub fn setCredentials(*_, client_id: string, client_secret: string): void!DingTalkError {
        if (client_id.len == 0 or client_secret.len == 0) return DingTalkError.InvalidConfig;
        if (hasControlChar(client_id) or hasControlChar(client_secret)) return DingTalkError.InvalidConfig;
        setOwnedStr(&_.client_id, client_id)?;
        zeroAndClearSecret(&_.client_secret);
        setOwnedStr(&_.client_secret, client_secret)?;
    }

    pub fn setAppKeySecret(*_, app_key: string, app_secret: string): void!DingTalkError {
        _.setCredentials(app_key, app_secret)?;
    }

    pub fn setWebhook(*_, url: string, secret: string): void!DingTalkError {
        if (url.len == 0 or hasControlChar(url)) return DingTalkError.InvalidConfig;
        if (hasControlChar(secret)) return DingTalkError.InvalidSecret;
        setOwnedStr(&_.webhook_url, url)?;
        zeroAndClearSecret(&_.webhook_secret);
        setOwnedStr(&_.webhook_secret, secret)?;
    }

    pub fn setRobotCode(*_, code: string): void!DingTalkError {
        if (hasControlChar(code)) return DingTalkError.InvalidConfig;
        setOwnedStr(&_.robot_code, code)?;
    }

    pub fn setCardTemplateId(*_, tpl_id: string): void!DingTalkError {
        if (hasControlChar(tpl_id)) return DingTalkError.InvalidConfig;
        setOwnedStr(&_.card_template_id, tpl_id)?;
    }

    pub fn addAllowedUser(*_, staff_id: string): void!DingTalkError {
        const t = trimAscii(staff_id);
        if (t.len == 0 or hasControlChar(t)) return DingTalkError.InvalidTarget;
        let i: usize = 0;
        while (i < _.allowed_users.len) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_users.items[i].asSlice(), t)) return;
        }
        _.allowed_users.reserve(1) catch return DingTalkError.OutOfMemory;
        let entry = cloneOwnedStr(_.alloc, t)?;
        _.allowed_users.appendAssumeCapacity(move entry);
    }

    pub fn isUserAllowed(staff_id: string): bool {
        if (_.allowed_users.len == 0) return true;
        let i: usize = 0;
        while (i < _.allowed_users.len) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_users.items[i].asSlice(), staff_id)) return true;
        }
        return false;
    }

    pub fn effectiveRobotCode(): string {
        return if (_.robot_code.len > 0) _.robot_code.asSlice() else _.client_id.asSlice();
    }

    pub fn supportsStreaming(): bool { return _.card_template_id.len > 0; }
    pub fn validateForStream(): void!DingTalkError {
        if (_.client_id.len == 0 or _.client_secret.len == 0) return DingTalkError.InvalidConfig;
    }
    pub fn validateForWebhook(): void!DingTalkError {
        if (_.webhook_url.len == 0) return DingTalkError.InvalidConfig;
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.client_id.~init();
        zeroAndClearSecret(&_.client_secret); _.client_secret.~init();
        _.webhook_url.~init();
        zeroAndClearSecret(&_.webhook_secret); _.webhook_secret.~init();
        _.robot_code.~init(); _.card_template_id.~init(); _.api_base.~init();
        let i: usize = 0;
        while (i < _.allowed_users.len) : (i += 1) { _.allowed_users.items[i].~init(); }
        _.allowed_users.~init();
    }

    ~init() { _.deinit(); }
}

// ============================================================================
// 4. DingTalkSigner (HMAC-SHA256 + Base64 + URL-Encode + Constant-Time Verify)
// ============================================================================

pub static struct DingTalkSigner {
    /// Computes raw 44-byte Base64 of `HMAC-SHA256(secret, "{timestamp_ms}\n{secret}")`.
    pub fn computeBase64Into(secret: string, timestamp_ms: i64, out_b64: *[DINGTALK_B64_SIG_LEN]u8): void!DingTalkError {
        if (secret.len == 0 or hasControlChar(secret)) return DingTalkError.InvalidSecret;
        if (timestamp_ms <= 0) return DingTalkError.InvalidTimestamp;
        let ts_buf: [32]u8 = undefined;
        const ts_str = std.fmt.bufPrint(&ts_buf, "{d}", .{timestamp_ms}) catch return DingTalkError.InvalidTimestamp;

        let stack_msg: [512]u8 = undefined;
        const msg_len = ts_str.len + 1 + secret.len;
        let digest: [DINGTALK_HMAC_DIGEST_LEN]u8 = undefined;
        if (msg_len <= stack_msg.len) {
            @memcpy(stack_msg[0..ts_str.len], ts_str);
            stack_msg[ts_str.len] = '\n';
            @memcpy(stack_msg[ts_str.len + 1 .. msg_len], secret);
            hmacSha256Raw(&digest, secret, stack_msg[0..msg_len]);
            secureZeroBytes(stack_msg[0..msg_len]);
        } else {
            let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
            mac.update(ts_str);
            mac.update("\n");
            mac.update(secret);
            mac.final(&digest);
        }

        const enc = encodeToSlice(out_b64[0..DINGTALK_B64_SIG_LEN], digest[0..DINGTALK_HMAC_DIGEST_LEN], Base64Variant.Standard) catch {
            return DingTalkError.InvalidSignature;
        };
        if (enc.len != DINGTALK_B64_SIG_LEN) return DingTalkError.InvalidSignature;
    }

    /// Returns raw Base64 signature `base64(hmac_sha256(secret, "{timestamp_ms}\n{secret}"))` (HTTP header `sign`).
    pub fn signBase64(alloc: std.mem.Allocator, secret: string, timestamp_ms: i64): OwnedStr!DingTalkError {
        let b64_buf: [DINGTALK_B64_SIG_LEN]u8 = undefined;
        DingTalkSigner.computeBase64Into(secret, timestamp_ms, &b64_buf)?;
        return cloneOwnedStr(alloc, b64_buf[0..DINGTALK_B64_SIG_LEN]);
    }

    /// Returns exact DingTalk webhook query signature: `url_encode(base64(hmac_sha256(secret, "{timestamp_ms}\n{secret}")))`.
    pub fn signWebhookQuery(alloc: std.mem.Allocator, secret: string, timestamp_ms: i64): OwnedStr!DingTalkError {
        let b64_buf: [DINGTALK_B64_SIG_LEN]u8 = undefined;
        DingTalkSigner.computeBase64Into(secret, timestamp_ms, &b64_buf)?;
        let url_buf: [DINGTALK_B64_SIG_LEN * 3]u8 = undefined;
        const n = PercentEncoding.encodeComponentToBuf(b64_buf[0..DINGTALK_B64_SIG_LEN], url_buf[0..]);
        return cloneOwnedStr(alloc, url_buf[0..n]);
    }

    /// Appends `timestamp` and URL-encoded `sign` query parameters to `webhook_url`.
    pub fn buildSignedWebhookUrl(alloc: std.mem.Allocator, webhook_url: string, secret: string, timestamp_ms: i64): OwnedStr!DingTalkError {
        if (webhook_url.len == 0 or hasControlChar(webhook_url)) return DingTalkError.InvalidConfig;
        let sig = DingTalkSigner.signWebhookQuery(alloc, secret, timestamp_ms)?;
        let out = OwnedBytes.init(alloc);
        pushStr(&out, webhook_url)?;
        pushByte(&out, if (std.mem.indexOfScalar(u8, webhook_url, '?') != null) '&' else '?')?;
        out.appendFmt("timestamp={d}&sign={s}", .{ timestamp_ms, sig.asSlice() }) catch return DingTalkError.OutOfMemory;
        return out;
    }

    /// Checks `|now_ms - timestamp_ms| <= window_ms` safely (official DingTalk window: ±3600s = 3,600,000 ms).
    pub fn isWithinReplayWindow(timestamp_ms: i64, now_ms: i64, window_ms: i64): bool {
        if (timestamp_ms <= 0 or now_ms <= 0 or window_ms < 0) return false;
        const delta: u64 = if (now_ms >= timestamp_ms)
            @as(u64, @intCast(now_ms - timestamp_ms))
        else
            @as(u64, @intCast(timestamp_ms - now_ms));
        return delta <= @as(u64, @intCast(window_ms));
    }

    pub fn verifyHeaderSign(secret: string, timestamp_ms: i64, now_ms: i64, provided_b64_sign: string, window_ms: i64): void!DingTalkError {
        if (!DingTalkSigner.isWithinReplayWindow(timestamp_ms, now_ms, window_ms)) return DingTalkError.TimestampExpired;
        let expected_b64: [DINGTALK_B64_SIG_LEN]u8 = undefined;
        DingTalkSigner.computeBase64Into(secret, timestamp_ms, &expected_b64)?;
        if (!constantTimeEql(expected_b64[0..DINGTALK_B64_SIG_LEN], provided_b64_sign)) return DingTalkError.InvalidSignature;
    }

    pub fn verifyWebhookSign(secret: string, timestamp_ms: i64, now_ms: i64, provided_url_sign: string, window_ms: i64): void!DingTalkError {
        if (!DingTalkSigner.isWithinReplayWindow(timestamp_ms, now_ms, window_ms)) return DingTalkError.TimestampExpired;
        let expected_b64: [DINGTALK_B64_SIG_LEN]u8 = undefined;
        DingTalkSigner.computeBase64Into(secret, timestamp_ms, &expected_b64)?;
        let expected_url: [DINGTALK_B64_SIG_LEN * 3]u8 = undefined;
        const n = PercentEncoding.encodeComponentToBuf(expected_b64[0..DINGTALK_B64_SIG_LEN], expected_url[0..]);
        if (!constantTimeEql(expected_url[0..n], provided_url_sign)) return DingTalkError.InvalidSignature;
    }

    /// Unified callback verifier accepting either raw Base64 header or URL-encoded query signature in constant time.
    pub fn verifyCallback(secret: string, timestamp_ms: i64, now_ms: i64, provided_sign: string, window_ms: i64): void!DingTalkError {
        if (!DingTalkSigner.isWithinReplayWindow(timestamp_ms, now_ms, window_ms)) return DingTalkError.TimestampExpired;
        if (provided_sign.len == 0) return DingTalkError.InvalidSignature;
        let expected_b64: [DINGTALK_B64_SIG_LEN]u8 = undefined;
        DingTalkSigner.computeBase64Into(secret, timestamp_ms, &expected_b64)?;
        let expected_url: [DINGTALK_B64_SIG_LEN * 3]u8 = undefined;
        const n = PercentEncoding.encodeComponentToBuf(expected_b64[0..DINGTALK_B64_SIG_LEN], expected_url[0..]);
        const ok_b64 = constantTimeEql(expected_b64[0..DINGTALK_B64_SIG_LEN], provided_sign);
        const ok_url = constantTimeEql(expected_url[0..n], provided_sign);
        if (!ok_b64 and !ok_url) return DingTalkError.InvalidSignature;
    }
}

// ============================================================================
// 5. Mention Stripping, Slash Commands & DeerFlow Markdown Adaptation
// ============================================================================

/// Strips leading `@mention` tokens from DingTalk group messages (ASCII `@` or fullwidth `＠`).
pub fn stripLeadingAtMentions(text: string): string {
    let s = trimAscii(text);
    while (s.len > 0) {
        let after_at: usize = 0;
        if (s[0] == '@') { after_at = 1; }
        else if (s.len >= 3 and s[0] == 0xEF and s[1] == 0xBC and s[2] == 0xA0) { after_at = 3; }
        else { break; }
        let p = after_at;
        while (p < s.len) {
            const c = s[p];
            if (c == ' ' or c == '\t' or c == '\r' or c == '\n') break;
            if (c == 0xC2 and p + 1 < s.len and s[p + 1] == 0xA0) break;
            if (c == 0xE3 and p + 2 < s.len and s[p + 1] == 0x80 and s[p + 2] == 0x80) break;
            p += 1;
        }
        while (p < s.len) {
            const c = s[p];
            if (c == ' ' or c == '\t' or c == '\r' or c == '\n') { p += 1; }
            else if (c == 0xC2 and p + 1 < s.len and s[p + 1] == 0xA0) { p += 2; }
            else if (c == 0xE3 and p + 2 < s.len and s[p + 1] == 0x80 and s[p + 2] == 0x80) { p += 3; }
            else { break; }
        }
        s = s[p..];
    }
    return trimAscii(s);
}

pub fn isDingTalkSlashCommand(text: string): bool {
    const clean = stripLeadingAtMentions(text);
    if (clean.len < 2 or clean[0] != '/') return false;
    let end: usize = 1;
    while (end < clean.len and clean[end] != ' ' and clean[end] != '\t' and clean[end] != '\r' and clean[end] != '\n') : (end += 1) {}
    const cmd = clean[1..end];
    return std.mem.eql(u8, cmd, "new") or std.mem.eql(u8, cmd, "reset") or
        std.mem.eql(u8, cmd, "status") or std.mem.eql(u8, cmd, "models") or
        std.mem.eql(u8, cmd, "model") or std.mem.eql(u8, cmd, "memory") or
        std.mem.eql(u8, cmd, "help") or std.mem.eql(u8, cmd, "stop");
}

fn isHorizontalRuleLine(line: string): bool {
    const t = trimAscii(line);
    if (t.len < 3) return false;
    let i: usize = 0;
    while (i < t.len) : (i += 1) { if (t[i] != '-') return false; }
    return true;
}

/// Adapts standard Markdown for DingTalk's `sampleMarkdown` renderer (DeerFlow port).
pub fn adaptMarkdownForDingTalk(alloc: std.mem.Allocator, text: string): OwnedStr!DingTalkError {
    let out = OwnedBytes.init(alloc);
    let in_code = false;
    let pos: usize = 0;
    while (pos < text.len) {
        let line_end = pos;
        while (line_end < text.len and text[line_end] != '\n') : (line_end += 1) {}
        const raw_line = text[pos..line_end];
        const has_nl = line_end < text.len;
        const line = if (raw_line.len > 0 and raw_line[raw_line.len - 1] == '\r') raw_line[0 .. raw_line.len - 1] else raw_line;
        const trimmed = trimAscii(line);

        if (std.mem.startsWith(u8, trimmed, "```")) {
            if (!in_code) {
                in_code = true;
                const lang = trimAscii(trimmed[3..]);
                if (lang.len > 0) { pushStr(&out, "> **")?; pushStr(&out, lang)?; pushStr(&out, "**\n")?; }
            } else {
                in_code = false;
                if (has_nl) pushByte(&out, '\n')?;
            }
        } else if (in_code) {
            pushStr(&out, "> ")?; pushStr(&out, line)?;
            if (has_nl) pushByte(&out, '\n')?;
        } else if (isHorizontalRuleLine(line)) {
            pushStr(&out, "───────────")?;
            if (has_nl) pushByte(&out, '\n')?;
        } else {
            let i: usize = 0;
            while (i < line.len) {
                if (line[i] == '`') {
                    if (end_idx := std.mem.indexOfScalarPos(u8, line, i + 1, '`')) {
                        if (end_idx > i + 1) {
                            pushStr(&out, "**")?; pushStr(&out, trimAscii(line[i + 1 .. end_idx]))?; pushStr(&out, "**")?;
                            i = end_idx + 1;
                            continue;
                        }
                    }
                }
                pushByte(&out, line[i])?;
                i += 1;
            }
            if (has_nl) pushByte(&out, '\n')?;
        }
        pos = if (has_nl) line_end + 1 else text.len;
    }
    return out;
}

// ============================================================================
// 6. DingTalkInboundMessage, Attachments, Parser & Dedup Ring
// ============================================================================

pub struct DingTalkInboundAttachment {
    pub kind: OwnedStr,
    pub download_code: OwnedStr,
    pub filename: OwnedStr,
    pub recognition: OwnedStr,
    pub duration_ms: i64,

    pub static fn init(alloc: std.mem.Allocator, kind: string, download_code: string, filename: string, recognition: string, duration_ms: i64): DingTalkInboundAttachment!DingTalkError {
        let k = cloneOwnedStr(alloc, kind)?;
        let dc = cloneOwnedStr(alloc, download_code)?;
        let fn_s = cloneOwnedStr(alloc, filename)?;
        let rec = cloneOwnedStr(alloc, recognition)?;
        return DingTalkInboundAttachment{ kind: move k, download_code: move dc, filename: move fn_s, recognition: move rec, duration_ms: duration_ms };
    }

    pub fn deinit(*_) { _.kind.~init(); _.download_code.~init(); _.filename.~init(); _.recognition.~init(); }
    ~init() { _.deinit(); }
}

pub struct DingTalkInboundMessage {
    alloc: std.mem.Allocator,
    released: bool,
    pub msg_id: OwnedStr,
    pub conversation_id: OwnedStr,
    pub conversation_type: DingTalkConversationType,
    pub conversation_title: OwnedStr,
    pub sender_staff_id: OwnedStr,
    pub sender_id: OwnedStr,
    pub sender_nick: OwnedStr,
    pub chatbot_corp_id: OwnedStr,
    pub robot_code: OwnedStr,
    pub msg_type: DingTalkMsgType,
    pub raw_text: OwnedStr,
    pub clean_text: OwnedStr,
    pub is_in_at_list: bool,
    pub session_webhook: OwnedStr,
    pub session_webhook_expired_ms: i64,
    pub create_at_ms: i64,
    pub is_command: bool,
    pub attachments: ManagedVec<DingTalkInboundAttachment>,

    pub fn chatId(): string {
        if (_.conversation_type == .Group) return _.conversation_id.asSlice();
        return if (_.sender_staff_id.len > 0) _.sender_staff_id.asSlice() else _.sender_id.asSlice();
    }

    pub fn topicId(): string { return if (_.conversation_type == .Group) _.msg_id.asSlice() else ""; }

    pub fn isSessionWebhookValid(now_ms: i64): bool {
        if (_.session_webhook.len == 0) return false;
        return _.session_webhook_expired_ms <= 0 or now_ms < _.session_webhook_expired_ms;
    }

    pub fn cardSourceKey(alloc: std.mem.Allocator): OwnedStr!DingTalkError {
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}:{s}:{s}:{s}", .{ _.conversation_type.code(), _.sender_staff_id.asSlice(), _.conversation_id.asSlice(), _.msg_id.asSlice() }) catch {
            return DingTalkError.OutOfMemory;
        };
        return out;
    }

    pub fn attachmentCount(): usize { return _.attachments.len; }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.msg_id.~init(); _.conversation_id.~init(); _.conversation_title.~init();
        _.sender_staff_id.~init(); _.sender_id.~init(); _.sender_nick.~init();
        _.chatbot_corp_id.~init(); _.robot_code.~init(); _.raw_text.~init();
        _.clean_text.~init(); _.session_webhook.~init();
        let i: usize = 0;
        while (i < _.attachments.len) : (i += 1) { _.attachments.items[i].deinit(); }
        _.attachments.~init();
    }

    ~init() { _.deinit(); }
}

fn parseRichTextArray(alloc: std.mem.Allocator, arr_json: string, text_out: *OwnedBytes, attachments: *ManagedVec<DingTalkInboundAttachment>): void!DingTalkError {
    let p = skipJsonWs(arr_json, 0);
    if (p >= arr_json.len or arr_json[p] != '[') return;
    p += 1;
    let img_idx: usize = 0;
    while (p < arr_json.len) {
        p = skipJsonWs(arr_json, p);
        if (p >= arr_json.len or arr_json[p] == ']') break;
        if (arr_json[p] == ',') { p += 1; continue; }
        const elem_end = scanJsonValueEnd(arr_json, p) ?? break;
        const elem = arr_json[p..elem_end];
        if (elem.len > 0 and elem[0] == '{') {
            if (part_opt := extractJsonStringAlloc(alloc, elem, "text")?) {
                let part = move part_opt;
                if (part.len > 0) { if (text_out.len > 0) pushByte(text_out, ' ')?; pushStr(text_out, part.asSlice())?; }
            }
            if (dl_opt := extractJsonStringAlloc(alloc, elem, "downloadCode")?) {
                let dl = move dl_opt;
                if (dl.len > 0) {
                    let name_buf: [32]u8 = undefined;
                    const fname = std.fmt.bufPrint(&name_buf, "image_{d}.png", .{img_idx}) catch "image.png";
                    attachments.reserve(1) catch return DingTalkError.OutOfMemory;
                    let att = DingTalkInboundAttachment.init(alloc, "image", dl.asSlice(), fname, "", 0)?;
                    attachments.appendAssumeCapacity(move att);
                    img_idx += 1;
                }
            }
        }
        p = elem_end;
    }
}

pub static struct DingTalkInboundParser {
    /// Parses a DingTalk Stream / Robot callback JSON payload into a `DingTalkInboundMessage`.
    pub fn parse(alloc: std.mem.Allocator, json_body: string): DingTalkInboundMessage!DingTalkError {
        if (json_body.len == 0 or json_body.len > DINGTALK_MAX_PAYLOAD_BYTES) return DingTalkError.InvalidJson;
        const start = skipJsonWs(json_body, 0);
        if (start >= json_body.len or json_body[start] != '{') return DingTalkError.InvalidJson;

        let conv_id = (extractJsonStringAlloc(alloc, json_body, "conversationId")?) ?? return DingTalkError.MissingField;
        let conv_type_raw = (extractJsonRawStringOrScalar(alloc, json_body, "conversationType")?) ?? cloneOwnedStr(alloc, "1")?;
        const conv_type = DingTalkConversationType.fromRaw(conv_type_raw.asSlice());
        let msg_type_str = (extractJsonStringAlloc(alloc, json_body, "msgtype")?) ?? cloneOwnedStr(alloc, "text")?;
        const msg_type = DingTalkMsgType.fromStr(msg_type_str.asSlice());

        let msg_id = extractJsonStrOrEmpty(alloc, json_body, "msgId")?;
        let conv_title = extractJsonStrOrEmpty(alloc, json_body, "conversationTitle")?;
        let sender_staff_id = extractJsonStrOrEmpty(alloc, json_body, "senderStaffId")?;
        let sender_id = extractJsonStrOrEmpty(alloc, json_body, "senderId")?;
        let sender_nick = extractJsonStrOrEmpty(alloc, json_body, "senderNick")?;
        let chatbot_corp_id = extractJsonStrOrEmpty(alloc, json_body, "chatbotCorpId")?;
        let robot_code = extractJsonStrOrEmpty(alloc, json_body, "robotCode")?;
        let session_webhook = extractJsonStrOrEmpty(alloc, json_body, "sessionWebhook")?;
        const session_expired = extractJsonInt(json_body, "sessionWebhookExpiredTime") ?? 0;
        const create_at = extractJsonInt(json_body, "createAt") ?? 0;
        const is_at = extractJsonBool(json_body, "isInAtList") ?? false;

        let raw_text = OwnedBytes.init(alloc);
        let attachments = ManagedVec<DingTalkInboundAttachment>.init(alloc);

        switch (msg_type) {
            .Text => {
                if (text_obj := findJsonObjectField(json_body, "text")) {
                    if (c_opt := extractJsonStringAlloc(alloc, text_obj, "content")?) {
                        let c_str = move c_opt;
                        pushStr(&raw_text, c_str.asSlice())?;
                    }
                }
            },
            .RichText => {
                if (content_obj := findJsonObjectField(json_body, "content")) {
                    if (rt_arr := findJsonObjectField(content_obj, "richText")) {
                        parseRichTextArray(alloc, rt_arr, &raw_text, &attachments)?;
                    }
                }
            },
            .Picture => {
                if (content_obj := findJsonObjectField(json_body, "content")) {
                    if (dl_opt := extractJsonStringAlloc(alloc, content_obj, "downloadCode")?) {
                        let dl = move dl_opt;
                        if (dl.len > 0) {
                            attachments.reserve(1) catch return DingTalkError.OutOfMemory;
                            let att = DingTalkInboundAttachment.init(alloc, "image", dl.asSlice(), "image.png", "", 0)?;
                            attachments.appendAssumeCapacity(move att);
                        }
                    }
                }
            },
            .Audio => {
                if (content_obj := findJsonObjectField(json_body, "content")) {
                    let dl = extractJsonStrOrEmpty(alloc, content_obj, "downloadCode")?;
                    let rec = extractJsonStrOrEmpty(alloc, content_obj, "recognition")?;
                    const dur = extractJsonInt(content_obj, "duration") ?? 0;
                    if (rec.len > 0) pushStr(&raw_text, rec.asSlice())?;
                    if (dl.len > 0) {
                        attachments.reserve(1) catch return DingTalkError.OutOfMemory;
                        let att = DingTalkInboundAttachment.init(alloc, "audio", dl.asSlice(), "audio.amr", rec.asSlice(), dur)?;
                        attachments.appendAssumeCapacity(move att);
                    }
                }
            },
            .File => {
                if (content_obj := findJsonObjectField(json_body, "content")) {
                    if (dl_opt := extractJsonStringAlloc(alloc, content_obj, "downloadCode")?) {
                        let dl = move dl_opt;
                        let fname = (extractJsonStringAlloc(alloc, content_obj, "fileName")?) ?? cloneOwnedStr(alloc, "file.bin")?;
                        if (dl.len > 0) {
                            attachments.reserve(1) catch return DingTalkError.OutOfMemory;
                            let att = DingTalkInboundAttachment.init(alloc, "file", dl.asSlice(), fname.asSlice(), "", 0)?;
                            attachments.appendAssumeCapacity(move att);
                        }
                    }
                }
            },
            .Video, .Unknown => {},
        }

        let clean_text = cloneOwnedStr(alloc, stripLeadingAtMentions(raw_text.asSlice()))?;
        const is_cmd = isDingTalkSlashCommand(clean_text.asSlice());

        return DingTalkInboundMessage{
            alloc: alloc, released: false, msg_id: move msg_id, conversation_id: move conv_id,
            conversation_type: conv_type, conversation_title: move conv_title,
            sender_staff_id: move sender_staff_id, sender_id: move sender_id, sender_nick: move sender_nick,
            chatbot_corp_id: move chatbot_corp_id, robot_code: move robot_code, msg_type: msg_type,
            raw_text: move raw_text, clean_text: move clean_text, is_in_at_list: is_at,
            session_webhook: move session_webhook, session_webhook_expired_ms: session_expired,
            create_at_ms: create_at, is_command: is_cmd, attachments: move attachments,
        };
    }

    /// Validates DingTalk Robot OpenAPI HTTP 200 send ACK (`processQueryKey`, invalid/flow-controlled lists).
    pub fn validateRobotSendResponse(json_body: string, recipient_staff_id: string): void!DingTalkError {
        const key_raw = findJsonObjectField(json_body, "processQueryKey") ?? return DingTalkError.ApiRejected;
        if (key_raw.len < 3 or key_raw[0] != '"' or key_raw[key_raw.len - 1] != '"') return DingTalkError.ApiRejected;
        if (trimAscii(key_raw[1 .. key_raw.len - 1]).len == 0) return DingTalkError.ApiRejected;
        if (recipient_staff_id.len == 0) return;

        if (inv_list := findJsonObjectField(json_body, "invalidStaffIdList")) {
            if (!std.mem.eql(u8, inv_list, "null")) {
                if (inv_list.len == 0 or inv_list[0] != '[' or jsonStringArrayContains(inv_list, recipient_staff_id)) {
                    return DingTalkError.ApiRejected;
                }
            }
        }
        if (fc_list := findJsonObjectField(json_body, "flowControlledStaffIdList")) {
            if (!std.mem.eql(u8, fc_list, "null")) {
                if (fc_list.len == 0 or fc_list[0] != '[' or jsonStringArrayContains(fc_list, recipient_staff_id)) {
                    return DingTalkError.ApiRejected;
                }
            }
        }
    }
}

pub struct DingTalkDedupEntry {
    pub msg_id: OwnedStr,
    pub seen_at_ms: i64,
    pub fn deinit(*_) { _.msg_id.~init(); _.seen_at_ms = 0; }
}

pub struct DingTalkDedupRing {
    alloc: std.mem.Allocator,
    released: bool,
    entries: ManagedVec<DingTalkDedupEntry>,
    capacity: usize,
    cursor: usize,
    ttl_ms: i64,

    pub static fn init(alloc: std.mem.Allocator, capacity: usize, ttl_ms: i64): DingTalkDedupRing {
        return DingTalkDedupRing{
            alloc: alloc, released: false, entries: ManagedVec<DingTalkDedupEntry>.init(alloc),
            capacity: if (capacity == 0) DINGTALK_DEDUP_CAPACITY else capacity, cursor: 0, ttl_ms: ttl_ms,
        };
    }

    pub fn checkAndInsert(*_, msg_id: string, now_ms: i64): bool!DingTalkError {
        if (msg_id.len == 0) return false;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].msg_id.asSlice(), msg_id)) {
                if (_.ttl_ms <= 0 or (now_ms >= _.entries.items[i].seen_at_ms and (now_ms - _.entries.items[i].seen_at_ms) <= _.ttl_ms)) {
                    return true;
                }
                _.entries.items[i].seen_at_ms = now_ms;
                return false;
            }
        }
        if (_.entries.len < _.capacity) {
            _.entries.reserve(1) catch return DingTalkError.OutOfMemory;
            let owned = cloneOwnedStr(_.alloc, msg_id)?;
            _.entries.appendAssumeCapacity(DingTalkDedupEntry{ msg_id: move owned, seen_at_ms: now_ms });
        } else {
            const idx = _.cursor % _.capacity;
            setOwnedStr(&_.entries.items[idx].msg_id, msg_id)?;
            _.entries.items[idx].seen_at_ms = now_ms;
            _.cursor = (idx + 1) % _.capacity;
        }
        return false;
    }

    pub fn count(): usize { return _.entries.len; }
    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) { _.entries.items[i].deinit(); }
        _.entries.~init();
    }
    ~init() { _.deinit(); }
}

// ============================================================================
// 7. UTF-8 Byte-Budget & Markdown Code-Fence Aware Chunker
// ============================================================================

fn utf8SafeCutIndex(s: string, max_bytes: usize): usize {
    if (s.len <= max_bytes) return s.len;
    let cut = max_bytes;
    while (cut > 0 and (s[cut] & 0xC0) == 0x80) : (cut -= 1) {}
    if (cut == 0) {
        let step: usize = 1;
        while (step < s.len and (s[step] & 0xC0) == 0x80) : (step += 1) {}
        return step;
    }
    return cut;
}

fn findUnclosedFenceLang(chunk: string): string? {
    let open = false;
    let lang: string = "";
    let pos: usize = 0;
    while (pos < chunk.len) {
        let line_end = pos;
        while (line_end < chunk.len and chunk[line_end] != '\n') : (line_end += 1) {}
        const trimmed = trimAscii(chunk[pos..line_end]);
        if (std.mem.startsWith(u8, trimmed, "```")) {
            if (!open) { open = true; lang = trimAscii(trimmed[3..]); }
            else { open = false; lang = ""; }
        }
        pos = if (line_end < chunk.len) line_end + 1 else chunk.len;
    }
    return if (open) lang else null;
}

pub struct DingTalkChunkList {
    alloc: std.mem.Allocator,
    released: bool,
    pub items: ManagedVec<OwnedStr>,

    pub fn count(): usize { return _.items.len; }
    pub fn at(idx: usize): string { return _.items.items[idx].asSlice(); }
    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) { _.items.items[i].~init(); }
        _.items.~init();
    }
    ~init() { _.deinit(); }
}

// ============================================================================
// 8. DingTalkOutboundBuilder (Webhook, ActionCard, FeedCard, Robot, AI Card)
// ============================================================================

pub struct DingTalkActionButton { pub title: string, pub action_url: string }
pub struct DingTalkFeedLink { pub title: string, pub message_url: string, pub pic_url: string }

pub static struct DingTalkOutboundBuilder {
    /// Splits `text` into UTF-8 safe chunks within `max_bytes`, closing/re-opening Markdown fences.
    pub fn chunkUtf8(alloc: std.mem.Allocator, text: string, max_bytes: usize): DingTalkChunkList!DingTalkError {
        if (max_bytes < 32) return DingTalkError.InvalidChunkLimit;
        let list = ManagedVec<OwnedStr>.init(alloc);

        if (text.len <= max_bytes) {
            list.reserve(1) catch return DingTalkError.OutOfMemory;
            let one = cloneOwnedStr(alloc, text)?;
            list.appendAssumeCapacity(move one);
        } else {
            let remaining = text;
            let pending_fence = OwnedBytes.init(alloc);
            while (remaining.len > 0) {
                const reopen_overhead: usize = if (pending_fence.len > 0) (3 + pending_fence.len + 1) else (0 as usize);
                const close_reserve: usize = 4;

                if (list.len >= DINGTALK_MAX_CHUNK_BATCH - 1 and remaining.len + reopen_overhead > max_bytes) {
                    const tail_overhead = reopen_overhead + DINGTALK_TRUNCATION_MARKER.len;
                    const budget: usize = if (max_bytes > tail_overhead) (max_bytes - tail_overhead) else (1 as usize);
                    const cut = utf8SafeCutIndex(remaining, budget);
                    let chunk = OwnedBytes.init(alloc);
                    if (pending_fence.len > 0) { pushStr(&chunk, "```")?; pushStr(&chunk, pending_fence.asSlice())?; pushByte(&chunk, '\n')?; }
                    pushStr(&chunk, remaining[0..cut])?;
                    pushStr(&chunk, DINGTALK_TRUNCATION_MARKER)?;
                    list.reserve(1) catch return DingTalkError.OutOfMemory;
                    list.appendAssumeCapacity(move chunk);
                    break;
                }

                if (remaining.len + reopen_overhead <= max_bytes) {
                    let chunk = OwnedBytes.init(alloc);
                    if (pending_fence.len > 0) { pushStr(&chunk, "```")?; pushStr(&chunk, pending_fence.asSlice())?; pushByte(&chunk, '\n')?; }
                    pushStr(&chunk, remaining)?;
                    list.reserve(1) catch return DingTalkError.OutOfMemory;
                    list.appendAssumeCapacity(move chunk);
                    break;
                }

                const body_budget: usize = if (max_bytes > reopen_overhead + close_reserve)
                    (max_bytes - reopen_overhead - close_reserve) else (max_bytes - reopen_overhead);
                let cut = utf8SafeCutIndex(remaining, body_budget);
                if (nl := std.mem.lastIndexOfScalar(u8, remaining[0..cut], '\n')) { if (nl > 0) cut = nl + 1; }

                let chunk = OwnedBytes.init(alloc);
                if (pending_fence.len > 0) { pushStr(&chunk, "```")?; pushStr(&chunk, pending_fence.asSlice())?; pushByte(&chunk, '\n')?; }
                pushStr(&chunk, remaining[0..cut])?;

                if (open_lang := findUnclosedFenceLang(chunk.asSlice())) {
                    let next_lang = cloneOwnedStr(alloc, open_lang)?;
                    if (chunk.len > 0 and chunk.asSlice()[chunk.len - 1] != '\n') pushByte(&chunk, '\n')?;
                    pushStr(&chunk, "```")?;
                    setOwnedStr(&pending_fence, next_lang.asSlice())?;
                } else { pending_fence.clearRetainingCapacity(); }

                list.reserve(1) catch return DingTalkError.OutOfMemory;
                list.appendAssumeCapacity(move chunk);
                remaining = remaining[cut..];
            }
        }
        return DingTalkChunkList{ alloc: alloc, released: false, items: move list };
    }

    pub fn buildWebhookText(alloc: std.mem.Allocator, content: string, at_mobiles: []const string, at_user_ids: []const string, is_at_all: bool): OwnedStr!DingTalkError {
        if (content.len == 0) return DingTalkError.MissingField;
        if (content.len > DINGTALK_MAX_TEXT_BYTES) return DingTalkError.MessageTooLong;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"text\",\"text\":{\"content\":", content)?;
        pushStr(&out, "},\"at\":{\"atMobiles\":")?; appendJsonStringArray(&out, at_mobiles)?;
        pushStr(&out, ",\"atUserIds\":")?; appendJsonStringArray(&out, at_user_ids)?;
        pushStr(&out, ",\"isAtAll\":")?; pushStr(&out, if (is_at_all) "true" else "false")?;
        pushStr(&out, "}}")?;
        return out;
    }

    pub fn buildWebhookMarkdown(alloc: std.mem.Allocator, title: string, text: string, at_mobiles: []const string, at_user_ids: []const string, is_at_all: bool): OwnedStr!DingTalkError {
        if (title.len == 0 or text.len == 0) return DingTalkError.MissingField;
        if (text.len > DINGTALK_MAX_MARKDOWN_BYTES) return DingTalkError.MessageTooLong;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"markdown\",\"markdown\":{\"title\":", title)?;
        jsonKvStr(&out, ",\"text\":", text)?;
        pushStr(&out, "},\"at\":{\"atMobiles\":")?; appendJsonStringArray(&out, at_mobiles)?;
        pushStr(&out, ",\"atUserIds\":")?; appendJsonStringArray(&out, at_user_ids)?;
        pushStr(&out, ",\"isAtAll\":")?; pushStr(&out, if (is_at_all) "true" else "false")?;
        pushStr(&out, "}}")?;
        return out;
    }

    pub fn buildActionCardSingle(alloc: std.mem.Allocator, title: string, text: string, single_title: string, single_url: string, btn_orientation: DingTalkBtnOrientation): OwnedStr!DingTalkError {
        if (title.len == 0 or text.len == 0 or single_title.len == 0 or single_url.len == 0) return DingTalkError.MissingField;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"actionCard\",\"actionCard\":{\"title\":", title)?;
        jsonKvStr(&out, ",\"text\":", text)?;
        jsonKvStr(&out, ",\"btnOrientation\":", btn_orientation.code())?;
        jsonKvStr(&out, ",\"singleTitle\":", single_title)?;
        jsonKvStr(&out, ",\"singleURL\":", single_url)?;
        pushStr(&out, "}}")?;
        return out;
    }

    pub fn buildActionCardMulti(alloc: std.mem.Allocator, title: string, text: string, buttons: []const DingTalkActionButton, btn_orientation: DingTalkBtnOrientation): OwnedStr!DingTalkError {
        if (title.len == 0 or text.len == 0 or buttons.len == 0) return DingTalkError.MissingField;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"actionCard\",\"actionCard\":{\"title\":", title)?;
        jsonKvStr(&out, ",\"text\":", text)?;
        jsonKvStr(&out, ",\"btnOrientation\":", btn_orientation.code())?;
        pushStr(&out, ",\"btns\":[")?;
        let i: usize = 0;
        while (i < buttons.len) : (i += 1) {
            if (i > 0) pushByte(&out, ',')?;
            jsonKvStr(&out, "{\"title\":", buttons[i].title)?;
            jsonKvStr(&out, ",\"actionURL\":", buttons[i].action_url)?;
            pushByte(&out, '}')?;
        }
        pushStr(&out, "]}}")?;
        return out;
    }

    pub fn buildFeedCard(alloc: std.mem.Allocator, links: []const DingTalkFeedLink): OwnedStr!DingTalkError {
        if (links.len == 0) return DingTalkError.MissingField;
        let out = OwnedBytes.init(alloc);
        pushStr(&out, "{\"msgtype\":\"feedCard\",\"feedCard\":{\"links\":[")?;
        let i: usize = 0;
        while (i < links.len) : (i += 1) {
            if (i > 0) pushByte(&out, ',')?;
            jsonKvStr(&out, "{\"title\":", links[i].title)?;
            jsonKvStr(&out, ",\"messageURL\":", links[i].message_url)?;
            jsonKvStr(&out, ",\"picURL\":", links[i].pic_url)?;
            pushByte(&out, '}')?;
        }
        pushStr(&out, "]}}")?;
        return out;
    }

    pub fn buildRobotP2pMarkdown(alloc: std.mem.Allocator, robot_code: string, user_id: string, title: string, text: string): OwnedStr!DingTalkError {
        if (robot_code.len == 0 or user_id.len == 0 or title.len == 0 or text.len == 0) return DingTalkError.MissingField;
        let param_json = OwnedBytes.init(alloc);
        jsonKvStr(&param_json, "{\"title\":", title)?;
        jsonKvStr(&param_json, ",\"text\":", text)?;
        pushByte(&param_json, '}')?;

        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgKey\":\"sampleMarkdown\",\"msgParam\":", param_json.asSlice())?;
        jsonKvStr(&out, ",\"robotCode\":", robot_code)?;
        jsonKvStr(&out, ",\"userIds\":[", user_id)?;
        pushStr(&out, "]}")?;
        return out;
    }

    pub fn buildRobotGroupMarkdown(alloc: std.mem.Allocator, robot_code: string, open_conversation_id: string, title: string, text: string): OwnedStr!DingTalkError {
        if (robot_code.len == 0 or open_conversation_id.len == 0 or title.len == 0 or text.len == 0) return DingTalkError.MissingField;
        let param_json = OwnedBytes.init(alloc);
        jsonKvStr(&param_json, "{\"title\":", title)?;
        jsonKvStr(&param_json, ",\"text\":", text)?;
        pushByte(&param_json, '}')?;

        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgKey\":\"sampleMarkdown\",\"msgParam\":", param_json.asSlice())?;
        jsonKvStr(&out, ",\"robotCode\":", robot_code)?;
        jsonKvStr(&out, ",\"openConversationId\":", open_conversation_id)?;
        pushByte(&out, '}')?;
        return out;
    }

    pub fn buildRobotMediaPayload(alloc: std.mem.Allocator, robot_code: string, conv_type: DingTalkConversationType, target_id: string, media_id: string, filename: string, file_size: usize, is_image: bool): OwnedStr!DingTalkError {
        if (robot_code.len == 0 or target_id.len == 0 or media_id.len == 0) return DingTalkError.MissingField;
        let param_json = OwnedBytes.init(alloc);
        if (is_image) {
            jsonKvStr(&param_json, "{\"photoURL\":", media_id)?;
            pushByte(&param_json, '}')?;
        } else {
            jsonKvStr(&param_json, "{\"fileUrl\":", media_id)?;
            jsonKvStr(&param_json, ",\"fileName\":", if (filename.len > 0) filename else "file.bin")?;
            param_json.appendFmt(",\"fileSize\":\"{d}\"}}", .{file_size}) catch return DingTalkError.OutOfMemory;
        }
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgKey\":", if (is_image) "sampleImageMsg" else "sampleFile")?;
        jsonKvStr(&out, ",\"msgParam\":", param_json.asSlice())?;
        jsonKvStr(&out, ",\"robotCode\":", robot_code)?;
        if (conv_type == .Group) {
            jsonKvStr(&out, ",\"openConversationId\":", target_id)?;
            pushByte(&out, '}')?;
        } else {
            jsonKvStr(&out, ",\"userIds\":[", target_id)?;
            pushStr(&out, "]}")?;
        }
        return out;
    }

    /// Builds DingTalk AI Card `POST /v1.0/card/instances/createAndDeliver` payload.
    pub fn buildAiCardCreateAndDeliver(alloc: std.mem.Allocator, card_template_id: string, out_track_id: string, conv_type: DingTalkConversationType, target_id: string, robot_code: string, initial_content: string, flow_status: DingTalkCardFlowStatus): OwnedStr!DingTalkError {
        if (card_template_id.len == 0 or out_track_id.len == 0 or target_id.len == 0) return DingTalkError.MissingField;
        if (conv_type == .Group and robot_code.len == 0) return DingTalkError.MissingField;

        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"cardTemplateId\":", card_template_id)?;
        jsonKvStr(&out, ",\"outTrackId\":", out_track_id)?;
        jsonKvStr(&out, ",\"cardData\":{\"cardParamMap\":{\"content\":", initial_content)?;
        jsonKvStr(&out, ",\"flowStatus\":", flow_status.code())?;
        pushStr(&out, "}},\"callbackType\":\"STREAM\",\"imGroupOpenSpaceModel\":{\"supportForward\":true},\"imRobotOpenSpaceModel\":{\"supportForward\":true},\"openSpaceId\":")?;

        let space_id = OwnedBytes.init(alloc);
        if (conv_type == .Group) {
            pushStr(&space_id, "dtv1.card//IM_GROUP.")?; pushStr(&space_id, target_id)?;
            appendJsonQuoted(&out, space_id.asSlice())?;
            jsonKvStr(&out, ",\"imGroupOpenDeliverModel\":{\"robotCode\":", robot_code)?;
            pushStr(&out, "}}")?;
        } else {
            pushStr(&space_id, "dtv1.card//IM_ROBOT.")?; pushStr(&space_id, target_id)?;
            appendJsonQuoted(&out, space_id.asSlice())?;
            pushStr(&out, ",\"imRobotOpenDeliverModel\":{\"spaceType\":\"IM_ROBOT\"}}")?;
        }
        return out;
    }

    /// Builds DingTalk AI Card streaming chunk update payload (`PUT /v1.0/card/streaming`).
    pub fn buildAiCardStreamUpdate(alloc: std.mem.Allocator, out_track_id: string, guid: string, key: string, content: string, flow_status: DingTalkCardFlowStatus, is_full: bool, is_finalize: bool, is_error: bool): OwnedStr!DingTalkError {
        if (out_track_id.len == 0 or guid.len == 0 or key.len == 0) return DingTalkError.MissingField;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"outTrackId\":", out_track_id)?;
        jsonKvStr(&out, ",\"guid\":", guid)?;
        jsonKvStr(&out, ",\"key\":", key)?;
        jsonKvStr(&out, ",\"content\":", content)?;
        jsonKvStr(&out, ",\"flowStatus\":", flow_status.code())?;
        pushStr(&out, ",\"isFull\":")?; pushStr(&out, if (is_full) "true" else "false")?;
        pushStr(&out, ",\"isFinalize\":")?; pushStr(&out, if (is_finalize) "true" else "false")?;
        pushStr(&out, ",\"isError\":")?; pushStr(&out, if (is_error) "true" else "false")?;
        pushByte(&out, '}')?;
        return out;
    }

    /// Builds DingTalk AI Card status update payload (`PUT /v1.0/card/instances`) for flowStatus transitions.
    pub fn buildAiCardStatusUpdate(alloc: std.mem.Allocator, out_track_id: string, content: string, flow_status: DingTalkCardFlowStatus): OwnedStr!DingTalkError {
        if (out_track_id.len == 0) return DingTalkError.MissingField;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"outTrackId\":", out_track_id)?;
        jsonKvStr(&out, ",\"cardData\":{\"cardParamMap\":{\"content\":", content)?;
        jsonKvStr(&out, ",\"flowStatus\":", flow_status.code())?;
        pushStr(&out, "}}}")?;
        return out;
    }
}

// ============================================================================
// 9. DingTalkAiCardTracker & DingTalkTokenCache
// ============================================================================

pub struct DingTalkAiCardSession {
    pub source_key: OwnedStr,
    pub out_track_id: OwnedStr,
    pub flow_status: DingTalkCardFlowStatus,
    pub chunk_seq: u64,
    pub fn deinit(*_) { _.source_key.~init(); _.out_track_id.~init(); }
}

pub struct DingTalkAiCardTracker {
    alloc: std.mem.Allocator,
    released: bool,
    sessions: ManagedVec<DingTalkAiCardSession>,

    pub static fn init(alloc: std.mem.Allocator): DingTalkAiCardTracker {
        return DingTalkAiCardTracker{ alloc: alloc, released: false, sessions: ManagedVec<DingTalkAiCardSession>.init(alloc) };
    }

    pub fn register(*_, source_key: string, out_track_id: string): void!DingTalkError {
        if (source_key.len == 0 or out_track_id.len == 0) return DingTalkError.MissingField;
        let i: usize = 0;
        while (i < _.sessions.len) : (i += 1) {
            if (std.mem.eql(u8, _.sessions.items[i].source_key.asSlice(), source_key)) {
                setOwnedStr(&_.sessions.items[i].out_track_id, out_track_id)?;
                _.sessions.items[i].flow_status = .Processing;
                _.sessions.items[i].chunk_seq = 0;
                return;
            }
        }
        _.sessions.reserve(1) catch return DingTalkError.OutOfMemory;
        let sk = cloneOwnedStr(_.alloc, source_key)?;
        let tid = cloneOwnedStr(_.alloc, out_track_id)?;
        _.sessions.appendAssumeCapacity(DingTalkAiCardSession{ source_key: move sk, out_track_id: move tid, flow_status: .Processing, chunk_seq: 0 });
    }

    pub fn transition(*_, source_key: string, next_status: DingTalkCardFlowStatus): string!DingTalkError {
        let i: usize = 0;
        while (i < _.sessions.len) : (i += 1) {
            if (std.mem.eql(u8, _.sessions.items[i].source_key.asSlice(), source_key)) {
                _.sessions.items[i].flow_status = next_status;
                _.sessions.items[i].chunk_seq += 1;
                return _.sessions.items[i].out_track_id.asSlice();
            }
        }
        return DingTalkError.CardTrackNotFound;
    }

    pub fn lookupTrackId(source_key: string): string? {
        let i: usize = 0;
        while (i < _.sessions.len) : (i += 1) {
            if (std.mem.eql(u8, _.sessions.items[i].source_key.asSlice(), source_key)) return _.sessions.items[i].out_track_id.asSlice();
        }
        return null;
    }

    pub fn lookupStatus(source_key: string): DingTalkCardFlowStatus? {
        let i: usize = 0;
        while (i < _.sessions.len) : (i += 1) {
            if (std.mem.eql(u8, _.sessions.items[i].source_key.asSlice(), source_key)) return _.sessions.items[i].flow_status;
        }
        return null;
    }

    pub fn remove(*_, source_key: string): bool {
        let i: usize = 0;
        while (i < _.sessions.len) : (i += 1) {
            if (std.mem.eql(u8, _.sessions.items[i].source_key.asSlice(), source_key)) {
                _.sessions.items[i].deinit();
                * = _.sessions.swapRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn activeCount(): usize { return _.sessions.len; }
    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.sessions.len) : (i += 1) { _.sessions.items[i].deinit(); }
        _.sessions.~init();
    }
    ~init() { _.deinit(); }
}

pub struct DingTalkTokenCache {
    alloc: std.mem.Allocator,
    released: bool,
    access_token: OwnedStr,
    pub expires_at_sec: i64,
    pub fetched_at_sec: i64,
    pub refresh_margin_sec: i64,
    pub refresh_count: u64,

    pub static fn init(alloc: std.mem.Allocator, refresh_margin_sec: i64): DingTalkTokenCache {
        return DingTalkTokenCache{
            alloc: alloc, released: false, access_token: OwnedBytes.init(alloc),
            expires_at_sec: 0, fetched_at_sec: 0,
            refresh_margin_sec: if (refresh_margin_sec < 0) DINGTALK_TOKEN_REFRESH_MARGIN_SEC else refresh_margin_sec,
            refresh_count: 0,
        };
    }

    pub static fn buildTokenRequestBody(alloc: std.mem.Allocator, client_id: string, client_secret: string): OwnedStr!DingTalkError {
        if (client_id.len == 0 or client_secret.len == 0) return DingTalkError.InvalidConfig;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"appKey\":", client_id)?;
        jsonKvStr(&out, ",\"appSecret\":", client_secret)?;
        pushByte(&out, '}')?;
        return out;
    }

    pub fn setToken(*_, token: string, expire_in_sec: i64, now_sec: i64): void!DingTalkError {
        const trimmed = trimAscii(token);
        if (trimmed.len == 0 or hasControlChar(trimmed)) return DingTalkError.TokenInvalid;
        const ttl = if (expire_in_sec > _.refresh_margin_sec) expire_in_sec else DINGTALK_TOKEN_DEFAULT_TTL_SEC;
        zeroAndClearSecret(&_.access_token);
        setOwnedStr(&_.access_token, trimmed)?;
        _.fetched_at_sec = now_sec;
        _.expires_at_sec = now_sec + ttl;
        _.refresh_count += 1;
    }

    pub fn updateFromJson(*_, json_body: string, now_sec: i64): void!DingTalkError {
        let tok = (extractJsonStringAlloc(_.alloc, json_body, "accessToken")?) ?? return DingTalkError.TokenInvalid;
        const exp = extractJsonInt(json_body, "expireIn") ?? DINGTALK_TOKEN_DEFAULT_TTL_SEC;
        _.setToken(tok.asSlice(), exp, now_sec)?;
    }

    pub fn getValidToken(now_sec: i64): string? {
        if (_.access_token.len == 0 or now_sec + _.refresh_margin_sec >= _.expires_at_sec) return null;
        return _.access_token.asSlice();
    }

    pub fn needsRefresh(now_sec: i64): bool { return _.getValidToken(now_sec) == null; }

    pub fn remainingTtlSec(now_sec: i64): i64 {
        return if (_.access_token.len == 0 or now_sec >= _.expires_at_sec) 0 else (_.expires_at_sec - now_sec);
    }

    pub fn invalidate(*_) { zeroAndClearSecret(&_.access_token); _.expires_at_sec = 0; }
    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        zeroAndClearSecret(&_.access_token); _.access_token.~init(); _.expires_at_sec = 0;
    }
    ~init() { _.deinit(); }
}
