// Type definitions for CP

export error TelegramError { InvalidToken, InvalidJson, RateLimited, ApiError, NetworkFailed, OutOfMemory }

export enum TelegramParseMode {
    Plain,
    MarkdownV2,
    Html
}

export class TelegramUpdate {
    update_id: i64,
    chat_id: i64,
    user_id: i64,
    message_id: i64,
    username: &[]u8,
    text: &[]u8,
    is_callback_query: bool,
    callback_data: &[]u8,
    chat_type: &[]u8,
}

export fn validateBotToken(token: &[]u8): bool;
export fn verifyWebhookSecret(header_val: &[]u8, expected_secret: &[]u8): bool;
export fn isJsonWs(c: u8): bool;
export fn isHexDigit(c: u8): bool;
export class JsonCursor {
    src: &[]u8,
    pos: usize,
    fn skipWs(_: auto);
    fn peek(): u8?;
    fn parseStringSlice(_: auto): !&[]u8;
    fn parseI64(_: auto): !i64;
    fn skipNumber(_: auto): !void;
    fn skipLiteral(_: auto, lit: &[]u8): !void;
    fn skipValue(_: auto, depth: u32): !void;
}

export fn parseUserObject(cursor: &mut JsonCursor, out: &mut TelegramUpdate): !void;
export fn parseChatObject(cursor: &mut JsonCursor, out: &mut TelegramUpdate): !void;
export fn parseMessageObject(cursor: &mut JsonCursor, out: &mut TelegramUpdate, parse_from: bool): !void;
export fn parseCallbackQueryObject(cursor: &mut JsonCursor, out: &mut TelegramUpdate): !void;
export fn parseWebhookUpdate(json: &[]u8): !TelegramUpdate;
export class ChatBucket {
    used: bool,
    chat_id: i64,
    milli_tokens: u64,
    last_refill_ms: i64,
    last_access_ms: i64,
}

export fn refillBucket(milli_tokens: &mut u64, last_refill_ms: &mut i64, max_milli: u64, window_ms: i64, now_ms: i64);
export fn waitMsForOneToken(milli_tokens: u64, max_milli: u64, window_ms: i64): i64;
export class TelegramRateLimiter {
    global_max_milli: u64,
    global_window_ms: i64,
    global_milli_tokens: u64,
    global_last_refill_ms: i64,
    global_initialized: bool,
    chat_max_milli: u64,
    chat_window_ms: i64,
    buckets: [128]ChatBucket,
    fn init(): TelegramRateLimiter;
    fn initCustom(global_burst: u32, global_window_ms: i64, chat_burst: u32, chat_window_ms: i64): TelegramRateLimiter;
    fn findOrCreateChatBucket(_: auto, chat_id: i64, now_ms: i64): usize;
    fn refillAll(_: auto, chat_id: i64, now_ms: i64): usize;
    fn tryAcquire(_: auto, chat_id: i64, now_ms: i64): bool;
    fn acquireOrError(_: auto, chat_id: i64, now_ms: i64): !void;
    fn retryAfterMs(_: auto, chat_id: i64, now_ms: i64): i64;
    fn reset(_: auto);
}

export fn appendU64(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, val: u64): !void;
export fn appendI64(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, val: i64): !void;
export fn hexCharLower(nibble: u8): u8;
export fn appendJsonEscapedString(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn buildSendMessageJson(alloc: std.mem.Allocator, chat_id: i64, text: &[]u8, parse_mode: TelegramParseMode, reply_to_msg_id: i64): ![]u8;
export fn buildGetUpdatesUrl(alloc: std.mem.Allocator, token: &[]u8, offset: i64, timeout_sec: u32): ![]u8;
export fn isValidMethodName(method: &[]u8): bool;
export class TelegramBotClient {
    token: &[]u8,
    base_url: &[]u8,
    limiter: TelegramRateLimiter,
    fn init(token: &[]u8): !TelegramBotClient;
    fn initWithBaseUrl(token: &[]u8, base_url: &[]u8): !TelegramBotClient;
    fn buildApiUrl(alloc: std.mem.Allocator, method: &[]u8): ![]u8;
    fn canSendNow(_: auto, chat_id: i64, now_ms: i64): bool;
    fn retryAfterMs(_: auto, chat_id: i64, now_ms: i64): i64;
    fn buildSendMessage(alloc: std.mem.Allocator, chat_id: i64, text: &[]u8, parse_mode: TelegramParseMode, reply_to_msg_id: i64): ![]u8;
    fn buildGetUpdates(alloc: std.mem.Allocator, offset: i64, timeout_sec: u32): ![]u8;
}

