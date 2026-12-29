// Origin: Absorbed from DeerFlow 2.0 telegram.py (MIT, bytedance/deer-flow)
// Pure-CP Zero-FFI Strict-RAII Telegram Bot API Adapter (`@agent/channel/im/telegram`)
// Covers: TelegramConfig (+ token redaction), TelegramWebhookVerifier (constant-time),
// TelegramUpdateParser (message/edited/channel_post/callback_query/caption/thread/reply/
// entities/document/photo/slash-command), InlineKeyboardBuilder, TelegramStreamPacer,
// HTML/MarkdownV2 escapers, UTF-16+UTF-8+code-fence 4096-unit splitter, TelegramOutboundBuilder.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { JSON, JsonValue } from "cap:json";

// --- Constants & Error Set ---

pub const TELEGRAM_MAX_MESSAGE_LENGTH: usize = 4096;
pub const TELEGRAM_MAX_RICH_MESSAGE_LENGTH: usize = 32768;
pub const TELEGRAM_MAX_CAPTION_LENGTH: usize = 1024;
pub const TELEGRAM_MAX_CALLBACK_DATA_BYTES: usize = 64;
pub const TELEGRAM_MAX_SECRET_TOKEN_BYTES: usize = 256;
pub const TELEGRAM_MAX_INBOUND_FILE_BYTES: u64 = 20_000_000;
pub const TELEGRAM_MAX_PHOTO_UPLOAD_BYTES: u64 = 10 * 1024 * 1024;
pub const TELEGRAM_MAX_DOC_UPLOAD_BYTES: u64 = 50 * 1024 * 1024;
pub const TELEGRAM_STREAM_EDIT_MIN_INTERVAL_MS: i64 = 1_000;
pub const TELEGRAM_STREAM_EDIT_GROUP_MIN_INTERVAL_MS: i64 = 3_000;
pub const TELEGRAM_MAX_TRACKED_STREAMS: usize = 256;
pub const TELEGRAM_SECRET_TOKEN_HEADER: []const u8 = "X-Telegram-Bot-Api-Secret-Token";
pub const TELEGRAM_API_BASE_URL: []const u8 = "https://api.telegram.org";

pub err TelegramError {
    OutOfMemory, InvalidJson, InvalidConfig, InvalidSecretToken,
    UnauthorizedChat, UnauthorizedUser, UnsupportedUpdate, MissingField,
    InvalidChunkLimit, CallbackDataTooLong, FileTooLarge, EmptyText,
}

// --- Enums ---

pub enum TelegramParseMode {
    Plain, HTML, MarkdownV2,

    pub fn apiName(): []const u8 {
        return switch (_) { .Plain => "", .HTML => "HTML", .MarkdownV2 => "MarkdownV2" };
    }

    pub static fn fromString(s: []const u8): TelegramParseMode {
        if (std.ascii.eqlIgnoreCase(s, "html")) return .HTML;
        if (std.ascii.eqlIgnoreCase(s, "markdownv2") || std.ascii.eqlIgnoreCase(s, "markdown_v2")) return .MarkdownV2;
        return .Plain;
    }
}

pub enum TelegramChatType {
    Private, Group, Supergroup, Channel, Unknown,

    pub static fn fromString(s: []const u8): TelegramChatType {
        if (std.mem.eql(u8, s, "private")) return .Private;
        if (std.mem.eql(u8, s, "group")) return .Group;
        if (std.mem.eql(u8, s, "supergroup")) return .Supergroup;
        if (std.mem.eql(u8, s, "channel")) return .Channel;
        return .Unknown;
    }

    pub fn isGroup(): bool { return _ == .Group || _ == .Supergroup; }

    pub fn apiName(): []const u8 {
        return switch (_) {
            .Private => "private", .Group => "group", .Supergroup => "supergroup",
            .Channel => "channel", .Unknown => "unknown",
        };
    }
}

pub enum TelegramUpdateKind {
    Unknown, Message, EditedMessage, ChannelPost, CallbackQuery,

    pub fn apiName(): []const u8 {
        return switch (_) {
            .Unknown => "unknown", .Message => "message", .EditedMessage => "edited_message",
            .ChannelPost => "channel_post", .CallbackQuery => "callback_query",
        };
    }
}

pub enum TelegramChatAction {
    Typing, UploadPhoto, RecordVideo, UploadVideo, RecordVoice,
    UploadVoice, UploadDocument, ChooseSticker, FindLocation,

    pub fn apiName(): []const u8 {
        return switch (_) {
            .Typing => "typing", .UploadPhoto => "upload_photo", .RecordVideo => "record_video",
            .UploadVideo => "upload_video", .RecordVoice => "record_voice", .UploadVoice => "upload_voice",
            .UploadDocument => "upload_document", .ChooseSticker => "choose_sticker", .FindLocation => "find_location",
        };
    }
}

// --- Internal JSON & String Helpers ---

fn appendOwned(out: *OwnedBytes, s: []const u8): void ! TelegramError {
    out.appendSlice(s) catch return TelegramError.OutOfMemory;
}

fn appendOwnedByte(out: *OwnedBytes, b: u8): void ! TelegramError {
    out.appendByte(b) catch return TelegramError.OutOfMemory;
}

fn makeOwned(alloc: std.mem.Allocator, s: []const u8): OwnedBytes ! TelegramError {
    return OwnedBytes.fromSlice(alloc, s) catch return TelegramError.OutOfMemory;
}

fn appendJsonString(out: *OwnedBytes, s: []const u8): void ! TelegramError {
    appendOwnedByte(out, '"')?;
    const hex_digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => appendOwned(out, "\\\"")?,
            '\\' => appendOwned(out, "\\\\")?,
            0x08 => appendOwned(out, "\\b")?,
            0x0C => appendOwned(out, "\\f")?,
            '\n' => appendOwned(out, "\\n")?,
            '\r' => appendOwned(out, "\\r")?,
            '\t' => appendOwned(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let seq: [6]u8 = ['\\', 'u', '0', '0', hex_digits[(c >> 4) & 0xF], hex_digits[c & 0xF]];
                    appendOwned(out, seq[0..6])?;
                } else {
                    appendOwnedByte(out, c)?;
                }
            },
        }
    }
    appendOwnedByte(out, '"')?;
}

fn appendI64(out: *OwnedBytes, v: i64): void ! TelegramError {
    let buf: [32]u8 = undefined;
    appendOwned(out, std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable)?;
}

fn appendU64(out: *OwnedBytes, v: u64): void ! TelegramError {
    let buf: [32]u8 = undefined;
    appendOwned(out, std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable)?;
}

fn jsonGetStr(obj: JsonValue, key: []const u8): []const u8 {
    if (v := obj.get(key)) {
        if (s := v.asString()) return s;
    }
    return "";
}

fn jsonGetI64(obj: JsonValue, key: []const u8): i64? {
    if (v := obj.get(key)) {
        if (n := v.asNumber()) {
            if (std.math.isFinite(n)) return @intFromFloat(n);
        }
        if (s := v.asString()) return std.fmt.parseInt(i64, s, 10) catch return null;
    }
    return null;
}

fn jsonGetU64(obj: JsonValue, key: []const u8): u64? {
    if (val := jsonGetI64(obj, key)) {
        if (val >= 0) return val as u64;
    }
    return null;
}

fn jsonGetBool(obj: JsonValue, key: []const u8): bool {
    if (v := obj.get(key)) {
        if (b := v.asBool()) return b;
    }
    return false;
}

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= data[i] as u64;
        h *%= 0x100000001b3;
    }
    return h;
}

// --- 1. TelegramConfig & Token Redaction ---

pub struct TelegramConfig {
    pub bot_token: []const u8 = "",
    pub secret_token: []const u8 = "",
    pub bot_username: []const u8 = "",
    pub allowed_chat_ids: []const i64 = &.{},
    pub allowed_user_ids: []const i64 = &.{},
    pub parse_mode: TelegramParseMode = .HTML,
    pub max_chunk_bytes: usize = TELEGRAM_MAX_MESSAGE_LENGTH,
    pub rich_messages: bool = false,
    pub disable_web_page_preview: bool = true,
    pub api_base_url: []const u8 = TELEGRAM_API_BASE_URL,

    pub fn validate(): void ! TelegramError {
        if (_.bot_token.len == 0 || std.mem.indexOfScalar(u8, _.bot_token, ':') == null) {
            return TelegramError.InvalidConfig;
        }
        if (_.max_chunk_bytes < 16 || _.max_chunk_bytes > TELEGRAM_MAX_RICH_MESSAGE_LENGTH) {
            return TelegramError.InvalidChunkLimit;
        }
        if (_.secret_token.len > 0 && !TelegramWebhookVerifier.isValidSecretTokenFormat(_.secret_token)) {
            return TelegramError.InvalidSecretToken;
        }
    }

    pub fn isChatAllowed(chat_id: i64): bool {
        if (_.allowed_chat_ids.len == 0) return true;
        let i: usize = 0;
        while (i < _.allowed_chat_ids.len) : (i += 1) {
            if (_.allowed_chat_ids[i] == chat_id) return true;
        }
        return false;
    }

    pub fn isUserAllowed(user_id: i64): bool {
        if (_.allowed_user_ids.len == 0) return true;
        if (user_id <= 0) return false;
        let i: usize = 0;
        while (i < _.allowed_user_ids.len) : (i += 1) {
            if (_.allowed_user_ids[i] == user_id) return true;
        }
        return false;
    }

    pub fn apiEndpoint(alloc: std.mem.Allocator, method: []const u8): OwnedBytes ! TelegramError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        const base = if (_.api_base_url.len > 0) _.api_base_url else TELEGRAM_API_BASE_URL;
        appendOwned(&out, std.mem.trimEnd(u8, base, "/"))?;
        appendOwned(&out, "/bot")?;
        appendOwned(&out, _.bot_token)?;
        appendOwnedByte(&out, '/')?;
        appendOwned(&out, method)?;
        return out;
    }

    /// Scrubs the configured bot token so Bot API credentials never leak into error logs.
    pub fn redactBotToken(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! TelegramError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        if (_.bot_token.len == 0) {
            appendOwned(&out, text)?;
            return out;
        }
        let pos: usize = 0;
        while (pos < text.len) {
            if (hit := std.mem.indexOfPos(u8, text, pos, _.bot_token)) {
                appendOwned(&out, text[pos..hit])?;
                appendOwned(&out, "[redacted]")?;
                pos = hit + _.bot_token.len;
            } else {
                appendOwned(&out, text[pos..])?;
                break;
            }
        }
        return out;
    }
}

// --- 2. TelegramWebhookVerifier (Constant-Time Secret Token Validation) ---

pub struct TelegramWebhookVerifier {
    expected_secret: []const u8 = "",

    pub static fn init(secret_token: []const u8): TelegramWebhookVerifier {
        return TelegramWebhookVerifier{ expected_secret: secret_token };
    }

    /// Constant-time byte comparison that never short-circuits on content mismatch.
    pub static fn constantTimeEql(a: []const u8, b: []const u8): bool {
        if (a.len != b.len) return false;
        let diff: u8 = 0;
        let i: usize = 0;
        while (i < a.len) : (i += 1) { diff |= a[i] ^ b[i]; }
        return diff == 0;
    }

    /// Telegram Bot API `setWebhook.secret_token`: 1..256 chars of `[A-Za-z0-9_-]`.
    pub static fn isValidSecretTokenFormat(token: []const u8): bool {
        if (token.len == 0 || token.len > TELEGRAM_MAX_SECRET_TOKEN_BYTES) return false;
        let i: usize = 0;
        while (i < token.len) : (i += 1) {
            const c = token[i];
            const ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
            if (!ok) return false;
        }
        return true;
    }

    pub fn verify(header_value: []const u8): bool {
        if (_.expected_secret.len == 0 || header_value.len == 0) return false;
        return TelegramWebhookVerifier.constantTimeEql(_.expected_secret, header_value);
    }

    pub fn verifyOrErr(header_value: []const u8): void ! TelegramError {
        if (!_.verify(header_value)) return TelegramError.InvalidSecretToken;
    }
}

// --- 3. Parsed Update Data Structures (Strict-RAII Owned Types) ---

pub struct TelegramUser {
    pub id: i64 = 0,
    pub is_bot: bool = false,
    pub first_name: OwnedBytes,
    pub last_name: OwnedBytes,
    pub username: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): TelegramUser {
        return TelegramUser{
            first_name: OwnedBytes.init(alloc),
            last_name: OwnedBytes.init(alloc),
            username: OwnedBytes.init(alloc),
        };
    }

    pub fn displayName(alloc: std.mem.Allocator): OwnedBytes ! TelegramError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        if (_.first_name.len > 0) {
            appendOwned(&out, _.first_name.asSlice())?;
            if (_.last_name.len > 0) {
                appendOwnedByte(&out, ' ')?;
                appendOwned(&out, _.last_name.asSlice())?;
            }
            return out;
        }
        if (_.username.len > 0) {
            appendOwned(&out, _.username.asSlice())?;
            return out;
        }
        appendI64(&out, _.id)?;
        return out;
    }

    pub fn deinit(*_) { _.first_name.deinit(); _.last_name.deinit(); _.username.deinit(); }
    ~init() { _.deinit(); }
}

pub struct TelegramChat {
    pub id: i64 = 0,
    pub chat_type: TelegramChatType = .Unknown,
    pub title: OwnedBytes,
    pub username: OwnedBytes,
    pub is_forum: bool = false,

    pub static fn init(alloc: std.mem.Allocator): TelegramChat {
        return TelegramChat{ title: OwnedBytes.init(alloc), username: OwnedBytes.init(alloc) };
    }

    pub fn deinit(*_) { _.title.deinit(); _.username.deinit(); }
    ~init() { _.deinit(); }
}

pub struct TelegramEntity {
    pub entity_type: OwnedBytes,
    pub offset: usize = 0,
    pub length: usize = 0,
    pub url: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): TelegramEntity {
        return TelegramEntity{ entity_type: OwnedBytes.init(alloc), url: OwnedBytes.init(alloc) };
    }

    pub fn deinit(*_) { _.entity_type.deinit(); _.url.deinit(); }
    ~init() { _.deinit(); }
}

pub struct TelegramDocument {
    pub file_id: OwnedBytes,
    pub file_unique_id: OwnedBytes,
    pub file_name: OwnedBytes,
    pub mime_type: OwnedBytes,
    pub file_size: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): TelegramDocument {
        return TelegramDocument{
            file_id: OwnedBytes.init(alloc),
            file_unique_id: OwnedBytes.init(alloc),
            file_name: OwnedBytes.init(alloc),
            mime_type: OwnedBytes.init(alloc),
        };
    }

    pub fn isWithinDownloadLimit(): bool { return _.file_size <= TELEGRAM_MAX_INBOUND_FILE_BYTES; }
    pub fn deinit(*_) { _.file_id.deinit(); _.file_unique_id.deinit(); _.file_name.deinit(); _.mime_type.deinit(); }
    ~init() { _.deinit(); }
}

pub struct TelegramPhotoSize {
    pub file_id: OwnedBytes,
    pub file_unique_id: OwnedBytes,
    pub width: u32 = 0,
    pub height: u32 = 0,
    pub file_size: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): TelegramPhotoSize {
        return TelegramPhotoSize{ file_id: OwnedBytes.init(alloc), file_unique_id: OwnedBytes.init(alloc) };
    }

    pub fn pixelArea(): u64 { return (_.width as u64) * (_.height as u64); }
    pub fn deinit(*_) { _.file_id.deinit(); _.file_unique_id.deinit(); }
    ~init() { _.deinit(); }
}

pub struct TelegramReplyInfo {
    pub present: bool = false,
    pub message_id: i64 = 0,
    pub from_user_id: i64 = 0,
    pub text: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): TelegramReplyInfo {
        return TelegramReplyInfo{ text: OwnedBytes.init(alloc) };
    }

    pub fn deinit(*_) { _.text.deinit(); }
    ~init() { _.deinit(); }
}

pub struct TelegramSlashCommand {
    pub present: bool = false,
    pub name: OwnedBytes,
    pub bot_mention: OwnedBytes,
    pub args: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): TelegramSlashCommand {
        return TelegramSlashCommand{
            name: OwnedBytes.init(alloc),
            bot_mention: OwnedBytes.init(alloc),
            args: OwnedBytes.init(alloc),
        };
    }

    pub fn deinit(*_) { _.name.deinit(); _.bot_mention.deinit(); _.args.deinit(); }
    ~init() { _.deinit(); }
}

pub struct TelegramMessage {
    pub message_id: i64 = 0,
    pub message_thread_id: i64 = 0,
    pub has_thread_id: bool = false,
    pub date: i64 = 0,
    pub chat: TelegramChat,
    pub has_from: bool = false,
    pub from_user: TelegramUser,
    pub text: OwnedBytes,
    pub caption: OwnedBytes,
    pub reply_to: TelegramReplyInfo,
    pub entities: ManagedVec<TelegramEntity>,
    pub has_document: bool = false,
    pub document: TelegramDocument,
    pub photos: ManagedVec<TelegramPhotoSize>,
    pub command: TelegramSlashCommand,

    pub static fn init(alloc: std.mem.Allocator): TelegramMessage {
        return TelegramMessage{
            chat: TelegramChat.init(alloc),
            from_user: TelegramUser.init(alloc),
            text: OwnedBytes.init(alloc),
            caption: OwnedBytes.init(alloc),
            reply_to: TelegramReplyInfo.init(alloc),
            entities: ManagedVec<TelegramEntity>.init(alloc),
            document: TelegramDocument.init(alloc),
            photos: ManagedVec<TelegramPhotoSize>.init(alloc),
            command: TelegramSlashCommand.init(alloc),
        };
    }

    /// Returns `text` if present, otherwise `caption` (matching DeerFlow `_on_text`).
    pub fn effectiveText(): []const u8 {
        return if (_.text.len > 0) _.text.asSlice() else _.caption.asSlice();
    }

    /// Returns the index of the highest-resolution photo (by pixel area, then file_size).
    pub fn largestPhotoIndex(): usize? {
        if (_.photos.len == 0) return null;
        let best_idx: usize = 0;
        let best_area: u64 = _.photos.buf[0].pixelArea();
        let best_size: u64 = _.photos.buf[0].file_size;
        let i: usize = 1;
        while (i < _.photos.len) : (i += 1) {
            const area = _.photos.buf[i].pixelArea();
            const sz = _.photos.buf[i].file_size;
            if (area > best_area || (area == best_area && sz > best_size)) {
                best_idx = i;
                best_area = area;
                best_size = sz;
            }
        }
        return best_idx;
    }

    /// Computes DeerFlow-compatible topic ID: `0` for private chats, else forum thread / reply / message ID.
    pub fn effectiveTopicId(): i64 {
        if (_.chat.chat_type == .Private) return 0;
        if (_.has_thread_id && _.message_thread_id > 0) return _.message_thread_id;
        if (_.reply_to.present && _.reply_to.message_id > 0) return _.reply_to.message_id;
        return _.message_id;
    }

    pub fn deinit(*_) {
        _.chat.deinit();
        _.from_user.deinit();
        _.text.deinit();
        _.caption.deinit();
        _.reply_to.deinit();
        let i: usize = 0;
        while (i < _.entities.len) : (i += 1) { _.entities.buf[i].deinit(); }
        _.entities.deinit();
        _.document.deinit();
        let j: usize = 0;
        while (j < _.photos.len) : (j += 1) { _.photos.buf[j].deinit(); }
        _.photos.deinit();
        _.command.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct TelegramCallbackQuery {
    pub id: OwnedBytes,
    pub data: OwnedBytes,
    pub inline_message_id: OwnedBytes,
    pub chat_instance: OwnedBytes,
    pub from_user: TelegramUser,
    pub has_message: bool = false,
    pub message: TelegramMessage,

    pub static fn init(alloc: std.mem.Allocator): TelegramCallbackQuery {
        return TelegramCallbackQuery{
            id: OwnedBytes.init(alloc),
            data: OwnedBytes.init(alloc),
            inline_message_id: OwnedBytes.init(alloc),
            chat_instance: OwnedBytes.init(alloc),
            from_user: TelegramUser.init(alloc),
            message: TelegramMessage.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.id.deinit();
        _.data.deinit();
        _.inline_message_id.deinit();
        _.chat_instance.deinit();
        _.from_user.deinit();
        _.message.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct TelegramUpdate {
    pub update_id: i64 = 0,
    pub kind: TelegramUpdateKind = .Unknown,
    pub has_message: bool = false,
    pub message: TelegramMessage,
    pub has_callback_query: bool = false,
    pub callback_query: TelegramCallbackQuery,

    pub static fn init(alloc: std.mem.Allocator): TelegramUpdate {
        return TelegramUpdate{
            message: TelegramMessage.init(alloc),
            callback_query: TelegramCallbackQuery.init(alloc),
        };
    }

    pub fn effectiveChatId(): i64? {
        if (_.has_message) return _.message.chat.id;
        if (_.has_callback_query && _.callback_query.has_message) return _.callback_query.message.chat.id;
        return null;
    }

    pub fn effectiveUserId(): i64? {
        if (_.has_message && _.message.has_from) return _.message.from_user.id;
        if (_.has_callback_query) return _.callback_query.from_user.id;
        return null;
    }

    pub fn deinit(*_) { _.message.deinit(); _.callback_query.deinit(); }
    ~init() { _.deinit(); }
}

// --- 4. TelegramUpdateParser ---

pub struct TelegramUpdateParser {
    static fn parseUser(alloc: std.mem.Allocator, obj: JsonValue): TelegramUser ! TelegramError {
        let user = TelegramUser.init(alloc);
        errdefer user.deinit();
        user.id = jsonGetI64(obj, "id") ?? 0;
        user.is_bot = jsonGetBool(obj, "is_bot");
        appendOwned(&user.first_name, jsonGetStr(obj, "first_name"))?;
        appendOwned(&user.last_name, jsonGetStr(obj, "last_name"))?;
        appendOwned(&user.username, jsonGetStr(obj, "username"))?;
        return user;
    }

    static fn parseChat(alloc: std.mem.Allocator, obj: JsonValue): TelegramChat ! TelegramError {
        let chat = TelegramChat.init(alloc);
        errdefer chat.deinit();
        chat.id = jsonGetI64(obj, "id") ?? 0;
        chat.chat_type = TelegramChatType.fromString(jsonGetStr(obj, "type"));
        appendOwned(&chat.title, jsonGetStr(obj, "title"))?;
        appendOwned(&chat.username, jsonGetStr(obj, "username"))?;
        chat.is_forum = jsonGetBool(obj, "is_forum");
        return chat;
    }

    static fn parseMessageObj(alloc: std.mem.Allocator, obj: JsonValue, bot_username: []const u8): TelegramMessage ! TelegramError {
        let msg = TelegramMessage.init(alloc);
        errdefer msg.deinit();

        msg.message_id = jsonGetI64(obj, "message_id") ?? 0;
        if (tid := jsonGetI64(obj, "message_thread_id")) {
            msg.message_thread_id = tid;
            msg.has_thread_id = true;
        }
        msg.date = jsonGetI64(obj, "date") ?? 0;

        if (chat_val := obj.get("chat")) {
            if (chat_val.isObject()) {
                msg.chat.deinit();
                msg.chat = TelegramUpdateParser.parseChat(alloc, chat_val)?;
            }
        }
        if (from_val := obj.get("from")) {
            if (from_val.isObject()) {
                msg.from_user.deinit();
                msg.from_user = TelegramUpdateParser.parseUser(alloc, from_val)?;
                msg.has_from = true;
            }
        }

        appendOwned(&msg.text, jsonGetStr(obj, "text"))?;
        appendOwned(&msg.caption, jsonGetStr(obj, "caption"))?;

        if (reply_val := obj.get("reply_to_message")) {
            if (reply_val.isObject()) {
                msg.reply_to.present = true;
                msg.reply_to.message_id = jsonGetI64(reply_val, "message_id") ?? 0;
                if (rf := reply_val.get("from")) {
                    if (rf.isObject()) msg.reply_to.from_user_id = jsonGetI64(rf, "id") ?? 0;
                }
                const rt = jsonGetStr(reply_val, "text");
                appendOwned(&msg.reply_to.text, if (rt.len > 0) rt else jsonGetStr(reply_val, "caption"))?;
            }
        }

        if (ent_val := (obj.get("entities") ?? obj.get("caption_entities"))) {
            if (arr := ent_val.asArray()) {
                let i: usize = 0;
                while (i < arr.len) : (i += 1) {
                    if (!arr[i].isObject()) continue;
                    let ent = TelegramEntity.init(alloc);
                    errdefer ent.deinit();
                    appendOwned(&ent.entity_type, jsonGetStr(arr[i], "type"))?;
                    ent.offset = (jsonGetU64(arr[i], "offset") ?? 0) as usize;
                    ent.length = (jsonGetU64(arr[i], "length") ?? 0) as usize;
                    appendOwned(&ent.url, jsonGetStr(arr[i], "url"))?;
                    msg.entities.push(move ent) catch return TelegramError.OutOfMemory;
                }
            }
        }

        if (doc_val := obj.get("document")) {
            if (doc_val.isObject()) {
                const fid = jsonGetStr(doc_val, "file_id");
                if (fid.len > 0) {
                    msg.has_document = true;
                    appendOwned(&msg.document.file_id, fid)?;
                    appendOwned(&msg.document.file_unique_id, jsonGetStr(doc_val, "file_unique_id"))?;
                    let safe_name = TelegramUpdateParser.sanitizeFilename(alloc, jsonGetStr(doc_val, "file_name"), "telegram-document.bin")?;
                    defer safe_name.deinit();
                    appendOwned(&msg.document.file_name, safe_name.asSlice())?;
                    const mime = jsonGetStr(doc_val, "mime_type");
                    appendOwned(&msg.document.mime_type, if (mime.len > 0) mime else "application/octet-stream")?;
                    msg.document.file_size = jsonGetU64(doc_val, "file_size") ?? 0;
                }
            }
        }

        if (photo_val := obj.get("photo")) {
            if (arr := photo_val.asArray()) {
                let i: usize = 0;
                while (i < arr.len) : (i += 1) {
                    if (!arr[i].isObject()) continue;
                    const fid = jsonGetStr(arr[i], "file_id");
                    if (fid.len == 0) continue;
                    let ps = TelegramPhotoSize.init(alloc);
                    errdefer ps.deinit();
                    appendOwned(&ps.file_id, fid)?;
                    appendOwned(&ps.file_unique_id, jsonGetStr(arr[i], "file_unique_id"))?;
                    ps.width = (jsonGetU64(arr[i], "width") ?? 0) as u32;
                    ps.height = (jsonGetU64(arr[i], "height") ?? 0) as u32;
                    ps.file_size = jsonGetU64(arr[i], "file_size") ?? 0;
                    msg.photos.push(move ps) catch return TelegramError.OutOfMemory;
                }
            }
        }

        const eff = msg.effectiveText();
        if (eff.len > 0) {
            msg.command.deinit();
            msg.command = TelegramUpdateParser.extractSlashCommand(alloc, eff, bot_username)?;
        }
        return msg;
    }

    pub static fn parse(alloc: std.mem.Allocator, raw_json: []const u8): TelegramUpdate ! TelegramError {
        return TelegramUpdateParser.parseWithBotUsername(alloc, raw_json, "");
    }

    pub static fn parseWithBotUsername(alloc: std.mem.Allocator, raw_json: []const u8, bot_username: []const u8): TelegramUpdate ! TelegramError {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();

        const root = JSON.parse(parse_arena.allocator(), raw_json) catch return TelegramError.InvalidJson;
        if (!root.isObject()) return TelegramError.InvalidJson;

        let upd = TelegramUpdate.init(alloc);
        errdefer upd.deinit();
        upd.update_id = jsonGetI64(root, "update_id") ?? return TelegramError.MissingField;

        if (cb_val := root.get("callback_query")) {
            if (cb_val.isObject()) {
                upd.kind = .CallbackQuery;
                upd.has_callback_query = true;
                appendOwned(&upd.callback_query.id, jsonGetStr(cb_val, "id"))?;
                appendOwned(&upd.callback_query.data, jsonGetStr(cb_val, "data"))?;
                appendOwned(&upd.callback_query.inline_message_id, jsonGetStr(cb_val, "inline_message_id"))?;
                appendOwned(&upd.callback_query.chat_instance, jsonGetStr(cb_val, "chat_instance"))?;
                if (from_val := cb_val.get("from")) {
                    if (from_val.isObject()) {
                        upd.callback_query.from_user.deinit();
                        upd.callback_query.from_user = TelegramUpdateParser.parseUser(alloc, from_val)?;
                    }
                }
                if (m_val := cb_val.get("message")) {
                    if (m_val.isObject()) {
                        upd.callback_query.message.deinit();
                        upd.callback_query.message = TelegramUpdateParser.parseMessageObj(alloc, m_val, bot_username)?;
                        upd.callback_query.has_message = true;
                    }
                }
                return upd;
            }
        }
        if (m_val := root.get("message")) {
            if (m_val.isObject()) {
                upd.kind = .Message;
                upd.has_message = true;
                upd.message.deinit();
                upd.message = TelegramUpdateParser.parseMessageObj(alloc, m_val, bot_username)?;
                return upd;
            }
        }
        if (em_val := root.get("edited_message")) {
            if (em_val.isObject()) {
                upd.kind = .EditedMessage;
                upd.has_message = true;
                upd.message.deinit();
                upd.message = TelegramUpdateParser.parseMessageObj(alloc, em_val, bot_username)?;
                return upd;
            }
        }
        if (post_val := root.get("channel_post")) {
            if (post_val.isObject()) {
                upd.kind = .ChannelPost;
                upd.has_message = true;
                upd.message.deinit();
                upd.message = TelegramUpdateParser.parseMessageObj(alloc, post_val, bot_username)?;
                return upd;
            }
        }
        return upd;
    }

    /// Extracts `/command[@bot_username] [args]`. Ignores commands addressed to another bot.
    pub static fn extractSlashCommand(alloc: std.mem.Allocator, text: []const u8, bot_username: []const u8): TelegramSlashCommand ! TelegramError {
        let cmd = TelegramSlashCommand.init(alloc);
        errdefer cmd.deinit();

        const trimmed = std.mem.trim(u8, text, " \t\r\n");
        if (trimmed.len < 2 || trimmed[0] != '/') return cmd;

        let tok_end: usize = 1;
        while (tok_end < trimmed.len) : (tok_end += 1) {
            const c = trimmed[tok_end];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') break;
        }
        const token = trimmed[1..tok_end];
        if (token.len == 0) return cmd;

        let raw_name: []const u8 = token;
        let mention: []const u8 = "";
        if (at_idx := std.mem.lastIndexOfScalar(u8, token, '@')) {
            raw_name = token[0..at_idx];
            mention = token[at_idx + 1 ..];
        }
        if (raw_name.len == 0) return cmd;

        let i: usize = 0;
        while (i < raw_name.len) : (i += 1) {
            const c = raw_name[i];
            const valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
            if (!valid) return cmd;
        }

        const clean_bot = std.mem.trimStart(u8, bot_username, "@");
        if (clean_bot.len > 0 && mention.len > 0 && !std.ascii.eqlIgnoreCase(mention, clean_bot)) return cmd;

        cmd.present = true;
        let k: usize = 0;
        while (k < raw_name.len) : (k += 1) { appendOwnedByte(&cmd.name, std.ascii.toLower(raw_name[k]))?; }
        appendOwned(&cmd.bot_mention, mention)?;
        if (tok_end < trimmed.len) {
            appendOwned(&cmd.args, std.mem.trim(u8, trimmed[tok_end..], " \t\r\n"))?;
        }
        return cmd;
    }

    /// Sanitizes an inbound attachment filename (strips path traversal & control chars).
    pub static fn sanitizeFilename(alloc: std.mem.Allocator, raw: []const u8, fallback: []const u8): OwnedBytes ! TelegramError {
        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        if (trimmed.len == 0) return makeOwned(alloc, fallback);

        let start: usize = 0;
        let i: usize = 0;
        while (i < trimmed.len) : (i += 1) {
            if (trimmed[i] == '/' || trimmed[i] == '\\') start = i + 1;
        }
        const base = trimmed[start..];
        if (base.len == 0 || std.mem.eql(u8, base, ".") || std.mem.eql(u8, base, "..")) {
            return makeOwned(alloc, fallback);
        }

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        let j: usize = 0;
        while (j < base.len) : (j += 1) {
            const c = base[j];
            if (c < 0x20 || c == 0x7F) return makeOwned(alloc, fallback);
            appendOwnedByte(&out, c)?;
        }
        return out;
    }
}

// --- 5. Escapers, Rich Construct Detection & UTF-16/UTF-8 Code-Fence Splitter ---

/// Counts UTF-16 code units in UTF-8 `text` (Telegram measures limits in UTF-16 units).
pub fn utf16CodeUnitLen(text: []const u8): usize {
    let units: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) { units += 1; i += 1; }
        else if ((b & 0xE0) == 0xC0) { units += 1; i += if (i + 2 <= text.len) 2 else text.len - i; }
        else if ((b & 0xF0) == 0xE0) { units += 1; i += if (i + 3 <= text.len) 3 else text.len - i; }
        else if ((b & 0xF8) == 0xF0) { units += 2; i += if (i + 4 <= text.len) 4 else text.len - i; }
        else { units += 1; i += 1; }
    }
    return units;
}

/// Returns byte length of the longest UTF-8 prefix fitting within `max_units` UTF-16 units.
pub fn prefixByteLenWithinUtf16(text: []const u8, max_units: usize): usize {
    let units: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        let step: usize = 1;
        let width: usize = 1;
        if ((b & 0xE0) == 0xC0) { step = if (i + 2 <= text.len) 2 else text.len - i; }
        else if ((b & 0xF0) == 0xE0) { step = if (i + 3 <= text.len) 3 else text.len - i; }
        else if ((b & 0xF8) == 0xF0) { step = if (i + 4 <= text.len) 4 else text.len - i; width = 2; }
        if (units + width > max_units) break;
        units += width;
        i += step;
    }
    return i;
}

/// Telegram HTML escaper (`&`, `<`, `>`, `"`).
pub fn escapeHtml(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! TelegramError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        switch (text[i]) {
            '&' => appendOwned(&out, "&amp;")?,
            '<' => appendOwned(&out, "&lt;")?,
            '>' => appendOwned(&out, "&gt;")?,
            '"' => appendOwned(&out, "&quot;")?,
            else => appendOwnedByte(&out, text[i])?,
        }
    }
    return out;
}

/// Telegram MarkdownV2 escaper: escapes `\` and all 18 reserved chars (`_ * [ ] ( ) ~ \` > # + - = | { } . !`).
pub fn escapeMarkdownV2(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! TelegramError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        const special = c == '\\' || c == '_' || c == '*' || c == '[' || c == ']' ||
            c == '(' || c == ')' || c == '~' || c == '`' || c == '>' || c == '#' ||
            c == '+' || c == '-' || c == '=' || c == '|' || c == '{' || c == '}' || c == '.' || c == '!';
        if (special) appendOwnedByte(&out, '\\')?;
        appendOwnedByte(&out, c)?;
    }
    return out;
}

/// Telegram MarkdownV2 code/pre interior escaper (only `\` and `` ` ``).
pub fn escapeMarkdownV2Code(alloc: std.mem.Allocator, code: []const u8): OwnedBytes ! TelegramError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < code.len) : (i += 1) {
        if (code[i] == '\\' || code[i] == '`') appendOwnedByte(&out, '\\')?;
        appendOwnedByte(&out, code[i])?;
    }
    return out;
}

/// Detects well-formed rich Markdown constructs (absorbed from DeerFlow `_has_rich_constructs`).
pub fn hasRichConstructs(text: []const u8): bool {
    if (std.mem.indexOf(u8, text, "```") != null || std.mem.indexOf(u8, text, "~~~") != null) return true;
    if (std.mem.indexOf(u8, text, "$$") != null || std.mem.indexOf(u8, text, "<details") != null) return true;
    if (std.mem.indexOf(u8, text, "](") != null && std.mem.indexOfScalar(u8, text, '[') != null) return true;
    if (first_bold := std.mem.indexOf(u8, text, "**")) {
        if (first_bold + 2 < text.len && std.mem.indexOfPos(u8, text, first_bold + 2, "**") != null) return true;
    }
    return false;
}

struct TgFenceState {
    in_fence: bool = false,
    lang_buf: [32]u8 = undefined,
    lang_len: usize = 0,
}

fn tgUpdateFenceState(state: *TgFenceState, segment: []const u8) {
    let i: usize = 0;
    while (i < segment.len) {
        let line_start = i;
        while (line_start < segment.len && (segment[line_start] == ' ' || segment[line_start] == '\t')) line_start += 1;
        let line_end = line_start;
        while (line_end < segment.len && segment[line_end] != '\n') line_end += 1;
        const trimmed = std.mem.trimEnd(u8, segment[line_start..line_end], " \t\r");
        if (trimmed.len >= 3 && trimmed[0] == '`' && trimmed[1] == '`' && trimmed[2] == '`') {
            if (!state.in_fence) {
                state.in_fence = true;
                const lang_raw = std.mem.trim(u8, trimmed[3..], " \t\r");
                const copy_len = if (lang_raw.len > 32) 32 else lang_raw.len;
                if (copy_len > 0) @memcpy(state.lang_buf[0..copy_len], lang_raw[0..copy_len]);
                state.lang_len = copy_len;
            } else {
                state.in_fence = false;
                state.lang_len = 0;
            }
        }
        i = if (line_end < segment.len) line_end + 1 else segment.len;
    }
}

fn tgFloorUtf8Boundary(text: []const u8, min_pos: usize, target_pos: usize): usize {
    let idx = if (target_pos > text.len) text.len else target_pos;
    while (idx > min_pos && (text[idx] & 0xC0) == 0x80) idx -= 1;
    if (idx <= min_pos && min_pos < text.len) {
        let adv = min_pos + 1;
        while (adv < text.len && (text[adv] & 0xC0) == 0x80) adv += 1;
        return adv;
    }
    return idx;
}

fn tgFindSplitPoint(text: []const u8, start: usize, max_end: usize, in_fence: bool): usize {
    if (max_end >= text.len) return text.len;
    const window = text[start..max_end];
    if (!in_fence) {
        if (para := std.mem.lastIndexOf(u8, window, "\n\n")) {
            if (para > 0) return start + para + 2;
        }
    }
    if (nl := std.mem.lastIndexOfScalar(u8, window, '\n')) {
        if (nl > 0) return start + nl + 1;
    }
    if (!in_fence) {
        if (sp := std.mem.lastIndexOfScalar(u8, window, ' ')) {
            if (sp > 0) return start + sp + 1;
        }
    }
    return tgFloorUtf8Boundary(text, start, max_end);
}

pub struct TelegramChunkList {
    pub chunks: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): TelegramChunkList {
        return TelegramChunkList{ chunks: ManagedVec<OwnedBytes>.init(alloc) };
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

/// Splits `text` into Telegram-safe chunks respecting BOTH byte length and UTF-16 unit limit
/// (`max_units`, default 4096), never splitting UTF-8 codepoints, closing/reopening ``` fences.
pub fn splitMessage(alloc: std.mem.Allocator, text: []const u8, max_units: usize): TelegramChunkList ! TelegramError {
    if (max_units < 16) return TelegramError.InvalidChunkLimit;

    let res = TelegramChunkList.init(alloc);
    errdefer res.deinit();
    if (text.len == 0) return res;
    if (text.len <= max_units && utf16CodeUnitLen(text) <= max_units) {
        let single = makeOwned(alloc, text)?;
        errdefer single.deinit();
        res.chunks.push(move single) catch return TelegramError.OutOfMemory;
        return res;
    }

    let fence = TgFenceState{};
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
        const carry = opened && (max_units > prefix_len + close_reserve + 4);
        const used_prefix = if (carry) prefix_len else 0;

        const rem = text[pos..];
        let split_end: usize = text.len;
        if (used_prefix + rem.len > max_units || used_prefix + utf16CodeUnitLen(rem) > max_units) {
            const avail = if (max_units > used_prefix + close_reserve + 4) (max_units - used_prefix - close_reserve)
                else if (max_units > used_prefix + 4) (max_units - used_prefix) else max_units;
            const utf16_end = pos + prefixByteLenWithinUtf16(rem, avail);
            const byte_end = if (pos + avail < text.len) pos + avail else text.len;
            const cap_end = if (utf16_end < byte_end) utf16_end else byte_end;
            split_end = tgFindSplitPoint(text, pos, cap_end, opened);
            if (split_end <= pos) split_end = tgFloorUtf8Boundary(text, pos, cap_end);
        }

        const body = text[pos..split_end];
        tgUpdateFenceState(&fence, body);
        const need_close = fence.in_fence && (split_end < text.len);

        let chunk = OwnedBytes.init(alloc);
        errdefer chunk.deinit();
        if (carry) {
            appendOwned(&chunk, "```")?;
            if (open_lang_len > 0) appendOwned(&chunk, open_lang[0..open_lang_len])?;
            appendOwnedByte(&chunk, '\n')?;
        }
        appendOwned(&chunk, body)?;
        if (need_close) {
            if (chunk.len > 0 && chunk.asSlice()[chunk.len - 1] != '\n') appendOwnedByte(&chunk, '\n')?;
            appendOwned(&chunk, "```")?;
        }
        res.chunks.push(move chunk) catch return TelegramError.OutOfMemory;
        pos = split_end;
    }
    return res;
}

// --- 6. Stream Edit Pacer (Absorbed from DeerFlow _send_stream_update) ---

pub struct TelegramStreamEntry {
    pub chat_id: i64 = 0,
    pub thread_id: i64 = 0,
    pub message_id: i64 = 0,
    pub last_edit_at_ms: i64 = 0,
    pub last_text_hash: u64 = 0,
}

pub enum TelegramStreamAction { SendNew, EditExisting, SkipThrottled, SkipUnchanged }

pub struct TelegramStreamPacer {
    pub entries: ManagedVec<TelegramStreamEntry>,
    pub max_tracked: usize = TELEGRAM_MAX_TRACKED_STREAMS,

    pub static fn init(alloc: std.mem.Allocator): TelegramStreamPacer {
        return TelegramStreamPacer{ entries: ManagedVec<TelegramStreamEntry>.init(alloc) };
    }

    fn findIndex(chat_id: i64, thread_id: i64): usize? {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (_.entries.buf[i].chat_id == chat_id && _.entries.buf[i].thread_id == thread_id) return i;
        }
        return null;
    }

    pub fn evaluateUpdate(chat_id: i64, thread_id: i64, text: []const u8, now_ms: i64): TelegramStreamAction {
        const idx_opt = _.findIndex(chat_id, thread_id);
        if (idx_opt == null) return .SendNew;
        const entry = _.entries.buf[idx_opt.?];
        const min_interval = if (chat_id < 0) TELEGRAM_STREAM_EDIT_GROUP_MIN_INTERVAL_MS else TELEGRAM_STREAM_EDIT_MIN_INTERVAL_MS;
        if (now_ms - entry.last_edit_at_ms < min_interval) return .SkipThrottled;
        if (fnv1a64(text) == entry.last_text_hash) return .SkipUnchanged;
        return .EditExisting;
    }

    pub fn recordSent(*_, chat_id: i64, thread_id: i64, message_id: i64, text: []const u8, now_ms: i64): void ! TelegramError {
        const hash = fnv1a64(text);
        if (idx := _.findIndex(chat_id, thread_id)) {
            _.entries.buf[idx].message_id = message_id;
            _.entries.buf[idx].last_edit_at_ms = now_ms;
            _.entries.buf[idx].last_text_hash = hash;
            return;
        }
        if (_.entries.len >= _.max_tracked && _.entries.len > 0) * = _.entries.orderedRemove(0);
        _.entries.push(TelegramStreamEntry{
            chat_id: chat_id, thread_id: thread_id, message_id: message_id, last_edit_at_ms: now_ms, last_text_hash: hash,
        }) catch return TelegramError.OutOfMemory;
    }

    pub fn finalize(*_, chat_id: i64, thread_id: i64): i64? {
        if (idx := _.findIndex(chat_id, thread_id)) {
            const msg_id = _.entries.buf[idx].message_id;
            * = _.entries.orderedRemove(idx);
            return msg_id;
        }
        return null;
    }

    /// Clips a cumulative streaming preview to 4096 UTF-16 units (appending `…` if truncated).
    pub static fn buildStreamPreview(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! TelegramError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        if (utf16CodeUnitLen(text) <= TELEGRAM_MAX_MESSAGE_LENGTH) {
            appendOwned(&out, text)?;
            return out;
        }
        const cut = prefixByteLenWithinUtf16(text, TELEGRAM_MAX_MESSAGE_LENGTH - 1);
        appendOwned(&out, text[0..cut])?;
        appendOwned(&out, "\xE2\x80\xA6")?;
        return out;
    }

    pub fn deinit(*_) { _.entries.deinit(); }
    ~init() { _.deinit(); }
}

// --- 7. InlineKeyboardBuilder & TelegramOutboundBuilder ---

pub struct InlineKeyboardButton {
    pub text: OwnedBytes,
    pub callback_data: OwnedBytes,
    pub url: OwnedBytes,
    pub is_url: bool = false,

    pub static fn initCallback(alloc: std.mem.Allocator, text: []const u8, callback_data: []const u8): InlineKeyboardButton ! TelegramError {
        if (callback_data.len == 0 || callback_data.len > TELEGRAM_MAX_CALLBACK_DATA_BYTES) {
            return TelegramError.CallbackDataTooLong;
        }
        let btn = InlineKeyboardButton{
            text: OwnedBytes.init(alloc), callback_data: OwnedBytes.init(alloc), url: OwnedBytes.init(alloc), is_url: false,
        };
        errdefer btn.deinit();
        appendOwned(&btn.text, text)?;
        appendOwned(&btn.callback_data, callback_data)?;
        return btn;
    }

    pub static fn initUrl(alloc: std.mem.Allocator, text: []const u8, url: []const u8): InlineKeyboardButton ! TelegramError {
        let btn = InlineKeyboardButton{
            text: OwnedBytes.init(alloc), callback_data: OwnedBytes.init(alloc), url: OwnedBytes.init(alloc), is_url: true,
        };
        errdefer btn.deinit();
        appendOwned(&btn.text, text)?;
        appendOwned(&btn.url, url)?;
        return btn;
    }

    pub fn deinit(*_) { _.text.deinit(); _.callback_data.deinit(); _.url.deinit(); }
    ~init() { _.deinit(); }
}

pub struct InlineKeyboardRow {
    pub buttons: ManagedVec<InlineKeyboardButton>,

    pub static fn init(alloc: std.mem.Allocator): InlineKeyboardRow {
        return InlineKeyboardRow{ buttons: ManagedVec<InlineKeyboardButton>.init(alloc) };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.buttons.len) : (i += 1) { _.buttons.buf[i].deinit(); }
        _.buttons.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct InlineKeyboardBuilder {
    alloc: std.mem.Allocator,
    pub rows: ManagedVec<InlineKeyboardRow>,

    pub static fn init(alloc: std.mem.Allocator): InlineKeyboardBuilder {
        return InlineKeyboardBuilder{ alloc: alloc, rows: ManagedVec<InlineKeyboardRow>.init(alloc) };
    }

    pub fn newRow(*_): void ! TelegramError {
        let row = InlineKeyboardRow.init(_.alloc);
        errdefer row.deinit();
        _.rows.push(move row) catch return TelegramError.OutOfMemory;
    }

    fn ensureRow(*_): usize ! TelegramError {
        if (_.rows.len == 0) _.newRow()?;
        return _.rows.len - 1;
    }

    pub fn addCallbackButton(*_, text: []const u8, callback_data: []const u8): void ! TelegramError {
        const r_idx = _.ensureRow()?;
        let btn = InlineKeyboardButton.initCallback(_.alloc, text, callback_data)?;
        errdefer btn.deinit();
        _.rows.buf[r_idx].buttons.push(move btn) catch return TelegramError.OutOfMemory;
    }

    pub fn addUrlButton(*_, text: []const u8, url: []const u8): void ! TelegramError {
        const r_idx = _.ensureRow()?;
        let btn = InlineKeyboardButton.initUrl(_.alloc, text, url)?;
        errdefer btn.deinit();
        _.rows.buf[r_idx].buttons.push(move btn) catch return TelegramError.OutOfMemory;
    }

    pub fn rowCount(): usize { return _.rows.len; }

    pub fn buttonCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.rows.len) : (i += 1) { total += _.rows.buf[i].buttons.len; }
        return total;
    }

    pub fn appendMarkupJson(out: *OwnedBytes): void ! TelegramError {
        appendOwned(out, "{\"inline_keyboard\":[")?;
        let r: usize = 0;
        while (r < _.rows.len) : (r += 1) {
            if (r > 0) appendOwnedByte(out, ',')?;
            appendOwnedByte(out, '[')?;
            const row = _.rows.buf[r];
            let c: usize = 0;
            while (c < row.buttons.len) : (c += 1) {
                if (c > 0) appendOwnedByte(out, ',')?;
                const btn = row.buttons.buf[c];
                appendOwned(out, "{\"text\":")?;
                appendJsonString(out, btn.text.asSlice())?;
                if (btn.is_url) {
                    appendOwned(out, ",\"url\":")?;
                    appendJsonString(out, btn.url.asSlice())?;
                } else {
                    appendOwned(out, ",\"callback_data\":")?;
                    appendJsonString(out, btn.callback_data.asSlice())?;
                }
                appendOwnedByte(out, '}')?;
            }
            appendOwnedByte(out, ']')?;
        }
        appendOwned(out, "]}")?;
    }

    pub fn buildMarkupJson(alloc: std.mem.Allocator): OwnedBytes ! TelegramError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        _.appendMarkupJson(&out)?;
        return out;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.rows.len) : (i += 1) { _.rows.buf[i].deinit(); }
        _.rows.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct TelegramSendOptions {
    pub parse_mode: TelegramParseMode = .Plain,
    pub reply_to_message_id: i64 = 0,
    pub message_thread_id: i64 = 0,
    pub disable_web_page_preview: bool = true,
    pub disable_notification: bool = false,
    pub allow_sending_without_reply: bool = true,
}

pub struct TelegramOutboundBuilder {
    /// Builds a Bot API `sendMessage` JSON payload.
    pub static fn sendMessage(alloc: std.mem.Allocator, chat_id: i64, text: []const u8, opts: TelegramSendOptions, keyboard: (*const InlineKeyboardBuilder)?): OwnedBytes ! TelegramError {
        if (text.len == 0) return TelegramError.EmptyText;
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendOwned(&out, "{\"chat_id\":")?; appendI64(&out, chat_id)?;
        appendOwned(&out, ",\"text\":")?; appendJsonString(&out, text)?;
        const mode_name = opts.parse_mode.apiName();
        if (mode_name.len > 0) { appendOwned(&out, ",\"parse_mode\":")?; appendJsonString(&out, mode_name)?; }
        if (opts.message_thread_id > 0) { appendOwned(&out, ",\"message_thread_id\":")?; appendI64(&out, opts.message_thread_id)?; }
        if (opts.reply_to_message_id > 0) {
            appendOwned(&out, ",\"reply_to_message_id\":")?; appendI64(&out, opts.reply_to_message_id)?;
            if (opts.allow_sending_without_reply && chat_id > 0) appendOwned(&out, ",\"allow_sending_without_reply\":true")?;
        }
        if (opts.disable_web_page_preview) appendOwned(&out, ",\"disable_web_page_preview\":true")?;
        if (opts.disable_notification) appendOwned(&out, ",\"disable_notification\":true")?;
        if (kb := keyboard) {
            if (kb.buttonCount() > 0) { appendOwned(&out, ",\"reply_markup\":")?; kb.appendMarkupJson(&out)?; }
        }
        appendOwnedByte(&out, '}')?;
        return out;
    }

    /// Builds a Bot API `editMessageText` JSON payload for streaming updates.
    pub static fn editMessageText(alloc: std.mem.Allocator, chat_id: i64, message_id: i64, text: []const u8, parse_mode: TelegramParseMode, keyboard: (*const InlineKeyboardBuilder)?): OwnedBytes ! TelegramError {
        if (text.len == 0) return TelegramError.EmptyText;
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        appendOwned(&out, "{\"chat_id\":")?; appendI64(&out, chat_id)?;
        appendOwned(&out, ",\"message_id\":")?; appendI64(&out, message_id)?;
        appendOwned(&out, ",\"text\":")?; appendJsonString(&out, text)?;
        const mode_name = parse_mode.apiName();
        if (mode_name.len > 0) { appendOwned(&out, ",\"parse_mode\":")?; appendJsonString(&out, mode_name)?; }
        if (kb := keyboard) {
            if (kb.buttonCount() > 0) { appendOwned(&out, ",\"reply_markup\":")?; kb.appendMarkupJson(&out)?; }
        }
        appendOwnedByte(&out, '}')?;
        return out;
    }

    /// Builds a Bot API `sendChatAction` JSON payload (`typing`, `upload_document`, etc.).
    pub static fn sendChatAction(alloc: std.mem.Allocator, chat_id: i64, action: TelegramChatAction, message_thread_id: i64): OwnedBytes ! TelegramError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        appendOwned(&out, "{\"chat_id\":")?; appendI64(&out, chat_id)?;
        appendOwned(&out, ",\"action\":")?; appendJsonString(&out, action.apiName())?;
        if (message_thread_id > 0) { appendOwned(&out, ",\"message_thread_id\":")?; appendI64(&out, message_thread_id)?; }
        appendOwnedByte(&out, '}')?;
        return out;
    }

    /// Builds a Bot API `answerCallbackQuery` JSON payload.
    pub static fn answerCallbackQuery(alloc: std.mem.Allocator, callback_query_id: []const u8, text: []const u8, show_alert: bool, cache_time: u32): OwnedBytes ! TelegramError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        appendOwned(&out, "{\"callback_query_id\":")?; appendJsonString(&out, callback_query_id)?;
        if (text.len > 0) { appendOwned(&out, ",\"text\":")?; appendJsonString(&out, text)?; }
        if (show_alert) appendOwned(&out, ",\"show_alert\":true")?;
        if (cache_time > 0) { appendOwned(&out, ",\"cache_time\":")?; appendU64(&out, cache_time as u64)?; }
        appendOwnedByte(&out, '}')?;
        return out;
    }

    /// Splits a long message into `<= max_units` chunks and builds `sendMessage` payloads, attaching `keyboard` to the final chunk.
    pub static fn sendChunkedMessages(alloc: std.mem.Allocator, chat_id: i64, text: []const u8, opts: TelegramSendOptions, max_units: usize, keyboard: (*const InlineKeyboardBuilder)?): TelegramChunkList ! TelegramError {
        let split = splitMessage(alloc, text, max_units)?;
        defer split.deinit();
        let payloads = TelegramChunkList.init(alloc);
        errdefer payloads.deinit();
        let i: usize = 0;
        while (i < split.count()) : (i += 1) {
            const kb_for_chunk = if (i + 1 == split.count()) keyboard else null;
            let payload = TelegramOutboundBuilder.sendMessage(alloc, chat_id, split.at(i), opts, kb_for_chunk)?;
            errdefer payload.deinit();
            payloads.chunks.push(move payload) catch return TelegramError.OutOfMemory;
        }
        return payloads;
    }
}
