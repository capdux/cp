// Origin: Merged from CapClaw src/channels/wecom.cp & DeerFlow 2.0 wecom.py (MIT)
// WeCom (企业微信) Pure-CP Zero-FFI Production IM Adapter:
//   - WeComConfig (corp_id, agent_id, secret, callback_token, encoding_aes_key, webhook_key/url, bot credentials)
//   - WeComSignature (SHA-1 sorted-args signature + constant-time GET echostr & POST callback verification)
//   - WeComXmlEnvelope & WeComCallbackParser (zero-alloc XXE-safe XML/CDATA extractor, JSON/AI-Bot parser,
//     CDATA-safe passive XML reply builder, @mention stripping, TTL dedup ring)
//   - WeComOutboundBuilder (Group Webhook Bot text/markdown/markdown_v2/news/template_card, Enterprise App
//     /cgi-bin/message/send payloads with safe flag, AI Bot stream reply, 2048B/4096B UTF-8 code-fence chunking)
//   - WeComTokenCache (access_token lifecycle & secure zeroing) & WeComAccountRegistry (multi-tenant guard)

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { StreamingHasher, HashAlg, constantTimeEql, secureZeroBytes } from "cap:crypto";
import { simdIndexOfJsonEscape } from "cap:json";

// ============================================================================
// 1. Constants, Errors & Enums
// ============================================================================

pub const WECOM_API_BASE: string = "https://qyapi.weixin.qq.com";
pub const WECOM_WEBHOOK_BASE: string = "https://qyapi.weixin.qq.com/cgi-bin/webhook/send?key=";
pub const WECOM_TOKEN_PLACEHOLDER: string = "{{WECOM_ACCESS_TOKEN}}";
pub const WECOM_SECRET_PLACEHOLDER: string = "{{WECOM_CORP_SECRET}}";

/// Official WeCom single-message UTF-8 byte budgets.
pub const WECOM_MAX_TEXT_BYTES: usize = 2048;
pub const WECOM_MAX_MARKDOWN_BYTES: usize = 4096;
pub const WECOM_BOT_STREAM_MAX_BYTES: usize = 20_480;

pub const WECOM_MAX_CORP_ID_LEN: usize = 64;
pub const WECOM_MAX_TARGET_LEN: usize = 256;
pub const WECOM_MAX_TOKEN_LEN: usize = 128;
pub const WECOM_MAX_XML_BYTES: usize = 262_144;
pub const WECOM_SHA1_HEX_LEN: usize = 40;
pub const WECOM_TOKEN_DEFAULT_TTL_SEC: i64 = 7_200;
pub const WECOM_TOKEN_REFRESH_MARGIN_SEC: i64 = 300;
pub const WECOM_MAX_CHUNK_BATCH: usize = 10;
pub const WECOM_DEDUP_CAPACITY: usize = 256;

const CDATA_PREFIX: string = "<![CDATA[";
const CDATA_SUFFIX: string = "]]>";
const WECOM_TRUNCATION_MARKER: string = "\n\n... (truncated)";

pub err WeComError {
    OutOfMemory, InvalidConfig, InvalidCorpId, InvalidAgentId, InvalidTarget,
    InvalidSignature, InvalidXml, InvalidJson, MissingField, MessageTooLong,
    InvalidChunkLimit, DuplicateMessage, TokenExpired, TokenInvalid, ApiRejected,
    AccountNotFound, AccountConflict,
}

pub enum WeComMsgType: u8 {
    Text, Image, Voice, Video, Location, Link, Event, Mixed, File, Markdown, Unknown,

    pub fn asStr(): string {
        return switch (_) {
            .Text => "text", .Image => "image", .Voice => "voice", .Video => "video",
            .Location => "location", .Link => "link", .Event => "event",
            .Mixed => "mixed", .File => "file", .Markdown => "markdown", .Unknown => "unknown",
        };
    }

    pub static fn fromStr(raw: string): WeComMsgType {
        if (std.mem.eql(u8, raw, "text")) return .Text;
        if (std.mem.eql(u8, raw, "image")) return .Image;
        if (std.mem.eql(u8, raw, "voice")) return .Voice;
        if (std.mem.eql(u8, raw, "video")) return .Video;
        if (std.mem.eql(u8, raw, "location")) return .Location;
        if (std.mem.eql(u8, raw, "link")) return .Link;
        if (std.mem.eql(u8, raw, "event")) return .Event;
        if (std.mem.eql(u8, raw, "mixed")) return .Mixed;
        if (std.mem.eql(u8, raw, "file")) return .File;
        if (std.mem.eql(u8, raw, "markdown")) return .Markdown;
        return .Unknown;
    }
}

pub enum WeComTemplateCardType: u8 {
    TextNotice, NewsNotice, ButtonInteraction,

    pub fn asStr(): string {
        return switch (_) {
            .TextNotice => "text_notice",
            .NewsNotice => "news_notice",
            .ButtonInteraction => "button_interaction",
        };
    }
}

pub enum WeComChatType: u8 {
    Single, Group,
    pub fn asStr(): string { return switch (_) { .Single => "single", .Group => "group" }; }
    pub static fn fromStr(raw: string): WeComChatType { return if (std.mem.eql(u8, raw, "group")) .Group else .Single; }
}

// ============================================================================
// 2. Internal Validation, String, CDATA & SIMD JSON Helpers
// ============================================================================

fn trimAscii(s: string): string {
    let a: usize = 0;
    while (a < s.len and (s[a] == ' ' or s[a] == '\t' or s[a] == '\r' or s[a] == '\n')) : (a += 1) {}
    let b: usize = s.len;
    while (b > a and (s[b - 1] == ' ' or s[b - 1] == '\t' or s[b - 1] == '\r' or s[b - 1] == '\n')) : (b -= 1) {}
    return s[a..b];
}

fn hasAnyControlChar(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] < 0x20 or s[i] == 0x7F) return true; }
    return false;
}

fn hasDangerousTextControlChar(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == 0x7F or (c < 0x20 and c != '\n' and c != '\r' and c != '\t')) return true;
    }
    return false;
}

pub fn validateCorpId(corp_id: string): void!WeComError {
    if (corp_id.len == 0 or corp_id.len > WECOM_MAX_CORP_ID_LEN) return WeComError.InvalidCorpId;
    let i: usize = 0;
    while (i < corp_id.len) : (i += 1) {
        const c = corp_id[i];
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_' or c == '-';
        if (!ok) return WeComError.InvalidCorpId;
    }
}

pub fn validateTargetUser(target: string): void!WeComError {
    if (target.len == 0 or target.len > WECOM_MAX_TARGET_LEN) return WeComError.InvalidTarget;
    if (hasAnyControlChar(target) or std.mem.indexOf(u8, target, "..") != null) return WeComError.InvalidTarget;
}

pub fn validateCallbackToken(token: string): void!WeComError {
    if (token.len == 0 or token.len > WECOM_MAX_TOKEN_LEN or hasAnyControlChar(token)) return WeComError.InvalidSignature;
}

fn pushStr(out: *OwnedBytes, s: string): void!WeComError { out.appendSlice(s) catch return WeComError.OutOfMemory; }
fn pushByte(out: *OwnedBytes, b: u8): void!WeComError { out.appendByte(b) catch return WeComError.OutOfMemory; }
fn cloneOwnedStr(alloc: std.mem.Allocator, s: string): OwnedStr!WeComError {
    return OwnedBytes.fromSlice(alloc, s) catch return WeComError.OutOfMemory;
}
fn setOwnedStr(target: *OwnedStr, s: string): void!WeComError { target.clearRetainingCapacity(); pushStr(target, s)?; }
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

/// Appends `s` inside XML CDATA, splitting embedded `]]>` into `]]]]><![CDATA[>` against breakout injection.
fn appendCdataSafe(out: *OwnedBytes, s: string): void!WeComError {
    let pos: usize = 0;
    while (pos < s.len) {
        if (rel := std.mem.indexOf(u8, s[pos..], CDATA_SUFFIX)) {
            if (rel > 0) pushStr(out, s[pos .. pos + rel])?;
            pushStr(out, "]]]]><![CDATA[>")?;
            pos += rel + CDATA_SUFFIX.len;
        } else { pushStr(out, s[pos..])?; break; }
    }
}

fn appendJsonEscaped(out: *OwnedBytes, src: string): void!WeComError {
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

fn appendJsonQuoted(out: *OwnedBytes, src: string): void!WeComError {
    pushByte(out, '"')?;
    appendJsonEscaped(out, src)?;
    pushByte(out, '"')?;
}

fn jsonKvStr(out: *OwnedBytes, prefix: string, val: string): void!WeComError {
    pushStr(out, prefix)?;
    appendJsonQuoted(out, val)?;
}

fn appendJsonStringArray(out: *OwnedBytes, items: []const string): void!WeComError {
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

fn unescapeJsonBody(raw_body: string, out: *OwnedBytes): void!WeComError {
    let i: usize = 0;
    while (i < raw_body.len) {
        if (raw_body[i] != '\\') { pushByte(out, raw_body[i])?; i += 1; continue; }
        if (i + 1 >= raw_body.len) return WeComError.InvalidJson;
        const next = raw_body[i + 1];
        if (next == '"' or next == '\\' or next == '/') { pushByte(out, next)?; i += 2; }
        else if (next == 'n') { pushByte(out, '\n')?; i += 2; }
        else if (next == 'r') { pushByte(out, '\r')?; i += 2; }
        else if (next == 't') { pushByte(out, '\t')?; i += 2; }
        else if (next == 'b') { pushByte(out, '\b')?; i += 2; }
        else if (next == 'f') { pushByte(out, 0x0C)?; i += 2; }
        else if (next == 'u') {
            if (i + 6 > raw_body.len) return WeComError.InvalidJson;
            const d0 = hexVal(raw_body[i + 2]); const d1 = hexVal(raw_body[i + 3]);
            const d2 = hexVal(raw_body[i + 4]); const d3 = hexVal(raw_body[i + 5]);
            if (d0 == 0xFF or d1 == 0xFF or d2 == 0xFF or d3 == 0xFF) return WeComError.InvalidJson;
            const cp: u21 = ((d0 as u21) << 12) | ((d1 as u21) << 8) | ((d2 as u21) << 4) | (d3 as u21);
            let utf8_buf: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(cp, &utf8_buf) catch { pushByte(out, '?')?; i += 6; continue; };
            pushStr(out, utf8_buf[0..n])?;
            i += 6;
        } else { return WeComError.InvalidJson; }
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

fn extractJsonStringAlloc(alloc: std.mem.Allocator, obj_json: string, key: string): (OwnedStr?)!WeComError {
    const raw = findJsonObjectField(obj_json, key) ?? return null;
    if (raw.len < 2 or raw[0] != '"' or raw[raw.len - 1] != '"') return null;
    let out = OwnedBytes.init(alloc);
    unescapeJsonBody(raw[1 .. raw.len - 1], &out)?;
    return out;
}

fn extractJsonStrOrEmpty(alloc: std.mem.Allocator, obj_json: string, key: string): OwnedStr!WeComError {
    return (extractJsonStringAlloc(alloc, obj_json, key)?) ?? OwnedBytes.init(alloc);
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

pub fn stripWeComLeadingMentions(text: string): string {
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

pub fn isWeComSlashCommand(text: string): bool {
    const clean = stripWeComLeadingMentions(text);
    if (clean.len < 2 or clean[0] != '/') return false;
    let end: usize = 1;
    while (end < clean.len and clean[end] != ' ' and clean[end] != '\t' and clean[end] != '\r' and clean[end] != '\n') : (end += 1) {}
    const cmd = clean[1..end];
    return std.mem.eql(u8, cmd, "new") or std.mem.eql(u8, cmd, "reset") or
        std.mem.eql(u8, cmd, "status") or std.mem.eql(u8, cmd, "models") or
        std.mem.eql(u8, cmd, "model") or std.mem.eql(u8, cmd, "memory") or
        std.mem.eql(u8, cmd, "help") or std.mem.eql(u8, cmd, "stop");
}

// ============================================================================
// 3. WeComConfig (Strict-RAII Configuration Container)
// ============================================================================

pub struct WeComConfig {
    alloc: std.mem.Allocator,
    released: bool,
    pub corp_id: OwnedStr,
    pub agent_id: u32,
    pub secret: OwnedStr,
    pub callback_token: OwnedStr,
    pub encoding_aes_key: OwnedStr,
    pub webhook_key: OwnedStr,
    pub webhook_url: OwnedStr,
    pub bot_id: OwnedStr,
    pub bot_secret: OwnedStr,
    pub token_refresh_margin_sec: i64,

    pub static fn init(alloc: std.mem.Allocator): WeComConfig {
        return WeComConfig{
            alloc: alloc, released: false,
            corp_id: OwnedBytes.init(alloc), agent_id: 0, secret: OwnedBytes.init(alloc),
            callback_token: OwnedBytes.init(alloc), encoding_aes_key: OwnedBytes.init(alloc),
            webhook_key: OwnedBytes.init(alloc), webhook_url: OwnedBytes.init(alloc),
            bot_id: OwnedBytes.init(alloc), bot_secret: OwnedBytes.init(alloc),
            token_refresh_margin_sec: WECOM_TOKEN_REFRESH_MARGIN_SEC,
        };
    }

    pub fn setAppCredentials(*_, corp_id: string, agent_id: u32, secret: string): void!WeComError {
        validateCorpId(corp_id)?;
        if (agent_id == 0) return WeComError.InvalidAgentId;
        if (secret.len == 0 or hasAnyControlChar(secret)) return WeComError.InvalidConfig;
        setOwnedStr(&_.corp_id, corp_id)?;
        _.agent_id = agent_id;
        zeroAndClearSecret(&_.secret);
        setOwnedStr(&_.secret, secret)?;
    }

    pub fn setCallback(*_, token: string, encoding_aes_key: string): void!WeComError {
        validateCallbackToken(token)?;
        if (encoding_aes_key.len > 0 and (encoding_aes_key.len != 43 or hasAnyControlChar(encoding_aes_key))) {
            return WeComError.InvalidConfig;
        }
        zeroAndClearSecret(&_.callback_token); setOwnedStr(&_.callback_token, token)?;
        zeroAndClearSecret(&_.encoding_aes_key); setOwnedStr(&_.encoding_aes_key, encoding_aes_key)?;
    }

    pub fn setWebhookKey(*_, key: string): void!WeComError {
        if (key.len == 0 or hasAnyControlChar(key)) return WeComError.InvalidConfig;
        zeroAndClearSecret(&_.webhook_key); setOwnedStr(&_.webhook_key, key)?;
    }

    pub fn setWebhookUrl(*_, url: string): void!WeComError {
        if (url.len == 0 or hasAnyControlChar(url)) return WeComError.InvalidConfig;
        setOwnedStr(&_.webhook_url, url)?;
    }

    pub fn setBotCredentials(*_, bot_id: string, bot_secret: string): void!WeComError {
        if (bot_id.len == 0 or bot_secret.len == 0 or hasAnyControlChar(bot_id) or hasAnyControlChar(bot_secret)) {
            return WeComError.InvalidConfig;
        }
        setOwnedStr(&_.bot_id, bot_id)?;
        zeroAndClearSecret(&_.bot_secret); setOwnedStr(&_.bot_secret, bot_secret)?;
    }

    pub fn effectiveWebhookUrl(alloc: std.mem.Allocator): OwnedStr!WeComError {
        if (_.webhook_url.len > 0) return cloneOwnedStr(alloc, _.webhook_url.asSlice());
        if (_.webhook_key.len > 0) {
            let out = OwnedBytes.init(alloc);
            pushStr(&out, WECOM_WEBHOOK_BASE)?;
            pushStr(&out, _.webhook_key.asSlice())?;
            return out;
        }
        return WeComError.InvalidConfig;
    }

    pub fn buildGetTokenUrl(alloc: std.mem.Allocator, use_zero_trust_placeholder: bool): OwnedStr!WeComError {
        validateCorpId(_.corp_id.asSlice())?;
        const sec = if (use_zero_trust_placeholder) WECOM_SECRET_PLACEHOLDER else _.secret.asSlice();
        if (sec.len == 0) return WeComError.InvalidConfig;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}/cgi-bin/gettoken?corpid={s}&corpsecret={s}", .{ WECOM_API_BASE, _.corp_id.asSlice(), sec }) catch {
            return WeComError.OutOfMemory;
        };
        return out;
    }

    pub fn validateForApp(): void!WeComError {
        validateCorpId(_.corp_id.asSlice())?;
        if (_.agent_id == 0) return WeComError.InvalidAgentId;
        if (_.secret.len == 0) return WeComError.InvalidConfig;
    }
    pub fn validateForCallback(): void!WeComError { validateCallbackToken(_.callback_token.asSlice())?; }
    pub fn validateForWebhook(): void!WeComError {
        if (_.webhook_url.len == 0 and _.webhook_key.len == 0) return WeComError.InvalidConfig;
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.corp_id.~init(); _.agent_id = 0;
        zeroAndClearSecret(&_.secret); _.secret.~init();
        zeroAndClearSecret(&_.callback_token); _.callback_token.~init();
        zeroAndClearSecret(&_.encoding_aes_key); _.encoding_aes_key.~init();
        zeroAndClearSecret(&_.webhook_key); _.webhook_key.~init();
        _.webhook_url.~init(); _.bot_id.~init();
        zeroAndClearSecret(&_.bot_secret); _.bot_secret.~init();
    }

    ~init() { _.deinit(); }
}

// ============================================================================
// 4. WeComSignature (SHA-1 Sorted-Args & Constant-Time Verify)
// ============================================================================

pub static struct WeComSignature {
    /// Computes 40-byte lowercase SHA-1 hex of `sorted([token, timestamp, nonce, msg_encrypt]).join("")`.
    pub fn computeHexBuf(token: string, timestamp: string, nonce: string, msg_encrypt: string, out_hex: *[WECOM_SHA1_HEX_LEN]u8): bool {
        if (token.len == 0 or timestamp.len == 0 or nonce.len == 0) return false;
        let parts: [4]string = .{ token, timestamp, nonce, msg_encrypt };
        const count: usize = if (msg_encrypt.len > 0) 4 else 3;

        let i: usize = 1;
        while (i < count) : (i += 1) {
            const key = parts[i];
            let j: usize = i;
            while (j > 0 and std.mem.order(u8, parts[j - 1], key) == .gt) { parts[j] = parts[j - 1]; j -= 1; }
            parts[j] = key;
        }

        let hasher = StreamingHasher.init(HashAlg.Sha1);
        let k: usize = 0;
        while (k < count) : (k += 1) { hasher.update(parts[k]); }
        let digest: [20]u8 = undefined;
        * = hasher.final(digest[0..20]) catch return false;

        let b_idx: usize = 0;
        while (b_idx < 20) : (b_idx += 1) {
            out_hex[b_idx * 2] = hexDigitLower((digest[b_idx] >> 4) & 0x0F);
            out_hex[b_idx * 2 + 1] = hexDigitLower(digest[b_idx] & 0x0F);
        }
        return true;
    }

    pub fn computeHex(alloc: std.mem.Allocator, token: string, timestamp: string, nonce: string, msg_encrypt: string): OwnedStr!WeComError {
        let hex_buf: [WECOM_SHA1_HEX_LEN]u8 = undefined;
        if (!WeComSignature.computeHexBuf(token, timestamp, nonce, msg_encrypt, &hex_buf)) return WeComError.InvalidSignature;
        return cloneOwnedStr(alloc, hex_buf[0..WECOM_SHA1_HEX_LEN]);
    }

    /// Constant-time verification of a 40-char hex WeCom signature (case-insensitive hex).
    pub fn verify(token: string, timestamp: string, nonce: string, msg_encrypt: string, expected_sig: string): bool {
        if (expected_sig.len != WECOM_SHA1_HEX_LEN) return false;
        let computed: [WECOM_SHA1_HEX_LEN]u8 = undefined;
        if (!WeComSignature.computeHexBuf(token, timestamp, nonce, msg_encrypt, &computed)) return false;
        let normalized: [WECOM_SHA1_HEX_LEN]u8 = undefined;
        let i: usize = 0;
        while (i < WECOM_SHA1_HEX_LEN) : (i += 1) {
            const c = expected_sig[i];
            normalized[i] = if (c >= 'A' and c <= 'F') (c + 32) else c;
        }
        return constantTimeEql(computed[0..WECOM_SHA1_HEX_LEN], normalized[0..WECOM_SHA1_HEX_LEN]);
    }

    /// Verifies GET callback URL verification (`msg_signature`, `timestamp`, `nonce`, `echostr`).
    pub fn verifyUrlEcho(token: string, timestamp: string, nonce: string, echostr: string, msg_signature: string): void!WeComError {
        if (echostr.len == 0 or !WeComSignature.verify(token, timestamp, nonce, echostr, msg_signature)) {
            return WeComError.InvalidSignature;
        }
    }

    /// Verifies POST callback message (`msg_signature`, `timestamp`, `nonce`, `msg_encrypt`).
    pub fn verifyCallbackPost(token: string, timestamp: string, nonce: string, msg_encrypt: string, msg_signature: string): void!WeComError {
        if (!WeComSignature.verify(token, timestamp, nonce, msg_encrypt, msg_signature)) return WeComError.InvalidSignature;
    }
}

// ============================================================================
// 5. Zero-Alloc XXE-Safe XML/CDATA Extractor & Dual XML/JSON Callback Parser
// ============================================================================

fn findOpenTagEnd(xml: string, tag: string, from_pos: usize): usize? {
    const needed = tag.len + 2;
    if (xml.len < needed or from_pos >= xml.len) return null;
    let pos = from_pos;
    while (pos + needed <= xml.len) {
        const rel = std.mem.indexOfScalar(u8, xml[pos..], '<') ?? return null;
        const start = pos + rel;
        if (std.mem.startsWith(u8, xml[start..], CDATA_PREFIX)) {
            const cdata_end = std.mem.indexOf(u8, xml[start + CDATA_PREFIX.len ..], CDATA_SUFFIX) ?? return null;
            pos = start + CDATA_PREFIX.len + cdata_end + CDATA_SUFFIX.len;
            continue;
        }
        if (start + needed > xml.len) return null;
        if (std.mem.eql(u8, xml[start + 1 .. start + 1 + tag.len], tag) and xml[start + 1 + tag.len] == '>') return start + needed;
        pos = start + 1;
    }
    return null;
}

fn findCloseTagStart(xml: string, tag: string, from_pos: usize): usize? {
    const needed = tag.len + 3;
    if (xml.len < needed or from_pos >= xml.len) return null;
    let pos = from_pos;
    while (pos + needed <= xml.len) {
        const rel = std.mem.indexOf(u8, xml[pos..], "</") ?? return null;
        const start = pos + rel;
        if (start + needed > xml.len) return null;
        if (std.mem.eql(u8, xml[start + 2 .. start + 2 + tag.len], tag) and xml[start + 2 + tag.len] == '>') return start;
        pos = start + 2;
    }
    return null;
}

/// Zero-allocation extractor for `<Tag><![CDATA[value]]></Tag>` or `<Tag>value</Tag>`.
pub fn extractXmlTagValue(xml: string, tag: string): string? {
    if (xml.len == 0 or tag.len == 0) return null;
    const content_start = findOpenTagEnd(xml, tag, 0) ?? return null;
    if (std.mem.startsWith(u8, xml[content_start..], CDATA_PREFIX)) {
        const cdata_start = content_start + CDATA_PREFIX.len;
        const rel_end = std.mem.indexOf(u8, xml[cdata_start..], CDATA_SUFFIX) ?? return null;
        const cdata_end = cdata_start + rel_end;
        const after_cdata = cdata_end + CDATA_SUFFIX.len;
        const close_pos = findCloseTagStart(xml, tag, after_cdata) ?? return null;
        let ws = after_cdata;
        while (ws < close_pos) : (ws += 1) {
            const c = xml[ws];
            if (c != ' ' and c != '\t' and c != '\r' and c != '\n') return null;
        }
        return xml[cdata_start..cdata_end];
    }
    const close_pos = findCloseTagStart(xml, tag, content_start) ?? return null;
    return xml[content_start..close_pos];
}

pub struct WeComXmlEnvelope {
    alloc: std.mem.Allocator,
    released: bool,
    pub to_user_name: OwnedStr,
    pub from_user_name: OwnedStr,
    pub create_time_sec: i64,
    pub msg_type_raw: OwnedStr,
    pub msg_type: WeComMsgType,
    pub content: OwnedStr,
    pub clean_content: OwnedStr,
    pub msg_id: OwnedStr,
    pub agent_id: OwnedStr,
    pub event: OwnedStr,
    pub event_key: OwnedStr,
    pub encrypt: OwnedStr,
    pub chat_id: OwnedStr,
    pub chat_type: WeComChatType,
    pub aibot_id: OwnedStr,
    pub media_url: OwnedStr,
    pub aes_key: OwnedStr,
    pub is_encrypted: bool,
    pub is_command: bool,

    pub static fn initEmpty(alloc: std.mem.Allocator): WeComXmlEnvelope {
        return WeComXmlEnvelope{
            alloc: alloc, released: false,
            to_user_name: OwnedBytes.init(alloc), from_user_name: OwnedBytes.init(alloc),
            create_time_sec: 0, msg_type_raw: OwnedBytes.init(alloc), msg_type: .Unknown,
            content: OwnedBytes.init(alloc), clean_content: OwnedBytes.init(alloc),
            msg_id: OwnedBytes.init(alloc), agent_id: OwnedBytes.init(alloc),
            event: OwnedBytes.init(alloc), event_key: OwnedBytes.init(alloc),
            encrypt: OwnedBytes.init(alloc), chat_id: OwnedBytes.init(alloc), chat_type: .Single,
            aibot_id: OwnedBytes.init(alloc), media_url: OwnedBytes.init(alloc),
            aes_key: OwnedBytes.init(alloc), is_encrypted: false, is_command: false,
        };
    }

    pub fn dedupKey(alloc: std.mem.Allocator): OwnedStr!WeComError {
        if (_.msg_id.len > 0) return cloneOwnedStr(alloc, _.msg_id.asSlice());
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}:{d}:{s}:{s}", .{ _.from_user_name.asSlice(), _.create_time_sec, _.event.asSlice(), _.event_key.asSlice() }) catch {
            return WeComError.OutOfMemory;
        };
        return out;
    }

    pub fn effectiveChatId(): string {
        return if (_.chat_type == .Group and _.chat_id.len > 0) _.chat_id.asSlice() else _.from_user_name.asSlice();
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.to_user_name.~init(); _.from_user_name.~init(); _.msg_type_raw.~init();
        _.content.~init(); _.clean_content.~init(); _.msg_id.~init(); _.agent_id.~init();
        _.event.~init(); _.event_key.~init(); _.encrypt.~init(); _.chat_id.~init();
        _.aibot_id.~init(); _.media_url.~init(); _.aes_key.~init();
    }

    ~init() { _.deinit(); }
}

pub static struct WeComCallbackParser {
    /// Parses decrypted or encrypted WeCom callback XML with XXE (`<!DOCTYPE`/`<!ENTITY`) guard.
    pub fn parseXml(alloc: std.mem.Allocator, xml_body: string): WeComXmlEnvelope!WeComError {
        if (xml_body.len == 0 or xml_body.len > WECOM_MAX_XML_BYTES) return WeComError.InvalidXml;
        if (std.mem.indexOf(u8, xml_body, "<xml>") == null or std.mem.indexOf(u8, xml_body, "</xml>") == null) {
            return WeComError.InvalidXml;
        }
        if (std.mem.indexOf(u8, xml_body, "<!DOCTYPE") != null or std.mem.indexOf(u8, xml_body, "<!ENTITY") != null) {
            return WeComError.InvalidXml;
        }

        const to_user = extractXmlTagValue(xml_body, "ToUserName") ?? return WeComError.MissingField;
        if (to_user.len == 0 or hasAnyControlChar(to_user)) return WeComError.InvalidXml;
        const agent_id_raw = extractXmlTagValue(xml_body, "AgentID") ?? "";
        if (hasAnyControlChar(agent_id_raw)) return WeComError.InvalidXml;

        let env = WeComXmlEnvelope.initEmpty(alloc);
        setOwnedStr(&env.to_user_name, to_user)?;
        setOwnedStr(&env.agent_id, agent_id_raw)?;

        if (enc := extractXmlTagValue(xml_body, "Encrypt")) {
            if (enc.len > 0) {
                if (hasAnyControlChar(enc)) return WeComError.InvalidXml;
                setOwnedStr(&env.encrypt, enc)?;
                env.is_encrypted = true;
                return env;
            }
        }

        const from_user = extractXmlTagValue(xml_body, "FromUserName") ?? return WeComError.MissingField;
        const msg_type_s = extractXmlTagValue(xml_body, "MsgType") ?? return WeComError.MissingField;
        if (from_user.len == 0 or msg_type_s.len == 0) return WeComError.MissingField;
        if (hasAnyControlChar(from_user) or hasAnyControlChar(msg_type_s)) return WeComError.InvalidXml;
        const msg_id_s = extractXmlTagValue(xml_body, "MsgId") ?? "";
        if (hasAnyControlChar(msg_id_s)) return WeComError.InvalidXml;

        const create_time_raw = extractXmlTagValue(xml_body, "CreateTime") ?? "";
        env.create_time_sec = if (create_time_raw.len > 0) (std.fmt.parseInt(i64, trimAscii(create_time_raw), 10) catch 0) else 0;
        setOwnedStr(&env.from_user_name, from_user)?;
        setOwnedStr(&env.msg_type_raw, msg_type_s)?;
        setOwnedStr(&env.msg_id, msg_id_s)?;
        env.msg_type = WeComMsgType.fromStr(msg_type_s);

        const event_s = extractXmlTagValue(xml_body, "Event") ?? "";
        const event_key_s = extractXmlTagValue(xml_body, "EventKey") ?? "";
        setOwnedStr(&env.event, event_s)?;
        setOwnedStr(&env.event_key, event_key_s)?;

        if (env.msg_type == .Text) {
            const raw_c = extractXmlTagValue(xml_body, "Content") ?? return WeComError.MissingField;
            pushStr(&env.content, raw_c)?;
        } else if (env.msg_type == .Event) {
            if (event_s.len == 0) return WeComError.MissingField;
            if (event_key_s.len > 0) {
                env.content.appendFmt("event:{s}:{s}", .{ event_s, event_key_s }) catch return WeComError.OutOfMemory;
            } else {
                env.content.appendFmt("event:{s}", .{event_s}) catch return WeComError.OutOfMemory;
            }
        } else if (raw_c := extractXmlTagValue(xml_body, "Content")) {
            pushStr(&env.content, raw_c)?;
        } else {
            env.content.appendFmt("[wecom:{s}]", .{msg_type_s}) catch return WeComError.OutOfMemory;
        }

        setOwnedStr(&env.clean_content, stripWeComLeadingMentions(env.content.asSlice()))?;
        env.is_command = isWeComSlashCommand(env.clean_content.asSlice());
        return env;
    }

    /// Parses DeerFlow-style WeCom AI Bot / JSON callback payloads (`msgid`, `aibotid`, `chattype`, `chatid`, etc.).
    pub fn parseJsonCallback(alloc: std.mem.Allocator, json_body: string): WeComXmlEnvelope!WeComError {
        if (json_body.len == 0 or json_body.len > WECOM_MAX_XML_BYTES) return WeComError.InvalidJson;
        const start = skipJsonWs(json_body, 0);
        if (start >= json_body.len or json_body[start] != '{') return WeComError.InvalidJson;
        const payload = findJsonObjectField(json_body, "body") ?? json_body;

        let env = WeComXmlEnvelope.initEmpty(alloc);
        if (enc_opt := extractJsonStringAlloc(alloc, payload, "encrypt")?) {
            let enc_s = move enc_opt;
            if (enc_s.len > 0) {
                setOwnedStr(&env.encrypt, enc_s.asSlice())?;
                env.is_encrypted = true;
                return env;
            }
        }

        let mid = extractJsonStrOrEmpty(alloc, payload, "msgid")?; setOwnedStr(&env.msg_id, mid.asSlice())?;
        let aid = extractJsonStrOrEmpty(alloc, payload, "aibotid")?; setOwnedStr(&env.aibot_id, aid.asSlice())?;
        let cid = extractJsonStrOrEmpty(alloc, payload, "chatid")?; setOwnedStr(&env.chat_id, cid.asSlice())?;
        let ct_s = (extractJsonStringAlloc(alloc, payload, "chattype")?) ?? cloneOwnedStr(alloc, "single")?;
        env.chat_type = WeComChatType.fromStr(ct_s.asSlice());
        let mt_s = (extractJsonStringAlloc(alloc, payload, "msgtype")?) ?? cloneOwnedStr(alloc, "text")?;
        setOwnedStr(&env.msg_type_raw, mt_s.asSlice())?;
        env.msg_type = WeComMsgType.fromStr(mt_s.asSlice());
        env.create_time_sec = extractJsonInt(payload, "create_time") ?? 0;

        if (from_obj := findJsonObjectField(payload, "from")) {
            if (uid_opt := extractJsonStringAlloc(alloc, from_obj, "userid")?) {
                let uid = move uid_opt;
                setOwnedStr(&env.from_user_name, uid.asSlice())?;
            }
        }
        if (env.from_user_name.len == 0) {
            if (uid_opt := extractJsonStringAlloc(alloc, payload, "userid")?) {
                let uid = move uid_opt;
                setOwnedStr(&env.from_user_name, uid.asSlice())?;
            }
        }
        let ev_s = extractJsonStrOrEmpty(alloc, payload, "event")?; setOwnedStr(&env.event, ev_s.asSlice())?;
        let evk_s = extractJsonStrOrEmpty(alloc, payload, "eventkey")?; setOwnedStr(&env.event_key, evk_s.asSlice())?;

        if (env.msg_type == .Text) {
            if (text_obj := findJsonObjectField(payload, "text")) {
                if (c_opt := extractJsonStringAlloc(alloc, text_obj, "content")?) {
                    let c_s = move c_opt;
                    pushStr(&env.content, trimAscii(c_s.asSlice()))?;
                }
            }
            if (quote_obj := findJsonObjectField(payload, "quote")) {
                if (qt_obj := findJsonObjectField(quote_obj, "text")) {
                    if (qc_opt := extractJsonStringAlloc(alloc, qt_obj, "content")?) {
                        let qc_s = move qc_opt;
                        const qt = trimAscii(qc_s.asSlice());
                        if (qt.len > 0) {
                            if (env.content.len > 0) pushByte(&env.content, '\n')?;
                            pushStr(&env.content, "Quote message: ")?; pushStr(&env.content, qt)?;
                        }
                    }
                }
            }
        } else if (env.msg_type == .Image or env.msg_type == .File) {
            if (m_obj := findJsonObjectField(payload, if (env.msg_type == .Image) "image" else "file")) {
                if (u_opt := extractJsonStringAlloc(alloc, m_obj, "url")?) { let u_s = move u_opt; setOwnedStr(&env.media_url, u_s.asSlice())?; }
                if (k_opt := extractJsonStringAlloc(alloc, m_obj, "aeskey")?) { let k_s = move k_opt; setOwnedStr(&env.aes_key, k_s.asSlice())?; }
            }
            pushStr(&env.content, if (env.msg_type == .Image) "[wecom:image]" else "[wecom:file]")?;
        } else if (env.msg_type == .Mixed) {
            if (mix_obj := findJsonObjectField(payload, "mixed")) {
                if (arr := findJsonObjectField(mix_obj, "msg_item")) {
                    let p = skipJsonWs(arr, 0);
                    if (p < arr.len and arr[p] == '[') {
                        p += 1;
                        while (p < arr.len) {
                            p = skipJsonWs(arr, p);
                            if (p >= arr.len or arr[p] == ']') break;
                            if (arr[p] == ',') { p += 1; continue; }
                            const elem_end = scanJsonValueEnd(arr, p) ?? break;
                            const elem = arr[p..elem_end];
                            if (t_obj := findJsonObjectField(elem, "text")) {
                                if (c_opt := extractJsonStringAlloc(alloc, t_obj, "content")?) {
                                    let c_s = move c_opt;
                                    const part = trimAscii(c_s.asSlice());
                                    if (part.len > 0) {
                                        if (env.content.len > 0) pushStr(&env.content, "\n\n")?;
                                        pushStr(&env.content, part)?;
                                    }
                                }
                            }
                            if (env.media_url.len == 0) {
                                if (img_obj := findJsonObjectField(elem, "image")) {
                                    if (u_opt := extractJsonStringAlloc(alloc, img_obj, "url")?) {
                                        let u_s = move u_opt;
                                        setOwnedStr(&env.media_url, u_s.asSlice())?;
                                    }
                                }
                            }
                            p = elem_end;
                        }
                    }
                }
            }
        }

        setOwnedStr(&env.clean_content, stripWeComLeadingMentions(env.content.asSlice()))?;
        env.is_command = isWeComSlashCommand(env.clean_content.asSlice());
        return env;
    }

    pub fn parseAuto(alloc: std.mem.Allocator, raw_body: string): WeComXmlEnvelope!WeComError {
        const t = trimAscii(raw_body);
        if (t.len == 0) return WeComError.InvalidXml;
        if (t[0] == '<') return WeComCallbackParser.parseXml(alloc, t);
        if (t[0] == '{') return WeComCallbackParser.parseJsonCallback(alloc, t);
        return WeComError.InvalidXml;
    }

    /// Builds a CDATA-safe WeCom passive text reply XML document (merged from CapClaw).
    pub fn buildPassiveTextReplyXml(alloc: std.mem.Allocator, to_user: string, from_user: string, create_time_sec: i64, content: string): OwnedStr!WeComError {
        validateTargetUser(to_user)?;
        validateTargetUser(from_user)?;
        if (content.len == 0) return WeComError.MissingField;
        if (content.len > WECOM_MAX_TEXT_BYTES) return WeComError.MessageTooLong;
        if (hasDangerousTextControlChar(content)) return WeComError.InvalidTarget;

        let out = OwnedBytes.init(alloc);
        pushStr(&out, "<xml><ToUserName><![CDATA[")?; appendCdataSafe(&out, to_user)?;
        pushStr(&out, "]]></ToUserName><FromUserName><![CDATA[")?; appendCdataSafe(&out, from_user)?;
        out.appendFmt("]]></FromUserName><CreateTime>{d}</CreateTime><MsgType><![CDATA[text]]></MsgType><Content><![CDATA[", .{create_time_sec}) catch {
            return WeComError.OutOfMemory;
        };
        appendCdataSafe(&out, content)?;
        pushStr(&out, "]]></Content></xml>")?;
        return out;
    }

    pub fn validateApiResponse(json_body: string): void!WeComError {
        if (code := extractJsonInt(json_body, "errcode")) { if (code != 0) return WeComError.ApiRejected; }
    }
}

pub struct WeComDedupEntry {
    pub key: OwnedStr,
    pub seen_at_ms: i64,
    pub fn deinit(*_) { _.key.~init(); _.seen_at_ms = 0; }
}

pub struct WeComDedupRing {
    alloc: std.mem.Allocator,
    released: bool,
    entries: ManagedVec<WeComDedupEntry>,
    capacity: usize,
    cursor: usize,
    ttl_ms: i64,

    pub static fn init(alloc: std.mem.Allocator, capacity: usize, ttl_ms: i64): WeComDedupRing {
        return WeComDedupRing{
            alloc: alloc, released: false, entries: ManagedVec<WeComDedupEntry>.init(alloc),
            capacity: if (capacity == 0) WECOM_DEDUP_CAPACITY else capacity, cursor: 0, ttl_ms: ttl_ms,
        };
    }

    pub fn checkAndInsert(*_, key: string, now_ms: i64): bool!WeComError {
        if (key.len == 0) return false;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key.asSlice(), key)) {
                if (_.ttl_ms <= 0 or (now_ms >= _.entries.items[i].seen_at_ms and (now_ms - _.entries.items[i].seen_at_ms) <= _.ttl_ms)) {
                    return true;
                }
                _.entries.items[i].seen_at_ms = now_ms;
                return false;
            }
        }
        if (_.entries.len < _.capacity) {
            _.entries.reserve(1) catch return WeComError.OutOfMemory;
            let owned = cloneOwnedStr(_.alloc, key)?;
            _.entries.appendAssumeCapacity(WeComDedupEntry{ key: move owned, seen_at_ms: now_ms });
        } else {
            const idx = _.cursor % _.capacity;
            setOwnedStr(&_.entries.items[idx].key, key)?;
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
// 6. UTF-8 & Markdown Code-Fence Aware Chunker (2048B Text / 4096B Markdown)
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

pub struct WeComChunkList {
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
// 7. WeComOutboundBuilder (Webhook Bot, Enterprise App, Template Cards, Chunking)
// ============================================================================

pub struct WeComNewsArticle { pub title: string, pub description: string, pub url: string, pub picurl: string }
pub struct WeComKvItem { pub keyname: string, pub value: string }
pub struct WeComCardButton { pub text: string, pub style: u8 = 1, pub key: string }
pub struct WeComCardAction { pub action_type: u8 = 1, pub url: string = "", pub appid: string = "", pub pagepath: string = "" }

pub struct WeComTemplateCard {
    pub card_type: WeComTemplateCardType = .TextNotice,
    pub source_desc: string = "",
    pub main_title: string = "",
    pub main_desc: string = "",
    pub emphasis_title: string = "",
    pub emphasis_desc: string = "",
    pub sub_title_text: string = "",
    pub card_image_url: string = "",
    pub card_image_aspect_ratio: string = "1.3",
    pub task_id: string = "",
    pub kv_items: []const WeComKvItem = &.{},
    pub buttons: []const WeComCardButton = &.{},
    pub card_action: WeComCardAction = .{},
}

fn appendTemplateCardObject(out: *OwnedBytes, card: WeComTemplateCard): void!WeComError {
    if (card.main_title.len == 0) return WeComError.MissingField;
    jsonKvStr(out, "{\"card_type\":", card.card_type.asStr())?;

    if (card.source_desc.len > 0) { jsonKvStr(out, ",\"source\":{\"desc\":", card.source_desc)?; pushByte(out, '}')?; }
    jsonKvStr(out, ",\"main_title\":{\"title\":", card.main_title)?;
    if (card.main_desc.len > 0) jsonKvStr(out, ",\"desc\":", card.main_desc)?;
    pushByte(out, '}')?;

    if (card.card_type == .TextNotice and card.emphasis_title.len > 0) {
        jsonKvStr(out, ",\"emphasis_content\":{\"title\":", card.emphasis_title)?;
        if (card.emphasis_desc.len > 0) jsonKvStr(out, ",\"desc\":", card.emphasis_desc)?;
        pushByte(out, '}')?;
    }

    if (card.card_type == .NewsNotice and card.card_image_url.len > 0) {
        jsonKvStr(out, ",\"card_image\":{\"url\":", card.card_image_url)?;
        pushStr(out, ",\"aspect_ratio\":")?;
        pushStr(out, if (card.card_image_aspect_ratio.len > 0) card.card_image_aspect_ratio else "1.3")?;
        pushByte(out, '}')?;
    }

    if (card.sub_title_text.len > 0) jsonKvStr(out, ",\"sub_title_text\":", card.sub_title_text)?;

    if (card.kv_items.len > 0) {
        pushStr(out, ",\"horizontal_content_list\":[")?;
        let i: usize = 0;
        while (i < card.kv_items.len) : (i += 1) {
            if (i > 0) pushByte(out, ',')?;
            jsonKvStr(out, "{\"keyname\":", card.kv_items[i].keyname)?;
            jsonKvStr(out, ",\"value\":", card.kv_items[i].value)?;
            pushByte(out, '}')?;
        }
        pushByte(out, ']')?;
    }

    if (card.card_type == .ButtonInteraction) {
        if (card.task_id.len > 0) jsonKvStr(out, ",\"task_id\":", card.task_id)?;
        if (card.buttons.len > 0) {
            pushStr(out, ",\"button_list\":[")?;
            let i: usize = 0;
            while (i < card.buttons.len) : (i += 1) {
                if (i > 0) pushByte(out, ',')?;
                jsonKvStr(out, "{\"text\":", card.buttons[i].text)?;
                out.appendFmt(",\"style\":{d},\"key\":", .{card.buttons[i].style}) catch return WeComError.OutOfMemory;
                appendJsonQuoted(out, card.buttons[i].key)?;
                pushByte(out, '}')?;
            }
            pushByte(out, ']')?;
        }
    }

    if (card.card_action.url.len > 0 or card.card_action.appid.len > 0) {
        out.appendFmt(",\"card_action\":{{\"type\":{d}", .{card.card_action.action_type}) catch return WeComError.OutOfMemory;
        if (card.card_action.url.len > 0) jsonKvStr(out, ",\"url\":", card.card_action.url)?;
        if (card.card_action.appid.len > 0) jsonKvStr(out, ",\"appid\":", card.card_action.appid)?;
        if (card.card_action.pagepath.len > 0) jsonKvStr(out, ",\"pagepath\":", card.card_action.pagepath)?;
        pushByte(out, '}')?;
    }

    pushByte(out, '}')?;
}

fn appendAppTargets(out: *OwnedBytes, to_user: string, to_party: string, to_tag: string): void!WeComError {
    if (to_user.len == 0 and to_party.len == 0 and to_tag.len == 0) return WeComError.InvalidTarget;
    let first = true;
    if (to_user.len > 0) { validateTargetUser(to_user)?; jsonKvStr(out, "\"touser\":", to_user)?; first = false; }
    if (to_party.len > 0) { validateTargetUser(to_party)?; if (!first) pushByte(out, ',')?; jsonKvStr(out, "\"toparty\":", to_party)?; first = false; }
    if (to_tag.len > 0) { validateTargetUser(to_tag)?; if (!first) pushByte(out, ',')?; jsonKvStr(out, "\"totag\":", to_tag)?; }
}

pub static struct WeComOutboundBuilder {
    /// Splits `text` within WeCom's 2048-byte `text` UTF-8 budget.
    pub fn chunkText(alloc: std.mem.Allocator, text: string): WeComChunkList!WeComError {
        return WeComOutboundBuilder.chunkUtf8(alloc, text, WECOM_MAX_TEXT_BYTES, false);
    }

    /// Splits `markdown` within WeCom's 4096-byte `markdown` UTF-8 budget preserving fenced code blocks.
    pub fn chunkMarkdown(alloc: std.mem.Allocator, markdown: string): WeComChunkList!WeComError {
        return WeComOutboundBuilder.chunkUtf8(alloc, markdown, WECOM_MAX_MARKDOWN_BYTES, true);
    }

    pub fn chunkUtf8(alloc: std.mem.Allocator, text: string, max_bytes: usize, preserve_code_blocks: bool): WeComChunkList!WeComError {
        if (max_bytes < 32) return WeComError.InvalidChunkLimit;
        let list = ManagedVec<OwnedStr>.init(alloc);

        if (text.len <= max_bytes) {
            list.reserve(1) catch return WeComError.OutOfMemory;
            let one = cloneOwnedStr(alloc, text)?;
            list.appendAssumeCapacity(move one);
        } else {
            let remaining = text;
            let pending_fence = OwnedBytes.init(alloc);
            while (remaining.len > 0) {
                const reopen_overhead: usize = if (preserve_code_blocks and pending_fence.len > 0) (3 + pending_fence.len + 1) else (0 as usize);
                const close_reserve: usize = if (preserve_code_blocks) (4 as usize) else (0 as usize);

                if (list.len >= WECOM_MAX_CHUNK_BATCH - 1 and remaining.len + reopen_overhead > max_bytes) {
                    const tail_overhead = reopen_overhead + WECOM_TRUNCATION_MARKER.len;
                    const budget: usize = if (max_bytes > tail_overhead) (max_bytes - tail_overhead) else (1 as usize);
                    const cut = utf8SafeCutIndex(remaining, budget);
                    let chunk = OwnedBytes.init(alloc);
                    if (preserve_code_blocks and pending_fence.len > 0) { pushStr(&chunk, "```")?; pushStr(&chunk, pending_fence.asSlice())?; pushByte(&chunk, '\n')?; }
                    pushStr(&chunk, remaining[0..cut])?;
                    pushStr(&chunk, WECOM_TRUNCATION_MARKER)?;
                    list.reserve(1) catch return WeComError.OutOfMemory;
                    list.appendAssumeCapacity(move chunk);
                    break;
                }

                if (remaining.len + reopen_overhead <= max_bytes) {
                    let chunk = OwnedBytes.init(alloc);
                    if (preserve_code_blocks and pending_fence.len > 0) { pushStr(&chunk, "```")?; pushStr(&chunk, pending_fence.asSlice())?; pushByte(&chunk, '\n')?; }
                    pushStr(&chunk, remaining)?;
                    list.reserve(1) catch return WeComError.OutOfMemory;
                    list.appendAssumeCapacity(move chunk);
                    break;
                }

                const body_budget: usize = if (max_bytes > reopen_overhead + close_reserve)
                    (max_bytes - reopen_overhead - close_reserve) else (max_bytes - reopen_overhead);
                let cut = utf8SafeCutIndex(remaining, body_budget);
                if (nl := std.mem.lastIndexOfScalar(u8, remaining[0..cut], '\n')) { if (nl > 0) cut = nl + 1; }

                let chunk = OwnedBytes.init(alloc);
                if (preserve_code_blocks and pending_fence.len > 0) { pushStr(&chunk, "```")?; pushStr(&chunk, pending_fence.asSlice())?; pushByte(&chunk, '\n')?; }
                pushStr(&chunk, remaining[0..cut])?;

                if (preserve_code_blocks) {
                    if (open_lang := findUnclosedFenceLang(chunk.asSlice())) {
                        let next_lang = cloneOwnedStr(alloc, open_lang)?;
                        if (chunk.len > 0 and chunk.asSlice()[chunk.len - 1] != '\n') pushByte(&chunk, '\n')?;
                        pushStr(&chunk, "```")?;
                        setOwnedStr(&pending_fence, next_lang.asSlice())?;
                    } else { pending_fence.clearRetainingCapacity(); }
                }

                list.reserve(1) catch return WeComError.OutOfMemory;
                list.appendAssumeCapacity(move chunk);
                remaining = remaining[cut..];
            }
        }
        return WeComChunkList{ alloc: alloc, released: false, items: move list };
    }

    // -- Group Webhook Bot Payloads (/cgi-bin/webhook/send?key=...) --------

    pub fn buildWebhookText(alloc: std.mem.Allocator, content: string, mentioned_list: []const string, mentioned_mobile_list: []const string): OwnedStr!WeComError {
        if (content.len == 0) return WeComError.MissingField;
        if (content.len > WECOM_MAX_TEXT_BYTES) return WeComError.MessageTooLong;
        if (hasDangerousTextControlChar(content)) return WeComError.InvalidTarget;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"text\",\"text\":{\"content\":", content)?;
        if (mentioned_list.len > 0) { pushStr(&out, ",\"mentioned_list\":")?; appendJsonStringArray(&out, mentioned_list)?; }
        if (mentioned_mobile_list.len > 0) { pushStr(&out, ",\"mentioned_mobile_list\":")?; appendJsonStringArray(&out, mentioned_mobile_list)?; }
        pushStr(&out, "}}")?;
        return out;
    }

    pub fn buildWebhookMarkdown(alloc: std.mem.Allocator, content: string): OwnedStr!WeComError {
        if (content.len == 0) return WeComError.MissingField;
        if (content.len > WECOM_MAX_MARKDOWN_BYTES) return WeComError.MessageTooLong;
        if (hasDangerousTextControlChar(content)) return WeComError.InvalidTarget;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"markdown\",\"markdown\":{\"content\":", content)?;
        pushStr(&out, "}}")?;
        return out;
    }

    pub fn buildWebhookMarkdownV2(alloc: std.mem.Allocator, content: string): OwnedStr!WeComError {
        if (content.len == 0) return WeComError.MissingField;
        if (content.len > WECOM_MAX_MARKDOWN_BYTES) return WeComError.MessageTooLong;
        if (hasDangerousTextControlChar(content)) return WeComError.InvalidTarget;
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"markdown_v2\",\"markdown_v2\":{\"content\":", content)?;
        pushStr(&out, "}}")?;
        return out;
    }

    pub fn buildWebhookNews(alloc: std.mem.Allocator, articles: []const WeComNewsArticle): OwnedStr!WeComError {
        if (articles.len == 0 or articles.len > 8) return WeComError.MissingField;
        let out = OwnedBytes.init(alloc);
        pushStr(&out, "{\"msgtype\":\"news\",\"news\":{\"articles\":[")?;
        let i: usize = 0;
        while (i < articles.len) : (i += 1) {
            if (i > 0) pushByte(&out, ',')?;
            jsonKvStr(&out, "{\"title\":", articles[i].title)?;
            jsonKvStr(&out, ",\"description\":", articles[i].description)?;
            jsonKvStr(&out, ",\"url\":", articles[i].url)?;
            jsonKvStr(&out, ",\"picurl\":", articles[i].picurl)?;
            pushByte(&out, '}')?;
        }
        pushStr(&out, "]}}")?;
        return out;
    }

    pub fn buildWebhookTemplateCard(alloc: std.mem.Allocator, card: WeComTemplateCard): OwnedStr!WeComError {
        let out = OwnedBytes.init(alloc);
        pushStr(&out, "{\"msgtype\":\"template_card\",\"template_card\":")?;
        appendTemplateCardObject(&out, card)?;
        pushByte(&out, '}')?;
        return out;
    }

    // -- Enterprise App Payloads (/cgi-bin/message/send?access_token=...) --

    pub fn buildAppSendUrl(alloc: std.mem.Allocator, access_token_or_placeholder: string): OwnedStr!WeComError {
        const tok = if (access_token_or_placeholder.len > 0) access_token_or_placeholder else WECOM_TOKEN_PLACEHOLDER;
        if (hasAnyControlChar(tok)) return WeComError.TokenInvalid;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}/cgi-bin/message/send?access_token={s}", .{ WECOM_API_BASE, tok }) catch return WeComError.OutOfMemory;
        return out;
    }

    pub fn buildAppText(alloc: std.mem.Allocator, agent_id: u32, to_user: string, to_party: string, to_tag: string, content: string, safe: bool): OwnedStr!WeComError {
        if (agent_id == 0) return WeComError.InvalidAgentId;
        if (content.len == 0) return WeComError.MissingField;
        if (content.len > WECOM_MAX_TEXT_BYTES) return WeComError.MessageTooLong;
        if (hasDangerousTextControlChar(content)) return WeComError.InvalidTarget;
        let out = OwnedBytes.init(alloc);
        pushByte(&out, '{')?;
        appendAppTargets(&out, to_user, to_party, to_tag)?;
        out.appendFmt(",\"msgtype\":\"text\",\"agentid\":{d},\"text\":{{\"content\":", .{agent_id}) catch return WeComError.OutOfMemory;
        appendJsonQuoted(&out, content)?;
        out.appendFmt("}},\"safe\":{d}}}", .{if (safe) (1 as u8) else (0 as u8)}) catch return WeComError.OutOfMemory;
        return out;
    }

    pub fn buildAppMarkdown(alloc: std.mem.Allocator, agent_id: u32, to_user: string, to_party: string, to_tag: string, content: string): OwnedStr!WeComError {
        if (agent_id == 0) return WeComError.InvalidAgentId;
        if (content.len == 0) return WeComError.MissingField;
        if (content.len > WECOM_MAX_MARKDOWN_BYTES) return WeComError.MessageTooLong;
        if (hasDangerousTextControlChar(content)) return WeComError.InvalidTarget;
        let out = OwnedBytes.init(alloc);
        pushByte(&out, '{')?;
        appendAppTargets(&out, to_user, to_party, to_tag)?;
        out.appendFmt(",\"msgtype\":\"markdown\",\"agentid\":{d},\"markdown\":{{\"content\":", .{agent_id}) catch return WeComError.OutOfMemory;
        appendJsonQuoted(&out, content)?;
        pushStr(&out, "}}")?;
        return out;
    }

    pub fn buildAppTemplateCard(alloc: std.mem.Allocator, agent_id: u32, to_user: string, to_party: string, to_tag: string, card: WeComTemplateCard, enable_id_trans: bool): OwnedStr!WeComError {
        if (agent_id == 0) return WeComError.InvalidAgentId;
        let out = OwnedBytes.init(alloc);
        pushByte(&out, '{')?;
        appendAppTargets(&out, to_user, to_party, to_tag)?;
        out.appendFmt(",\"msgtype\":\"template_card\",\"agentid\":{d},\"template_card\":", .{agent_id}) catch return WeComError.OutOfMemory;
        appendTemplateCardObject(&out, card)?;
        out.appendFmt(",\"enable_id_trans\":{d}}}", .{if (enable_id_trans) (1 as u8) else (0 as u8)}) catch return WeComError.OutOfMemory;
        return out;
    }

    pub fn buildBotStreamReply(alloc: std.mem.Allocator, stream_id: string, content: string, finish: bool): OwnedStr!WeComError {
        if (stream_id.len == 0) return WeComError.MissingField;
        let clipped = OwnedBytes.init(alloc);
        if (content.len <= WECOM_BOT_STREAM_MAX_BYTES) {
            pushStr(&clipped, content)?;
        } else {
            const cut = utf8SafeCutIndex(content, WECOM_BOT_STREAM_MAX_BYTES - WECOM_TRUNCATION_MARKER.len);
            pushStr(&clipped, content[0..cut])?;
            pushStr(&clipped, WECOM_TRUNCATION_MARKER)?;
        }
        let out = OwnedBytes.init(alloc);
        jsonKvStr(&out, "{\"msgtype\":\"stream\",\"stream\":{\"id\":", stream_id)?;
        pushStr(&out, ",\"finish\":")?; pushStr(&out, if (finish) "true" else "false")?;
        jsonKvStr(&out, ",\"content\":", clipped.asSlice())?;
        pushStr(&out, "}}")?;
        return out;
    }
}

// ============================================================================
// 8. WeComTokenCache & Multi-Tenant WeComAccountRegistry
// ============================================================================

pub struct WeComTokenCache {
    alloc: std.mem.Allocator,
    released: bool,
    access_token: OwnedStr,
    pub expires_at_sec: i64,
    pub fetched_at_sec: i64,
    pub refresh_margin_sec: i64,
    pub refresh_count: u64,

    pub static fn init(alloc: std.mem.Allocator, refresh_margin_sec: i64): WeComTokenCache {
        return WeComTokenCache{
            alloc: alloc, released: false, access_token: OwnedBytes.init(alloc),
            expires_at_sec: 0, fetched_at_sec: 0,
            refresh_margin_sec: if (refresh_margin_sec < 0) WECOM_TOKEN_REFRESH_MARGIN_SEC else refresh_margin_sec,
            refresh_count: 0,
        };
    }

    pub fn setToken(*_, token: string, expires_in_sec: i64, now_sec: i64): void!WeComError {
        const trimmed = trimAscii(token);
        if (trimmed.len == 0 or hasAnyControlChar(trimmed)) return WeComError.TokenInvalid;
        const ttl = if (expires_in_sec > _.refresh_margin_sec) expires_in_sec else WECOM_TOKEN_DEFAULT_TTL_SEC;
        zeroAndClearSecret(&_.access_token);
        setOwnedStr(&_.access_token, trimmed)?;
        _.fetched_at_sec = now_sec;
        _.expires_at_sec = now_sec + ttl;
        _.refresh_count += 1;
    }

    pub fn updateFromJson(*_, json_body: string, now_sec: i64): void!WeComError {
        WeComCallbackParser.validateApiResponse(json_body)?;
        let tok = (extractJsonStringAlloc(_.alloc, json_body, "access_token")?) ?? return WeComError.TokenInvalid;
        const exp = extractJsonInt(json_body, "expires_in") ?? WECOM_TOKEN_DEFAULT_TTL_SEC;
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

pub struct WeComAccountEntry {
    pub tenant_id: OwnedStr,
    pub corp_id: OwnedStr,
    pub agent_id: u32,
    pub callback_token: OwnedStr,

    pub fn deinit(*_) {
        _.tenant_id.~init(); _.corp_id.~init();
        zeroAndClearSecret(&_.callback_token); _.callback_token.~init(); _.agent_id = 0;
    }
}

pub struct WeComAccountRegistry {
    alloc: std.mem.Allocator,
    released: bool,
    accounts: ManagedVec<WeComAccountEntry>,

    pub static fn init(alloc: std.mem.Allocator): WeComAccountRegistry {
        return WeComAccountRegistry{ alloc: alloc, released: false, accounts: ManagedVec<WeComAccountEntry>.init(alloc) };
    }

    fn findIndexByCorpId(corp_id: string): usize? {
        let i: usize = 0;
        while (i < _.accounts.len) : (i += 1) {
            if (std.mem.eql(u8, _.accounts.items[i].corp_id.asSlice(), corp_id)) return i;
        }
        return null;
    }

    pub fn registerAccount(*_, tenant_id: string, corp_id: string, agent_id: u32, callback_token: string): void!WeComError {
        if (tenant_id.len == 0 or hasAnyControlChar(tenant_id)) return WeComError.InvalidTarget;
        validateCorpId(corp_id)?;
        if (agent_id == 0) return WeComError.InvalidAgentId;
        validateCallbackToken(callback_token)?;

        if (idx := _.findIndexByCorpId(corp_id)) {
            if (!std.mem.eql(u8, _.accounts.items[idx].tenant_id.asSlice(), tenant_id)) return WeComError.AccountConflict;
            zeroAndClearSecret(&_.accounts.items[idx].callback_token);
            setOwnedStr(&_.accounts.items[idx].callback_token, callback_token)?;
            _.accounts.items[idx].agent_id = agent_id;
            return;
        }

        _.accounts.reserve(1) catch return WeComError.OutOfMemory;
        let t_owned = cloneOwnedStr(_.alloc, tenant_id)?;
        let c_owned = cloneOwnedStr(_.alloc, corp_id)?;
        let tok_owned = cloneOwnedStr(_.alloc, callback_token)?;
        _.accounts.appendAssumeCapacity(WeComAccountEntry{
            tenant_id: move t_owned, corp_id: move c_owned, agent_id: agent_id, callback_token: move tok_owned,
        });
    }

    pub fn resolveTenantByCorpId(corp_id: string): string? {
        const idx = _.findIndexByCorpId(corp_id) ?? return null;
        return _.accounts.items[idx].tenant_id.asSlice();
    }

    pub fn verifyCallbackSignature(corp_id: string, timestamp: string, nonce: string, msg_encrypt: string, expected_sig: string): bool {
        const idx = _.findIndexByCorpId(corp_id) ?? return false;
        return WeComSignature.verify(_.accounts.items[idx].callback_token.asSlice(), timestamp, nonce, msg_encrypt, expected_sig);
    }

    pub fn removeTenant(*_, tenant_id: string): bool {
        let removed = false;
        let i: usize = 0;
        while (i < _.accounts.len) {
            if (std.mem.eql(u8, _.accounts.items[i].tenant_id.asSlice(), tenant_id)) {
                _.accounts.items[i].deinit();
                * = _.accounts.swapRemove(i);
                removed = true;
            } else { i += 1; }
        }
        return removed;
    }

    pub fn accountCount(): usize { return _.accounts.len; }
    pub fn tenantAccountCount(tenant_id: string): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.accounts.len) : (i += 1) {
            if (std.mem.eql(u8, _.accounts.items[i].tenant_id.asSlice(), tenant_id)) count += 1;
        }
        return count;
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.accounts.len) : (i += 1) { _.accounts.items[i].deinit(); }
        _.accounts.~init();
    }

    ~init() { _.deinit(); }
}
