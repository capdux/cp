// Origin: Absorbed from DeerFlow 2.0 feishu.py & feishu_card_interaction.py (MIT, bytedance/deer-flow)
// Pure-CP, zero-FFI Feishu (Lark) Bot/Webhook, Event v2 Verifier, Token Lifecycle,
// Inbound Message Parser (`im.message.receive_v1`), and Outbound / UTF-8 Code-Fence Chunker.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { hmacSha256Raw, constantTimeEql } from "cap:crypto";
import { Base64Variant, encodeToSlice } from "cap:base64";
import { JsonParser, JsonValue, escapeJsonContent } from "cap:json";

// ============================================================================
// 1. Constants, Errors & Core Domain Enums
// ============================================================================

pub const FEISHU_CN_API_BASE: []const u8 = "https://open.feishu.cn";
pub const LARK_INTL_API_BASE: []const u8 = "https://open.larksuite.com";
pub const FEISHU_WEBHOOK_REPLAY_WINDOW_SECS: i64 = 300;
pub const FEISHU_CARD_MAX_BYTES: usize = 24 * 1024;
pub const FEISHU_TEXT_MAX_BYTES: usize = 12 * 1024;
pub const FEISHU_MAX_CARDS_PER_REPLY: usize = 10;
pub const FEISHU_DEFAULT_TOKEN_REFRESH_MARGIN_SECS: i64 = 300;
pub const FEISHU_DEFAULT_DEDUP_CAPACITY: usize = 4096;
pub const FEISHU_DEFAULT_DEDUP_TTL_SECS: i64 = 600;
pub const FEISHU_WEBHOOK_SIGN_B64_LEN: usize = 44;
pub const FEISHU_EVENT_SIGN_HEX_LEN: usize = 64;

const CARD_TRUNCATION_MARKER: []const u8 = "\n\n... (truncated)";
const CARD_CONTINUES_MARKER: []const u8 = "\n\n…";
const LRU_NONE: usize = std.math.maxInt(usize);

pub err FeishuError {
    OutOfMemory, InvalidConfig, EmptyAppId, EmptyAppSecret, EmptySecret, EmptyWebhookUrl,
    InvalidTimestamp, TimestampExpired, TimestampSkewed, SignatureMismatch, MissingSignature,
    MissingEncryptKey, VerificationTokenMismatch, InvalidJson, InvalidPayload, UnsupportedEventType,
    DuplicateEvent, TokenExpired, TokenMissing, EmptyMessage, InvalidChunkLimit, InvalidReceiveId,
    BufferTooSmall, EncodingFailed, ApiError,
}

pub enum FeishuDomain {
    FeishuCn, LarkIntl, Custom,

    pub fn apiBaseUrl(): []const u8 {
        return switch (_) { .FeishuCn => FEISHU_CN_API_BASE, .LarkIntl => LARK_INTL_API_BASE, .Custom => "" };
    }
    pub fn asStr(): []const u8 {
        return switch (_) { .FeishuCn => "feishu", .LarkIntl => "lark", .Custom => "custom" };
    }
    pub static fn parse(raw: []const u8): FeishuDomain {
        if (std.mem.eql(u8, raw, "lark") || std.mem.eql(u8, raw, "intl") || std.mem.eql(u8, raw, "larksuite")) return .LarkIntl;
        if (std.mem.eql(u8, raw, "custom")) return .Custom;
        return .FeishuCn;
    }
}

pub enum FeishuChatType {
    P2p, Group, TopicGroup, Unknown,

    pub fn asStr(): []const u8 {
        return switch (_) { .P2p => "p2p", .Group => "group", .TopicGroup => "topic_group", .Unknown => "unknown" };
    }
    pub fn isGroup(): bool { return _ == .Group || _ == .TopicGroup; }
    pub static fn parse(raw: []const u8): FeishuChatType {
        if (std.mem.eql(u8, raw, "p2p")) return .P2p;
        if (std.mem.eql(u8, raw, "group")) return .Group;
        if (std.mem.eql(u8, raw, "topic_group")) return .TopicGroup;
        return .Unknown;
    }
}

pub enum FeishuReceiveIdType {
    OpenId, UserId, UnionId, Email, ChatId,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .OpenId => "open_id", .UserId => "user_id", .UnionId => "union_id",
            .Email => "email", .ChatId => "chat_id",
        };
    }
    pub static fn parse(raw: []const u8): FeishuReceiveIdType? {
        if (std.mem.eql(u8, raw, "open_id")) return .OpenId;
        if (std.mem.eql(u8, raw, "user_id")) return .UserId;
        if (std.mem.eql(u8, raw, "union_id")) return .UnionId;
        if (std.mem.eql(u8, raw, "email")) return .Email;
        if (std.mem.eql(u8, raw, "chat_id")) return .ChatId;
        return null;
    }
}

pub enum FeishuMsgType {
    Text, Post, Image, File, Audio, Media, Sticker, Interactive, ShareChat, ShareUser, Unknown,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Text => "text", .Post => "post", .Image => "image", .File => "file",
            .Audio => "audio", .Media => "media", .Sticker => "sticker",
            .Interactive => "interactive", .ShareChat => "share_chat", .ShareUser => "share_user",
            .Unknown => "unknown",
        };
    }
    pub static fn parse(raw: []const u8): FeishuMsgType {
        if (std.mem.eql(u8, raw, "text")) return .Text;
        if (std.mem.eql(u8, raw, "post")) return .Post;
        if (std.mem.eql(u8, raw, "image")) return .Image;
        if (std.mem.eql(u8, raw, "file")) return .File;
        if (std.mem.eql(u8, raw, "audio")) return .Audio;
        if (std.mem.eql(u8, raw, "media")) return .Media;
        if (std.mem.eql(u8, raw, "sticker")) return .Sticker;
        if (std.mem.eql(u8, raw, "interactive")) return .Interactive;
        if (std.mem.eql(u8, raw, "share_chat")) return .ShareChat;
        if (std.mem.eql(u8, raw, "share_user")) return .ShareUser;
        return .Unknown;
    }
}

pub enum FeishuAttachmentKind {
    Image, File, Audio, Media, Sticker,

    pub fn asStr(): []const u8 {
        return switch (_) { .Image => "image", .File => "file", .Audio => "audio", .Media => "media", .Sticker => "sticker" };
    }
}

pub enum FeishuEventKind {
    UrlVerification, MessageReceiveV1, CardActionTrigger, MessageReadV1, ChatMemberBotAddedV1, Unknown,

    pub static fn parse(raw: []const u8): FeishuEventKind {
        if (std.mem.eql(u8, raw, "url_verification")) return .UrlVerification;
        if (std.mem.eql(u8, raw, "im.message.receive_v1")) return .MessageReceiveV1;
        if (std.mem.eql(u8, raw, "card.action.trigger")) return .CardActionTrigger;
        if (std.mem.eql(u8, raw, "im.message.message_read_v1")) return .MessageReadV1;
        if (std.mem.eql(u8, raw, "im.chat.member.bot.added_v1")) return .ChatMemberBotAddedV1;
        return .Unknown;
    }
}

// ============================================================================
// 2. FeishuConfig
// ============================================================================

pub struct FeishuConfig {
    app_id: []const u8 = "",
    app_secret: []const u8 = "",
    verification_token: []const u8 = "",
    encrypt_key: []const u8 = "",
    webhook_url: []const u8 = "",
    webhook_secret: []const u8 = "",
    max_chunk_bytes: usize = FEISHU_CARD_MAX_BYTES,
    domain: FeishuDomain = .FeishuCn,
    custom_base_url: []const u8 = "",
    replay_window_secs: i64 = FEISHU_WEBHOOK_REPLAY_WINDOW_SECS,
    token_refresh_margin_secs: i64 = FEISHU_DEFAULT_TOKEN_REFRESH_MARGIN_SECS,
    bot_open_id: []const u8 = "",
    bot_name: []const u8 = "",

    pub fn apiBaseUrl(): []const u8 {
        if (_.domain == .Custom && _.custom_base_url.len > 0) return _.custom_base_url;
        return _.domain.apiBaseUrl();
    }
    pub fn hasWebhookSecret(): bool { return _.webhook_secret.len > 0; }
    pub fn hasEncryptKey(): bool { return _.encrypt_key.len > 0; }
    pub fn hasVerificationToken(): bool { return _.verification_token.len > 0; }

    pub fn validate(): FeishuError!void {
        if (_.app_id.len == 0) return FeishuError.EmptyAppId;
        if (_.app_secret.len == 0) return FeishuError.EmptyAppSecret;
        if (_.max_chunk_bytes < 256) return FeishuError.InvalidChunkLimit;
        if (_.replay_window_secs < 0) return FeishuError.InvalidConfig;
        if (_.domain == .Custom && _.custom_base_url.len == 0) return FeishuError.InvalidConfig;
    }

    pub fn validateWebhook(): FeishuError!void {
        if (_.webhook_url.len == 0) return FeishuError.EmptyWebhookUrl;
        if (_.max_chunk_bytes < 256) return FeishuError.InvalidChunkLimit;
        if (_.replay_window_secs < 0) return FeishuError.InvalidConfig;
    }

    pub fn buildEndpointUrl(alloc: std.mem.Allocator, path: []const u8): FeishuError!OwnedBytes {
        let base = _.apiBaseUrl();
        while (base.len > 0 && base[base.len - 1] == '/') base = base[0 .. base.len - 1];
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, base)?;
        if (path.len > 0 && path[0] != '/') appendByte(&out, '/')?;
        appendStr(&out, path)?;
        return out;
    }

    pub fn tokenEndpointUrl(alloc: std.mem.Allocator): FeishuError!OwnedBytes {
        return _.buildEndpointUrl(alloc, "/open-apis/auth/v3/tenant_access_token/internal");
    }
    pub fn createMessageUrl(alloc: std.mem.Allocator, id_type: FeishuReceiveIdType): FeishuError!OwnedBytes {
        let out = _.buildEndpointUrl(alloc, "/open-apis/im/v1/messages?receive_id_type=")?; errdefer out.deinit();
        appendStr(&out, id_type.asStr())?;
        return out;
    }
    pub fn replyMessageUrl(alloc: std.mem.Allocator, message_id: []const u8): FeishuError!OwnedBytes {
        if (message_id.len == 0) return FeishuError.InvalidReceiveId;
        let out = _.buildEndpointUrl(alloc, "/open-apis/im/v1/messages/")?; errdefer out.deinit();
        appendStr(&out, message_id)?; appendStr(&out, "/reply")?;
        return out;
    }
    pub fn patchMessageUrl(alloc: std.mem.Allocator, message_id: []const u8): FeishuError!OwnedBytes {
        if (message_id.len == 0) return FeishuError.InvalidReceiveId;
        let out = _.buildEndpointUrl(alloc, "/open-apis/im/v1/messages/")?; errdefer out.deinit();
        appendStr(&out, message_id)?;
        return out;
    }
    pub fn reactionUrl(alloc: std.mem.Allocator, message_id: []const u8): FeishuError!OwnedBytes {
        if (message_id.len == 0) return FeishuError.InvalidReceiveId;
        let out = _.buildEndpointUrl(alloc, "/open-apis/im/v1/messages/")?; errdefer out.deinit();
        appendStr(&out, message_id)?; appendStr(&out, "/reactions")?;
        return out;
    }
}

// ============================================================================
// 3. Internal JSON, Owned-String & Replay Window Helpers
// ============================================================================

fn appendStr(out: *OwnedBytes, s: []const u8): FeishuError!void {
    out.appendSlice(s) catch return FeishuError.OutOfMemory;
}
fn appendByte(out: *OwnedBytes, b: u8): FeishuError!void {
    out.appendByte(b) catch return FeishuError.OutOfMemory;
}
fn ownStr(alloc: std.mem.Allocator, src: []const u8): FeishuError!OwnedBytes {
    return OwnedBytes.fromSlice(alloc, src) catch return FeishuError.OutOfMemory;
}

fn jsonGetStr(obj: JsonValue, key: []const u8): []const u8 {
    if (obj.tag != .Object) return "";
    let i: usize = 0;
    while (i < obj.obj_val.len) : (i += 1) {
        if (std.mem.eql(u8, obj.obj_val[i].key, key)) {
            return if (obj.obj_val[i].value.tag == .String) obj.obj_val[i].value.str_val else "";
        }
    }
    return "";
}

fn ownJsonPath2(alloc: std.mem.Allocator, root: JsonValue, k1: []const u8, k2: []const u8): FeishuError!OwnedBytes {
    if (o1 := root.get(k1)) {
        if (o1.isObject()) return ownStr(alloc, jsonGetStr(o1, k2));
    }
    return OwnedBytes.init(alloc);
}

fn ownJsonPath3(alloc: std.mem.Allocator, root: JsonValue, k1: []const u8, k2: []const u8, k3: []const u8): FeishuError!OwnedBytes {
    if (o1 := root.get(k1)) {
        if (o1.isObject()) return ownJsonPath2(alloc, o1, k2, k3);
    }
    return OwnedBytes.init(alloc);
}

pub fn appendJsonEscapedStr(out: *OwnedBytes, src: []const u8): FeishuError!void {
    appendByte(out, '"')?;
    let stack_buf: [512]u8 = undefined;
    let i: usize = 0;
    while (i < src.len) {
        const chunk_len = @min(src.len - i, 64);
        const escaped = escapeJsonContent(src[i .. i + chunk_len], stack_buf[0..]) ?? return FeishuError.EncodingFailed;
        appendStr(out, escaped)?;
        i += chunk_len;
    }
    appendByte(out, '"')?;
}

fn appendIntDecimal(out: *OwnedBytes, value: i64): FeishuError!void {
    let buf: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch return FeishuError.EncodingFailed;
    appendStr(out, formatted)?;
}

fn parseDecimalI64(raw: []const u8): FeishuError!i64 {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return FeishuError.InvalidTimestamp;
    return std.fmt.parseInt(i64, trimmed, 10) catch return FeishuError.InvalidTimestamp;
}

fn checkReplayWindow(timestamp_secs: i64, now_secs: i64, window_secs: i64): FeishuError!void {
    if (window_secs <= 0) return;
    const diff: i128 = (now_secs as i128) - (timestamp_secs as i128);
    const w: i128 = window_secs as i128;
    if (diff > w) return FeishuError.TimestampExpired;
    if (diff < -w) return FeishuError.TimestampSkewed;
}

fn asciiLowerByte(c: u8): u8 { return if (c >= 'A' && c <= 'Z') (c + 32) else c; }

fn constantTimeHexEql(expected_lower: []const u8, provided: []const u8): bool {
    if (expected_lower.len != provided.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < expected_lower.len) : (i += 1) diff |= (expected_lower[i] ^ asciiLowerByte(provided[i]));
    return diff == 0;
}

// ============================================================================
// 4. FeishuWebhookSigner (HMAC-SHA256 + ±300s Replay Guard)
// ============================================================================

/// Feishu Custom Bot Webhook v2 signer & verifier:
///   sign = base64(hmac_sha256(key = "{timestamp}\n{secret}", msg = ""))
pub struct FeishuWebhookSigner {
    secret: []const u8,
    replay_window_secs: i64 = FEISHU_WEBHOOK_REPLAY_WINDOW_SECS,

    pub static fn init(secret: []const u8): FeishuError!FeishuWebhookSigner {
        if (secret.len == 0) return FeishuError.EmptySecret;
        return FeishuWebhookSigner{ secret: secret, replay_window_secs: FEISHU_WEBHOOK_REPLAY_WINDOW_SECS };
    }
    pub static fn initWithWindow(secret: []const u8, replay_window_secs: i64): FeishuError!FeishuWebhookSigner {
        if (secret.len == 0) return FeishuError.EmptySecret;
        if (replay_window_secs < 0) return FeishuError.InvalidConfig;
        return FeishuWebhookSigner{ secret: secret, replay_window_secs: replay_window_secs };
    }

    pub fn signTimestampStrToBuf(timestamp_str: []const u8, out_buf: []u8): FeishuError![]const u8 {
        if (_.secret.len == 0) return FeishuError.EmptySecret;
        if (timestamp_str.len == 0) return FeishuError.InvalidTimestamp;
        if (out_buf.len < FEISHU_WEBHOOK_SIGN_B64_LEN) return FeishuError.BufferTooSmall;

        let digest: [32]u8 = undefined;
        if (timestamp_str.len + 1 + _.secret.len <= 512) {
            let key_buf: [512]u8 = undefined;
            @memcpy(key_buf[0..timestamp_str.len], timestamp_str);
            key_buf[timestamp_str.len] = '\n';
            @memcpy(key_buf[timestamp_str.len + 1 .. timestamp_str.len + 1 + _.secret.len], _.secret);
            hmacSha256Raw(&digest, key_buf[0 .. timestamp_str.len + 1 + _.secret.len], "");
        } else {
            let h = std.crypto.hash.sha2.Sha256.init(.{});
            h.update(timestamp_str); h.update("\n"); h.update(_.secret);
            let hashed_key: [32]u8 = undefined;
            h.final(&hashed_key);
            hmacSha256Raw(&digest, hashed_key[0..], "");
        }
        return encodeToSlice(out_buf, digest[0..], Base64Variant.Standard) catch return FeishuError.EncodingFailed;
    }

    pub fn signToBuf(timestamp_secs: i64, out_buf: []u8): FeishuError![]const u8 {
        let ts_buf: [32]u8 = undefined;
        const ts_str = std.fmt.bufPrint(ts_buf[0..], "{d}", .{timestamp_secs}) catch return FeishuError.InvalidTimestamp;
        return _.signTimestampStrToBuf(ts_str, out_buf);
    }

    pub fn signAlloc(alloc: std.mem.Allocator, timestamp_secs: i64): FeishuError!OwnedBytes {
        let sig_buf: [64]u8 = undefined;
        const sig = _.signToBuf(timestamp_secs, sig_buf[0..])?;
        return ownStr(alloc, sig);
    }

    pub fn verify(timestamp_secs: i64, now_secs: i64, provided_sign: []const u8): FeishuError!void {
        if (provided_sign.len == 0) return FeishuError.MissingSignature;
        checkReplayWindow(timestamp_secs, now_secs, _.replay_window_secs)?;
        let expected_buf: [64]u8 = undefined;
        const expected = _.signToBuf(timestamp_secs, expected_buf[0..])?;
        if (!constantTimeEql(expected, provided_sign)) return FeishuError.SignatureMismatch;
    }

    pub fn verifyStr(timestamp_str: []const u8, now_secs: i64, provided_sign: []const u8): FeishuError!void {
        return _.verify(parseDecimalI64(timestamp_str)?, now_secs, provided_sign);
    }
    pub fn verifyBool(timestamp_secs: i64, now_secs: i64, provided_sign: []const u8): bool {
        _.verify(timestamp_secs, now_secs, provided_sign) catch return false;
        return true;
    }
}

// ============================================================================
// 5. Bounded O(1) LRU Event ID Deduplication Cache
// ============================================================================

struct DedupLruNode {
    key: OwnedBytes,
    recorded_at_secs: i64 = 0,
    prev: usize = LRU_NONE,
    next: usize = LRU_NONE,
    active: bool = false,
}

pub struct FeishuEventDedupCache {
    alloc: std.mem.Allocator,
    nodes: ManagedVec<DedupLruNode>,
    free_slots: ManagedVec<usize>,
    index_map: ManagedStringMap<usize>,
    head: usize = LRU_NONE,
    tail: usize = LRU_NONE,
    active_count: usize = 0,
    max_entries: usize = FEISHU_DEFAULT_DEDUP_CAPACITY,
    ttl_secs: i64 = FEISHU_DEFAULT_DEDUP_TTL_SECS,

    pub static fn init(alloc: std.mem.Allocator, max_entries: usize, ttl_secs: i64): FeishuError!FeishuEventDedupCache {
        if (max_entries == 0 || ttl_secs < 0) return FeishuError.InvalidConfig;
        return FeishuEventDedupCache{
            alloc: alloc, nodes: ManagedVec<DedupLruNode>.init(alloc),
            free_slots: ManagedVec<usize>.init(alloc), index_map: ManagedStringMap<usize>.init(alloc),
            max_entries: max_entries, ttl_secs: ttl_secs,
        };
    }

    pub fn count(): usize { return _.active_count; }
    pub fn capacity(): usize { return _.max_entries; }

    fn detachNode(*_, idx: usize) {
        const p = _.nodes.buf[idx].prev;
        const n = _.nodes.buf[idx].next;
        if (p != LRU_NONE) { _.nodes.buf[p].next = n; } else { _.head = n; }
        if (n != LRU_NONE) { _.nodes.buf[n].prev = p; } else { _.tail = p; }
        _.nodes.buf[idx].prev = LRU_NONE; _.nodes.buf[idx].next = LRU_NONE;
    }
    fn pushHead(*_, idx: usize) {
        _.nodes.buf[idx].prev = LRU_NONE;
        _.nodes.buf[idx].next = _.head;
        if (_.head != LRU_NONE) { _.nodes.buf[_.head].prev = idx; } else { _.tail = idx; }
        _.head = idx;
    }
    fn removeSlot(*_, idx: usize) {
        if (!_.nodes.buf[idx].active) return;
        _.detachNode(idx);
        * = _.index_map.remove(_.nodes.buf[idx].key.asSlice());
        _.nodes.buf[idx].key.clear(); _.nodes.buf[idx].active = false; _.nodes.buf[idx].recorded_at_secs = 0;
        if (_.active_count > 0) _.active_count -= 1;
        _.free_slots.push(idx) catch {};
    }
    fn isExpiredAt(recorded_at_secs: i64, now_secs: i64): bool {
        return _.ttl_secs > 0 && (now_secs - recorded_at_secs) > _.ttl_secs;
    }

    pub fn isDuplicate(event_id: []const u8, now_secs: i64): bool {
        if (event_id.len == 0) return false;
        if (idx := _.index_map.get(event_id)) {
            return _.nodes.buf[idx].active && !_.isExpiredAt(_.nodes.buf[idx].recorded_at_secs, now_secs);
        }
        return false;
    }

    pub fn checkAndRecord(*_, event_id: []const u8, now_secs: i64): FeishuError!bool {
        if (event_id.len == 0) return FeishuError.InvalidPayload;
        if (idx := _.index_map.get(event_id)) {
            if (_.nodes.buf[idx].active) {
                const expired = _.isExpiredAt(_.nodes.buf[idx].recorded_at_secs, now_secs);
                _.nodes.buf[idx].recorded_at_secs = now_secs;
                if (_.head != idx) { _.detachNode(idx); _.pushHead(idx); }
                return expired;
            }
        }
        while (_.active_count >= _.max_entries && _.tail != LRU_NONE) _.removeSlot(_.tail);

        let slot_idx: usize = 0;
        if (reused := _.free_slots.pop()) {
            slot_idx = reused;
            _.nodes.buf[slot_idx].key.clear();
            appendStr(&_.nodes.buf[slot_idx].key, event_id)?;
            _.nodes.buf[slot_idx].recorded_at_secs = now_secs;
            _.nodes.buf[slot_idx].prev = LRU_NONE; _.nodes.buf[slot_idx].next = LRU_NONE;
            _.nodes.buf[slot_idx].active = true;
        } else {
            let owned_key = ownStr(_.alloc, event_id)?; errdefer owned_key.deinit();
            slot_idx = _.nodes.length();
            _.nodes.push(DedupLruNode{ key: owned_key, recorded_at_secs: now_secs, active: true }) catch return FeishuError.OutOfMemory;
        }
        _.index_map.put(event_id, slot_idx) catch { _.nodes.buf[slot_idx].active = false; return FeishuError.OutOfMemory; };
        _.pushHead(slot_idx);
        _.active_count += 1;
        return true;
    }

    pub fn pruneExpired(*_, now_secs: i64): usize {
        if (_.ttl_secs == 0) return 0;
        let pruned: usize = 0;
        let cur = _.tail;
        while (cur != LRU_NONE) {
            const prev_idx = _.nodes.buf[cur].prev;
            if (_.isExpiredAt(_.nodes.buf[cur].recorded_at_secs, now_secs)) { _.removeSlot(cur); pruned += 1; }
            cur = prev_idx;
        }
        return pruned;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() {
        let i: usize = 0;
        while (i < _.nodes.length()) : (i += 1) _.nodes.buf[i].key.deinit();
        _.nodes.deinit(); _.free_slots.deinit(); _.index_map.deinit();
        _.head = LRU_NONE; _.tail = LRU_NONE; _.active_count = 0;
    }
}

// ============================================================================
// 6. FeishuEventVerifier (Event v2 SHA-256, Challenge & LRU Dedup)
// ============================================================================

pub struct FeishuChallengeResult {
    challenge: OwnedBytes, token: OwnedBytes, event_type: OwnedBytes,
    pub fn deinit(*_) { _.~init(); }
    ~init() { _.challenge.deinit(); _.token.deinit(); _.event_type.deinit(); }
}

pub struct FeishuEventHeader {
    schema: OwnedBytes, event_id: OwnedBytes, event_type: OwnedBytes,
    token: OwnedBytes, app_id: OwnedBytes, tenant_key: OwnedBytes,
    create_time: OwnedBytes, kind: FeishuEventKind = .Unknown,

    pub fn deinit(*_) { _.~init(); }
    ~init() {
        _.schema.deinit(); _.event_id.deinit(); _.event_type.deinit();
        _.token.deinit(); _.app_id.deinit(); _.tenant_key.deinit(); _.create_time.deinit();
    }
}

pub struct FeishuEventHeadersInput {
    timestamp: []const u8 = "", nonce: []const u8 = "", signature: []const u8 = "",
}

pub struct FeishuEventVerifier {
    alloc: std.mem.Allocator,
    encrypt_key: OwnedBytes,
    verification_token: OwnedBytes,
    replay_window_secs: i64 = FEISHU_WEBHOOK_REPLAY_WINDOW_SECS,
    dedup: FeishuEventDedupCache,

    pub static fn init(alloc: std.mem.Allocator, encrypt_key: []const u8, verification_token: []const u8, dedup_capacity: usize, dedup_ttl_secs: i64): FeishuError!FeishuEventVerifier {
        let ek = ownStr(alloc, encrypt_key)?; errdefer ek.deinit();
        let vt = ownStr(alloc, verification_token)?; errdefer vt.deinit();
        let cache = FeishuEventDedupCache.init(alloc, dedup_capacity, dedup_ttl_secs)?;
        return FeishuEventVerifier{ alloc: alloc, encrypt_key: ek, verification_token: vt, dedup: cache };
    }

    pub static fn initFromConfig(alloc: std.mem.Allocator, cfg: FeishuConfig): FeishuError!FeishuEventVerifier {
        let v = FeishuEventVerifier.init(alloc, cfg.encrypt_key, cfg.verification_token, FEISHU_DEFAULT_DEDUP_CAPACITY, FEISHU_DEFAULT_DEDUP_TTL_SECS)?;
        return FeishuEventVerifier{
            alloc: v.alloc, encrypt_key: v.encrypt_key, verification_token: v.verification_token,
            replay_window_secs: cfg.replay_window_secs, dedup: v.dedup,
        };
    }

    pub static fn computeEventSignatureToBuf(timestamp: []const u8, nonce: []const u8, encrypt_key: []const u8, raw_body: []const u8, out_buf: []u8): FeishuError![]const u8 {
        if (out_buf.len < FEISHU_EVENT_SIGN_HEX_LEN) return FeishuError.BufferTooSmall;
        let hasher = std.crypto.hash.sha2.Sha256.init(.{});
        hasher.update(timestamp); hasher.update(nonce); hasher.update(encrypt_key); hasher.update(raw_body);
        let digest: [32]u8 = undefined;
        hasher.final(&digest);
        const hex = std.fmt.bytesToHex(digest, .lower);
        @memcpy(out_buf[0..64], hex[0..64]);
        return out_buf[0..64];
    }

    pub fn computeSignatureAlloc(alloc: std.mem.Allocator, timestamp: []const u8, nonce: []const u8, raw_body: []const u8): FeishuError!OwnedBytes {
        if (_.encrypt_key.length() == 0) return FeishuError.MissingEncryptKey;
        let hex_buf: [64]u8 = undefined;
        const hex = FeishuEventVerifier.computeEventSignatureToBuf(timestamp, nonce, _.encrypt_key.asSlice(), raw_body, hex_buf[0..])?;
        return ownStr(alloc, hex);
    }

    pub fn verifySignature(timestamp: []const u8, nonce: []const u8, raw_body: []const u8, provided_signature: []const u8, now_secs: i64?): FeishuError!void {
        if (_.encrypt_key.length() == 0) return FeishuError.MissingEncryptKey;
        if (provided_signature.len == 0) return FeishuError.MissingSignature;
        if (now := now_secs) checkReplayWindow(parseDecimalI64(timestamp)?, now, _.replay_window_secs)?;
        let expected_buf: [64]u8 = undefined;
        const expected = FeishuEventVerifier.computeEventSignatureToBuf(timestamp, nonce, _.encrypt_key.asSlice(), raw_body, expected_buf[0..])?;
        if (!constantTimeHexEql(expected, provided_signature)) return FeishuError.SignatureMismatch;
    }

    pub fn parseChallenge(alloc: std.mem.Allocator, raw_body: []const u8): FeishuError!FeishuChallengeResult {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();
        const root = JsonParser.parse(parse_arena.allocator(), raw_body) catch return FeishuError.InvalidJson;
        if (!root.isObject()) return FeishuError.InvalidPayload;

        const typ_str = jsonGetStr(root, "type");
        if (!std.mem.eql(u8, typ_str, "url_verification")) return FeishuError.UnsupportedEventType;
        const ch_str = jsonGetStr(root, "challenge");
        if (ch_str.len == 0) return FeishuError.InvalidPayload;
        const tok_str = jsonGetStr(root, "token");
        if (_.verification_token.length() > 0 && !constantTimeEql(_.verification_token.asSlice(), tok_str)) {
            return FeishuError.VerificationTokenMismatch;
        }
        let challenge = ownStr(alloc, ch_str)?; errdefer challenge.deinit();
        let token = ownStr(alloc, tok_str)?; errdefer token.deinit();
        let event_type = ownStr(alloc, typ_str)?;
        return FeishuChallengeResult{ challenge: challenge, token: token, event_type: event_type };
    }

    pub static fn buildChallengeResponse(alloc: std.mem.Allocator, challenge: []const u8): FeishuError!OwnedBytes {
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "{\"challenge\":")?;
        appendJsonEscapedStr(&out, challenge)?;
        appendByte(&out, '}')?;
        return out;
    }

    pub fn handleChallengeJson(alloc: std.mem.Allocator, raw_body: []const u8): FeishuError!OwnedBytes {
        let parsed = _.parseChallenge(alloc, raw_body)?;
        defer parsed.deinit();
        return FeishuEventVerifier.buildChallengeResponse(alloc, parsed.challenge.asSlice());
    }

    pub static fn parseEventHeader(alloc: std.mem.Allocator, raw_body: []const u8): FeishuError!FeishuEventHeader {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();
        const root = JsonParser.parse(parse_arena.allocator(), raw_body) catch return FeishuError.InvalidJson;
        if (!root.isObject()) return FeishuError.InvalidPayload;

        const schema_raw = jsonGetStr(root, "schema");
        const has_hdr = root.get("header") != null;
        let schema = ownStr(alloc, if (schema_raw.len > 0) schema_raw else "1.0")?; errdefer schema.deinit();
        let event_id = if (has_hdr) ownJsonPath2(alloc, root, "header", "event_id")? else ownStr(alloc, jsonGetStr(root, "uuid"))?; errdefer event_id.deinit();
        let event_type = if (has_hdr) ownJsonPath2(alloc, root, "header", "event_type")? else ownStr(alloc, jsonGetStr(root, "type"))?; errdefer event_type.deinit();
        let token = if (has_hdr) ownJsonPath2(alloc, root, "header", "token")? else ownStr(alloc, jsonGetStr(root, "token"))?; errdefer token.deinit();
        let app_id = ownJsonPath2(alloc, root, "header", "app_id")?; errdefer app_id.deinit();
        let tenant_key = ownJsonPath2(alloc, root, "header", "tenant_key")?; errdefer tenant_key.deinit();
        let create_time = ownJsonPath2(alloc, root, "header", "create_time")?;
        const kind = FeishuEventKind.parse(event_type.asSlice());
        return FeishuEventHeader{
            schema: schema, event_id: event_id, event_type: event_type, token: token,
            app_id: app_id, tenant_key: tenant_key, create_time: create_time, kind: kind,
        };
    }

    pub fn checkAndRecordEventId(*_, event_id: []const u8, now_secs: i64): FeishuError!bool {
        return _.dedup.checkAndRecord(event_id, now_secs);
    }

    pub fn verifyAndCheckEvent(*_, alloc: std.mem.Allocator, headers: FeishuEventHeadersInput, raw_body: []const u8, now_secs: i64): FeishuError!FeishuEventHeader {
        if (_.encrypt_key.length() > 0) {
            _.verifySignature(headers.timestamp, headers.nonce, raw_body, headers.signature, now_secs)?;
        }
        let hdr = FeishuEventVerifier.parseEventHeader(alloc, raw_body)?; errdefer hdr.deinit();
        if (_.verification_token.length() > 0 && !constantTimeEql(_.verification_token.asSlice(), hdr.token.asSlice())) {
            return FeishuError.VerificationTokenMismatch;
        }
        if (hdr.event_id.length() > 0 && !(_.dedup.checkAndRecord(hdr.event_id.asSlice(), now_secs)?)) {
            return FeishuError.DuplicateEvent;
        }
        return hdr;
    }

    pub fn dedupCount(): usize { return _.dedup.count(); }
    pub fn pruneExpiredDedup(*_, now_secs: i64): usize { return _.dedup.pruneExpired(now_secs); }
    pub fn deinit(*_) { _.~init(); }
    ~init() { _.encrypt_key.deinit(); _.verification_token.deinit(); _.dedup.deinit(); }
}

// ============================================================================
// 7. FeishuTokenState (`tenant_access_token` Lifecycle Cache)
// ============================================================================

pub struct FeishuTokenState {
    alloc: std.mem.Allocator,
    token: OwnedBytes,
    obtained_at_secs: i64 = 0,
    expires_at_secs: i64 = 0,
    refresh_margin_secs: i64 = FEISHU_DEFAULT_TOKEN_REFRESH_MARGIN_SECS,
    refresh_count: u64 = 0,
    last_api_code: i32 = 0,

    pub static fn init(alloc: std.mem.Allocator, refresh_margin_secs: i64): FeishuTokenState {
        return FeishuTokenState{
            alloc: alloc, token: OwnedBytes.init(alloc),
            refresh_margin_secs: if (refresh_margin_secs < 0) 0 else refresh_margin_secs,
        };
    }

    pub fn update(*_, new_token: []const u8, expires_in_secs: i64, now_secs: i64): FeishuError!void {
        if (new_token.len == 0 || expires_in_secs <= 0) return FeishuError.InvalidPayload;
        _.token.clear();
        appendStr(&_.token, new_token)?;
        _.obtained_at_secs = now_secs; _.expires_at_secs = now_secs + expires_in_secs;
        _.refresh_count += 1; _.last_api_code = 0;
    }

    pub fn updateFromResponseJson(*_, raw_body: []const u8, now_secs: i64): FeishuError!void {
        let parse_arena = std.heap.ArenaAllocator.init(_.alloc);
        defer parse_arena.deinit();
        const root = JsonParser.parse(parse_arena.allocator(), raw_body) catch return FeishuError.InvalidJson;
        if (!root.isObject()) return FeishuError.InvalidPayload;
        if (code_val := root.get("code")) {
            _.last_api_code = (code_val.asNumber() ?? -1.0) as i32;
            if (_.last_api_code != 0) return FeishuError.ApiError;
        }
        const tok_str = jsonGetStr(root, "tenant_access_token");
        const exp_val = root.get("expire") ?? return FeishuError.InvalidPayload;
        return _.update(tok_str, (exp_val.asNumber() ?? return FeishuError.InvalidPayload) as i64, now_secs);
    }

    pub fn isValid(now_secs: i64): bool { return _.token.length() > 0 && now_secs < _.expires_at_secs; }
    pub fn needsRefresh(now_secs: i64): bool { return _.token.length() == 0 || (now_secs + _.refresh_margin_secs) >= _.expires_at_secs; }
    pub fn remainingSecs(now_secs: i64): i64 { return if (_.isValid(now_secs)) (_.expires_at_secs - now_secs) else 0; }
    pub fn getValidToken(now_secs: i64): ([]const u8)? { return if (_.isValid(now_secs)) _.token.asSlice() else null; }

    pub fn buildAuthHeader(alloc: std.mem.Allocator, now_secs: i64): FeishuError!OwnedBytes {
        if (_.token.length() == 0) return FeishuError.TokenMissing;
        if (!_.isValid(now_secs)) return FeishuError.TokenExpired;
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "Bearer ")?; appendStr(&out, _.token.asSlice())?;
        return out;
    }

    pub fn invalidate(*_) {
        @memset(_.token.asMutSlice(), 0); _.token.clear();
        _.obtained_at_secs = 0; _.expires_at_secs = 0;
    }

    pub static fn buildTokenRequestJson(alloc: std.mem.Allocator, app_id: []const u8, app_secret: []const u8): FeishuError!OwnedBytes {
        if (app_id.len == 0) return FeishuError.EmptyAppId;
        if (app_secret.len == 0) return FeishuError.EmptyAppSecret;
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "{\"app_id\":")?; appendJsonEscapedStr(&out, app_id)?;
        appendStr(&out, ",\"app_secret\":")?; appendJsonEscapedStr(&out, app_secret)?;
        appendByte(&out, '}')?;
        return out;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() { @memset(_.token.asMutSlice(), 0); _.token.deinit(); }
}

// ============================================================================
// 8. FeishuInboundMessage & `im.message.receive_v1` Full Parser
// ============================================================================

pub struct FeishuMention {
    key: OwnedBytes, open_id: OwnedBytes, user_id: OwnedBytes,
    union_id: OwnedBytes, name: OwnedBytes, tenant_key: OwnedBytes,
    pub fn deinit(*_) { _.~init(); }
    ~init() {
        _.key.deinit(); _.open_id.deinit(); _.user_id.deinit();
        _.union_id.deinit(); _.name.deinit(); _.tenant_key.deinit();
    }
}

pub struct FeishuAttachment {
    kind: FeishuAttachmentKind = .File, key: OwnedBytes, file_name: OwnedBytes, duration_ms: i64 = 0,
    pub fn deinit(*_) { _.~init(); }
    ~init() { _.key.deinit(); _.file_name.deinit(); }
}

pub struct FeishuInboundMessage {
    event_id: OwnedBytes, app_id: OwnedBytes, tenant_key: OwnedBytes, create_time_ms: i64 = 0,
    message_id: OwnedBytes, chat_id: OwnedBytes, chat_type: FeishuChatType = .Unknown,
    root_id: OwnedBytes, parent_id: OwnedBytes, thread_id: OwnedBytes,
    sender_open_id: OwnedBytes, sender_user_id: OwnedBytes, sender_union_id: OwnedBytes, sender_type: OwnedBytes,
    msg_type: FeishuMsgType = .Unknown, raw_content: OwnedBytes, post_title: OwnedBytes,
    text: OwnedBytes, clean_text: OwnedBytes,
    mentions: ManagedVec<FeishuMention>, attachments: ManagedVec<FeishuAttachment>,
    post_file_count: usize = 0, is_bot_mentioned: bool = false, is_reply: bool = false,

    pub fn isGroup(): bool { return _.chat_type.isGroup(); }

    pub fn resolveThreadTopicId(): []const u8 {
        if (_.thread_id.length() > 0) return _.thread_id.asSlice();
        if (_.root_id.length() > 0) return _.root_id.asSlice();
        if (_.parent_id.length() > 0) return _.parent_id.asSlice();
        if (_.chat_type == .P2p) return "";
        return _.message_id.asSlice();
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() {
        _.event_id.deinit(); _.app_id.deinit(); _.tenant_key.deinit();
        _.message_id.deinit(); _.chat_id.deinit(); _.root_id.deinit(); _.parent_id.deinit(); _.thread_id.deinit();
        _.sender_open_id.deinit(); _.sender_user_id.deinit(); _.sender_union_id.deinit(); _.sender_type.deinit();
        _.raw_content.deinit(); _.post_title.deinit(); _.text.deinit(); _.clean_text.deinit();
        let i: usize = 0; while (i < _.mentions.length()) : (i += 1) _.mentions.buf[i].deinit();
        _.mentions.deinit();
        let j: usize = 0; while (j < _.attachments.length()) : (j += 1) _.attachments.buf[j].deinit();
        _.attachments.deinit();
    }
}

fn isValidLangChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
        c == '_' || c == '+' || c == '#' || c == '.' || c == '-';
}

fn appendPostLinkText(out: *OwnedBytes, elem: JsonValue): FeishuError!void {
    const label = jsonGetStr(elem, "text");
    const href = jsonGetStr(elem, "href");
    if (label.len == 0 || href.len == 0 || std.mem.eql(u8, label, href)) {
        return appendStr(out, if (href.len > 0) href else label);
    }
    appendByte(out, '[')?;
    let i: usize = 0;
    while (i < label.len) : (i += 1) {
        if (label[i] == '\\' || label[i] == '[' || label[i] == ']') appendByte(out, '\\')?;
        appendByte(out, label[i])?;
    }
    appendStr(out, "](")?;
    let needs_angle = false;
    let j: usize = 0;
    while (j < href.len) : (j += 1) {
        if (href[j] == ' ' || href[j] == '\t' || href[j] == '(' || href[j] == ')') { needs_angle = true; break; }
    }
    if (needs_angle) appendByte(out, '<')?;
    appendStr(out, href)?;
    if (needs_angle) appendByte(out, '>')?;
    appendByte(out, ')')?;
}

fn appendPostCodeBlock(out: *OwnedBytes, elem: JsonValue): FeishuError!bool {
    const raw_code = jsonGetStr(elem, "text");
    if (std.mem.trim(u8, raw_code, " \t\r\n").len == 0) return false;
    const lang = jsonGetStr(elem, "language");
    let valid_lang = lang.len > 0;
    let k: usize = 0;
    while (k < lang.len) : (k += 1) if (!isValidLangChar(lang[k])) { valid_lang = false; break; }

    let max_ticks: usize = 0;
    let cur_ticks: usize = 0;
    let i: usize = 0;
    while (i < raw_code.len) : (i += 1) {
        if (raw_code[i] == '`') { cur_ticks += 1; if (cur_ticks > max_ticks) max_ticks = cur_ticks; } else { cur_ticks = 0; }
    }
    const fence_len: usize = @max(3 as usize, max_ticks + 1);
    let t: usize = 0; while (t < fence_len) : (t += 1) appendByte(out, '`')?;
    if (valid_lang) { let li: usize = 0; while (li < lang.len) : (li += 1) appendByte(out, asciiLowerByte(lang[li]))?; }
    appendByte(out, '\n')?;
    let code_end = raw_code.len;
    while (code_end > 0 && raw_code[code_end - 1] == '\n') code_end -= 1;
    appendStr(out, raw_code[0..code_end])?;
    appendByte(out, '\n')?;
    let t2: usize = 0; while (t2 < fence_len) : (t2 += 1) appendByte(out, '`')?;
    return true;
}

fn hasAttachmentFileKey(attachments: *const ManagedVec<FeishuAttachment>, file_key: []const u8): bool {
    let i: usize = 0;
    while (i < attachments.length()) : (i += 1) if (std.mem.eql(u8, attachments.buf[i].key.asSlice(), file_key)) return true;
    return false;
}

fn pushAttachment(alloc: std.mem.Allocator, attachments: *ManagedVec<FeishuAttachment>, kind: FeishuAttachmentKind, key: []const u8, file_name: []const u8, duration_ms: i64): FeishuError!void {
    if (key.len == 0) return;
    let owned_key = ownStr(alloc, key)?; errdefer owned_key.deinit();
    let owned_name = ownStr(alloc, file_name)?; errdefer owned_name.deinit();
    attachments.push(FeishuAttachment{ kind: kind, key: owned_key, file_name: owned_name, duration_ms: duration_ms }) catch return FeishuError.OutOfMemory;
}

fn appendParagraph(out: *OwnedBytes, para: []const u8): FeishuError!void {
    if (para.len == 0) return;
    if (out.length() > 0) appendStr(out, "\n\n")?;
    appendStr(out, para)?;
}

fn parsePostBody(alloc: std.mem.Allocator, post_obj: JsonValue, out_title: *OwnedBytes, out_text: *OwnedBytes, attachments: *ManagedVec<FeishuAttachment>): FeishuError!void {
    const title_raw = std.mem.trim(u8, jsonGetStr(post_obj, "title"), " \t\r\n");
    if (title_raw.len > 0) { appendStr(out_title, title_raw)?; appendParagraph(out_text, title_raw)?; }
    const content_val = post_obj.get("content") ?? return;
    const paragraphs = content_val.asArray() ?? return;

    let para_buf = OwnedBytes.init(alloc); defer para_buf.deinit();
    let code_buf = OwnedBytes.init(alloc); defer code_buf.deinit();
    let pi: usize = 0;
    while (pi < paragraphs.len) : (pi += 1) {
        const elems = paragraphs[pi].asArray() ?? continue;
        para_buf.clear();
        let ei: usize = 0;
        while (ei < elems.len) : (ei += 1) {
            const el = elems[ei];
            if (!el.isObject()) continue;
            const tag = jsonGetStr(el, "tag");
            if (std.mem.eql(u8, tag, "text")) {
                const tv = jsonGetStr(el, "text");
                if (tv.len > 0) { if (para_buf.length() > 0) appendByte(&para_buf, ' ')?; appendStr(&para_buf, tv)?; }
            } else if (std.mem.eql(u8, tag, "at")) {
                const at_t = jsonGetStr(el, "text");
                const chosen = if (at_t.len > 0) at_t else jsonGetStr(el, "user_id");
                if (chosen.len > 0) { if (para_buf.length() > 0) appendByte(&para_buf, ' ')?; appendStr(&para_buf, chosen)?; }
            } else if (std.mem.eql(u8, tag, "a")) {
                if (para_buf.length() > 0) appendByte(&para_buf, ' ')?;
                appendPostLinkText(&para_buf, el)?;
            } else if (std.mem.eql(u8, tag, "code_block")) {
                code_buf.clear();
                if (appendPostCodeBlock(&code_buf, el)?) {
                    if (para_buf.length() > 0) { appendParagraph(out_text, para_buf.asSlice())?; para_buf.clear(); }
                    appendParagraph(out_text, code_buf.asSlice())?;
                }
            } else if (std.mem.eql(u8, tag, "img")) {
                const ik = jsonGetStr(el, "image_key");
                if (ik.len > 0) {
                    pushAttachment(alloc, attachments, .Image, ik, "", 0)?;
                    if (para_buf.length() > 0) appendByte(&para_buf, ' ')?;
                    appendStr(&para_buf, "[image]")?;
                }
            } else if (std.mem.eql(u8, tag, "file") || std.mem.eql(u8, tag, "media")) {
                const fk = jsonGetStr(el, "file_key");
                if (fk.len > 0) {
                    const akind: FeishuAttachmentKind = if (std.mem.eql(u8, tag, "media")) .Media else .File;
                    pushAttachment(alloc, attachments, akind, fk, jsonGetStr(el, "file_name"), 0)?;
                    if (para_buf.length() > 0) appendByte(&para_buf, ' ')?;
                    appendStr(&para_buf, "[file]")?;
                }
            }
        }
        if (para_buf.length() > 0) appendParagraph(out_text, para_buf.asSlice())?;
    }
}

pub fn stripFeishuMentions(alloc: std.mem.Allocator, text: []const u8, mentions: []const FeishuMention): FeishuError!OwnedBytes {
    let out = OwnedBytes.init(alloc); errdefer out.deinit();
    let i: usize = 0;
    while (i < text.len) {
        let matched_len: usize = 0;
        let mi: usize = 0;
        while (mi < mentions.len) : (mi += 1) {
            const key = mentions[mi].key.asSlice();
            if (key.len > 0 && i + key.len <= text.len && std.mem.eql(u8, text[i .. i + key.len], key)) { matched_len = key.len; break; }
        }
        if (matched_len == 0 && i + 7 <= text.len && std.mem.eql(u8, text[i .. i + 7], "@_user_")) {
            let end_idx = i + 7;
            while (end_idx < text.len && text[end_idx] >= '0' && text[end_idx] <= '9') end_idx += 1;
            if (end_idx > i + 7) matched_len = end_idx - i;
        }
        if (matched_len > 0) {
            i += matched_len;
            while (i < text.len && (text[i] == ' ' || text[i] == '\t')) i += 1;
            continue;
        }
        appendByte(&out, text[i])?;
        i += 1;
    }
    const trimmed = std.mem.trim(u8, out.asSlice(), " \t\r\n");
    if (trimmed.len == out.length()) return out;
    let clean = ownStr(alloc, trimmed)?;
    out.deinit();
    return clean;
}

pub fn stripLeadingMentions(text: []const u8): []const u8 {
    let cur = std.mem.trim(u8, text, " \t\r\n");
    while (cur.len > 0 && cur[0] == '@') {
        let sp: usize = 1;
        while (sp < cur.len && cur[sp] != ' ' && cur[sp] != '\t' && cur[sp] != '\n' && cur[sp] != '\r') sp += 1;
        if (sp >= cur.len) return "";
        cur = std.mem.trim(u8, cur[sp..], " \t\r\n");
    }
    return cur;
}

pub fn detectBotMention(mentions: []const FeishuMention, bot_open_id: []const u8, bot_name: []const u8): bool {
    let i: usize = 0;
    while (i < mentions.len) : (i += 1) {
        const m = mentions[i];
        if (bot_open_id.len > 0 && std.mem.eql(u8, m.open_id.asSlice(), bot_open_id)) return true;
        if (bot_name.len > 0 && std.mem.eql(u8, m.name.asSlice(), bot_name)) return true;
        if (bot_open_id.len == 0 && bot_name.len == 0 && std.mem.eql(u8, m.key.asSlice(), "@_user_1")) return true;
    }
    return false;
}

fn parseMentionsArray(alloc: std.mem.Allocator, msg_obj: JsonValue, dst: *ManagedVec<FeishuMention>): FeishuError!void {
    const m_val = msg_obj.get("mentions") ?? return;
    const m_arr = m_val.asArray() ?? return;
    let i: usize = 0;
    while (i < m_arr.len) : (i += 1) {
        const m_obj = m_arr[i];
        if (!m_obj.isObject()) continue;
        let mk = ownStr(alloc, jsonGetStr(m_obj, "key"))?; errdefer mk.deinit();
        let mo = ownJsonPath2(alloc, m_obj, "id", "open_id")?; errdefer mo.deinit();
        let mu = ownJsonPath2(alloc, m_obj, "id", "user_id")?; errdefer mu.deinit();
        let mun = ownJsonPath2(alloc, m_obj, "id", "union_id")?; errdefer mun.deinit();
        let mn = ownStr(alloc, jsonGetStr(m_obj, "name"))?; errdefer mn.deinit();
        let mt = ownStr(alloc, jsonGetStr(m_obj, "tenant_key"))?; errdefer mt.deinit();
        dst.push(FeishuMention{ key: mk, open_id: mo, user_id: mu, union_id: mun, name: mn, tenant_key: mt }) catch return FeishuError.OutOfMemory;
    }
}

pub fn parseInboundMessageEvent(alloc: std.mem.Allocator, raw_json: []const u8, bot_open_id: []const u8, bot_name: []const u8): FeishuError!FeishuInboundMessage {
    let parse_arena = std.heap.ArenaAllocator.init(alloc);
    defer parse_arena.deinit();
    const root = JsonParser.parse(parse_arena.allocator(), raw_json) catch return FeishuError.InvalidJson;
    if (!root.isObject()) return FeishuError.InvalidPayload;

    let ev_type = ownJsonPath2(alloc, root, "header", "event_type")?;
    defer ev_type.deinit();
    if (ev_type.length() > 0 && !std.mem.eql(u8, ev_type.asSlice(), "im.message.receive_v1")) return FeishuError.UnsupportedEventType;

    const ev = root.get("event") ?? return FeishuError.InvalidPayload;
    if (!ev.isObject()) return FeishuError.InvalidPayload;
    const msg_obj = ev.get("message") ?? return FeishuError.InvalidPayload;
    if (!msg_obj.isObject()) return FeishuError.InvalidPayload;

    const message_id_str = jsonGetStr(msg_obj, "message_id");
    const chat_id_str = jsonGetStr(msg_obj, "chat_id");
    if (message_id_str.len == 0 || chat_id_str.len == 0) return FeishuError.InvalidPayload;

    const root_id_str = jsonGetStr(msg_obj, "root_id");
    const parent_id_str = jsonGetStr(msg_obj, "parent_id");
    const thread_id_str = jsonGetStr(msg_obj, "thread_id");
    const msg_type_str = jsonGetStr(msg_obj, "message_type");
    const content_raw = jsonGetStr(msg_obj, "content");
    const ctime_str = jsonGetStr(msg_obj, "create_time");
    const create_time_ms: i64 = if (ctime_str.len > 0) (parseDecimalI64(ctime_str) catch 0) else 0;

    let mentions = ManagedVec<FeishuMention>.init(alloc);
    errdefer { let mi: usize = 0; while (mi < mentions.length()) : (mi += 1) mentions.buf[mi].deinit(); mentions.deinit(); }
    parseMentionsArray(alloc, msg_obj, &mentions)?;

    let attachments = ManagedVec<FeishuAttachment>.init(alloc);
    errdefer { let ai: usize = 0; while (ai < attachments.length()) : (ai += 1) attachments.buf[ai].deinit(); attachments.deinit(); }
    let post_title = OwnedBytes.init(alloc); errdefer post_title.deinit();
    let extracted = OwnedBytes.init(alloc); errdefer extracted.deinit();
    let post_file_count: usize = 0;

    if (content_raw.len > 0) {
        const cval = JsonParser.parse(parse_arena.allocator(), content_raw) catch return FeishuError.InvalidJson;
        if (cval.isObject()) {
            if (tv := cval.get("text")) {
                appendStr(&extracted, tv.asString() ?? "")?;
            } else if (cv := cval.get("content")) {
                if (cv.isArray()) parsePostBody(alloc, cval, &post_title, &extracted, &attachments)?;
            } else if (zh := cval.get("zh_cn")) {
                if (zh.isObject()) parsePostBody(alloc, zh, &post_title, &extracted, &attachments)?;
            } else if (en := cval.get("en_us")) {
                if (en.isObject()) parsePostBody(alloc, en, &post_title, &extracted, &attachments)?;
            } else if (fv := cval.get("file_key")) {
                const fk = fv.asString() ?? "";
                let dur: i64 = 0;
                if (dv := cval.get("duration")) dur = (dv.asNumber() ?? 0.0) as i64;
                if (fk.len > 0) {
                    const kind: FeishuAttachmentKind = switch (FeishuMsgType.parse(msg_type_str)) { .Audio => .Audio, .Media => .Media, else => .File };
                    pushAttachment(alloc, &attachments, kind, fk, jsonGetStr(cval, "file_name"), dur)?;
                    appendStr(&extracted, "[file]")?;
                }
            } else if (iv := cval.get("image_key")) {
                const ik = iv.asString() ?? "";
                if (ik.len > 0) { pushAttachment(alloc, &attachments, .Image, ik, "", 0)?; appendStr(&extracted, "[image]")?; }
            }
            if (files_val := cval.get("files")) {
                if (files_arr := files_val.asArray()) {
                    let fi: usize = 0;
                    while (fi < files_arr.len) : (fi += 1) {
                        const att = files_arr[fi];
                        if (!att.isObject()) continue;
                        if (isf := att.get("is_folder")) if (isf.asBool() ?? false) continue;
                        const fk = jsonGetStr(att, "file_key");
                        if (fk.len == 0 || hasAttachmentFileKey(&attachments, fk)) continue;
                        pushAttachment(alloc, &attachments, .File, fk, jsonGetStr(att, "file_name"), 0)?;
                        post_file_count += 1;
                    }
                }
            }
        }
    }

    let final_text = ownStr(alloc, std.mem.trim(u8, extracted.asSlice(), " \t\r\n"))?; errdefer final_text.deinit();
    extracted.deinit();
    let clean_text = stripFeishuMentions(alloc, final_text.asSlice(), mentions.asSlice())?; errdefer clean_text.deinit();

    let event_id = ownJsonPath2(alloc, root, "header", "event_id")?; errdefer event_id.deinit();
    let app_id = ownJsonPath2(alloc, root, "header", "app_id")?; errdefer app_id.deinit();
    let tenant_key = ownJsonPath2(alloc, root, "header", "tenant_key")?; errdefer tenant_key.deinit();
    let message_id = ownStr(alloc, message_id_str)?; errdefer message_id.deinit();
    let chat_id = ownStr(alloc, chat_id_str)?; errdefer chat_id.deinit();
    let root_id = ownStr(alloc, root_id_str)?; errdefer root_id.deinit();
    let parent_id = ownStr(alloc, parent_id_str)?; errdefer parent_id.deinit();
    let thread_id = ownStr(alloc, thread_id_str)?; errdefer thread_id.deinit();
    let sender_open_id = ownJsonPath3(alloc, ev, "sender", "sender_id", "open_id")?; errdefer sender_open_id.deinit();
    let sender_user_id = ownJsonPath3(alloc, ev, "sender", "sender_id", "user_id")?; errdefer sender_user_id.deinit();
    let sender_union_id = ownJsonPath3(alloc, ev, "sender", "sender_id", "union_id")?; errdefer sender_union_id.deinit();
    let sender_type = ownJsonPath2(alloc, ev, "sender", "sender_type")?; errdefer sender_type.deinit();
    let raw_content_owned = ownStr(alloc, content_raw)?;

    return FeishuInboundMessage{
        event_id: event_id, app_id: app_id, tenant_key: tenant_key, create_time_ms: create_time_ms,
        message_id: message_id, chat_id: chat_id, chat_type: FeishuChatType.parse(jsonGetStr(msg_obj, "chat_type")),
        root_id: root_id, parent_id: parent_id, thread_id: thread_id,
        sender_open_id: sender_open_id, sender_user_id: sender_user_id, sender_union_id: sender_union_id, sender_type: sender_type,
        msg_type: FeishuMsgType.parse(msg_type_str), raw_content: raw_content_owned, post_title: post_title,
        text: final_text, clean_text: clean_text, mentions: mentions, attachments: attachments,
        post_file_count: post_file_count,
        is_bot_mentioned: detectBotMention(mentions.asSlice(), bot_open_id, bot_name),
        is_reply: (root_id_str.len > 0 || parent_id_str.len > 0 || thread_id_str.len > 0),
    };
}

// ============================================================================
// 9. Card Markdown Rewriter & UTF-8 Code-Fence-Aware Chunker
// ============================================================================

pub fn cardByteEscapedCost(b: u8): usize {
    if (b == '"' || b == '\\') return 4;
    if (b == '\b' || b == 0x0C || b == '\n' || b == '\r' || b == '\t') return 3;
    if (b < 0x20) return 7;
    return 1;
}
pub fn cardTextBodyBytes(text: []const u8): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) total += cardByteEscapedCost(text[i]);
    return total;
}

struct FenceInfo { marker_char: u8 = '`', marker_len: usize = 0, lang_start: usize = 0, lang_end: usize = 0 }

fn detectFenceLine(line: []const u8): FenceInfo? {
    let i: usize = 0;
    while (i < line.len && (line[i] == ' ' || line[i] == '\t')) i += 1;
    if (i + 3 > line.len) return null;
    const ch = line[i];
    if (ch != '`' && ch != '~') return null;
    let count: usize = 0;
    while (i + count < line.len && line[i + count] == ch) count += 1;
    if (count < 3) return null;
    let ls = i + count;
    while (ls < line.len && (line[ls] == ' ' || line[ls] == '\t')) ls += 1;
    let le = line.len;
    while (le > ls && (line[le - 1] == ' ' || line[le - 1] == '\t' || line[le - 1] == '\r')) le -= 1;
    return FenceInfo{ marker_char: ch, marker_len: count, lang_start: ls, lang_end: le };
}

fn isClosingFenceLine(line: []const u8, marker_char: u8, min_len: usize): bool {
    let i: usize = 0;
    while (i < line.len && (line[i] == ' ' || line[i] == '\t')) i += 1;
    let count: usize = 0;
    while (i + count < line.len && line[i + count] == marker_char) count += 1;
    if (count < min_len) return false;
    let j = i + count;
    while (j < line.len) : (j += 1) if (line[j] != ' ' && line[j] != '\t' && line[j] != '\r') return false;
    return true;
}

/// Rewrites `![alt](url "title")` outside code fences & inline code spans to `[alt](url)`.
pub fn rewriteFeishuCardMarkdown(alloc: std.mem.Allocator, text: []const u8): FeishuError!OwnedBytes {
    if (std.mem.indexOf(u8, text, "![") == null) return ownStr(alloc, text);
    let out = OwnedBytes.init(alloc); errdefer out.deinit();
    let in_fence = false;
    let fence_char: u8 = '`';
    let fence_len: usize = 0;

    let pos: usize = 0;
    while (pos < text.len) {
        const nl_rel = std.mem.indexOfScalar(u8, text[pos..], '\n');
        const line_end = if (nl_rel != null) pos + nl_rel.? else text.len;
        const has_nl = nl_rel != null;
        const line = text[pos..line_end];

        if (in_fence) {
            appendStr(&out, line)?;
            if (has_nl) appendByte(&out, '\n')?;
            if (isClosingFenceLine(line, fence_char, fence_len)) in_fence = false;
            pos = if (has_nl) line_end + 1 else text.len;
            continue;
        }
        if (fi := detectFenceLine(line)) {
            in_fence = true; fence_char = fi.marker_char; fence_len = fi.marker_len;
            appendStr(&out, line)?;
            if (has_nl) appendByte(&out, '\n')?;
            pos = if (has_nl) line_end + 1 else text.len;
            continue;
        }

        let i: usize = 0;
        while (i < line.len) {
            if (line[i] == '`') {
                let tick_len: usize = 0;
                while (i + tick_len < line.len && line[i + tick_len] == '`') tick_len += 1;
                let search = i + tick_len;
                let found_close: usize? = null;
                while (search < line.len) {
                    if (line[search] == '`') {
                        let c_len: usize = 0;
                        while (search + c_len < line.len && line[search + c_len] == '`') c_len += 1;
                        if (c_len == tick_len) { found_close = search + c_len; break; }
                        search += c_len;
                    } else { search += 1; }
                }
                const next_i = found_close ?? (i + tick_len);
                appendStr(&out, line[i..next_i])?;
                i = next_i;
                continue;
            }
            if (i + 1 < line.len && line[i] == '!' && line[i + 1] == '[') {
                if (close_br := std.mem.indexOfScalarPos(u8, line, i + 2, ']')) {
                    if (close_br + 1 < line.len && line[close_br + 1] == '(') {
                        if (close_par := std.mem.indexOfScalarPos(u8, line, close_br + 2, ')')) {
                            const inner = line[close_br + 2 .. close_par];
                            let target_end = inner.len;
                            let ti: usize = 0;
                            while (ti < inner.len) : (ti += 1) if (inner[ti] == ' ' || inner[ti] == '\t') { target_end = ti; break; }
                            appendByte(&out, '[')?; appendStr(&out, line[i + 2 .. close_br])?;
                            appendStr(&out, "](")?; appendStr(&out, inner[0..target_end])?; appendByte(&out, ')')?;
                            i = close_par + 1;
                            continue;
                        }
                    }
                }
            }
            appendByte(&out, line[i])?;
            i += 1;
        }
        if (has_nl) appendByte(&out, '\n')?;
        pos = if (has_nl) line_end + 1 else text.len;
    }
    return out;
}

fn clampUtf8Boundary(src: []const u8, start: usize, end_idx: usize): usize {
    if (end_idx >= src.len) return src.len;
    if (end_idx <= start) return start;
    let cur = end_idx;
    while (cur > start && (src[cur] & 0xC0) == 0x80) cur -= 1;
    if (cur == start) {
        const seq_len = std.unicode.utf8ByteSequenceLength(src[start]) catch 1;
        return @min(src.len, start + seq_len);
    }
    return cur;
}

pub struct FeishuChunkList {
    chunks: ManagedVec<OwnedBytes>,
    pub fn length(): usize { return _.chunks.length(); }
    pub fn get(idx: usize): ([]const u8)? { return if (idx < _.chunks.length()) _.chunks.buf[idx].asSlice() else null; }
    pub fn deinit(*_) { _.~init(); }
    ~init() {
        let i: usize = 0; while (i < _.chunks.length()) : (i += 1) _.chunks.buf[i].deinit();
        _.chunks.deinit();
    }
}

/// Intelligent UTF-8 & Markdown code-fence-aware chunker for Feishu messages and cards.
pub fn chunkFeishuMarkdown(alloc: std.mem.Allocator, text: []const u8, max_chunk_bytes: usize): FeishuError!FeishuChunkList {
    if (max_chunk_bytes < 32) return FeishuError.InvalidChunkLimit;
    let list = ManagedVec<OwnedBytes>.init(alloc);
    errdefer { let ci: usize = 0; while (ci < list.length()) : (ci += 1) list.buf[ci].deinit(); list.deinit(); }
    if (text.len == 0) return FeishuChunkList{ chunks: list };
    if (text.len <= max_chunk_bytes) {
        let single = ownStr(alloc, text)?;
        list.push(single) catch return FeishuError.OutOfMemory;
        return FeishuChunkList{ chunks: list };
    }

    let active_fence = false;
    let active_char: u8 = '`';
    let active_len: usize = 3;
    let active_lang = OwnedBytes.init(alloc);
    defer active_lang.deinit();

    let cursor: usize = 0;
    while (cursor < text.len) {
        let chunk = OwnedBytes.init(alloc); errdefer chunk.deinit();
        const close_reserve: usize = if (active_fence) (active_len + 2) else 10;

        if (active_fence) {
            let fi: usize = 0; while (fi < active_len) : (fi += 1) appendByte(&chunk, active_char)?;
            appendStr(&chunk, active_lang.asSlice())?;
            appendByte(&chunk, '\n')?;
        }

        const overhead = chunk.length();
        const body_budget: usize = if (max_chunk_bytes > overhead + close_reserve) (max_chunk_bytes - overhead - close_reserve) else @max(16 as usize, max_chunk_bytes - overhead);
        let split_end: usize = text.len;
        if (text.len - cursor > body_budget) {
            const hard_end = clampUtf8Boundary(text, cursor, cursor + body_budget);
            let chosen = hard_end;
            const min_good = cursor + (body_budget / 2);
            let found_split = false;

            let p_scan = hard_end;
            while (p_scan > min_good + 1) : (p_scan -= 1) {
                if (text[p_scan - 1] == '\n' && text[p_scan - 2] == '\n') { chosen = p_scan; found_split = true; break; }
            }
            if (!found_split) {
                let n_scan = hard_end;
                while (n_scan > cursor) : (n_scan -= 1) if (text[n_scan - 1] == '\n') { chosen = n_scan; found_split = true; break; }
            }
            if (!found_split) {
                let s_scan = hard_end;
                while (s_scan > min_good) : (s_scan -= 1) if (text[s_scan - 1] == ' ') { chosen = s_scan; found_split = true; break; }
            }
            split_end = clampUtf8Boundary(text, cursor, chosen);
            if (split_end <= cursor) {
                const seq = std.unicode.utf8ByteSequenceLength(text[cursor]) catch 1;
                split_end = @min(text.len, cursor + seq);
            }
        }

        const seg = text[cursor..split_end];
        appendStr(&chunk, seg)?;

        let seg_pos: usize = 0;
        while (seg_pos < seg.len) {
            const nl = std.mem.indexOfScalar(u8, seg[seg_pos..], '\n');
            const l_end = if (nl != null) seg_pos + nl.? else seg.len;
            const line = seg[seg_pos..l_end];
            if (active_fence) {
                if (isClosingFenceLine(line, active_char, active_len)) { active_fence = false; active_lang.clear(); }
            } else if (fi := detectFenceLine(line)) {
                active_fence = true; active_char = fi.marker_char; active_len = fi.marker_len;
                active_lang.clear();
                if (fi.lang_end > fi.lang_start) appendStr(&active_lang, line[fi.lang_start..fi.lang_end])?;
            }
            seg_pos = if (nl != null) l_end + 1 else seg.len;
        }

        cursor = split_end;
        if (active_fence && cursor < text.len) {
            if (chunk.length() > 0 && chunk.asSlice()[chunk.length() - 1] != '\n') appendByte(&chunk, '\n')?;
            let cf: usize = 0; while (cf < active_len) : (cf += 1) appendByte(&chunk, active_char)?;
        }
        list.push(chunk) catch return FeishuError.OutOfMemory;
    }
    return FeishuChunkList{ chunks: list };
}

pub fn clipCardText(alloc: std.mem.Allocator, text: []const u8, max_bytes: usize, is_streaming: bool): FeishuError!OwnedBytes {
    if (cardTextBodyBytes(text) <= max_bytes) return ownStr(alloc, text);
    const marker = if (is_streaming) CARD_CONTINUES_MARKER else CARD_TRUNCATION_MARKER;
    const marker_cost = cardTextBodyBytes(marker);
    const budget: usize = if (max_bytes > marker_cost) (max_bytes - marker_cost) else 0;

    let used: usize = 0;
    let end_idx: usize = 0;
    while (end_idx < text.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(text[end_idx]) catch 1;
        const cp_end = @min(text.len, end_idx + seq_len);
        let cp_cost: usize = 0;
        let b_idx = end_idx;
        while (b_idx < cp_end) : (b_idx += 1) cp_cost += cardByteEscapedCost(text[b_idx]);
        if (used + cp_cost > budget) break;
        used += cp_cost;
        end_idx = cp_end;
    }
    let out = OwnedBytes.init(alloc); errdefer out.deinit();
    appendStr(&out, text[0..end_idx])?; appendStr(&out, marker)?;
    return out;
}

// ============================================================================
// 10. FeishuOutboundBuilder (Custom Webhook & OpenAPI Messages / Reply / Patch)
// ============================================================================

pub static struct FeishuOutboundBuilder {
    fn appendWebhookAuthFields(out: *OwnedBytes, timestamp_secs: i64?, signer: FeishuWebhookSigner?): FeishuError!void {
        if (ts := timestamp_secs) {
            if (s := signer) {
                let sig_buf: [64]u8 = undefined;
                const sig = s.signToBuf(ts, sig_buf[0..])?;
                appendStr(out, "\"timestamp\":\"")?; appendIntDecimal(out, ts)?;
                appendStr(out, "\",\"sign\":")?; appendJsonEscapedStr(out, sig)?; appendByte(out, ',')?;
            }
        }
    }

    pub fn buildWebhookText(alloc: std.mem.Allocator, text: []const u8, timestamp_secs: i64?, signer: FeishuWebhookSigner?): FeishuError!OwnedBytes {
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendByte(&out, '{')?; appendWebhookAuthFields(&out, timestamp_secs, signer)?;
        appendStr(&out, "\"msg_type\":\"text\",\"content\":{\"text\":")?;
        appendJsonEscapedStr(&out, text)?; appendStr(&out, "}}")?;
        return out;
    }

    pub fn buildWebhookPost(alloc: std.mem.Allocator, title: []const u8, lines: []const []const u8, lang: []const u8, timestamp_secs: i64?, signer: FeishuWebhookSigner?): FeishuError!OwnedBytes {
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendByte(&out, '{')?; appendWebhookAuthFields(&out, timestamp_secs, signer)?;
        appendStr(&out, "\"msg_type\":\"post\",\"content\":{\"post\":{")?;
        appendJsonEscapedStr(&out, if (lang.len > 0) lang else "zh_cn")?;
        appendStr(&out, ":{\"title\":")?; appendJsonEscapedStr(&out, title)?;
        appendStr(&out, ",\"content\":[")?;
        let i: usize = 0;
        while (i < lines.len) : (i += 1) {
            if (i > 0) appendByte(&out, ',')?;
            appendStr(&out, "[{\"tag\":\"text\",\"text\":")?; appendJsonEscapedStr(&out, lines[i])?; appendStr(&out, "}]")?;
        }
        appendStr(&out, "]}}}}")?;
        return out;
    }

    pub fn buildWebhookInteractive(alloc: std.mem.Allocator, card_json: []const u8, timestamp_secs: i64?, signer: FeishuWebhookSigner?): FeishuError!OwnedBytes {
        if (card_json.len == 0) return FeishuError.EmptyMessage;
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendByte(&out, '{')?; appendWebhookAuthFields(&out, timestamp_secs, signer)?;
        appendStr(&out, "\"msg_type\":\"interactive\",\"card\":")?; appendStr(&out, card_json)?; appendByte(&out, '}')?;
        return out;
    }

    pub fn buildCreateMessageRequest(alloc: std.mem.Allocator, receive_id: []const u8, msg_type: FeishuMsgType, content_json: []const u8, uuid: []const u8): FeishuError!OwnedBytes {
        if (receive_id.len == 0) return FeishuError.InvalidReceiveId;
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "{\"receive_id\":")?; appendJsonEscapedStr(&out, receive_id)?;
        appendStr(&out, ",\"msg_type\":")?; appendJsonEscapedStr(&out, msg_type.asStr())?;
        appendStr(&out, ",\"content\":")?; appendJsonEscapedStr(&out, content_json)?;
        if (uuid.len > 0) { appendStr(&out, ",\"uuid\":")?; appendJsonEscapedStr(&out, uuid)?; }
        appendByte(&out, '}')?;
        return out;
    }

    pub fn buildCreateTextMessage(alloc: std.mem.Allocator, receive_id: []const u8, text: []const u8, uuid: []const u8): FeishuError!OwnedBytes {
        let inner = OwnedBytes.init(alloc); defer inner.deinit();
        appendStr(&inner, "{\"text\":")?; appendJsonEscapedStr(&inner, text)?; appendByte(&inner, '}')?;
        return FeishuOutboundBuilder.buildCreateMessageRequest(alloc, receive_id, .Text, inner.asSlice(), uuid);
    }

    pub fn buildCreateCardMessage(alloc: std.mem.Allocator, receive_id: []const u8, card_json: []const u8, uuid: []const u8): FeishuError!OwnedBytes {
        return FeishuOutboundBuilder.buildCreateMessageRequest(alloc, receive_id, .Interactive, card_json, uuid);
    }

    pub fn buildReplyMessageRequest(alloc: std.mem.Allocator, msg_type: FeishuMsgType, content_json: []const u8, reply_in_thread: bool, uuid: []const u8): FeishuError!OwnedBytes {
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "{\"msg_type\":")?; appendJsonEscapedStr(&out, msg_type.asStr())?;
        appendStr(&out, ",\"content\":")?; appendJsonEscapedStr(&out, content_json)?;
        if (reply_in_thread) appendStr(&out, ",\"reply_in_thread\":true")?;
        if (uuid.len > 0) { appendStr(&out, ",\"uuid\":")?; appendJsonEscapedStr(&out, uuid)?; }
        appendByte(&out, '}')?;
        return out;
    }

    pub fn buildReplyCardMessage(alloc: std.mem.Allocator, card_json: []const u8, reply_in_thread: bool, uuid: []const u8): FeishuError!OwnedBytes {
        return FeishuOutboundBuilder.buildReplyMessageRequest(alloc, .Interactive, card_json, reply_in_thread, uuid);
    }

    pub fn buildPatchCardMessage(alloc: std.mem.Allocator, card_json: []const u8): FeishuError!OwnedBytes {
        if (card_json.len == 0) return FeishuError.EmptyMessage;
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "{\"content\":")?; appendJsonEscapedStr(&out, card_json)?; appendByte(&out, '}')?;
        return out;
    }

    pub fn buildReactionRequest(alloc: std.mem.Allocator, emoji_type: []const u8): FeishuError!OwnedBytes {
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "{\"reaction_type\":{\"emoji_type\":")?;
        appendJsonEscapedStr(&out, if (emoji_type.len > 0) emoji_type else "THUMBSUP")?;
        appendStr(&out, "}}")?;
        return out;
    }

    pub fn buildSimpleMarkdownCard(alloc: std.mem.Allocator, markdown: []const u8): FeishuError!OwnedBytes {
        let safe_md = rewriteFeishuCardMarkdown(alloc, markdown)?; defer safe_md.deinit();
        let out = OwnedBytes.init(alloc); errdefer out.deinit();
        appendStr(&out, "{\"schema\":\"2.0\",\"config\":{\"wide_screen_mode\":true,\"update_multi\":true},\"body\":{\"elements\":[{\"tag\":\"markdown\",\"content\":")?;
        appendJsonEscapedStr(&out, safe_md.asSlice())?;
        appendStr(&out, "}]}}")?;
        return out;
    }

    pub fn buildChunkedMarkdownCards(alloc: std.mem.Allocator, markdown: []const u8, max_chunk_bytes: usize): FeishuError!FeishuChunkList {
        let chunks = chunkFeishuMarkdown(alloc, markdown, max_chunk_bytes)?; defer chunks.deinit();
        let cards = ManagedVec<OwnedBytes>.init(alloc);
        errdefer { let ci: usize = 0; while (ci < cards.length()) : (ci += 1) cards.buf[ci].deinit(); cards.deinit(); }
        let i: usize = 0;
        while (i < chunks.length()) : (i += 1) {
            let card_json = FeishuOutboundBuilder.buildSimpleMarkdownCard(alloc, chunks.get(i) ?? "")?;
            cards.push(card_json) catch { card_json.deinit(); return FeishuError.OutOfMemory; };
        }
        return FeishuChunkList{ chunks: cards };
    }
}
