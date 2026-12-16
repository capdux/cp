# `@cap/telegram`

纯 CP 实现的 Telegram Bot API 客户端、零拷贝 Webhook `Update` 解析器、常量时间 `X-Telegram-Bot-Api-Secret-Token` 验签器，以及多租户每会话 + 全局令牌桶限流器（替代 `grammy` + `@grammyjs/transformer-throttler`）。

- **零 C/外部依赖**：100% 纯 CP 实现，零 `anyopaque`，零堆内存泄漏。
- **零拷贝 Webhook 解析**：`parseWebhookUpdate` 支持 `message`、`edited_message` 与 `callback_query`，字符串字段直接零拷贝切片引用原始 JSON，同时严格校验 JSON 语法。
- **常量时间密钥校验**：`verifyWebhookSecret` 对 `X-Telegram-Bot-Api-Secret-Token` 执行常量时间比对（空密钥默认拒绝）。
- **Telegram 官方限流模型**：`TelegramRateLimiter` 内置全局 30 req/s 与单会话 1 req/s 双令牌桶（支持 `initCustom` 自定义），原子扣减避免误耗配额，采用 128 槽定长 LRU 表免堆分配。

## 快速上手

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
        let body = buildSendMessageJson(alloc, upd.chat_id, "你好！", TelegramParseMode.MarkdownV2, upd.message_id)?;
        defer alloc.free(body);
    }
}
```

## 核心 API

- `TelegramError`：`InvalidToken` / `InvalidJson` / `RateLimited` / `ApiError` / `NetworkFailed` / `OutOfMemory`
- `TelegramParseMode`：`Plain` / `MarkdownV2` / `Html`
- `TelegramUpdate`：`update_id`、`chat_id`、`user_id`、`message_id`、`username`、`text`、`is_callback_query`、`callback_data`、`chat_type`
- `validateBotToken(token): bool`
- `verifyWebhookSecret(header_val, expected_secret): bool`
- `parseWebhookUpdate(json): TelegramUpdate!`
- `TelegramRateLimiter`：`init()` / `initCustom(...)` / `tryAcquire(chat_id, now_ms)` / `acquireOrError(chat_id, now_ms)` / `retryAfterMs(chat_id, now_ms)` / `reset()`
- `buildSendMessageJson(alloc, chat_id, text, parse_mode, reply_to_msg_id): ([]u8)!`
- `buildGetUpdatesUrl(alloc, token, offset, timeout_sec): ([]u8)!`
- `TelegramBotClient`：`init(token)` / `initWithBaseUrl(token, base_url)` / `buildApiUrl(alloc, method)` / `canSendNow(chat_id, now_ms)` / `retryAfterMs(chat_id, now_ms)` / `buildSendMessage(...)` / `buildGetUpdates(alloc, offset, timeout_sec)`

## 许可证

MIT（对标 [grammy](https://github.com/grammyjs/grammY) 与 [@grammyjs/transformer-throttler](https://github.com/grammyjs/transformer-throttler)）
