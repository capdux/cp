// Origin: Absorbed from DeerFlow 2.0 discord.py (MIT, bytedance/deer-flow)
// Pure-CP Zero-FFI Strict-RAII Discord Interactions, Gateway & Embed Adapter (`@agent/channel/im/discord`)
// Covers: DiscordConfig (+ CDN host guard), DiscordSignatureVerifier (pure std.crypto.sign.Ed25519
// ZERO FFI + ±300s replay window), DiscordEventParser (PING/APPLICATION_COMMAND/MESSAGE_COMPONENT/
// AUTOCOMPLETE/MODAL_SUBMIT/MESSAGE_CREATE + mention stripping + bot filter), DiscordEmbedBuilder,
// DiscordActionRowBuilder (buttons + string select), DiscordMessagePayloadBuilder, 2000-char splitter.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { JSON, JsonValue } from "cap:json";

// --- Constants & Error Set ---

pub const DISCORD_MAX_MESSAGE_LEN: usize = 2000;
pub const DISCORD_MAX_EMBED_TITLE: usize = 256;
pub const DISCORD_MAX_EMBED_DESC: usize = 4096;
pub const DISCORD_MAX_EMBED_FIELDS: usize = 25;
pub const DISCORD_MAX_EMBEDS_PER_MESSAGE: usize = 10;
pub const DISCORD_MAX_ACTION_ROWS: usize = 5;
pub const DISCORD_MAX_BUTTONS_PER_ROW: usize = 5;
pub const DISCORD_MAX_SELECT_OPTIONS: usize = 25;
pub const DISCORD_MAX_INBOUND_FILE_BYTES: u64 = 25 * 1024 * 1024;
pub const DISCORD_REPLAY_WINDOW_SECONDS: i64 = 300;
pub const DISCORD_SIG_HEADER: []const u8 = "X-Signature-Ed25519";
pub const DISCORD_TS_HEADER: []const u8 = "X-Signature-Timestamp";
pub const DISCORD_FLAG_EPHEMERAL: u32 = 64;

pub err DiscordError {
    OutOfMemory,
    InvalidJson,
    InvalidConfig,
    InvalidPublicKey,
    InvalidSignatureHex,
    InvalidTimestamp,
    TimestampExpired,
    SignatureVerificationFailed,
    UnsupportedEvent,
    BotSelfLoop,
    UnauthorizedGuild,
    InvalidChunkLimit,
    TooManyFields,
    TooManyComponents,
    InvalidColor,
    EmptyText,
}

// --- Enums ---

pub enum DiscordEventKind {
    Unknown,
    InteractionPing,
    ApplicationCommand,
    MessageComponent,
    ApplicationCommandAutocomplete,
    ModalSubmit,
    MessageCreate,

    pub fn apiName(): []const u8 {
        return switch (_) {
            .Unknown => "unknown",
            .InteractionPing => "PING",
            .ApplicationCommand => "APPLICATION_COMMAND",
            .MessageComponent => "MESSAGE_COMPONENT",
            .ApplicationCommandAutocomplete => "APPLICATION_COMMAND_AUTOCOMPLETE",
            .ModalSubmit => "MODAL_SUBMIT",
            .MessageCreate => "MESSAGE_CREATE",
        };
    }
}

pub enum DiscordButtonStyle: u8 {
    Primary = 1,
    Secondary = 2,
    Success = 3,
    Danger = 4,
    Link = 5,

    pub fn toU8(): u8 { return _ as u8; }
}

pub enum DiscordInteractionCallbackType: u8 {
    Pong = 1,
    ChannelMessageWithSource = 4,
    DeferredChannelMessageWithSource = 5,
    DeferredUpdateMessage = 6,
    UpdateMessage = 7,

    pub fn toU8(): u8 { return _ as u8; }
}

// --- Internal JSON, Hex & String Helpers ---

fn dcAppend(out: *OwnedBytes, s: []const u8): void ! DiscordError {
    out.appendSlice(s) catch return DiscordError.OutOfMemory;
}

fn dcAppendByte(out: *OwnedBytes, b: u8): void ! DiscordError {
    out.appendByte(b) catch return DiscordError.OutOfMemory;
}

fn dcMakeOwned(alloc: std.mem.Allocator, s: []const u8): OwnedBytes ! DiscordError {
    return OwnedBytes.fromSlice(alloc, s) catch return DiscordError.OutOfMemory;
}

fn dcAppendJsonString(out: *OwnedBytes, s: []const u8): void ! DiscordError {
    dcAppendByte(out, '"')?;
    const hex_digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => dcAppend(out, "\\\"")?,
            '\\' => dcAppend(out, "\\\\")?,
            0x08 => dcAppend(out, "\\b")?,
            0x0C => dcAppend(out, "\\f")?,
            '\n' => dcAppend(out, "\\n")?,
            '\r' => dcAppend(out, "\\r")?,
            '\t' => dcAppend(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let seq: [6]u8 = ['\\', 'u', '0', '0', hex_digits[(c >> 4) & 0xF], hex_digits[c & 0xF]];
                    dcAppend(out, seq[0..6])?;
                } else {
                    dcAppendByte(out, c)?;
                }
            },
        }
    }
    dcAppendByte(out, '"')?;
}

fn dcAppendU64(out: *OwnedBytes, v: u64): void ! DiscordError {
    let buf: [32]u8 = undefined;
    dcAppend(out, std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable)?;
}

fn dcJsonGetStr(obj: JsonValue, key: []const u8): []const u8 {
    if (v := obj.get(key)) {
        if (s := v.asString()) return s;
    }
    return "";
}

fn dcJsonGetU64(obj: JsonValue, key: []const u8): u64? {
    if (v := obj.get(key)) {
        if (n := v.asNumber()) {
            if (std.math.isFinite(n) && n >= 0.0) return @intFromFloat(n);
        }
        if (s := v.asString()) return std.fmt.parseInt(u64, s, 10) catch return null;
    }
    return null;
}

fn dcJsonGetBool(obj: JsonValue, key: []const u8): bool {
    if (v := obj.get(key)) {
        if (b := v.asBool()) return b;
    }
    return false;
}

fn dcHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn dcDecodeHexBytes(hex: []const u8, out: []u8): bool {
    if (hex.len != out.len * 2) return false;
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        const hi = dcHexNibble(hex[i * 2]) ?? return false;
        const lo = dcHexNibble(hex[i * 2 + 1]) ?? return false;
        out[i] = (hi << 4) | lo;
    }
    return true;
}

fn dcEncodeHexBytes(bytes: []const u8, out: []u8) {
    const hex_digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        out[i * 2] = hex_digits[(bytes[i] >> 4) & 0xF];
        out[i * 2 + 1] = hex_digits[bytes[i] & 0xF];
    }
}

// --- 1. DiscordConfig ---

pub struct DiscordConfig {
    pub bot_token: []const u8 = "",
    pub application_id: []const u8 = "",
    pub public_key_hex: []const u8 = "",
    pub webhook_url: []const u8 = "",
    pub allowed_guild_ids: []const []const u8 = &.{},
    pub allowed_channel_ids: []const []const u8 = &.{},
    pub mention_only: bool = false,
    pub thread_mode: bool = false,
    pub max_chunk_bytes: usize = DISCORD_MAX_MESSAGE_LEN,
    pub replay_window_seconds: i64 = DISCORD_REPLAY_WINDOW_SECONDS,

    pub fn validate(): void ! DiscordError {
        if (_.bot_token.len == 0 && _.webhook_url.len == 0 && (_.application_id.len == 0 || _.public_key_hex.len == 0)) {
            return DiscordError.InvalidConfig;
        }
        if (_.public_key_hex.len > 0) {
            let pk_tmp: [32]u8 = undefined;
            if (!dcDecodeHexBytes(_.public_key_hex, pk_tmp[0..])) return DiscordError.InvalidPublicKey;
        }
        if (_.max_chunk_bytes < 16 || _.max_chunk_bytes > DISCORD_MAX_MESSAGE_LEN) return DiscordError.InvalidChunkLimit;
        if (_.replay_window_seconds < 0) return DiscordError.InvalidConfig;
    }

    pub fn isGuildAllowed(guild_id: []const u8): bool {
        if (_.allowed_guild_ids.len == 0) return true;
        if (guild_id.len == 0) return false;
        let i: usize = 0;
        while (i < _.allowed_guild_ids.len) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_guild_ids[i], guild_id)) return true;
        }
        return false;
    }

    pub fn isChannelAllowed(channel_id: []const u8): bool {
        if (_.allowed_channel_ids.len == 0) return true;
        if (channel_id.len == 0) return false;
        let i: usize = 0;
        while (i < _.allowed_channel_ids.len) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_channel_ids[i], channel_id)) return true;
        }
        return false;
    }

    /// Dot-boundary-aware Discord CDN host check (DeerFlow `_is_discord_cdn_url`).
    pub static fn isDiscordCdnUrl(url: []const u8): bool {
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

        const suffixes: [3][]const u8 = ["discordapp.net", "discordapp.com", "discord.com"];
        let i: usize = 0;
        while (i < suffixes.len) : (i += 1) {
            const suf = suffixes[i];
            if (std.ascii.eqlIgnoreCase(host, suf)) return true;
            if (host.len > suf.len + 1) {
                const dot_pos = host.len - suf.len - 1;
                if (host[dot_pos] == '.' && std.ascii.eqlIgnoreCase(host[dot_pos + 1 ..], suf)) return true;
            }
        }
        return false;
    }
}

// --- 2. DiscordSignatureVerifier (Pure std.crypto.sign.Ed25519 — ZERO FFI!) ---

pub struct DiscordSignedBundle {
    pub public_key_hex: [64]u8,
    pub signature_hex: [128]u8,

    pub fn publicKeyHex(): []const u8 { return _.public_key_hex[0..64]; }
    pub fn signatureHex(): []const u8 { return _.signature_hex[0..128]; }
}

pub struct DiscordSignatureVerifier {
    public_key_bytes: [32]u8,
    pub replay_window_seconds: i64 = DISCORD_REPLAY_WINDOW_SECONDS,

    pub static fn initFromHex(public_key_hex: []const u8): DiscordSignatureVerifier ! DiscordError {
        return DiscordSignatureVerifier.initFromHexWithWindow(public_key_hex, DISCORD_REPLAY_WINDOW_SECONDS);
    }

    pub static fn initFromHexWithWindow(public_key_hex: []const u8, replay_window_seconds: i64): DiscordSignatureVerifier ! DiscordError {
        let pk_bytes: [32]u8 = undefined;
        if (!dcDecodeHexBytes(public_key_hex, pk_bytes[0..])) return DiscordError.InvalidPublicKey;
        * = std.crypto.sign.Ed25519.PublicKey.fromBytes(pk_bytes) catch return DiscordError.InvalidPublicKey;
        return DiscordSignatureVerifier{ public_key_bytes: pk_bytes, replay_window_seconds: replay_window_seconds };
    }

    pub static fn initFromBytes(public_key_bytes: [32]u8): DiscordSignatureVerifier ! DiscordError {
        * = std.crypto.sign.Ed25519.PublicKey.fromBytes(public_key_bytes) catch return DiscordError.InvalidPublicKey;
        return DiscordSignatureVerifier{ public_key_bytes: public_key_bytes };
    }

    /// Verifies `X-Signature-Timestamp` (`±300s`) + `X-Signature-Ed25519` over `timestamp ++ raw_body`.
    pub fn verify(
        alloc: std.mem.Allocator,
        timestamp_str: []const u8,
        raw_body: []const u8,
        signature_hex: []const u8,
        now_epoch_sec: i64,
    ): void ! DiscordError {
        if (timestamp_str.len == 0) return DiscordError.InvalidTimestamp;
        const ts = std.fmt.parseInt(i64, timestamp_str, 10) catch return DiscordError.InvalidTimestamp;
        if (ts < 0) return DiscordError.InvalidTimestamp;

        const delta = if (now_epoch_sec >= ts) (now_epoch_sec - ts) else (ts - now_epoch_sec);
        if (delta > _.replay_window_seconds) return DiscordError.TimestampExpired;

        let sig_bytes: [64]u8 = undefined;
        if (!dcDecodeHexBytes(signature_hex, sig_bytes[0..])) return DiscordError.InvalidSignatureHex;

        const pk = std.crypto.sign.Ed25519.PublicKey.fromBytes(_.public_key_bytes) catch return DiscordError.InvalidPublicKey;
        const sig = std.crypto.sign.Ed25519.Signature.fromBytes(sig_bytes);

        let msg_buf = OwnedBytes.init(alloc);
        defer msg_buf.deinit();
        dcAppend(&msg_buf, timestamp_str)?;
        dcAppend(&msg_buf, raw_body)?;
        sig.verify(msg_buf.asSlice(), pk) catch return DiscordError.SignatureVerificationFailed;
    }

    pub fn isValid(alloc: std.mem.Allocator, timestamp_str: []const u8, raw_body: []const u8, signature_hex: []const u8, now_epoch_sec: i64): bool {
        _.verify(alloc, timestamp_str, raw_body, signature_hex, now_epoch_sec) catch return false;
        return true;
    }

    /// Deterministically generates an Ed25519 keypair from `seed` and signs `timestamp_str ++ raw_body`.
    pub static fn signInteractionDeterministic(
        alloc: std.mem.Allocator,
        seed: [32]u8,
        timestamp_str: []const u8,
        raw_body: []const u8,
    ): DiscordSignedBundle ! DiscordError {
        const kp = std.crypto.sign.Ed25519.KeyPair.generateDeterministic(seed) catch return DiscordError.InvalidPublicKey;
        let msg_buf = OwnedBytes.init(alloc);
        defer msg_buf.deinit();
        dcAppend(&msg_buf, timestamp_str)?;
        dcAppend(&msg_buf, raw_body)?;

        const sig = kp.sign(msg_buf.asSlice(), null) catch return DiscordError.SignatureVerificationFailed;
        const pk_raw = kp.public_key.toBytes();
        const sig_raw = sig.toBytes();

        let bundle = DiscordSignedBundle{ public_key_hex: undefined, signature_hex: undefined };
        dcEncodeHexBytes(pk_raw[0..32], bundle.public_key_hex[0..64]);
        dcEncodeHexBytes(sig_raw[0..64], bundle.signature_hex[0..128]);
        return bundle;
    }
}

// --- 3. Parsed Event Models & DiscordEventParser ---

pub struct DiscordAuthor {
    pub id: OwnedBytes,
    pub username: OwnedBytes,
    pub global_name: OwnedBytes,
    pub discriminator: OwnedBytes,
    pub is_bot: bool = false,

    pub static fn init(alloc: std.mem.Allocator): DiscordAuthor {
        return DiscordAuthor{
            id: OwnedBytes.init(alloc), username: OwnedBytes.init(alloc),
            global_name: OwnedBytes.init(alloc), discriminator: OwnedBytes.init(alloc),
        };
    }

    pub fn displayName(): []const u8 {
        if (_.global_name.len > 0) return _.global_name.asSlice();
        if (_.username.len > 0) return _.username.asSlice();
        return _.id.asSlice();
    }

    pub fn deinit(*_) { _.id.deinit(); _.username.deinit(); _.global_name.deinit(); _.discriminator.deinit(); }
    ~init() { _.deinit(); }
}

pub struct DiscordAttachment {
    pub id: OwnedBytes,
    pub filename: OwnedBytes,
    pub content_type: OwnedBytes,
    pub url: OwnedBytes,
    pub size: u64 = 0,
    pub is_image: bool = false,

    pub static fn init(alloc: std.mem.Allocator): DiscordAttachment {
        return DiscordAttachment{
            id: OwnedBytes.init(alloc), filename: OwnedBytes.init(alloc),
            content_type: OwnedBytes.init(alloc), url: OwnedBytes.init(alloc),
        };
    }

    pub fn isWithinDownloadLimit(): bool { return _.size <= DISCORD_MAX_INBOUND_FILE_BYTES; }
    pub fn deinit(*_) { _.id.deinit(); _.filename.deinit(); _.content_type.deinit(); _.url.deinit(); }
    ~init() { _.deinit(); }
}

pub struct DiscordCommandOption {
    pub name: OwnedBytes,
    pub value: OwnedBytes,
    pub option_type: u8 = 0,

    pub static fn init(alloc: std.mem.Allocator): DiscordCommandOption {
        return DiscordCommandOption{ name: OwnedBytes.init(alloc), value: OwnedBytes.init(alloc) };
    }

    pub fn deinit(*_) { _.name.deinit(); _.value.deinit(); }
    ~init() { _.deinit(); }
}

pub struct DiscordModalInput {
    pub custom_id: OwnedBytes,
    pub value: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): DiscordModalInput {
        return DiscordModalInput{ custom_id: OwnedBytes.init(alloc), value: OwnedBytes.init(alloc) };
    }

    pub fn deinit(*_) { _.custom_id.deinit(); _.value.deinit(); }
    ~init() { _.deinit(); }
}

pub struct DiscordEvent {
    pub kind: DiscordEventKind = .Unknown,
    pub interaction_type: u8 = 0,
    pub id: OwnedBytes,
    pub token: OwnedBytes,
    pub application_id: OwnedBytes,
    pub guild_id: OwnedBytes,
    pub channel_id: OwnedBytes,
    pub thread_id: OwnedBytes,
    pub message_id: OwnedBytes,
    pub has_author: bool = false,
    pub author: DiscordAuthor,
    pub content: OwnedBytes,
    pub clean_content: OwnedBytes,
    pub bot_mentioned: bool = false,
    pub command_name: OwnedBytes,
    pub options: ManagedVec<DiscordCommandOption>,
    pub custom_id: OwnedBytes,
    pub component_type: u8 = 0,
    pub selected_values: ManagedVec<OwnedBytes>,
    pub modal_inputs: ManagedVec<DiscordModalInput>,
    pub mention_ids: ManagedVec<OwnedBytes>,
    pub attachments: ManagedVec<DiscordAttachment>,
    pub is_bot_authored: bool = false,

    pub static fn init(alloc: std.mem.Allocator): DiscordEvent {
        return DiscordEvent{
            id: OwnedBytes.init(alloc), token: OwnedBytes.init(alloc), application_id: OwnedBytes.init(alloc),
            guild_id: OwnedBytes.init(alloc), channel_id: OwnedBytes.init(alloc), thread_id: OwnedBytes.init(alloc),
            message_id: OwnedBytes.init(alloc), author: DiscordAuthor.init(alloc),
            content: OwnedBytes.init(alloc), clean_content: OwnedBytes.init(alloc), command_name: OwnedBytes.init(alloc),
            options: ManagedVec<DiscordCommandOption>.init(alloc), custom_id: OwnedBytes.init(alloc),
            selected_values: ManagedVec<OwnedBytes>.init(alloc), modal_inputs: ManagedVec<DiscordModalInput>.init(alloc),
            mention_ids: ManagedVec<OwnedBytes>.init(alloc), attachments: ManagedVec<DiscordAttachment>.init(alloc),
        };
    }

    pub fn isPing(): bool { return _.kind == .InteractionPing; }

    pub fn deinit(*_) {
        _.id.deinit(); _.token.deinit(); _.application_id.deinit(); _.guild_id.deinit();
        _.channel_id.deinit(); _.thread_id.deinit(); _.message_id.deinit(); _.author.deinit();
        _.content.deinit(); _.clean_content.deinit(); _.command_name.deinit(); _.custom_id.deinit();
        let i: usize = 0;
        while (i < _.options.len) : (i += 1) { _.options.buf[i].deinit(); }
        _.options.deinit();
        let j: usize = 0;
        while (j < _.selected_values.len) : (j += 1) { _.selected_values.buf[j].deinit(); }
        _.selected_values.deinit();
        let k: usize = 0;
        while (k < _.modal_inputs.len) : (k += 1) { _.modal_inputs.buf[k].deinit(); }
        _.modal_inputs.deinit();
        let m: usize = 0;
        while (m < _.mention_ids.len) : (m += 1) { _.mention_ids.buf[m].deinit(); }
        _.mention_ids.deinit();
        let a: usize = 0;
        while (a < _.attachments.len) : (a += 1) { _.attachments.buf[a].deinit(); }
        _.attachments.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct DiscordEventParser {
    static fn parseUserObj(alloc: std.mem.Allocator, obj: JsonValue): DiscordAuthor ! DiscordError {
        let author = DiscordAuthor.init(alloc);
        errdefer author.deinit();
        dcAppend(&author.id, dcJsonGetStr(obj, "id"))?;
        dcAppend(&author.username, dcJsonGetStr(obj, "username"))?;
        dcAppend(&author.global_name, dcJsonGetStr(obj, "global_name"))?;
        dcAppend(&author.discriminator, dcJsonGetStr(obj, "discriminator"))?;
        author.is_bot = dcJsonGetBool(obj, "bot");
        return author;
    }

    /// Strips `<@BOT_ID>` and `<@!BOT_ID>` mention tags from `text`.
    pub static fn stripBotMention(alloc: std.mem.Allocator, text: []const u8, bot_user_id: []const u8, found_out: *bool): OwnedBytes ! DiscordError {
        found_out.* = false;
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        if (bot_user_id.len == 0) {
            dcAppend(&out, std.mem.trim(u8, text, " \t\r\n"))?;
            return out;
        }

        let tag1 = OwnedBytes.init(alloc);
        defer tag1.deinit();
        dcAppend(&tag1, "<@")?; dcAppend(&tag1, bot_user_id)?; dcAppendByte(&tag1, '>')?;

        let tag2 = OwnedBytes.init(alloc);
        defer tag2.deinit();
        dcAppend(&tag2, "<@!")?; dcAppend(&tag2, bot_user_id)?; dcAppendByte(&tag2, '>')?;

        let pos: usize = 0;
        while (pos < text.len) {
            if (pos + tag1.len <= text.len && std.mem.eql(u8, text[pos .. pos + tag1.len], tag1.asSlice())) {
                found_out.* = true; pos += tag1.len; continue;
            }
            if (pos + tag2.len <= text.len && std.mem.eql(u8, text[pos .. pos + tag2.len], tag2.asSlice())) {
                found_out.* = true; pos += tag2.len; continue;
            }
            dcAppendByte(&out, text[pos])?;
            pos += 1;
        }
        return dcMakeOwned(alloc, std.mem.trim(u8, out.asSlice(), " \t\r\n"));
    }

    static fn jsonValueToOwned(alloc: std.mem.Allocator, val: JsonValue): OwnedBytes ! DiscordError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        if (s := val.asString()) { dcAppend(&out, s)?; return out; }
        if (b := val.asBool()) { dcAppend(&out, if (b) "true" else "false")?; return out; }
        if (n := val.asNumber()) {
            if (std.math.isFinite(n)) {
                let buf: [64]u8 = undefined;
                if (@abs(n) < 9007199254740992.0 && @trunc(n) == n) {
                    const iv: i64 = @intFromFloat(n);
                    dcAppend(&out, std.fmt.bufPrint(&buf, "{d}", .{iv}) catch unreachable)?;
                } else {
                    dcAppend(&out, std.fmt.bufPrint(&buf, "{d}", .{n}) catch unreachable)?;
                }
            }
        }
        return out;
    }

    /// Parses a Discord HTTP Interaction JSON payload (type 1..5).
    pub static fn parseInteraction(alloc: std.mem.Allocator, raw_json: []const u8): DiscordEvent ! DiscordError {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();

        const root = JSON.parse(parse_arena.allocator(), raw_json) catch return DiscordError.InvalidJson;
        if (!root.isObject()) return DiscordError.InvalidJson;

        let ev = DiscordEvent.init(alloc);
        errdefer ev.deinit();

        ev.interaction_type = (dcJsonGetU64(root, "type") ?? return DiscordError.UnsupportedEvent) as u8;
        ev.kind = switch (ev.interaction_type) {
            1 => .InteractionPing,
            2 => .ApplicationCommand,
            3 => .MessageComponent,
            4 => .ApplicationCommandAutocomplete,
            5 => .ModalSubmit,
            else => .Unknown,
        };

        dcAppend(&ev.id, dcJsonGetStr(root, "id"))?;
        dcAppend(&ev.token, dcJsonGetStr(root, "token"))?;
        dcAppend(&ev.application_id, dcJsonGetStr(root, "application_id"))?;
        dcAppend(&ev.guild_id, dcJsonGetStr(root, "guild_id"))?;
        dcAppend(&ev.channel_id, dcJsonGetStr(root, "channel_id"))?;

        if (member_val := root.get("member")) {
            if (member_val.isObject()) {
                if (u_val := member_val.get("user")) {
                    if (u_val.isObject()) {
                        ev.author.deinit();
                        ev.author = DiscordEventParser.parseUserObj(alloc, u_val)?;
                        ev.has_author = true;
                        ev.is_bot_authored = ev.author.is_bot;
                    }
                }
            }
        }
        if (!ev.has_author) {
            if (u_val := root.get("user")) {
                if (u_val.isObject()) {
                    ev.author.deinit();
                    ev.author = DiscordEventParser.parseUserObj(alloc, u_val)?;
                    ev.has_author = true;
                    ev.is_bot_authored = ev.author.is_bot;
                }
            }
        }
        if (msg_val := root.get("message")) {
            if (msg_val.isObject()) dcAppend(&ev.message_id, dcJsonGetStr(msg_val, "id"))?;
        }

        if (data_val := root.get("data")) {
            if (data_val.isObject()) {
                dcAppend(&ev.command_name, dcJsonGetStr(data_val, "name"))?;
                dcAppend(&ev.custom_id, dcJsonGetStr(data_val, "custom_id"))?;
                ev.component_type = (dcJsonGetU64(data_val, "component_type") ?? 0) as u8;

                if (opts_val := data_val.get("options")) {
                    if (arr := opts_val.asArray()) {
                        let i: usize = 0;
                        while (i < arr.len) : (i += 1) {
                            if (!arr[i].isObject()) continue;
                            let opt = DiscordCommandOption.init(alloc);
                            errdefer opt.deinit();
                            dcAppend(&opt.name, dcJsonGetStr(arr[i], "name"))?;
                            opt.option_type = (dcJsonGetU64(arr[i], "type") ?? 0) as u8;
                            if (v := arr[i].get("value")) {
                                opt.value.deinit();
                                opt.value = DiscordEventParser.jsonValueToOwned(alloc, v)?;
                            }
                            ev.options.push(move opt) catch return DiscordError.OutOfMemory;
                        }
                    }
                }

                if (vals_val := data_val.get("values")) {
                    if (arr := vals_val.asArray()) {
                        let i: usize = 0;
                        while (i < arr.len) : (i += 1) {
                            if (s := arr[i].asString()) {
                                let sv = dcMakeOwned(alloc, s)?;
                                errdefer sv.deinit();
                                ev.selected_values.push(move sv) catch return DiscordError.OutOfMemory;
                            }
                        }
                    }
                }

                if (rows_val := data_val.get("components")) {
                    if (rows := rows_val.asArray()) {
                        let r: usize = 0;
                        while (r < rows.len) : (r += 1) {
                            if (!rows[r].isObject()) continue;
                            if (comps_val := rows[r].get("components")) {
                                if (comps := comps_val.asArray()) {
                                    let c: usize = 0;
                                    while (c < comps.len) : (c += 1) {
                                        if (!comps[c].isObject()) continue;
                                        const cid = dcJsonGetStr(comps[c], "custom_id");
                                        if (cid.len == 0) continue;
                                        let inp = DiscordModalInput.init(alloc);
                                        errdefer inp.deinit();
                                        dcAppend(&inp.custom_id, cid)?;
                                        dcAppend(&inp.value, dcJsonGetStr(comps[c], "value"))?;
                                        ev.modal_inputs.push(move inp) catch return DiscordError.OutOfMemory;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return ev;
    }

    static fn parseMessageCreateObj(alloc: std.mem.Allocator, obj: JsonValue, bot_user_id: []const u8): DiscordEvent ! DiscordError {
        let ev = DiscordEvent.init(alloc);
        errdefer ev.deinit();

        ev.kind = .MessageCreate;
        dcAppend(&ev.message_id, dcJsonGetStr(obj, "id"))?;
        dcAppend(&ev.id, ev.message_id.asSlice())?;
        dcAppend(&ev.guild_id, dcJsonGetStr(obj, "guild_id"))?;
        dcAppend(&ev.channel_id, dcJsonGetStr(obj, "channel_id"))?;
        if (thr_val := obj.get("thread")) {
            if (thr_val.isObject()) dcAppend(&ev.thread_id, dcJsonGetStr(thr_val, "id"))?;
        }

        if (auth_val := obj.get("author")) {
            if (auth_val.isObject()) {
                ev.author.deinit();
                ev.author = DiscordEventParser.parseUserObj(alloc, auth_val)?;
                ev.has_author = true;
                ev.is_bot_authored = ev.author.is_bot || (bot_user_id.len > 0 && std.mem.eql(u8, ev.author.id.asSlice(), bot_user_id));
            }
        }

        const raw_content = dcJsonGetStr(obj, "content");
        dcAppend(&ev.content, raw_content)?;
        let mentioned_in_text: bool = false;
        let clean = DiscordEventParser.stripBotMention(alloc, raw_content, bot_user_id, &mentioned_in_text)?;
        ev.clean_content.deinit();
        ev.clean_content = move clean;
        ev.bot_mentioned = mentioned_in_text;

        if (mentions_val := obj.get("mentions")) {
            if (arr := mentions_val.asArray()) {
                let i: usize = 0;
                while (i < arr.len) : (i += 1) {
                    if (!arr[i].isObject()) continue;
                    const uid = dcJsonGetStr(arr[i], "id");
                    if (uid.len == 0) continue;
                    if (bot_user_id.len > 0 && std.mem.eql(u8, uid, bot_user_id)) ev.bot_mentioned = true;
                    let mid = dcMakeOwned(alloc, uid)?;
                    errdefer mid.deinit();
                    ev.mention_ids.push(move mid) catch return DiscordError.OutOfMemory;
                }
            }
        }

        if (atts_val := obj.get("attachments")) {
            if (arr := atts_val.asArray()) {
                let i: usize = 0;
                while (i < arr.len) : (i += 1) {
                    if (!arr[i].isObject()) continue;
                    const url = dcJsonGetStr(arr[i], "url");
                    if (url.len == 0) continue;
                    let att = DiscordAttachment.init(alloc);
                    errdefer att.deinit();
                    dcAppend(&att.id, dcJsonGetStr(arr[i], "id"))?;
                    dcAppend(&att.filename, dcJsonGetStr(arr[i], "filename"))?;
                    const ct = dcJsonGetStr(arr[i], "content_type");
                    dcAppend(&att.content_type, if (ct.len > 0) ct else "application/octet-stream")?;
                    dcAppend(&att.url, url)?;
                    att.size = dcJsonGetU64(arr[i], "size") ?? 0;
                    att.is_image = std.mem.startsWith(u8, att.content_type.asSlice(), "image/");
                    ev.attachments.push(move att) catch return DiscordError.OutOfMemory;
                }
            }
        }
        return ev;
    }

    pub static fn parseGatewayDispatch(alloc: std.mem.Allocator, raw_json: []const u8, bot_user_id: []const u8): DiscordEvent ! DiscordError {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();
        const root = JSON.parse(parse_arena.allocator(), raw_json) catch return DiscordError.InvalidJson;
        if (!root.isObject()) return DiscordError.InvalidJson;

        if (d_val := root.get("d")) {
            if (d_val.isObject()) {
                const t_name = dcJsonGetStr(root, "t");
                if (t_name.len == 0 || std.mem.eql(u8, t_name, "MESSAGE_CREATE")) {
                    return DiscordEventParser.parseMessageCreateObj(alloc, d_val, bot_user_id);
                }
                return DiscordError.UnsupportedEvent;
            }
        }
        return DiscordEventParser.parseMessageCreateObj(alloc, root, bot_user_id);
    }

    pub static fn parseAuto(alloc: std.mem.Allocator, raw_json: []const u8, bot_user_id: []const u8): DiscordEvent ! DiscordError {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();
        const root = JSON.parse(parse_arena.allocator(), raw_json) catch return DiscordError.InvalidJson;
        if (!root.isObject()) return DiscordError.InvalidJson;
        if (root.get("t") != null || root.get("author") != null) {
            return DiscordEventParser.parseGatewayDispatch(alloc, raw_json, bot_user_id);
        }
        return DiscordEventParser.parseInteraction(alloc, raw_json);
    }

    pub static fn buildPongResponse(alloc: std.mem.Allocator): OwnedBytes ! DiscordError {
        return dcMakeOwned(alloc, "{\"type\":1}");
    }

    pub static fn buildInteractionReplyJson(
        alloc: std.mem.Allocator,
        callback_type: DiscordInteractionCallbackType,
        content: []const u8,
        ephemeral: bool,
    ): OwnedBytes ! DiscordError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        dcAppend(&out, "{\"type\":")?;
        dcAppendU64(&out, callback_type.toU8() as u64)?;
        if (callback_type == .Pong) { dcAppendByte(&out, '}')?; return out; }
        dcAppend(&out, ",\"data\":{\"content\":")?;
        dcAppendJsonString(&out, content)?;
        dcAppend(&out, ",\"allowed_mentions\":{\"parse\":[]}")?;
        if (ephemeral) {
            dcAppend(&out, ",\"flags\":")?;
            dcAppendU64(&out, DISCORD_FLAG_EPHEMERAL as u64)?;
        }
        dcAppend(&out, "}}")?;
        return out;
    }
}

// --- 4. DiscordEmbedBuilder & DiscordActionRowBuilder ---

pub struct DiscordEmbedField {
    pub name: OwnedBytes,
    pub value: OwnedBytes,
    pub is_inline: bool = false,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, value: []const u8, is_inline: bool): DiscordEmbedField ! DiscordError {
        let f = DiscordEmbedField{ name: OwnedBytes.init(alloc), value: OwnedBytes.init(alloc), is_inline: is_inline };
        errdefer f.deinit();
        dcAppend(&f.name, name)?;
        dcAppend(&f.value, value)?;
        return f;
    }

    pub fn deinit(*_) { _.name.deinit(); _.value.deinit(); }
    ~init() { _.deinit(); }
}

pub struct DiscordEmbedBuilder {
    alloc: std.mem.Allocator,
    pub title: OwnedBytes,
    pub description: OwnedBytes,
    pub url: OwnedBytes,
    pub color: u32 = 0,
    pub has_color: bool = false,
    pub footer_text: OwnedBytes,
    pub footer_icon_url: OwnedBytes,
    pub author_name: OwnedBytes,
    pub author_url: OwnedBytes,
    pub author_icon_url: OwnedBytes,
    pub timestamp: OwnedBytes,
    pub thumbnail_url: OwnedBytes,
    pub image_url: OwnedBytes,
    pub fields: ManagedVec<DiscordEmbedField>,

    pub static fn init(alloc: std.mem.Allocator): DiscordEmbedBuilder {
        return DiscordEmbedBuilder{
            alloc: alloc, title: OwnedBytes.init(alloc), description: OwnedBytes.init(alloc), url: OwnedBytes.init(alloc),
            footer_text: OwnedBytes.init(alloc), footer_icon_url: OwnedBytes.init(alloc),
            author_name: OwnedBytes.init(alloc), author_url: OwnedBytes.init(alloc), author_icon_url: OwnedBytes.init(alloc),
            timestamp: OwnedBytes.init(alloc), thumbnail_url: OwnedBytes.init(alloc), image_url: OwnedBytes.init(alloc),
            fields: ManagedVec<DiscordEmbedField>.init(alloc),
        };
    }

    pub fn setTitle(*_, title: []const u8): void ! DiscordError { _.title.clear(); dcAppend(&_.title, title)?; }
    pub fn setDescription(*_, desc: []const u8): void ! DiscordError { _.description.clear(); dcAppend(&_.description, desc)?; }
    pub fn setUrl(*_, url: []const u8): void ! DiscordError { _.url.clear(); dcAppend(&_.url, url)?; }
    pub fn setTimestamp(*_, iso8601: []const u8): void ! DiscordError { _.timestamp.clear(); dcAppend(&_.timestamp, iso8601)?; }
    pub fn setThumbnail(*_, url: []const u8): void ! DiscordError { _.thumbnail_url.clear(); dcAppend(&_.thumbnail_url, url)?; }
    pub fn setImage(*_, url: []const u8): void ! DiscordError { _.image_url.clear(); dcAppend(&_.image_url, url)?; }

    pub fn setColor(*_, rgb24: u32): void ! DiscordError {
        if (rgb24 > 0xFFFFFF) return DiscordError.InvalidColor;
        _.color = rgb24;
        _.has_color = true;
    }

    pub fn addField(*_, name: []const u8, value: []const u8, is_inline: bool): void ! DiscordError {
        if (_.fields.len >= DISCORD_MAX_EMBED_FIELDS) return DiscordError.TooManyFields;
        let f = DiscordEmbedField.init(_.alloc, name, value, is_inline)?;
        errdefer f.deinit();
        _.fields.push(move f) catch return DiscordError.OutOfMemory;
    }

    pub fn setFooter(*_, text: []const u8, icon_url: []const u8): void ! DiscordError {
        _.footer_text.clear(); _.footer_icon_url.clear();
        dcAppend(&_.footer_text, text)?; dcAppend(&_.footer_icon_url, icon_url)?;
    }

    pub fn setAuthor(*_, name: []const u8, url: []const u8, icon_url: []const u8): void ! DiscordError {
        _.author_name.clear(); _.author_url.clear(); _.author_icon_url.clear();
        dcAppend(&_.author_name, name)?; dcAppend(&_.author_url, url)?; dcAppend(&_.author_icon_url, icon_url)?;
    }

    pub fn appendJson(out: *OwnedBytes): void ! DiscordError {
        dcAppendByte(out, '{')?;
        let first: bool = true;
        if (_.title.len > 0) { dcAppend(out, "\"title\":")?; dcAppendJsonString(out, _.title.asSlice())?; first = false; }
        if (_.description.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"description\":")?; dcAppendJsonString(out, _.description.asSlice())?; first = false;
        }
        if (_.url.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"url\":")?; dcAppendJsonString(out, _.url.asSlice())?; first = false;
        }
        if (_.has_color) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"color\":")?; dcAppendU64(out, _.color as u64)?; first = false;
        }
        if (_.timestamp.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"timestamp\":")?; dcAppendJsonString(out, _.timestamp.asSlice())?; first = false;
        }
        if (_.author_name.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"author\":{\"name\":")?; dcAppendJsonString(out, _.author_name.asSlice())?;
            if (_.author_url.len > 0) { dcAppend(out, ",\"url\":")?; dcAppendJsonString(out, _.author_url.asSlice())?; }
            if (_.author_icon_url.len > 0) { dcAppend(out, ",\"icon_url\":")?; dcAppendJsonString(out, _.author_icon_url.asSlice())?; }
            dcAppendByte(out, '}')?; first = false;
        }
        if (_.footer_text.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"footer\":{\"text\":")?; dcAppendJsonString(out, _.footer_text.asSlice())?;
            if (_.footer_icon_url.len > 0) { dcAppend(out, ",\"icon_url\":")?; dcAppendJsonString(out, _.footer_icon_url.asSlice())?; }
            dcAppendByte(out, '}')?; first = false;
        }
        if (_.thumbnail_url.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"thumbnail\":{\"url\":")?; dcAppendJsonString(out, _.thumbnail_url.asSlice())?;
            dcAppendByte(out, '}')?; first = false;
        }
        if (_.image_url.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"image\":{\"url\":")?; dcAppendJsonString(out, _.image_url.asSlice())?;
            dcAppendByte(out, '}')?; first = false;
        }
        if (_.fields.len > 0) {
            if (!first) dcAppendByte(out, ',')?;
            dcAppend(out, "\"fields\":[")?;
            let i: usize = 0;
            while (i < _.fields.len) : (i += 1) {
                if (i > 0) dcAppendByte(out, ',')?;
                const f = _.fields.buf[i];
                dcAppend(out, "{\"name\":")?; dcAppendJsonString(out, f.name.asSlice())?;
                dcAppend(out, ",\"value\":")?; dcAppendJsonString(out, f.value.asSlice())?;
                dcAppend(out, if (f.is_inline) ",\"inline\":true}" else ",\"inline\":false}")?;
            }
            dcAppendByte(out, ']')?;
        }
        dcAppendByte(out, '}')?;
    }

    pub fn buildJson(alloc: std.mem.Allocator): OwnedBytes ! DiscordError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        _.appendJson(&out)?;
        return out;
    }

    pub fn deinit(*_) {
        _.title.deinit(); _.description.deinit(); _.url.deinit();
        _.footer_text.deinit(); _.footer_icon_url.deinit();
        _.author_name.deinit(); _.author_url.deinit(); _.author_icon_url.deinit();
        _.timestamp.deinit(); _.thumbnail_url.deinit(); _.image_url.deinit();
        let i: usize = 0;
        while (i < _.fields.len) : (i += 1) { _.fields.buf[i].deinit(); }
        _.fields.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct DiscordSelectOption {
    pub label: []const u8 = "",
    pub value: []const u8 = "",
    pub description: []const u8 = "",
    pub is_default: bool = false,
}

pub struct DiscordActionRowBuilder {
    alloc: std.mem.Allocator,
    pub components: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): DiscordActionRowBuilder {
        return DiscordActionRowBuilder{ alloc: alloc, components: ManagedVec<OwnedBytes>.init(alloc) };
    }

    pub fn componentCount(): usize { return _.components.len; }

    pub fn addButton(*_, style: DiscordButtonStyle, label: []const u8, custom_id: []const u8, disabled: bool): void ! DiscordError {
        if (_.components.len >= DISCORD_MAX_BUTTONS_PER_ROW) return DiscordError.TooManyComponents;
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        dcAppend(&out, "{\"type\":2,\"style\":")?;
        dcAppendU64(&out, style.toU8() as u64)?;
        dcAppend(&out, ",\"label\":")?; dcAppendJsonString(&out, label)?;
        dcAppend(&out, ",\"custom_id\":")?; dcAppendJsonString(&out, custom_id)?;
        if (disabled) dcAppend(&out, ",\"disabled\":true")?;
        dcAppendByte(&out, '}')?;
        _.components.push(move out) catch return DiscordError.OutOfMemory;
    }

    pub fn addLinkButton(*_, label: []const u8, url: []const u8, disabled: bool): void ! DiscordError {
        if (_.components.len >= DISCORD_MAX_BUTTONS_PER_ROW) return DiscordError.TooManyComponents;
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        dcAppend(&out, "{\"type\":2,\"style\":5,\"label\":")?; dcAppendJsonString(&out, label)?;
        dcAppend(&out, ",\"url\":")?; dcAppendJsonString(&out, url)?;
        if (disabled) dcAppend(&out, ",\"disabled\":true")?;
        dcAppendByte(&out, '}')?;
        _.components.push(move out) catch return DiscordError.OutOfMemory;
    }

    pub fn addStringSelect(
        *_,
        custom_id: []const u8,
        placeholder: []const u8,
        min_values: u8,
        max_values: u8,
        options: []const DiscordSelectOption,
    ): void ! DiscordError {
        if (_.components.len > 0 || options.len > DISCORD_MAX_SELECT_OPTIONS) return DiscordError.TooManyComponents;
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        dcAppend(&out, "{\"type\":3,\"custom_id\":")?; dcAppendJsonString(&out, custom_id)?;
        if (placeholder.len > 0) { dcAppend(&out, ",\"placeholder\":")?; dcAppendJsonString(&out, placeholder)?; }
        dcAppend(&out, ",\"min_values\":")?; dcAppendU64(&out, min_values as u64)?;
        dcAppend(&out, ",\"max_values\":")?; dcAppendU64(&out, max_values as u64)?;
        dcAppend(&out, ",\"options\":[")?;
        let i: usize = 0;
        while (i < options.len) : (i += 1) {
            if (i > 0) dcAppendByte(&out, ',')?;
            const opt = options[i];
            dcAppend(&out, "{\"label\":")?; dcAppendJsonString(&out, opt.label)?;
            dcAppend(&out, ",\"value\":")?; dcAppendJsonString(&out, opt.value)?;
            if (opt.description.len > 0) { dcAppend(&out, ",\"description\":")?; dcAppendJsonString(&out, opt.description)?; }
            if (opt.is_default) dcAppend(&out, ",\"default\":true")?;
            dcAppendByte(&out, '}')?;
        }
        dcAppend(&out, "]}")?;
        _.components.push(move out) catch return DiscordError.OutOfMemory;
    }

    pub fn appendJson(out: *OwnedBytes): void ! DiscordError {
        dcAppend(out, "{\"type\":1,\"components\":[")?;
        let i: usize = 0;
        while (i < _.components.len) : (i += 1) {
            if (i > 0) dcAppendByte(out, ',')?;
            dcAppend(out, _.components.buf[i].asSlice())?;
        }
        dcAppend(out, "]}")?;
    }

    pub fn buildJson(alloc: std.mem.Allocator): OwnedBytes ! DiscordError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        _.appendJson(&out)?;
        return out;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.components.len) : (i += 1) { _.components.buf[i].deinit(); }
        _.components.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct DiscordMessageOptions {
    pub suppress_mentions: bool = true,
    pub username: []const u8 = "",
    pub avatar_url: []const u8 = "",
    pub ephemeral: bool = false,
}

pub struct DiscordMessagePayloadBuilder {
    pub static fn buildMessagePayload(
        alloc: std.mem.Allocator,
        content: []const u8,
        embed: (*const DiscordEmbedBuilder)?,
        row: (*const DiscordActionRowBuilder)?,
        opts: DiscordMessageOptions,
    ): OwnedBytes ! DiscordError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        dcAppendByte(&out, '{')?;
        let first: bool = true;

        if (content.len > 0) { dcAppend(&out, "\"content\":")?; dcAppendJsonString(&out, content)?; first = false; }
        if (opts.username.len > 0) {
            if (!first) dcAppendByte(&out, ',')?;
            dcAppend(&out, "\"username\":")?; dcAppendJsonString(&out, opts.username)?; first = false;
        }
        if (opts.avatar_url.len > 0) {
            if (!first) dcAppendByte(&out, ',')?;
            dcAppend(&out, "\"avatar_url\":")?; dcAppendJsonString(&out, opts.avatar_url)?; first = false;
        }
        if (eb := embed) {
            if (!first) dcAppendByte(&out, ',')?;
            dcAppend(&out, "\"embeds\":[")?; eb.appendJson(&out)?; dcAppendByte(&out, ']')?; first = false;
        }
        if (ar := row) {
            if (ar.componentCount() > 0) {
                if (!first) dcAppendByte(&out, ',')?;
                dcAppend(&out, "\"components\":[")?; ar.appendJson(&out)?; dcAppendByte(&out, ']')?; first = false;
            }
        }
        if (opts.suppress_mentions) {
            if (!first) dcAppendByte(&out, ',')?;
            dcAppend(&out, "\"allowed_mentions\":{\"parse\":[]}")?; first = false;
        }
        if (opts.ephemeral) {
            if (!first) dcAppendByte(&out, ',')?;
            dcAppend(&out, "\"flags\":")?; dcAppendU64(&out, DISCORD_FLAG_EPHEMERAL as u64)?;
        }
        dcAppendByte(&out, '}')?;
        return out;
    }
}

// --- 5. 2000-Char Code-Fence-Aware Splitter (Absorbed from DeerFlow discord.py) ---

pub struct DiscordChunkList {
    pub chunks: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): DiscordChunkList {
        return DiscordChunkList{ chunks: ManagedVec<OwnedBytes>.init(alloc) };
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

struct DcFenceState {
    in_fence: bool = false,
    lang_buf: [32]u8 = undefined,
    lang_len: usize = 0,
}

fn dcIsLangChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '_' || c == '+' || c == '-' || c == '.' || c == '#';
}

fn dcUpdateFenceState(state: *DcFenceState, segment: []const u8) {
    let i: usize = 0;
    while (i < segment.len) {
        if (!state.in_fence && segment[i] == '\\' && i + 1 < segment.len) { i += 2; continue; }
        if (i + 2 < segment.len && segment[i] == '`' && segment[i + 1] == '`' && segment[i + 2] == '`') {
            if (!state.in_fence) {
                state.in_fence = true;
                let lang_pos = i + 3;
                let lang_end = lang_pos;
                while (lang_end < segment.len && dcIsLangChar(segment[lang_end])) lang_end += 1;
                if (lang_end > lang_pos && lang_end < segment.len && (segment[lang_end] == '\n' || segment[lang_end] == '\r')) {
                    const copy_len = if (lang_end - lang_pos > 32) 32 else (lang_end - lang_pos);
                    @memcpy(state.lang_buf[0..copy_len], segment[lang_pos .. lang_pos + copy_len]);
                    state.lang_len = copy_len;
                    i = lang_end + 1;
                } else {
                    state.lang_len = 0;
                    i += 3;
                }
            } else {
                state.in_fence = false;
                state.lang_len = 0;
                i += 3;
            }
        } else i += 1;
    }
}

fn dcHardSplitPoint(text: []const u8, start: usize, target_end: usize): usize {
    let split_at = if (target_end > text.len) text.len else target_end;
    while (split_at > start) {
        if (split_at < text.len && (text[split_at] & 0xC0) == 0x80) { split_at -= 1; continue; }
        if (text[split_at - 1] == '\\') { split_at -= 1; continue; }
        if (split_at < text.len && text[split_at - 1] == '`' && text[split_at] == '`') { split_at -= 1; continue; }
        if (split_at < text.len && text[split_at - 1] == '\r' && text[split_at] == '\n') { split_at -= 1; continue; }
        break;
    }
    if (split_at <= start) {
        let adv = start + 1;
        while (adv < text.len && (text[adv] & 0xC0) == 0x80) adv += 1;
        return adv;
    }
    return split_at;
}

/// Splits `text` into Discord-safe chunks (`<= max_chars`, default 2000), preferring line breaks,
/// never breaking UTF-8/CRLF/backtick runs, closing/reopening Markdown code blocks with language tag.
pub fn splitMessage(alloc: std.mem.Allocator, text: []const u8, max_chars: usize): DiscordChunkList ! DiscordError {
    if (max_chars < 16) return DiscordError.InvalidChunkLimit;
    let res = DiscordChunkList.init(alloc);
    errdefer res.deinit();
    if (text.len == 0) return res;
    if (text.len <= max_chars) {
        let single = dcMakeOwned(alloc, text)?;
        errdefer single.deinit();
        res.chunks.push(move single) catch return DiscordError.OutOfMemory;
        return res;
    }

    let fence = DcFenceState{};
    let pos: usize = 0;
    while (pos < text.len) {
        const opened = fence.in_fence;
        let open_lang: [32]u8 = undefined;
        let open_lang_len: usize = 0;
        if (opened) {
            open_lang_len = fence.lang_len;
            if (open_lang_len > 0) @memcpy(open_lang[0..open_lang_len], fence.lang_buf[0..open_lang_len]);
        }

        const prefix_len: usize = if (opened) (3 + open_lang_len + 1) else 0;
        const close_reserve: usize = 4;
        const carry = opened && (prefix_len + close_reserve <= max_chars / 4) && (max_chars > prefix_len + close_reserve + 4);
        const used_prefix = if (carry) prefix_len else 0;

        let split_end: usize = text.len;
        if (used_prefix + (text.len - pos) > max_chars) {
            const avail = if (max_chars > used_prefix + close_reserve + 4) (max_chars - used_prefix - close_reserve)
                else (max_chars - used_prefix);
            const cap_end = if (pos + avail < text.len) pos + avail else text.len;
            const win = text[pos..cap_end];
            if (nl := std.mem.lastIndexOfScalar(u8, win, '\n')) {
                if (nl > 0) split_end = pos + nl + 1;
            }
            if (split_end == text.len) split_end = dcHardSplitPoint(text, pos, cap_end);
        }

        const body = text[pos..split_end];
        dcUpdateFenceState(&fence, body);
        const need_close = fence.in_fence && (split_end < text.len);

        let chunk = OwnedBytes.init(alloc);
        errdefer chunk.deinit();
        if (carry) {
            dcAppend(&chunk, "```")?;
            if (open_lang_len > 0) dcAppend(&chunk, open_lang[0..open_lang_len])?;
            dcAppendByte(&chunk, '\n')?;
        }
        dcAppend(&chunk, body)?;
        if (need_close) {
            if (chunk.len > 0 && chunk.asSlice()[chunk.len - 1] != '\n') dcAppendByte(&chunk, '\n')?;
            dcAppend(&chunk, "```")?;
        }
        res.chunks.push(move chunk) catch return DiscordError.OutOfMemory;
        pos = split_end;
    }
    return res;
}
