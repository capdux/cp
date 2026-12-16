// Source: grammy (MIT) + @grammyjs/transformer-throttler (MIT)
// @cap/telegram — Pure-CP Telegram Bot API client, zero-copy webhook Update parser,
// constant-time X-Telegram-Bot-Api-Secret-Token verifier, and multi-tenant per-chat + global
// token-bucket rate limiter.

const std = @import("std");

pub err TelegramError {
    InvalidToken,
    InvalidJson,
    RateLimited,
    ApiError,
    NetworkFailed,
    OutOfMemory,
}

pub enum TelegramParseMode {
    Plain,
    MarkdownV2,
    Html,
}

/// Zero-copy representation of a parsed Telegram Bot API `Update`.
/// String slices borrow directly from the input webhook JSON payload.
pub struct TelegramUpdate {
    update_id: i64 = 0,
    chat_id: i64 = 0,
    user_id: i64 = 0,
    message_id: i64 = 0,
    username: []const u8 = "",
    text: []const u8 = "",
    is_callback_query: bool = false,
    callback_data: []const u8 = "",
    chat_type: []const u8 = "",
}

// ============================================================================
// Token Validation & Webhook Secret Verification
// ============================================================================

/// Validate a Telegram Bot API token (`<numeric_bot_id>:<secret>`).
/// Rejects empty parts, whitespace, control characters, and URL-breaking delimiters.
pub fn validateBotToken(token: []const u8): bool {
    if (token.len < 3) {
        return false;
    }
    let colon_idx: usize = 0;
    let found_colon = false;
    let i: usize = 0;
    while (i < token.len) {
        let c = token[i];
        if (c == ':') {
            if (found_colon) {
                return false;
            }
            colon_idx = i;
            found_colon = true;
        } else if (!found_colon) {
            if (c < '0' || c > '9') {
                return false;
            }
        } else {
            if (c <= 0x20 || c >= 0x7f || c == '/' || c == '?' || c == '#' || c == '&' || c == '\\' || c == '@') {
                return false;
            }
        }
        i += 1;
    }
    if (!found_colon || colon_idx == 0 || colon_idx + 1 >= token.len) {
        return false;
    }
    return true;
}

/// Constant-time verification of the `X-Telegram-Bot-Api-Secret-Token` HTTP header.
/// Fails closed if `expected_secret` is empty.
pub fn verifyWebhookSecret(header_val: []const u8, expected_secret: []const u8): bool {
    if (expected_secret.len == 0) {
        return false;
    }
    let diff: u8 = if (header_val.len == expected_secret.len) 0 else 1;
    let i: usize = 0;
    while (i < expected_secret.len) {
        let b: u8 = if (i < header_val.len) header_val[i] else 0;
        diff |= expected_secret[i] ^ b;
        i += 1;
    }
    return diff == 0;
}

// ============================================================================
// Lightweight Zero-Copy Webhook Update JSON Parser
// ============================================================================

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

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
            return TelegramError.InvalidJson;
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
            if (c < 0x20) {
                return TelegramError.InvalidJson;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) {
                    return TelegramError.InvalidJson;
                }
                let esc = _.src[_.pos];
                if (esc == 'u') {
                    if (_.pos + 4 >= _.src.len) {
                        return TelegramError.InvalidJson;
                    }
                    let h: usize = 1;
                    while (h <= 4) {
                        if (!isHexDigit(_.src[_.pos + h])) {
                            return TelegramError.InvalidJson;
                        }
                        h += 1;
                    }
                    _.pos += 5;
                } else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                    _.pos += 1;
                } else {
                    return TelegramError.InvalidJson;
                }
            } else {
                _.pos += 1;
            }
        }
        return TelegramError.InvalidJson;
    }

    fn parseI64(*_): i64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return TelegramError.InvalidJson;
        }
        let neg = false;
        if (_.src[_.pos] == '-') {
            neg = true;
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return TelegramError.InvalidJson;
        }
        let acc: u64 = 0;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            let digit: u64 = (_.src[_.pos] - '0') as u64;
            if (acc > 922337203685477580) {
                return TelegramError.InvalidJson;
            }
            acc = acc * 10 + digit;
            _.pos += 1;
        }
        if (_.pos < _.src.len && (_.src[_.pos] == '.' || _.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            return TelegramError.InvalidJson;
        }
        if (neg) {
            if (acc > 9223372036854775808) {
                return TelegramError.InvalidJson;
            }
            if (acc == 9223372036854775808) {
                return -9223372036854775808;
            }
            return -(acc as i64);
        }
        if (acc > 9223372036854775807) {
            return TelegramError.InvalidJson;
        }
        return acc as i64;
    }

    fn skipNumber(*_): void! {
        if (_.pos < _.src.len && _.src[_.pos] == '-') {
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return TelegramError.InvalidJson;
        }
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return TelegramError.InvalidJson;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                _.pos += 1;
            }
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return TelegramError.InvalidJson;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
    }

    fn skipLiteral(*_, lit: []const u8): void! {
        if (_.pos + lit.len > _.src.len) {
            return TelegramError.InvalidJson;
        }
        if (!std.mem.eql(u8, _.src[_.pos..(_.pos + lit.len)], lit)) {
            return TelegramError.InvalidJson;
        }
        _.pos += lit.len;
    }

    fn skipValue(*_, depth: u32): void! {
        if (depth > 32) {
            return TelegramError.InvalidJson;
        }
        _.skipWs();
        if (_.pos >= _.src.len) {
            return TelegramError.InvalidJson;
        }
        let c = _.src[_.pos];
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
                    return TelegramError.InvalidJson;
                }
                _.pos += 1;
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return TelegramError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                } else if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                } else {
                    return TelegramError.InvalidJson;
                }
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
                    return TelegramError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                } else if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                } else {
                    return TelegramError.InvalidJson;
                }
            }
        }
        if (c == 't') {
            _.skipLiteral("true")?;
            return;
        }
        if (c == 'f') {
            _.skipLiteral("false")?;
            return;
        }
        if (c == 'n') {
            _.skipLiteral("null")?;
            return;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            _.skipNumber()?;
            return;
        }
        return TelegramError.InvalidJson;
    }
}

fn parseUserObject(cursor: *JsonCursor, out: *TelegramUpdate): void! {
    cursor.skipWs();
    if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != '{') {
        return TelegramError.InvalidJson;
    }
    cursor.pos += 1;
    cursor.skipWs();
    if (cursor.pos < cursor.src.len && cursor.src[cursor.pos] == '}') {
        cursor.pos += 1;
        return;
    }
    while (true) {
        let key = cursor.parseStringSlice()?;
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != ':') {
            return TelegramError.InvalidJson;
        }
        cursor.pos += 1;
        cursor.skipWs();
        if (std.mem.eql(u8, key, "id")) {
            out.user_id = cursor.parseI64()?;
        } else if (std.mem.eql(u8, key, "username")) {
            out.username = cursor.parseStringSlice()?;
        } else {
            cursor.skipValue(1)?;
        }
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len) {
            return TelegramError.InvalidJson;
        }
        if (cursor.src[cursor.pos] == ',') {
            cursor.pos += 1;
        } else if (cursor.src[cursor.pos] == '}') {
            cursor.pos += 1;
            return;
        } else {
            return TelegramError.InvalidJson;
        }
    }
}

fn parseChatObject(cursor: *JsonCursor, out: *TelegramUpdate): void! {
    cursor.skipWs();
    if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != '{') {
        return TelegramError.InvalidJson;
    }
    cursor.pos += 1;
    cursor.skipWs();
    if (cursor.pos < cursor.src.len && cursor.src[cursor.pos] == '}') {
        cursor.pos += 1;
        return;
    }
    while (true) {
        let key = cursor.parseStringSlice()?;
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != ':') {
            return TelegramError.InvalidJson;
        }
        cursor.pos += 1;
        cursor.skipWs();
        if (std.mem.eql(u8, key, "id")) {
            out.chat_id = cursor.parseI64()?;
        } else if (std.mem.eql(u8, key, "type")) {
            out.chat_type = cursor.parseStringSlice()?;
        } else {
            cursor.skipValue(1)?;
        }
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len) {
            return TelegramError.InvalidJson;
        }
        if (cursor.src[cursor.pos] == ',') {
            cursor.pos += 1;
        } else if (cursor.src[cursor.pos] == '}') {
            cursor.pos += 1;
            return;
        } else {
            return TelegramError.InvalidJson;
        }
    }
}

fn parseMessageObject(cursor: *JsonCursor, out: *TelegramUpdate, parse_from: bool): void! {
    cursor.skipWs();
    if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != '{') {
        return TelegramError.InvalidJson;
    }
    cursor.pos += 1;
    cursor.skipWs();
    if (cursor.pos < cursor.src.len && cursor.src[cursor.pos] == '}') {
        cursor.pos += 1;
        return;
    }
    while (true) {
        let key = cursor.parseStringSlice()?;
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != ':') {
            return TelegramError.InvalidJson;
        }
        cursor.pos += 1;
        cursor.skipWs();
        if (std.mem.eql(u8, key, "message_id")) {
            out.message_id = cursor.parseI64()?;
        } else if (std.mem.eql(u8, key, "from") && parse_from) {
            parseUserObject(cursor, out)?;
        } else if (std.mem.eql(u8, key, "chat")) {
            parseChatObject(cursor, out)?;
        } else if (std.mem.eql(u8, key, "text")) {
            out.text = cursor.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "caption")) {
            let cap = cursor.parseStringSlice()?;
            if (out.text.len == 0) {
                out.text = cap;
            }
        } else {
            cursor.skipValue(1)?;
        }
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len) {
            return TelegramError.InvalidJson;
        }
        if (cursor.src[cursor.pos] == ',') {
            cursor.pos += 1;
        } else if (cursor.src[cursor.pos] == '}') {
            cursor.pos += 1;
            return;
        } else {
            return TelegramError.InvalidJson;
        }
    }
}

fn parseCallbackQueryObject(cursor: *JsonCursor, out: *TelegramUpdate): void! {
    cursor.skipWs();
    if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != '{') {
        return TelegramError.InvalidJson;
    }
    cursor.pos += 1;
    cursor.skipWs();
    if (cursor.pos < cursor.src.len && cursor.src[cursor.pos] == '}') {
        cursor.pos += 1;
        return;
    }
    while (true) {
        let key = cursor.parseStringSlice()?;
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != ':') {
            return TelegramError.InvalidJson;
        }
        cursor.pos += 1;
        cursor.skipWs();
        if (std.mem.eql(u8, key, "from")) {
            parseUserObject(cursor, out)?;
        } else if (std.mem.eql(u8, key, "data")) {
            out.callback_data = cursor.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "message")) {
            // In callback_query, `message.from` is the bot itself; keep `callback_query.from`.
            parseMessageObject(cursor, out, false)?;
        } else {
            cursor.skipValue(1)?;
        }
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len) {
            return TelegramError.InvalidJson;
        }
        if (cursor.src[cursor.pos] == ',') {
            cursor.pos += 1;
        } else if (cursor.src[cursor.pos] == '}') {
            cursor.pos += 1;
            return;
        } else {
            return TelegramError.InvalidJson;
        }
    }
}

/// Zero-copy parser for Telegram Bot API webhook `Update` JSON payloads.
/// Supports `message`, `edited_message`, and `callback_query`.
/// Rejects malformed JSON or objects missing `update_id` with `TelegramError.InvalidJson`.
pub fn parseWebhookUpdate(json: []const u8): TelegramUpdate! {
    let cursor = JsonCursor { src: json, pos: 0 };
    cursor.skipWs();
    if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != '{') {
        return TelegramError.InvalidJson;
    }
    cursor.pos += 1;
    cursor.skipWs();
    if (cursor.pos < cursor.src.len && cursor.src[cursor.pos] == '}') {
        // Empty object has no update_id
        return TelegramError.InvalidJson;
    }

    let out = TelegramUpdate {};
    let has_update_id = false;

    while (true) {
        let key = cursor.parseStringSlice()?;
        cursor.skipWs();
        if (cursor.pos >= cursor.src.len || cursor.src[cursor.pos] != ':') {
            return TelegramError.InvalidJson;
        }
        cursor.pos += 1;
        cursor.skipWs();

        if (std.mem.eql(u8, key, "update_id")) {
            out.update_id = cursor.parseI64()?;
            has_update_id = true;
        } else if (std.mem.eql(u8, key, "message") || std.mem.eql(u8, key, "edited_message")) {
            parseMessageObject(&cursor, &out, true)?;
        } else if (std.mem.eql(u8, key, "callback_query")) {
            out.is_callback_query = true;
            parseCallbackQueryObject(&cursor, &out)?;
        } else {
            cursor.skipValue(0)?;
        }

        cursor.skipWs();
        if (cursor.pos >= cursor.src.len) {
            return TelegramError.InvalidJson;
        }
        if (cursor.src[cursor.pos] == ',') {
            cursor.pos += 1;
        } else if (cursor.src[cursor.pos] == '}') {
            cursor.pos += 1;
            break;
        } else {
            return TelegramError.InvalidJson;
        }
    }

    cursor.skipWs();
    if (cursor.pos != cursor.src.len || !has_update_id) {
        return TelegramError.InvalidJson;
    }
    return out;
}

// ============================================================================
// Per-Chat + Global Token-Bucket Rate Limiter (@grammyjs/transformer-throttler)
// ============================================================================

const MILLI_UNIT: u64 = 1000;
const MAX_TRACKED_CHATS: usize = 128;

struct ChatBucket {
    used: bool = false,
    chat_id: i64 = 0,
    milli_tokens: u64 = 0,
    last_refill_ms: i64 = 0,
    last_access_ms: i64 = 0,
}

fn refillBucket(milli_tokens: *u64, last_refill_ms: *i64, max_milli: u64, window_ms: i64, now_ms: i64) {
    if (now_ms <= last_refill_ms.*) {
        return;
    }
    let elapsed: u64 = (now_ms - last_refill_ms.*) as u64;
    let win: u64 = if (window_ms > 0) (window_ms as u64) else 1;
    if (elapsed >= win) {
        milli_tokens.* = max_milli;
        last_refill_ms.* = now_ms;
        return;
    }
    let added: u64 = (elapsed * max_milli) / win;
    if (added > 0) {
        let next = milli_tokens.* + added;
        if (next >= max_milli) {
            milli_tokens.* = max_milli;
            last_refill_ms.* = now_ms;
        } else {
            milli_tokens.* = next;
            let consumed_ms: u64 = (added * win) / max_milli;
            if (consumed_ms > 0) {
                last_refill_ms.* += consumed_ms as i64;
            } else {
                last_refill_ms.* = now_ms;
            }
        }
    }
}

fn waitMsForOneToken(milli_tokens: u64, max_milli: u64, window_ms: i64): i64 {
    if (milli_tokens >= MILLI_UNIT) {
        return 0;
    }
    if (max_milli == 0 || window_ms <= 0) {
        return 1000;
    }
    let deficit: u64 = MILLI_UNIT - milli_tokens;
    let win: u64 = window_ms as u64;
    // Ceiling division: ceil(deficit * win / max_milli)
    let wait_ms: u64 = (deficit * win + max_milli - 1) / max_milli;
    return if (wait_ms == 0) 1 else (wait_ms as i64);
}

/// Multi-tenant safe token-bucket rate limiter enforcing Telegram Bot API limits:
/// - Global cap: 30 requests / second across all chats
/// - Per-chat cap: 1 request / second per chat (configurable via `initCustom`)
/// Uses a fixed 128-slot LRU table (zero heap allocation, zero leak risk).
pub struct TelegramRateLimiter {
    global_max_milli: u64 = 30 * MILLI_UNIT,
    global_window_ms: i64 = 1000,
    global_milli_tokens: u64 = 30 * MILLI_UNIT,
    global_last_refill_ms: i64 = 0,
    global_initialized: bool = false,
    chat_max_milli: u64 = 1 * MILLI_UNIT,
    chat_window_ms: i64 = 1000,
    buckets: [128]ChatBucket = undefined,

    /// Create a rate limiter with Telegram Bot API defaults (30 req/s global, 1 req/s per chat).
    pub static fn init(): TelegramRateLimiter {
        return TelegramRateLimiter.initCustom(30, 1000, 1, 1000);
    }

    /// Create a rate limiter with custom burst capacities and refill windows (in milliseconds).
    pub static fn initCustom(
        global_burst: u32,
        global_window_ms: i64,
        chat_burst: u32,
        chat_window_ms: i64,
    ): TelegramRateLimiter {
        let g_max: u64 = (if (global_burst > 0) global_burst else 1) as u64 * MILLI_UNIT;
        let c_max: u64 = (if (chat_burst > 0) chat_burst else 1) as u64 * MILLI_UNIT;
        let g_win: i64 = if (global_window_ms > 0) global_window_ms else 1000;
        let c_win: i64 = if (chat_window_ms > 0) chat_window_ms else 1000;
        let lim = TelegramRateLimiter {
            global_max_milli: g_max,
            global_window_ms: g_win,
            global_milli_tokens: g_max,
            global_last_refill_ms: 0,
            global_initialized: false,
            chat_max_milli: c_max,
            chat_window_ms: c_win,
            buckets: undefined,
        };
        let i: usize = 0;
        while (i < MAX_TRACKED_CHATS) {
            lim.buckets[i] = ChatBucket {};
            i += 1;
        }
        return lim;
    }

    fn findOrCreateChatBucket(*_, chat_id: i64, now_ms: i64): usize {
        let free_idx: usize? = null;
        let oldest_idx: usize = 0;
        let oldest_ts: i64 = 9223372036854775807;

        let i: usize = 0;
        while (i < MAX_TRACKED_CHATS) {
            if (_.buckets[i].used) {
                if (_.buckets[i].chat_id == chat_id) {
                    _.buckets[i].last_access_ms = now_ms;
                    return i;
                }
                if (_.buckets[i].last_access_ms < oldest_ts) {
                    oldest_ts = _.buckets[i].last_access_ms;
                    oldest_idx = i;
                }
            } else if (free_idx == null) {
                free_idx = i;
            }
            i += 1;
        }

        let slot: usize = free_idx orelse oldest_idx;
        _.buckets[slot] = ChatBucket {
            used: true,
            chat_id: chat_id,
            milli_tokens: _.chat_max_milli,
            last_refill_ms: now_ms,
            last_access_ms: now_ms,
        };
        return slot;
    }

    fn refillAll(*_, chat_id: i64, now_ms: i64): usize {
        if (!_.global_initialized) {
            _.global_initialized = true;
            _.global_last_refill_ms = now_ms;
            _.global_milli_tokens = _.global_max_milli;
        } else {
            refillBucket(&_.global_milli_tokens, &_.global_last_refill_ms, _.global_max_milli, _.global_window_ms, now_ms);
        }
        let slot = _.findOrCreateChatBucket(chat_id, now_ms);
        refillBucket(&_.buckets[slot].milli_tokens, &_.buckets[slot].last_refill_ms, _.chat_max_milli, _.chat_window_ms, now_ms);
        return slot;
    }

    /// Attempt to consume 1 global token and 1 per-chat token at timestamp `now_ms`.
    /// Atomic: if either bucket lacks a token, neither bucket is decremented.
    pub fn tryAcquire(*_, chat_id: i64, now_ms: i64): bool {
        let slot = _.refillAll(chat_id, now_ms);
        if (_.global_milli_tokens < MILLI_UNIT || _.buckets[slot].milli_tokens < MILLI_UNIT) {
            return false;
        }
        _.global_milli_tokens -= MILLI_UNIT;
        _.buckets[slot].milli_tokens -= MILLI_UNIT;
        return true;
    }

    /// Like `tryAcquire`, returning `TelegramError.RateLimited` when throttled.
    pub fn acquireOrError(*_, chat_id: i64, now_ms: i64): void! {
        if (!_.tryAcquire(chat_id, now_ms)) {
            return TelegramError.RateLimited;
        }
    }

    /// Return milliseconds to wait before `chat_id` can send again (0 if allowed now).
    pub fn retryAfterMs(*_, chat_id: i64, now_ms: i64): i64 {
        let slot = _.refillAll(chat_id, now_ms);
        let g_wait = waitMsForOneToken(_.global_milli_tokens, _.global_max_milli, _.global_window_ms);
        let c_wait = waitMsForOneToken(_.buckets[slot].milli_tokens, _.chat_max_milli, _.chat_window_ms);
        return if (g_wait > c_wait) g_wait else c_wait;
    }

    /// Reset all global and per-chat rate limit buckets to full capacity.
    pub fn reset(*_) {
        _.global_milli_tokens = _.global_max_milli;
        _.global_last_refill_ms = 0;
        _.global_initialized = false;
        let i: usize = 0;
        while (i < MAX_TRACKED_CHATS) {
            _.buckets[i] = ChatBucket {};
            i += 1;
        }
    }
}

// ============================================================================
// JSON Payload & Bot API URL Builders
// ============================================================================

fn appendU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, val: u64): void! {
    let buf: [24]u8 = undefined;
    let n: usize = 0;
    let v = val;
    if (v == 0) {
        out.append(alloc, '0') catch return TelegramError.OutOfMemory;
        return;
    }
    while (v > 0) {
        buf[n] = ('0' as u8) + ((v % 10) as u8);
        v = v / 10;
        n += 1;
    }
    let i: usize = n;
    while (i > 0) {
        i -= 1;
        out.append(alloc, buf[i]) catch return TelegramError.OutOfMemory;
    }
}

fn appendI64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, val: i64): void! {
    if (val < 0) {
        out.append(alloc, '-') catch return TelegramError.OutOfMemory;
        if (val == -9223372036854775808) {
            out.appendSlice(alloc, "9223372036854775808") catch return TelegramError.OutOfMemory;
            return;
        }
        appendU64(out, alloc, (-val) as u64)?;
        return;
    }
    appendU64(out, alloc, val as u64)?;
}

fn hexCharLower(nibble: u8): u8 {
    return if (nibble < 10) ('0' + nibble) else ('a' + (nibble - 10));
}

fn appendJsonEscapedString(out: *std.ArrayList(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    out.append(alloc, '"') catch return TelegramError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return TelegramError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return TelegramError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return TelegramError.OutOfMemory;
        } else if (c == 0x0c) {
            out.appendSlice(alloc, "\\f") catch return TelegramError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return TelegramError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return TelegramError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return TelegramError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = undefined;
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            esc[4] = hexCharLower((c >> 4) & 0x0f);
            esc[5] = hexCharLower(c & 0x0f);
            out.appendSlice(alloc, esc[0..6]) catch return TelegramError.OutOfMemory;
        } else {
            // Standard ASCII and multi-byte UTF-8 pass through verbatim
            out.append(alloc, c) catch return TelegramError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return TelegramError.OutOfMemory;
}

/// Build a JSON request body for Telegram Bot API `sendMessage`.
/// Properly escapes quotes, backslashes, control characters, and preserves UTF-8 verbatim.
/// Caller owns returned slice (`alloc.free(res)`).
pub fn buildSendMessageJson(
    alloc: std.mem.Allocator,
    chat_id: i64,
    text: []const u8,
    parse_mode: TelegramParseMode,
    reply_to_msg_id: i64,
): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"chat_id\":") catch return TelegramError.OutOfMemory;
    appendI64(&out, alloc, chat_id)?;
    out.appendSlice(alloc, ",\"text\":") catch return TelegramError.OutOfMemory;
    appendJsonEscapedString(&out, alloc, text)?;

    if (parse_mode == TelegramParseMode.MarkdownV2) {
        out.appendSlice(alloc, ",\"parse_mode\":\"MarkdownV2\"") catch return TelegramError.OutOfMemory;
    } else if (parse_mode == TelegramParseMode.Html) {
        out.appendSlice(alloc, ",\"parse_mode\":\"HTML\"") catch return TelegramError.OutOfMemory;
    }

    if (reply_to_msg_id > 0) {
        out.appendSlice(alloc, ",\"reply_to_message_id\":") catch return TelegramError.OutOfMemory;
        appendI64(&out, alloc, reply_to_msg_id)?;
    }

    out.append(alloc, '}') catch return TelegramError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return TelegramError.OutOfMemory;
}

/// Build a Telegram Bot API `getUpdates` long-polling URL.
/// Caller owns returned slice (`alloc.free(url)`).
pub fn buildGetUpdatesUrl(
    alloc: std.mem.Allocator,
    token: []const u8,
    offset: i64,
    timeout_sec: u32,
): ([]u8)! {
    if (!validateBotToken(token)) {
        return TelegramError.InvalidToken;
    }
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "https://api.telegram.org/bot") catch return TelegramError.OutOfMemory;
    out.appendSlice(alloc, token) catch return TelegramError.OutOfMemory;
    out.appendSlice(alloc, "/getUpdates?offset=") catch return TelegramError.OutOfMemory;
    appendI64(&out, alloc, offset)?;
    out.appendSlice(alloc, "&timeout=") catch return TelegramError.OutOfMemory;
    appendU64(&out, alloc, timeout_sec as u64)?;

    return out.toOwnedSlice(alloc) catch return TelegramError.OutOfMemory;
}

// ============================================================================
// TelegramBotClient
// ============================================================================

fn isValidMethodName(method: []const u8): bool {
    if (method.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < method.len) {
        let c = method[i];
        let ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// High-level Telegram Bot API client combining token validation, URL construction,
/// payload serialization, and integrated per-chat + global rate limiting.
pub struct TelegramBotClient {
    token: []const u8,
    base_url: []const u8,
    limiter: TelegramRateLimiter,

    /// Initialize a client against `https://api.telegram.org`.
    pub static fn init(token: []const u8): TelegramBotClient! {
        return TelegramBotClient.initWithBaseUrl(token, "https://api.telegram.org");
    }

    /// Initialize a client against a custom Bot API server base URL (e.g. local Bot API server).
    pub static fn initWithBaseUrl(token: []const u8, base_url: []const u8): TelegramBotClient! {
        if (!validateBotToken(token)) {
            return TelegramError.InvalidToken;
        }
        if (base_url.len == 0) {
            return TelegramError.ApiError;
        }
        return TelegramBotClient {
            token: token,
            base_url: base_url,
            limiter: TelegramRateLimiter.init(),
        };
    }

    /// Construct `<base_url>/bot<token>/<method>`. Caller owns returned slice (`alloc.free(url)`).
    pub fn buildApiUrl(alloc: std.mem.Allocator, method: []const u8): ([]u8)! {
        if (!isValidMethodName(method)) {
            return TelegramError.ApiError;
        }
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, _.base_url) catch return TelegramError.OutOfMemory;
        if (_.base_url[_.base_url.len - 1] != '/') {
            out.append(alloc, '/') catch return TelegramError.OutOfMemory;
        }
        out.appendSlice(alloc, "bot") catch return TelegramError.OutOfMemory;
        out.appendSlice(alloc, _.token) catch return TelegramError.OutOfMemory;
        out.append(alloc, '/') catch return TelegramError.OutOfMemory;
        out.appendSlice(alloc, method) catch return TelegramError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return TelegramError.OutOfMemory;
    }

    /// Check and acquire rate-limit quota for sending to `chat_id` at timestamp `now_ms`.
    pub fn canSendNow(*_, chat_id: i64, now_ms: i64): bool {
        return _.limiter.tryAcquire(chat_id, now_ms);
    }

    /// Return milliseconds until `chat_id` can send again (0 if allowed now).
    pub fn retryAfterMs(*_, chat_id: i64, now_ms: i64): i64 {
        return _.limiter.retryAfterMs(chat_id, now_ms);
    }

    /// Convenience helper to serialize a `sendMessage` JSON body.
    pub fn buildSendMessage(
        alloc: std.mem.Allocator,
        chat_id: i64,
        text: []const u8,
        parse_mode: TelegramParseMode,
        reply_to_msg_id: i64,
    ): ([]u8)! {
        return buildSendMessageJson(alloc, chat_id, text, parse_mode, reply_to_msg_id);
    }

    /// Convenience helper to construct a `getUpdates` URL using this client's `base_url` and `token`.
    pub fn buildGetUpdates(alloc: std.mem.Allocator, offset: i64, timeout_sec: u32): ([]u8)! {
        let base = _.buildApiUrl(alloc, "getUpdates")?;
        defer alloc.free(base);

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, base) catch return TelegramError.OutOfMemory;
        out.appendSlice(alloc, "?offset=") catch return TelegramError.OutOfMemory;
        appendI64(&out, alloc, offset)?;
        out.appendSlice(alloc, "&timeout=") catch return TelegramError.OutOfMemory;
        appendU64(&out, alloc, timeout_sec as u64)?;
        return out.toOwnedSlice(alloc) catch return TelegramError.OutOfMemory;
    }
}
