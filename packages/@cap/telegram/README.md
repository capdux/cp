# `@cap/telegram`

Pure-CP Telegram Bot API client, zero-copy webhook `Update` parser, constant-time `X-Telegram-Bot-Api-Secret-Token` verifier, and multi-tenant per-chat + global token-bucket rate limiter (replaces `grammy` + `@grammyjs/transformer-throttler`).

- **Zero native/C dependencies**: 100% pure CP, zero `anyopaque`, zero heap leaks.
- **Zero-copy webhook parsing**: `parseWebhookUpdate` extracts `message`, `edited_message`, and `callback_query` fields directly as slices over the incoming JSON buffer while strictly validating JSON structure.
- **Constant-time webhook authentication**: `verifyWebhookSecret` validates `X-Telegram-Bot-Api-Secret-Token` in constant time (fail-closed on empty expected secret).
- **Telegram Bot API rate limiting**: `TelegramRateLimiter` enforces both the global 30 req/s ceiling and per-chat 1 req/s ceiling (configurable via `initCustom`), atomically acquiring both buckets with a fixed 128-slot LRU chat table.

## Quick Start

```ts
const std = @import("std");
import {
    TelegramParseMode,
    TelegramBotClient,
    parseWebhookUpdate,
    verifyWebhookSecret,
    buildSendMessageJson,
} from "@cap/telegram";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let client = TelegramBotClient.init("123456:ABC-DEF1234ghIkl-zyx57W2v1u123ew11")?;

    if (!verifyWebhookSecret(header_token, expected_secret)) {
        return;
    }

    let upd = parseWebhookUpdate(webhook_body)?;
    if (client.canSendNow(upd.chat_id, now_ms)) {
        let url = client.buildApiUrl(alloc, "sendMessage")?;
        defer alloc.free(url);
        let body = buildSendMessageJson(alloc, upd.chat_id, "Hello!", TelegramParseMode.MarkdownV2, upd.message_id)?;
        defer alloc.free(body);
    }
}
```

## API

- `TelegramError` — `InvalidToken | InvalidJson | RateLimited | ApiError | NetworkFailed | OutOfMemory`
- `TelegramParseMode` — `Plain | MarkdownV2 | Html`
- `TelegramUpdate` — `update_id`, `chat_id`, `user_id`, `message_id`, `username`, `text`, `is_callback_query`, `callback_data`, `chat_type`
- `validateBotToken(token): bool`
- `verifyWebhookSecret(header_val, expected_secret): bool`
- `parseWebhookUpdate(json): TelegramUpdate!`
- `TelegramRateLimiter.init()` / `initCustom(global_burst, global_window_ms, chat_burst, chat_window_ms)` / `tryAcquire(chat_id, now_ms)` / `acquireOrError(chat_id, now_ms)` / `retryAfterMs(chat_id, now_ms)` / `reset()`
- `buildSendMessageJson(alloc, chat_id, text, parse_mode, reply_to_msg_id): ([]u8)!`
- `buildGetUpdatesUrl(alloc, token, offset, timeout_sec): ([]u8)!`
- `TelegramBotClient.init(token)` / `initWithBaseUrl(token, base_url)` / `buildApiUrl(alloc, method)` / `canSendNow(chat_id, now_ms)` / `retryAfterMs(chat_id, now_ms)` / `buildSendMessage(...)` / `buildGetUpdates(alloc, offset, timeout_sec)`

## License

MIT (Inspired by [grammy](https://github.com/grammyjs/grammY) & [@grammyjs/transformer-throttler](https://github.com/grammyjs/transformer-throttler))
