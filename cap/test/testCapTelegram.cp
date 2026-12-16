// End-to-end test suite for @cap/telegram (pure-CP Telegram Bot API client,
// zero-copy webhook Update parser, constant-time secret verifier, and per-chat + global rate limiter)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    TelegramError,
    TelegramParseMode,
    TelegramUpdate,
    validateBotToken,
    verifyWebhookSecret,
    parseWebhookUpdate,
    TelegramRateLimiter,
    buildSendMessageJson,
    buildGetUpdatesUrl,
    TelegramBotClient,
} from "@cap/telegram";

test("1. @cap/telegram — parseWebhookUpdate handles message, edited_message, callback_query, and rejects invalid JSON", () => {
    // 1a. Standard text message update (including negative supergroup chat_id)
    const msg_json =
        "{\"update_id\":10001,\"message\":{\"message_id\":42,\"from\":{\"id\":777001,\"is_bot\":false,\"first_name\":\"Alice\",\"username\":\"alice_dev\"},\"chat\":{\"id\":-1009876543210,\"title\":\"OpenClaw\",\"type\":\"supergroup\"},\"date\":1710000000,\"text\":\"/start hello\"}}";
    const upd1 = parseWebhookUpdate(msg_json)?;
    expect_eq(upd1.update_id, 10001 as i64);
    expect_eq(upd1.message_id, 42 as i64);
    expect_eq(upd1.user_id, 777001 as i64);
    expect_eq(upd1.chat_id, -1009876543210 as i64);
    expect(std.mem.eql(u8, upd1.username, "alice_dev")).toBe(true);
    expect(std.mem.eql(u8, upd1.chat_type, "supergroup")).toBe(true);
    expect(std.mem.eql(u8, upd1.text, "/start hello")).toBe(true);
    expect(upd1.is_callback_query).toBe(false);
    expect_eq(upd1.callback_data.len, 0 as usize);

    // 1b. Edited message update
    const edited_json =
        "{\"update_id\":10002,\"edited_message\":{\"message_id\":43,\"from\":{\"id\":555,\"username\":\"bob\"},\"chat\":{\"id\":555,\"type\":\"private\"},\"text\":\"edited text\"}}";
    const upd2 = parseWebhookUpdate(edited_json)?;
    expect_eq(upd2.update_id, 10002 as i64);
    expect_eq(upd2.message_id, 43 as i64);
    expect_eq(upd2.chat_id, 555 as i64);
    expect(std.mem.eql(u8, upd2.username, "bob")).toBe(true);
    expect(std.mem.eql(u8, upd2.chat_type, "private")).toBe(true);
    expect(std.mem.eql(u8, upd2.text, "edited text")).toBe(true);
    expect(upd2.is_callback_query).toBe(false);

    // 1c. callback_query update (keeps callback_query.from, NOT bot's message.from!)
    const cb_json =
        "{\"update_id\":10003,\"callback_query\":{\"id\":\"cb_99\",\"from\":{\"id\":888002,\"username\":\"carol\"},\"message\":{\"message_id\":99,\"from\":{\"id\":111,\"username\":\"my_bot\"},\"chat\":{\"id\":888002,\"type\":\"private\"},\"text\":\"Choose:\"},\"data\":\"action:approve:42\"}}";
    const upd3 = parseWebhookUpdate(cb_json)?;
    expect_eq(upd3.update_id, 10003 as i64);
    expect(upd3.is_callback_query).toBe(true);
    expect_eq(upd3.user_id, 888002 as i64);
    expect(std.mem.eql(u8, upd3.username, "carol")).toBe(true);
    expect_eq(upd3.chat_id, 888002 as i64);
    expect_eq(upd3.message_id, 99 as i64);
    expect(std.mem.eql(u8, upd3.chat_type, "private")).toBe(true);
    expect(std.mem.eql(u8, upd3.text, "Choose:")).toBe(true);
    expect(std.mem.eql(u8, upd3.callback_data, "action:approve:42")).toBe(true);

    // 1d. Invalid JSON rejections
    let bad1 = false;
    let _e1 = parseWebhookUpdate("{not json") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidJson")) {
            bad1 = true;
        }
        TelegramUpdate {}
    };
    expect(bad1).toBe(true);

    let bad2 = false;
    let _e2 = parseWebhookUpdate("{\"message\":{\"text\":\"missing update_id\"}}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidJson")) {
            bad2 = true;
        }
        TelegramUpdate {}
    };
    expect(bad2).toBe(true);

    let bad3 = false;
    let _e3 = parseWebhookUpdate("{\"update_id\":1} trailing") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidJson")) {
            bad3 = true;
        }
        TelegramUpdate {}
    };
    expect(bad3).toBe(true);
});

test("2. @cap/telegram — verifyWebhookSecret constant-time valid and invalid checks", () => {
    expect(verifyWebhookSecret("s3cr3t-tok3n_XYZ", "s3cr3t-tok3n_XYZ")).toBe(true);
    expect(verifyWebhookSecret("s3cr3t-tok3n_XYz", "s3cr3t-tok3n_XYZ")).toBe(false);
    expect(verifyWebhookSecret("s3cr3t-tok3n_XY", "s3cr3t-tok3n_XYZ")).toBe(false);
    expect(verifyWebhookSecret("s3cr3t-tok3n_XYZ!", "s3cr3t-tok3n_XYZ")).toBe(false);
    expect(verifyWebhookSecret("", "s3cr3t-tok3n_XYZ")).toBe(false);
    // Fail-closed when expected_secret is empty
    expect(verifyWebhookSecret("", "")).toBe(false);
    expect(verifyWebhookSecret("anything", "")).toBe(false);
});

test("3. @cap/telegram — TelegramRateLimiter burst, per-chat throttling, global 30 req/s cap, and refill", () => {
    let lim = TelegramRateLimiter.init();

    // Per-chat throttling: chat 100 allows 1st msg at t=1000, blocks 2nd msg at t=1200
    expect(lim.tryAcquire(100, 1000)).toBe(true);
    expect(lim.tryAcquire(100, 1200)).toBe(false);
    expect(lim.retryAfterMs(100, 1200) > 0).toBe(true);

    // Different chat 200 is unaffected at t=1200
    expect(lim.tryAcquire(200, 1200)).toBe(true);
    expect(lim.tryAcquire(200, 1200)).toBe(false);

    // Window refill: after 1000ms (at t=2000), chat 100 refills and succeeds
    expect(lim.tryAcquire(100, 2000)).toBe(true);

    // Global 30 req/s burst across 30 distinct chats at t=5000
    lim.reset();
    let c: i64 = 1;
    while (c <= 30) {
        expect(lim.tryAcquire(c, 5000)).toBe(true);
        c += 1;
    }
    // 31st distinct chat at same millisecond hits global 30 req/s cap
    expect(lim.tryAcquire(31, 5000)).toBe(false);
    expect(lim.retryAfterMs(31, 5000) > 0).toBe(true);

    // After 100ms, global bucket refills ~3 tokens (30/s * 0.1s = 3)
    expect(lim.tryAcquire(31, 5100)).toBe(true);
    expect(lim.tryAcquire(32, 5100)).toBe(true);
    expect(lim.tryAcquire(33, 5100)).toBe(true);
    expect(lim.tryAcquire(34, 5100)).toBe(false);

    // acquireOrError surfaces RateLimited
    let got_rate_limited = false;
    lim.acquireOrError(34, 5100) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "RateLimited")) {
            got_rate_limited = true;
        }
    };
    expect(got_rate_limited).toBe(true);
});

test("4. @cap/telegram — buildSendMessageJson JSON escaping & buildGetUpdatesUrl & TelegramBotClient", () => {
    const alloc = std.heap.page_allocator;

    // 4a. JSON escaping: quotes, backslashes, newlines, tabs, control char, UTF-8
    const raw_text = "Hello \"World\"!\nLine2\t\\ok\x01 🚀你好";
    const json1 = buildSendMessageJson(alloc, -10012345, raw_text, TelegramParseMode.MarkdownV2, 77)?;
    defer alloc.free(json1);
    const expected1 =
        "{\"chat_id\":-10012345,\"text\":\"Hello \\\"World\\\"!\\nLine2\\t\\\\ok\\u0001 🚀你好\",\"parse_mode\":\"MarkdownV2\",\"reply_to_message_id\":77}";
    expect(std.mem.eql(u8, json1, expected1)).toBe(true);

    // 4b. Plain mode with no reply_to_msg_id omits optional fields
    const json2 = buildSendMessageJson(alloc, 42, "simple", TelegramParseMode.Plain, 0)?;
    defer alloc.free(json2);
    expect(std.mem.eql(u8, json2, "{\"chat_id\":42,\"text\":\"simple\"}")).toBe(true);

    // 4c. HTML mode
    const json3 = buildSendMessageJson(alloc, 42, "<b>hi</b>", TelegramParseMode.Html, 0)?;
    defer alloc.free(json3);
    expect(std.mem.eql(u8, json3, "{\"chat_id\":42,\"text\":\"<b>hi</b>\",\"parse_mode\":\"HTML\"}")).toBe(true);

    // 4d. buildGetUpdatesUrl valid & invalid token
    const token = "123456789:AAH-valid_Token_0123456789";
    const url = buildGetUpdatesUrl(alloc, token, 500, 30)?;
    defer alloc.free(url);
    expect(std.mem.eql(u8, url, "https://api.telegram.org/bot123456789:AAH-valid_Token_0123456789/getUpdates?offset=500&timeout=30")).toBe(true);

    expect(validateBotToken(token)).toBe(true);
    expect(validateBotToken("invalid-no-colon")).toBe(false);
    expect(validateBotToken("12345:bad/path")).toBe(false);

    let got_invalid_token = false;
    let _bad_url = buildGetUpdatesUrl(alloc, "bad_token", 0, 10) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidToken")) {
            got_invalid_token = true;
        }
        alloc.dupe(u8, "") catch unreachable
    };
    alloc.free(_bad_url);
    expect(got_invalid_token).toBe(true);

    // 4e. TelegramBotClient init, buildApiUrl, canSendNow
    let client = TelegramBotClient.init(token)?;
    const send_url = client.buildApiUrl(alloc, "sendMessage")?;
    defer alloc.free(send_url);
    expect(std.mem.eql(u8, send_url, "https://api.telegram.org/bot123456789:AAH-valid_Token_0123456789/sendMessage")).toBe(true);

    expect(client.canSendNow(999, 10000)).toBe(true);
    expect(client.canSendNow(999, 10100)).toBe(false);
    expect(client.canSendNow(999, 11000)).toBe(true);
});
