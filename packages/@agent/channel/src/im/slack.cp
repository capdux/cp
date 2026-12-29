// Origin: Absorbed from DeerFlow 2.0 slack.py (MIT, bytedance/deer-flow)
// Pure-CP Zero-FFI Strict-RAII Slack Events API & Block Kit Adapter (`@agent/channel/im/slack`)
// Covers: SlackConfig (+ files.slack.com host guard), SlackSignatureVerifier (v0= HMAC-SHA256
// constant-time + ±300s replay protection), SlackEventParser (url_verification, message,
// app_mention, reaction_added, file_share, bot self-loop guard, block_actions),
// SlackBlockKitBuilder (header/section/fields/divider/context/actions+confirm + postMessage/
// update/webhook/reactions), mrkdwn escaper & UTF-8 code-fence-aware chunking.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { JSON, JsonValue } from "cap:json";

// --- Constants & Error Set ---

pub const SLACK_MAX_CHUNK_BYTES: usize = 40_000;
pub const SLACK_SECTION_TEXT_MAX_BYTES: usize = 3_000;
pub const SLACK_HEADER_TEXT_MAX_BYTES: usize = 150;
pub const SLACK_MAX_BLOCKS_PER_MESSAGE: usize = 50;
pub const SLACK_REPLAY_WINDOW_SECONDS: i64 = 300;
pub const SLACK_MAX_INBOUND_FILE_BYTES: u64 = 50 * 1024 * 1024;
pub const SLACK_SIGNATURE_VERSION: []const u8 = "v0";
pub const SLACK_SIGNATURE_HEADER: []const u8 = "X-Slack-Signature";
pub const SLACK_TIMESTAMP_HEADER: []const u8 = "X-Slack-Request-Timestamp";

pub err SlackError {
    OutOfMemory,
    InvalidJson,
    InvalidConfig,
    InvalidTimestamp,
    TimestampExpired,
    InvalidSignature,
    UnsupportedPayload,
    BotSelfLoop,
    IgnoredSubtype,
    InvalidChunkLimit,
    TooManyBlocks,
    EmptyText,
}

// --- Enums ---

pub enum SlackPayloadKind {
    Unknown,
    UrlVerification,
    EventCallback,
    BlockActions,
    ViewSubmission,

    pub static fn fromString(s: []const u8): SlackPayloadKind {
        if (std.mem.eql(u8, s, "url_verification")) return .UrlVerification;
        if (std.mem.eql(u8, s, "event_callback")) return .EventCallback;
        if (std.mem.eql(u8, s, "block_actions")) return .BlockActions;
        if (std.mem.eql(u8, s, "view_submission")) return .ViewSubmission;
        return .Unknown;
    }

    pub fn apiName(): []const u8 {
        return switch (_) {
            .Unknown => "unknown",
            .UrlVerification => "url_verification",
            .EventCallback => "event_callback",
            .BlockActions => "block_actions",
            .ViewSubmission => "view_submission",
        };
    }
}

pub enum SlackEventKind {
    Unknown,
    Message,
    AppMention,
    ReactionAdded,

    pub static fn fromString(s: []const u8): SlackEventKind {
        if (std.mem.eql(u8, s, "message")) return .Message;
        if (std.mem.eql(u8, s, "app_mention")) return .AppMention;
        if (std.mem.eql(u8, s, "reaction_added")) return .ReactionAdded;
        return .Unknown;
    }

    pub fn apiName(): []const u8 {
        return switch (_) {
            .Unknown => "unknown",
            .Message => "message",
            .AppMention => "app_mention",
            .ReactionAdded => "reaction_added",
        };
    }
}

pub enum SlackButtonStyle {
    Default,
    Primary,
    Danger,

    pub fn apiName(): []const u8 {
        return switch (_) {
            .Default => "",
            .Primary => "primary",
            .Danger => "danger",
        };
    }
}

// --- Internal JSON & String Helpers ---

fn slAppend(out: *OwnedBytes, s: []const u8): void ! SlackError {
    out.appendSlice(s) catch return SlackError.OutOfMemory;
}

fn slAppendByte(out: *OwnedBytes, b: u8): void ! SlackError {
    out.appendByte(b) catch return SlackError.OutOfMemory;
}

fn slMakeOwned(alloc: std.mem.Allocator, s: []const u8): OwnedBytes ! SlackError {
    return OwnedBytes.fromSlice(alloc, s) catch return SlackError.OutOfMemory;
}

fn slAppendJsonString(out: *OwnedBytes, s: []const u8): void ! SlackError {
    slAppendByte(out, '"')?;
    const hex_digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => slAppend(out, "\\\"")?,
            '\\' => slAppend(out, "\\\\")?,
            0x08 => slAppend(out, "\\b")?,
            0x0C => slAppend(out, "\\f")?,
            '\n' => slAppend(out, "\\n")?,
            '\r' => slAppend(out, "\\r")?,
            '\t' => slAppend(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let seq: [6]u8 = ['\\', 'u', '0', '0', hex_digits[(c >> 4) & 0xF], hex_digits[c & 0xF]];
                    slAppend(out, seq[0..6])?;
                } else {
                    slAppendByte(out, c)?;
                }
            },
        }
    }
    slAppendByte(out, '"')?;
}

fn slJsonGetStr(obj: JsonValue, key: []const u8): []const u8 {
    if (v := obj.get(key)) {
        if (s := v.asString()) return s;
    }
    return "";
}

fn slJsonGetU64(obj: JsonValue, key: []const u8): u64? {
    if (v := obj.get(key)) {
        if (n := v.asNumber()) {
            if (std.math.isFinite(n) && n >= 0.0) return @intFromFloat(n);
        }
        if (s := v.asString()) return std.fmt.parseInt(u64, s, 10) catch return null;
    }
    return null;
}

fn slConstantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { diff |= a[i] ^ b[i]; }
    return diff == 0;
}

fn slBytesToLowerHex32(digest: [32]u8): [64]u8 {
    const hex_digits = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        out[i * 2] = hex_digits[(digest[i] >> 4) & 0xF];
        out[i * 2 + 1] = hex_digits[digest[i] & 0xF];
    }
    return out;
}

// --- 1. SlackConfig ---

pub struct SlackConfig {
    pub bot_token: []const u8 = "",
    pub app_token: []const u8 = "",
    pub signing_secret: []const u8 = "",
    pub webhook_url: []const u8 = "",
    pub bot_user_id: []const u8 = "",
    pub allowed_user_ids: []const []const u8 = &.{},
    pub max_chunk_bytes: usize = SLACK_MAX_CHUNK_BYTES,
    pub replay_window_seconds: i64 = SLACK_REPLAY_WINDOW_SECONDS,

    pub fn validate(): void ! SlackError {
        if (_.bot_token.len == 0 && _.webhook_url.len == 0) return SlackError.InvalidConfig;
        if (_.max_chunk_bytes < 16 || _.max_chunk_bytes > SLACK_MAX_CHUNK_BYTES) return SlackError.InvalidChunkLimit;
        if (_.replay_window_seconds < 0) return SlackError.InvalidConfig;
    }

    pub fn isUserAllowed(user_id: []const u8): bool {
        if (_.allowed_user_ids.len == 0) return true;
        if (user_id.len == 0) return false;
        let i: usize = 0;
        while (i < _.allowed_user_ids.len) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_user_ids[i], user_id)) return true;
        }
        return false;
    }

    /// Gates Bearer token downloads strictly to `https://[*.]files.slack.com` (DeerFlow `_is_allowed_private_file_url`).
    pub static fn isAllowedPrivateFileUrl(url: []const u8): bool {
        const prefix = "https://";
        if (url.len <= prefix.len || !std.ascii.eqlIgnoreCase(url[0..prefix.len], prefix)) return false;

        const rest = url[prefix.len..];
        let host_end: usize = 0;
        while (host_end < rest.len) : (host_end += 1) {
            const c = rest[host_end];
            if (c == '/' || c == '?' || c == '#' || c == ':') break;
            if (c == '@') return false;
        }
        const host = rest[0..host_end];
        if (host.len == 0) return false;

        const suffix = "files.slack.com";
        if (std.ascii.eqlIgnoreCase(host, suffix)) return true;
        if (host.len > suffix.len + 1) {
            const dot_pos = host.len - suffix.len - 1;
            if (host[dot_pos] == '.' && std.ascii.eqlIgnoreCase(host[dot_pos + 1 ..], suffix)) return true;
        }
        return false;
    }
}

// --- 2. SlackSignatureVerifier (v0= HMAC-SHA256 + ±300s Replay Protection) ---

pub struct SlackSignatureVerifier {
    signing_secret: []const u8 = "",
    pub replay_window_seconds: i64 = SLACK_REPLAY_WINDOW_SECONDS,

    pub static fn init(signing_secret: []const u8): SlackSignatureVerifier {
        return SlackSignatureVerifier{ signing_secret: signing_secret };
    }

    pub static fn initWithWindow(signing_secret: []const u8, replay_window_seconds: i64): SlackSignatureVerifier {
        return SlackSignatureVerifier{ signing_secret: signing_secret, replay_window_seconds: replay_window_seconds };
    }

    /// Computes exact Slack signature `v0=<hex(hmac_sha256(secret, "v0:{ts}:{body}"))>`.
    pub static fn computeSignature(
        alloc: std.mem.Allocator,
        signing_secret: []const u8,
        timestamp_str: []const u8,
        raw_body: []const u8,
    ): OwnedBytes ! SlackError {
        if (signing_secret.len == 0) return SlackError.InvalidConfig;
        let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(signing_secret);
        mac.update("v0:");
        mac.update(timestamp_str);
        mac.update(":");
        mac.update(raw_body);
        let digest: [32]u8 = undefined;
        defer std.crypto.secureZero(u8, digest[0..]);
        mac.final(&digest);

        let hex_buf = slBytesToLowerHex32(digest);
        defer std.crypto.secureZero(u8, hex_buf[0..]);

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        slAppend(&out, "v0=")?;
        slAppend(&out, hex_buf[0..64])?;
        return out;
    }

    /// Verifies `X-Slack-Request-Timestamp` (`±replay_window_seconds`) and constant-time `X-Slack-Signature`.
    pub fn verify(
        timestamp_str: []const u8,
        raw_body: []const u8,
        signature_header: []const u8,
        now_epoch_sec: i64,
    ): void ! SlackError {
        if (_.signing_secret.len == 0) return SlackError.InvalidConfig;
        if (timestamp_str.len == 0) return SlackError.InvalidTimestamp;
        const ts = std.fmt.parseInt(i64, timestamp_str, 10) catch return SlackError.InvalidTimestamp;
        if (ts < 0) return SlackError.InvalidTimestamp;

        const delta = if (now_epoch_sec >= ts) (now_epoch_sec - ts) else (ts - now_epoch_sec);
        if (delta > _.replay_window_seconds) return SlackError.TimestampExpired;

        if (signature_header.len != 67 || !std.mem.eql(u8, signature_header[0..3], "v0=")) {
            return SlackError.InvalidSignature;
        }

        let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(_.signing_secret);
        mac.update("v0:");
        mac.update(timestamp_str);
        mac.update(":");
        mac.update(raw_body);
        let digest: [32]u8 = undefined;
        defer std.crypto.secureZero(u8, digest[0..]);
        mac.final(&digest);

        let expected: [67]u8 = undefined;
        defer std.crypto.secureZero(u8, expected[0..]);
        expected[0] = 'v';
        expected[1] = '0';
        expected[2] = '=';
        const hex_part = slBytesToLowerHex32(digest);
        @memcpy(expected[3..67], hex_part[0..64]);

        let norm_hdr: [67]u8 = undefined;
        defer std.crypto.secureZero(u8, norm_hdr[0..]);
        let i: usize = 0;
        while (i < 67) : (i += 1) { norm_hdr[i] = std.ascii.toLower(signature_header[i]); }

        if (!slConstantTimeEql(expected[0..67], norm_hdr[0..67])) return SlackError.InvalidSignature;
    }

    pub fn isValid(timestamp_str: []const u8, raw_body: []const u8, signature_header: []const u8, now_epoch_sec: i64): bool {
        _.verify(timestamp_str, raw_body, signature_header, now_epoch_sec) catch return false;
        return true;
    }
}

// --- 3. Parsed Event Models & SlackEventParser ---

pub struct SlackFileAttachment {
    pub id: OwnedBytes,
    pub name: OwnedBytes,
    pub mimetype: OwnedBytes,
    pub filetype: OwnedBytes,
    pub url_private_download: OwnedBytes,
    pub size: u64 = 0,
    pub is_image: bool = false,

    pub static fn init(alloc: std.mem.Allocator): SlackFileAttachment {
        return SlackFileAttachment{
            id: OwnedBytes.init(alloc), name: OwnedBytes.init(alloc), mimetype: OwnedBytes.init(alloc),
            filetype: OwnedBytes.init(alloc), url_private_download: OwnedBytes.init(alloc),
        };
    }

    pub fn isWithinDownloadLimit(): bool { return _.size <= SLACK_MAX_INBOUND_FILE_BYTES; }
    pub fn deinit(*_) {
        _.id.deinit(); _.name.deinit(); _.mimetype.deinit(); _.filetype.deinit(); _.url_private_download.deinit();
    }
    ~init() { _.deinit(); }
}

pub struct SlackActionItem {
    pub action_id: OwnedBytes,
    pub block_id: OwnedBytes,
    pub action_type: OwnedBytes,
    pub value: OwnedBytes,
    pub text: OwnedBytes,
    pub selected_option: OwnedBytes,
    pub action_ts: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): SlackActionItem {
        return SlackActionItem{
            action_id: OwnedBytes.init(alloc), block_id: OwnedBytes.init(alloc), action_type: OwnedBytes.init(alloc),
            value: OwnedBytes.init(alloc), text: OwnedBytes.init(alloc), selected_option: OwnedBytes.init(alloc),
            action_ts: OwnedBytes.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.action_id.deinit(); _.block_id.deinit(); _.action_type.deinit(); _.value.deinit();
        _.text.deinit(); _.selected_option.deinit(); _.action_ts.deinit();
    }
    ~init() { _.deinit(); }
}

pub struct SlackEvent {
    pub payload_kind: SlackPayloadKind = .Unknown,
    pub event_kind: SlackEventKind = .Unknown,
    pub challenge: OwnedBytes,
    pub team_id: OwnedBytes,
    pub event_id: OwnedBytes,
    pub api_app_id: OwnedBytes,
    pub channel_id: OwnedBytes,
    pub channel_type: OwnedBytes,
    pub user_id: OwnedBytes,
    pub bot_id: OwnedBytes,
    pub subtype: OwnedBytes,
    pub text: OwnedBytes,
    pub clean_text: OwnedBytes,
    pub ts: OwnedBytes,
    pub thread_ts: OwnedBytes,
    pub effective_thread_ts: OwnedBytes,
    pub reaction: OwnedBytes,
    pub item_channel: OwnedBytes,
    pub item_ts: OwnedBytes,
    pub trigger_id: OwnedBytes,
    pub response_url: OwnedBytes,
    pub is_bot_message: bool = false,
    pub is_accepted_subtype: bool = true,
    pub files: ManagedVec<SlackFileAttachment>,
    pub actions: ManagedVec<SlackActionItem>,

    pub static fn init(alloc: std.mem.Allocator): SlackEvent {
        return SlackEvent{
            challenge: OwnedBytes.init(alloc), team_id: OwnedBytes.init(alloc), event_id: OwnedBytes.init(alloc),
            api_app_id: OwnedBytes.init(alloc), channel_id: OwnedBytes.init(alloc), channel_type: OwnedBytes.init(alloc),
            user_id: OwnedBytes.init(alloc), bot_id: OwnedBytes.init(alloc), subtype: OwnedBytes.init(alloc),
            text: OwnedBytes.init(alloc), clean_text: OwnedBytes.init(alloc), ts: OwnedBytes.init(alloc),
            thread_ts: OwnedBytes.init(alloc), effective_thread_ts: OwnedBytes.init(alloc),
            reaction: OwnedBytes.init(alloc), item_channel: OwnedBytes.init(alloc), item_ts: OwnedBytes.init(alloc),
            trigger_id: OwnedBytes.init(alloc), response_url: OwnedBytes.init(alloc),
            files: ManagedVec<SlackFileAttachment>.init(alloc), actions: ManagedVec<SlackActionItem>.init(alloc),
        };
    }

    pub fn shouldIgnore(): bool { return _.is_bot_message || !_.is_accepted_subtype; }

    pub fn deinit(*_) {
        _.challenge.deinit(); _.team_id.deinit(); _.event_id.deinit(); _.api_app_id.deinit();
        _.channel_id.deinit(); _.channel_type.deinit(); _.user_id.deinit(); _.bot_id.deinit();
        _.subtype.deinit(); _.text.deinit(); _.clean_text.deinit(); _.ts.deinit();
        _.thread_ts.deinit(); _.effective_thread_ts.deinit(); _.reaction.deinit();
        _.item_channel.deinit(); _.item_ts.deinit(); _.trigger_id.deinit(); _.response_url.deinit();
        let i: usize = 0;
        while (i < _.files.len) : (i += 1) { _.files.buf[i].deinit(); }
        _.files.deinit();
        let j: usize = 0;
        while (j < _.actions.len) : (j += 1) { _.actions.buf[j].deinit(); }
        _.actions.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct SlackEventParser {
    /// Strips a leading `<@BOT_ID>` or `<@BOT_ID|label>` mention (DeerFlow `_strip_leading_slack_bot_mention`).
    pub static fn stripLeadingBotMention(text: []const u8, bot_user_id: []const u8): []const u8 {
        const clean_bot = std.mem.trimStart(u8, bot_user_id, "@");
        if (clean_bot.len == 0 || text.len < 4 || text[0] != '<' || text[1] != '@') return text;
        const close_idx = std.mem.indexOfScalar(u8, text, '>') ?? return text;
        if (close_idx <= 2) return text;

        let inner = text[2..close_idx];
        if (pipe_idx := std.mem.indexOfScalar(u8, inner, '|')) inner = inner[0..pipe_idx];
        inner = std.mem.trimStart(u8, inner, "!");
        if (!std.mem.eql(u8, inner, clean_bot)) return text;
        return std.mem.trimStart(u8, text[close_idx + 1 ..], " \t\r\n");
    }

    /// Decodes Slack's three inbound entities (`&lt;` -> `<`, `&gt;` -> `>`, `&amp;` -> `&`).
    pub static fn unescapeSlackText(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! SlackError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < text.len) {
            if (text[i] == '&') {
                if (i + 4 <= text.len && std.mem.eql(u8, text[i .. i + 4], "&lt;")) { slAppendByte(&out, '<')?; i += 4; continue; }
                if (i + 4 <= text.len && std.mem.eql(u8, text[i .. i + 4], "&gt;")) { slAppendByte(&out, '>')?; i += 4; continue; }
                if (i + 5 <= text.len && std.mem.eql(u8, text[i .. i + 5], "&amp;")) { slAppendByte(&out, '&')?; i += 5; continue; }
            }
            slAppendByte(&out, text[i])?;
            i += 1;
        }
        return out;
    }

    pub static fn parse(alloc: std.mem.Allocator, raw_json: []const u8): SlackEvent ! SlackError {
        return SlackEventParser.parseWithBotUserId(alloc, raw_json, "");
    }

    pub static fn parseWithBotUserId(alloc: std.mem.Allocator, raw_json: []const u8, bot_user_id: []const u8): SlackEvent ! SlackError {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();

        const root = JSON.parse(parse_arena.allocator(), raw_json) catch return SlackError.InvalidJson;
        if (!root.isObject()) return SlackError.InvalidJson;

        let ev = SlackEvent.init(alloc);
        errdefer ev.deinit();

        ev.payload_kind = SlackPayloadKind.fromString(slJsonGetStr(root, "type"));
        slAppend(&ev.team_id, slJsonGetStr(root, "team_id"))?;
        slAppend(&ev.event_id, slJsonGetStr(root, "event_id"))?;
        slAppend(&ev.api_app_id, slJsonGetStr(root, "api_app_id"))?;

        switch (ev.payload_kind) {
            .UrlVerification => {
                slAppend(&ev.challenge, slJsonGetStr(root, "challenge"))?;
                return ev;
            },
            .EventCallback => {
                const event_val = root.get("event") ?? return SlackError.UnsupportedPayload;
                if (!event_val.isObject()) return SlackError.InvalidJson;

                ev.event_kind = SlackEventKind.fromString(slJsonGetStr(event_val, "type"));
                if (ev.team_id.len == 0) {
                    const t2 = slJsonGetStr(root, "team");
                    slAppend(&ev.team_id, if (t2.len > 0) t2 else slJsonGetStr(event_val, "team"))?;
                }

                slAppend(&ev.channel_id, slJsonGetStr(event_val, "channel"))?;
                slAppend(&ev.channel_type, slJsonGetStr(event_val, "channel_type"))?;
                slAppend(&ev.user_id, slJsonGetStr(event_val, "user"))?;
                slAppend(&ev.bot_id, slJsonGetStr(event_val, "bot_id"))?;
                slAppend(&ev.subtype, slJsonGetStr(event_val, "subtype"))?;

                const raw_text = std.mem.trim(u8, slJsonGetStr(event_val, "text"), " \t\r\n");
                slAppend(&ev.text, raw_text)?;
                const stripped = if (ev.event_kind == .AppMention) SlackEventParser.stripLeadingBotMention(raw_text, bot_user_id) else raw_text;
                let unesc = SlackEventParser.unescapeSlackText(alloc, stripped)?;
                defer unesc.deinit();
                slAppend(&ev.clean_text, unesc.asSlice())?;

                const msg_ts = slJsonGetStr(event_val, "ts");
                const thr_ts = slJsonGetStr(event_val, "thread_ts");
                slAppend(&ev.ts, msg_ts)?;
                slAppend(&ev.thread_ts, thr_ts)?;
                slAppend(&ev.effective_thread_ts, if (thr_ts.len > 0) thr_ts else msg_ts)?;

                const clean_bot = std.mem.trimStart(u8, bot_user_id, "@");
                const same_as_bot = clean_bot.len > 0 && std.mem.eql(u8, ev.user_id.asSlice(), clean_bot);
                if (ev.bot_id.len > 0 || same_as_bot || std.mem.eql(u8, ev.subtype.asSlice(), "bot_message")) {
                    ev.is_bot_message = true;
                }
                if (ev.subtype.len > 0 && !std.mem.eql(u8, ev.subtype.asSlice(), "file_share")) {
                    ev.is_accepted_subtype = false;
                }

                if (ev.event_kind == .ReactionAdded) {
                    slAppend(&ev.reaction, slJsonGetStr(event_val, "reaction"))?;
                    if (item_val := event_val.get("item")) {
                        if (item_val.isObject()) {
                            slAppend(&ev.item_channel, slJsonGetStr(item_val, "channel"))?;
                            slAppend(&ev.item_ts, slJsonGetStr(item_val, "ts"))?;
                            if (ev.channel_id.len == 0) slAppend(&ev.channel_id, ev.item_channel.asSlice())?;
                        }
                    }
                }

                if (files_val := event_val.get("files")) {
                    if (arr := files_val.asArray()) {
                        let i: usize = 0;
                        while (i < arr.len) : (i += 1) {
                            if (!arr[i].isObject()) continue;
                            const dl_raw = slJsonGetStr(arr[i], "url_private_download");
                            const dl = if (dl_raw.len > 0) dl_raw else slJsonGetStr(arr[i], "url_private");
                            if (dl.len == 0) continue;
                            let att = SlackFileAttachment.init(alloc);
                            errdefer att.deinit();
                            slAppend(&att.id, slJsonGetStr(arr[i], "id"))?;
                            const fname = slJsonGetStr(arr[i], "name");
                            slAppend(&att.name, if (fname.len > 0) fname else slJsonGetStr(arr[i], "title"))?;
                            const mime = slJsonGetStr(arr[i], "mimetype");
                            slAppend(&att.mimetype, if (mime.len > 0) mime else "application/octet-stream")?;
                            slAppend(&att.filetype, slJsonGetStr(arr[i], "filetype"))?;
                            slAppend(&att.url_private_download, dl)?;
                            att.size = slJsonGetU64(arr[i], "size") ?? 0;
                            att.is_image = std.mem.startsWith(u8, att.mimetype.asSlice(), "image/");
                            ev.files.push(move att) catch return SlackError.OutOfMemory;
                        }
                    }
                }
                return ev;
            },
            .BlockActions => {
                slAppend(&ev.trigger_id, slJsonGetStr(root, "trigger_id"))?;
                slAppend(&ev.response_url, slJsonGetStr(root, "response_url"))?;
                if (team_obj := root.get("team")) {
                    if (team_obj.isObject() && ev.team_id.len == 0) slAppend(&ev.team_id, slJsonGetStr(team_obj, "id"))?;
                }
                if (user_obj := root.get("user")) {
                    if (user_obj.isObject()) slAppend(&ev.user_id, slJsonGetStr(user_obj, "id"))?;
                }
                if (ch_obj := root.get("channel")) {
                    if (ch_obj.isObject()) slAppend(&ev.channel_id, slJsonGetStr(ch_obj, "id"))?;
                }
                if (msg_obj := root.get("message")) {
                    if (msg_obj.isObject()) {
                        const mts = slJsonGetStr(msg_obj, "ts");
                        const mthr = slJsonGetStr(msg_obj, "thread_ts");
                        slAppend(&ev.ts, mts)?;
                        slAppend(&ev.thread_ts, mthr)?;
                        slAppend(&ev.effective_thread_ts, if (mthr.len > 0) mthr else mts)?;
                    }
                }
                if (acts_val := root.get("actions")) {
                    if (arr := acts_val.asArray()) {
                        let i: usize = 0;
                        while (i < arr.len) : (i += 1) {
                            if (!arr[i].isObject()) continue;
                            let act = SlackActionItem.init(alloc);
                            errdefer act.deinit();
                            slAppend(&act.action_id, slJsonGetStr(arr[i], "action_id"))?;
                            slAppend(&act.block_id, slJsonGetStr(arr[i], "block_id"))?;
                            slAppend(&act.action_type, slJsonGetStr(arr[i], "type"))?;
                            slAppend(&act.value, slJsonGetStr(arr[i], "value"))?;
                            slAppend(&act.action_ts, slJsonGetStr(arr[i], "action_ts"))?;
                            if (txt_obj := arr[i].get("text")) {
                                if (txt_obj.isObject()) slAppend(&act.text, slJsonGetStr(txt_obj, "text"))?;
                            }
                            if (sel_obj := arr[i].get("selected_option")) {
                                if (sel_obj.isObject()) slAppend(&act.selected_option, slJsonGetStr(sel_obj, "value"))?;
                            }
                            ev.actions.push(move act) catch return SlackError.OutOfMemory;
                        }
                    }
                }
                return ev;
            },
            else => return ev,
        }
    }

    pub static fn parseFiltered(alloc: std.mem.Allocator, raw_json: []const u8, bot_user_id: []const u8): SlackEvent ! SlackError {
        let ev = SlackEventParser.parseWithBotUserId(alloc, raw_json, bot_user_id)?;
        errdefer ev.deinit();
        if (ev.is_bot_message) return SlackError.BotSelfLoop;
        if (!ev.is_accepted_subtype) return SlackError.IgnoredSubtype;
        return ev;
    }

    pub static fn buildUrlVerificationResponse(alloc: std.mem.Allocator, challenge: []const u8): OwnedBytes ! SlackError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"challenge\":")?;
        slAppendJsonString(&out, challenge)?;
        slAppendByte(&out, '}')?;
        return out;
    }
}

// --- 4. Slack mrkdwn Escaper & UTF-8 Code-Fence-Aware Chunker ---

/// Escapes Slack reserved chars (`&`, `<`, `>`) while preserving line-leading `>` blockquotes.
pub fn escapeMrkdwn(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! SlackError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let at_line_start: bool = true;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (c == '&') { slAppend(&out, "&amp;")?; at_line_start = false; }
        else if (c == '<') { slAppend(&out, "&lt;")?; at_line_start = false; }
        else if (c == '>') {
            if (at_line_start) slAppendByte(&out, '>')? else slAppend(&out, "&gt;")?;
            at_line_start = false;
        } else {
            slAppendByte(&out, c)?;
            at_line_start = (c == '\n');
        }
    }
    return out;
}

pub struct SlackChunkList {
    pub chunks: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): SlackChunkList {
        return SlackChunkList{ chunks: ManagedVec<OwnedBytes>.init(alloc) };
    }

    pub fn count(): usize { return _.chunks.len; }
    pub fn at(idx: usize): []const u8 { return _.chunks.buf[idx].asSlice(); }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.chunks.len) : (i += 1) { _.chunks.buf[i].deinit(); }
        _.chunks.deinit();
    }
    ~init() { _.deinit(); }
}

struct SlFenceState { in_fence: bool = false }

fn slUpdateFenceState(state: *SlFenceState, seg: []const u8) {
    let i: usize = 0;
    while (i + 2 < seg.len) {
        if (seg[i] == '`' && seg[i + 1] == '`' && seg[i + 2] == '`') { state.in_fence = !state.in_fence; i += 3; }
        else i += 1;
    }
}

fn slFloorUtf8(text: []const u8, min_pos: usize, target_pos: usize): usize {
    let idx = if (target_pos > text.len) text.len else target_pos;
    while (idx > min_pos && (text[idx] & 0xC0) == 0x80) idx -= 1;
    if (idx <= min_pos && min_pos < text.len) {
        let adv = min_pos + 1;
        while (adv < text.len && (text[adv] & 0xC0) == 0x80) adv += 1;
        return adv;
    }
    return idx;
}

/// Splits Slack messages or Block Kit sections safely across UTF-8 & code-fence boundaries.
pub fn splitMessage(alloc: std.mem.Allocator, text: []const u8, max_bytes: usize): SlackChunkList ! SlackError {
    if (max_bytes < 16) return SlackError.InvalidChunkLimit;
    let res = SlackChunkList.init(alloc);
    errdefer res.deinit();
    if (text.len == 0) return res;
    if (text.len <= max_bytes) {
        let single = slMakeOwned(alloc, text)?;
        errdefer single.deinit();
        res.chunks.push(move single) catch return SlackError.OutOfMemory;
        return res;
    }

    let fence = SlFenceState{};
    let pos: usize = 0;
    while (pos < text.len) {
        const opened = fence.in_fence;
        const prefix_len: usize = if (opened) 4 else 0;
        const close_reserve: usize = 4;
        const carry = opened && (max_bytes > prefix_len + close_reserve + 4);
        const used_prefix = if (carry) prefix_len else 0;

        let split_end: usize = text.len;
        if (used_prefix + (text.len - pos) > max_bytes) {
            const avail = if (max_bytes > used_prefix + close_reserve + 4) (max_bytes - used_prefix - close_reserve)
                else (max_bytes - used_prefix);
            const cap_end = if (pos + avail < text.len) pos + avail else text.len;
            const win = text[pos..cap_end];
            if (!opened) {
                if (p := std.mem.lastIndexOf(u8, win, "\n\n")) {
                    if (p > 0) split_end = pos + p + 2;
                }
            }
            if (split_end == text.len) {
                if (nl := std.mem.lastIndexOfScalar(u8, win, '\n')) {
                    if (nl > 0) split_end = pos + nl + 1;
                }
            }
            if (split_end == text.len) split_end = slFloorUtf8(text, pos, cap_end);
        }

        const body = text[pos..split_end];
        slUpdateFenceState(&fence, body);
        const need_close = fence.in_fence && (split_end < text.len);

        let chunk = OwnedBytes.init(alloc);
        errdefer chunk.deinit();
        if (carry) slAppend(&chunk, "```\n")?;
        slAppend(&chunk, body)?;
        if (need_close) {
            if (chunk.len > 0 && chunk.asSlice()[chunk.len - 1] != '\n') slAppendByte(&chunk, '\n')?;
            slAppend(&chunk, "```")?;
        }
        res.chunks.push(move chunk) catch return SlackError.OutOfMemory;
        pos = split_end;
    }
    return res;
}

// --- 5. SlackBlockKitBuilder (Block Kit Cards + Web API & Webhook Payloads) ---

pub struct SlackConfirmDialog {
    pub title: []const u8 = "Are you sure?",
    pub text: []const u8 = "",
    pub confirm: []const u8 = "Confirm",
    pub deny: []const u8 = "Cancel",
    pub style: SlackButtonStyle = .Default,
}

pub struct SlackButtonSpec {
    pub text: []const u8 = "",
    pub action_id: []const u8 = "",
    pub value: []const u8 = "",
    pub url: []const u8 = "",
    pub style: SlackButtonStyle = .Default,
    pub has_confirm: bool = false,
    pub confirm: SlackConfirmDialog = .{},
}

pub struct SlackBlockKitBuilder {
    alloc: std.mem.Allocator,
    pub blocks: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): SlackBlockKitBuilder {
        return SlackBlockKitBuilder{ alloc: alloc, blocks: ManagedVec<OwnedBytes>.init(alloc) };
    }

    pub fn blockCount(): usize { return _.blocks.len; }

    fn pushBlock(*_, move blk: OwnedBytes): void ! SlackError {
        if (_.blocks.len >= SLACK_MAX_BLOCKS_PER_MESSAGE) return SlackError.TooManyBlocks;
        _.blocks.push(move blk) catch return SlackError.OutOfMemory;
    }

    pub fn addHeader(*_, plain_text: []const u8): void ! SlackError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"type\":\"header\",\"text\":{\"type\":\"plain_text\",\"text\":")?;
        const clipped = if (plain_text.len > SLACK_HEADER_TEXT_MAX_BYTES)
            plain_text[0..slFloorUtf8(plain_text, 0, SLACK_HEADER_TEXT_MAX_BYTES)] else plain_text;
        slAppendJsonString(&out, clipped)?;
        slAppend(&out, ",\"emoji\":true}}")?;
        _.pushBlock(move out)?;
    }

    pub fn addSectionMrkdwn(*_, mrkdwn_text: []const u8): void ! SlackError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"type\":\"section\",\"text\":{\"type\":\"mrkdwn\",\"text\":")?;
        slAppendJsonString(&out, mrkdwn_text)?;
        slAppend(&out, "}}")?;
        _.pushBlock(move out)?;
    }

    pub fn addSectionPlainText(*_, plain_text: []const u8): void ! SlackError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"type\":\"section\",\"text\":{\"type\":\"plain_text\",\"text\":")?;
        slAppendJsonString(&out, plain_text)?;
        slAppend(&out, ",\"emoji\":true}}")?;
        _.pushBlock(move out)?;
    }

    pub fn addSectionFields(*_, fields: []const []const u8): void ! SlackError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"type\":\"section\",\"fields\":[")?;
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            if (i > 0) slAppendByte(&out, ',')?;
            slAppend(&out, "{\"type\":\"mrkdwn\",\"text\":")?;
            slAppendJsonString(&out, fields[i])?;
            slAppendByte(&out, '}')?;
        }
        slAppend(&out, "]}")?;
        _.pushBlock(move out)?;
    }

    pub fn addDivider(*_): void ! SlackError {
        let out = slMakeOwned(_.alloc, "{\"type\":\"divider\"}")?;
        errdefer out.deinit();
        _.pushBlock(move out)?;
    }

    pub fn addContextMrkdwn(*_, elements: []const []const u8): void ! SlackError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"type\":\"context\",\"elements\":[")?;
        let i: usize = 0;
        while (i < elements.len) : (i += 1) {
            if (i > 0) slAppendByte(&out, ',')?;
            slAppend(&out, "{\"type\":\"mrkdwn\",\"text\":")?;
            slAppendJsonString(&out, elements[i])?;
            slAppendByte(&out, '}')?;
        }
        slAppend(&out, "]}")?;
        _.pushBlock(move out)?;
    }

    pub fn addActionsButtons(*_, block_id: []const u8, buttons: []const SlackButtonSpec): void ! SlackError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"type\":\"actions\"")?;
        if (block_id.len > 0) {
            slAppend(&out, ",\"block_id\":")?;
            slAppendJsonString(&out, block_id)?;
        }
        slAppend(&out, ",\"elements\":[")?;

        let i: usize = 0;
        while (i < buttons.len) : (i += 1) {
            if (i > 0) slAppendByte(&out, ',')?;
            const btn = buttons[i];
            slAppend(&out, "{\"type\":\"button\",\"text\":{\"type\":\"plain_text\",\"text\":")?;
            slAppendJsonString(&out, btn.text)?;
            slAppend(&out, ",\"emoji\":true},\"action_id\":")?;
            slAppendJsonString(&out, btn.action_id)?;
            if (btn.value.len > 0) { slAppend(&out, ",\"value\":")?; slAppendJsonString(&out, btn.value)?; }
            if (btn.url.len > 0) { slAppend(&out, ",\"url\":")?; slAppendJsonString(&out, btn.url)?; }
            const style_name = btn.style.apiName();
            if (style_name.len > 0) { slAppend(&out, ",\"style\":")?; slAppendJsonString(&out, style_name)?; }
            if (btn.has_confirm) {
                slAppend(&out, ",\"confirm\":{\"title\":{\"type\":\"plain_text\",\"text\":")?;
                slAppendJsonString(&out, btn.confirm.title)?;
                slAppend(&out, "},\"text\":{\"type\":\"mrkdwn\",\"text\":")?;
                slAppendJsonString(&out, btn.confirm.text)?;
                slAppend(&out, "},\"confirm\":{\"type\":\"plain_text\",\"text\":")?;
                slAppendJsonString(&out, btn.confirm.confirm)?;
                slAppend(&out, "},\"deny\":{\"type\":\"plain_text\",\"text\":")?;
                slAppendJsonString(&out, btn.confirm.deny)?;
                slAppendByte(&out, '}')?;
                const cstyle = btn.confirm.style.apiName();
                if (cstyle.len > 0) { slAppend(&out, ",\"style\":")?; slAppendJsonString(&out, cstyle)?; }
                slAppendByte(&out, '}')?;
            }
            slAppendByte(&out, '}')?;
        }
        slAppend(&out, "]}")?;
        _.pushBlock(move out)?;
    }

    pub fn appendBlocksArrayJson(out: *OwnedBytes): void ! SlackError {
        slAppendByte(out, '[')?;
        let i: usize = 0;
        while (i < _.blocks.len) : (i += 1) {
            if (i > 0) slAppendByte(out, ',')?;
            slAppend(out, _.blocks.buf[i].asSlice())?;
        }
        slAppendByte(out, ']')?;
    }

    pub fn buildBlocksJson(alloc: std.mem.Allocator): OwnedBytes ! SlackError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        _.appendBlocksArrayJson(&out)?;
        return out;
    }

    pub fn buildPostMessagePayload(
        alloc: std.mem.Allocator,
        channel: []const u8,
        fallback_text: []const u8,
        thread_ts: []const u8,
        reply_broadcast: bool,
    ): OwnedBytes ! SlackError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"channel\":")?;
        slAppendJsonString(&out, channel)?;
        slAppend(&out, ",\"text\":")?;
        slAppendJsonString(&out, fallback_text)?;
        if (thread_ts.len > 0) {
            slAppend(&out, ",\"thread_ts\":")?;
            slAppendJsonString(&out, thread_ts)?;
            if (reply_broadcast) slAppend(&out, ",\"reply_broadcast\":true")?;
        }
        if (_.blocks.len > 0) {
            slAppend(&out, ",\"blocks\":")?;
            _.appendBlocksArrayJson(&out)?;
        }
        slAppendByte(&out, '}')?;
        return out;
    }

    pub fn buildUpdateMessagePayload(
        alloc: std.mem.Allocator,
        channel: []const u8,
        ts: []const u8,
        fallback_text: []const u8,
    ): OwnedBytes ! SlackError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"channel\":")?;
        slAppendJsonString(&out, channel)?;
        slAppend(&out, ",\"ts\":")?;
        slAppendJsonString(&out, ts)?;
        slAppend(&out, ",\"text\":")?;
        slAppendJsonString(&out, fallback_text)?;
        if (_.blocks.len > 0) {
            slAppend(&out, ",\"blocks\":")?;
            _.appendBlocksArrayJson(&out)?;
        }
        slAppendByte(&out, '}')?;
        return out;
    }

    pub fn buildWebhookPayload(alloc: std.mem.Allocator, fallback_text: []const u8): OwnedBytes ! SlackError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"text\":")?;
        slAppendJsonString(&out, fallback_text)?;
        if (_.blocks.len > 0) {
            slAppend(&out, ",\"blocks\":")?;
            _.appendBlocksArrayJson(&out)?;
        }
        slAppendByte(&out, '}')?;
        return out;
    }

    pub static fn buildReactionAddPayload(
        alloc: std.mem.Allocator,
        channel: []const u8,
        timestamp: []const u8,
        emoji_name: []const u8,
    ): OwnedBytes ! SlackError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        slAppend(&out, "{\"channel\":")?;
        slAppendJsonString(&out, channel)?;
        slAppend(&out, ",\"timestamp\":")?;
        slAppendJsonString(&out, timestamp)?;
        slAppend(&out, ",\"name\":")?;
        slAppendJsonString(&out, emoji_name)?;
        slAppendByte(&out, '}')?;
        return out;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.blocks.len) : (i += 1) { _.blocks.buf[i].deinit(); }
        _.blocks.deinit();
    }

    ~init() { _.deinit(); }
}
