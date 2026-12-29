// Comprehensive standalone 0-leak verification suite for @agent/channel global IM adapters:
//   1. Telegram (`packages/@agent/channel/src/im/telegram.cp`)
//   2. Slack    (`packages/@agent/channel/src/im/slack.cp`)
//   3. Discord  (`packages/@agent/channel/src/im/discord.cp`)
//
// Runs inside `fn main()!` with `std.heap.DebugAllocator(.{})` asserting 0 memory leaks.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { JSON } from "cap:json";
import * as tg from "../../packages/@agent/channel/src/im/telegram.cp";
import * as sl from "../../packages/@agent/channel/src/im/slack.cp";
import * as dc from "../../packages/@agent/channel/src/im/discord.cp";

fn assertTrue(cond: bool, msg: []const u8)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.TestAssertionFailed;
    }
}

fn assertStrEq(actual: []const u8, expected: []const u8, msg: []const u8)! {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT STR EQ FAILED ({s}):\n  actual:   '{s}'\n  expected: '{s}'\n", .{ msg, actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertValidJson(alloc: std.mem.Allocator, raw: []const u8, label: []const u8)! {
    let parse_arena = std.heap.ArenaAllocator.init(alloc);
    defer parse_arena.deinit();
    const val = JSON.parse(parse_arena.allocator(), raw) catch {
        std.debug.print("INVALID JSON ({s}): {s}\n", .{ label, raw });
        return error.InvalidJsonOutput;
    };
    * = val;
}

// ============================================================================
// 1. Telegram Production Verification
// ============================================================================

fn testTelegram(alloc: std.mem.Allocator)! {
    // 1.1 Config validation, allowlist & token redaction
    const allowed_chats: [1]i64 = [-1001234567890];
    const allowed_users: [1]i64 = [42001];
    const cfg = tg.TelegramConfig{
        bot_token: "123456:ABC-DEF1234ghIkl-zyx57W2v1u123ew11",
        secret_token: "tg_secret_token-2026_OK",
        bot_username: "CapFlowBot",
        allowed_chat_ids: allowed_chats[0..],
        allowed_user_ids: allowed_users[0..],
        parse_mode: .MarkdownV2,
        max_chunk_bytes: 4096,
    };
    cfg.validate()?;
    assertTrue(cfg.isChatAllowed(-1001234567890), "tg allowed chat")?;
    assertTrue(!cfg.isChatAllowed(99999), "tg disallowed chat")?;
    assertTrue(cfg.isUserAllowed(42001), "tg allowed user")?;
    assertTrue(!cfg.isUserAllowed(0), "tg user 0 rejected")?;

    let ep = cfg.apiEndpoint(alloc, "sendMessage")?;
    defer ep.deinit();
    assertStrEq(
        ep.asSlice(),
        "https://api.telegram.org/bot123456:ABC-DEF1234ghIkl-zyx57W2v1u123ew11/sendMessage",
        "tg apiEndpoint",
    )?;

    let redacted = cfg.redactBotToken(alloc, "GET https://api.telegram.org/bot123456:ABC-DEF1234ghIkl-zyx57W2v1u123ew11/getFile failed")?;
    defer redacted.deinit();
    assertTrue(std.mem.indexOf(u8, redacted.asSlice(), "ABC-DEF") == null, "tg token redacted")?;
    assertTrue(std.mem.indexOf(u8, redacted.asSlice(), "[redacted]") != null, "tg redacted marker")?;

    // 1.2 Constant-time secret token verification
    const verifier = tg.TelegramWebhookVerifier.init(cfg.secret_token);
    assertTrue(verifier.verify("tg_secret_token-2026_OK"), "tg secret valid")?;
    assertTrue(!verifier.verify("tg_secret_token-2026_NO"), "tg secret mismatch")?;
    assertTrue(!verifier.verify("short"), "tg secret wrong length")?;
    assertTrue(!verifier.verify(""), "tg secret empty")?;
    assertTrue(!tg.TelegramWebhookVerifier.isValidSecretTokenFormat("bad token with space!"), "tg secret bad format")?;

    // 1.3 Update message parsing (thread, reply_to, entities, document, photo, slash command)
    const msg_json =
        "{\"update_id\":88001,\"message\":{\"message_id\":501,\"message_thread_id\":77,\"date\":1735000000," ++
        "\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\",\"title\":\"CapFlow Ops\",\"is_forum\":true}," ++
        "\"from\":{\"id\":42001,\"is_bot\":false,\"first_name\":\"Alice\",\"last_name\":\"Lin\",\"username\":\"alicelin\"}," ++
        "\"text\":\"/model@CapFlowBot claude-3.7-sonnet\"," ++
        "\"reply_to_message\":{\"message_id\":499,\"from\":{\"id\":99},\"text\":\"prev msg\"}," ++
        "\"entities\":[{\"type\":\"bot_command\",\"offset\":0,\"length\":17}]," ++
        "\"document\":{\"file_id\":\"doc-1\",\"file_unique_id\":\"u-doc-1\",\"file_name\":\"../../etc/report.pdf\",\"mime_type\":\"application/pdf\",\"file_size\":4096}," ++
        "\"photo\":[{\"file_id\":\"ph-sm\",\"file_unique_id\":\"u1\",\"width\":90,\"height\":90,\"file_size\":1024}," ++
        "{\"file_id\":\"ph-lg\",\"file_unique_id\":\"u2\",\"width\":1280,\"height\":720,\"file_size\":85000}]}}";

    let upd = tg.TelegramUpdateParser.parseWithBotUsername(alloc, msg_json, "CapFlowBot")?;
    defer upd.deinit();
    assertTrue(upd.update_id == 88001, "tg update_id")?;
    assertTrue(upd.kind == .Message && upd.has_message, "tg kind Message")?;
    assertTrue(upd.message.message_id == 501, "tg message_id")?;
    assertTrue(upd.message.has_thread_id && upd.message.message_thread_id == 77, "tg thread_id")?;
    assertTrue(upd.message.effectiveTopicId() == 77, "tg topic_id")?;
    assertTrue(upd.message.chat.chat_type == .Supergroup && upd.message.chat.is_forum, "tg supergroup forum")?;
    assertTrue(upd.message.reply_to.present && upd.message.reply_to.message_id == 499, "tg reply_to")?;
    assertTrue(upd.message.entities.len == 1, "tg entities count")?;
    assertTrue(upd.message.has_document, "tg document present")?;
    assertStrEq(upd.message.document.file_name.asSlice(), "report.pdf", "tg sanitized doc filename")?;
    assertTrue(upd.message.photos.len == 2, "tg photos count")?;
    const best_photo_idx = upd.message.largestPhotoIndex() ?? 99;
    assertTrue(best_photo_idx == 1, "tg largest photo index")?;
    assertStrEq(upd.message.photos.buf[best_photo_idx].file_id.asSlice(), "ph-lg", "tg largest photo file_id")?;
    assertTrue(upd.message.command.present, "tg slash command extracted")?;
    assertStrEq(upd.message.command.name.asSlice(), "model", "tg cmd name")?;
    assertStrEq(upd.message.command.args.asSlice(), "claude-3.7-sonnet", "tg cmd args")?;

    // Caption fallback check
    const caption_json = "{\"update_id\":88002,\"message\":{\"message_id\":502,\"date\":1735000001,\"chat\":{\"id\":42001,\"type\":\"private\"},\"caption\":\"Check this chart\"}}";
    let upd_cap = tg.TelegramUpdateParser.parse(alloc, caption_json)?;
    defer upd_cap.deinit();
    assertStrEq(upd_cap.message.effectiveText(), "Check this chart", "tg caption fallback")?;
    assertTrue(upd_cap.message.effectiveTopicId() == 0, "tg private topic_id=0")?;

    // 1.4 Callback query parsing
    const cb_json =
        "{\"update_id\":88003,\"callback_query\":{\"id\":\"cbq-9988\",\"data\":\"approve:deploy:42\"," ++
        "\"chat_instance\":\"inst-1\",\"from\":{\"id\":42001,\"is_bot\":false,\"first_name\":\"Alice\"}," ++
        "\"message\":{\"message_id\":501,\"date\":1735000000,\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\"},\"text\":\"Deploy?\"}}}";
    let upd_cb = tg.TelegramUpdateParser.parse(alloc, cb_json)?;
    defer upd_cb.deinit();
    assertTrue(upd_cb.kind == .CallbackQuery && upd_cb.has_callback_query, "tg callback_query kind")?;
    assertStrEq(upd_cb.callback_query.id.asSlice(), "cbq-9988", "tg cbq id")?;
    assertStrEq(upd_cb.callback_query.data.asSlice(), "approve:deploy:42", "tg cbq data")?;
    assertTrue((upd_cb.effectiveChatId() ?? 0) == -1001234567890, "tg cbq effective chat")?;

    // 1.5 InlineKeyboardBuilder + Outbound JSON builders
    let kb = tg.InlineKeyboardBuilder.init(alloc);
    defer kb.deinit();
    kb.addCallbackButton("Approve", "approve:deploy:42")?;
    kb.addCallbackButton("Reject", "reject:deploy:42")?;
    kb.newRow()?;
    kb.addUrlButton("View Run", "https://capflow.dev/runs/42")?;
    assertTrue(kb.rowCount() == 2 && kb.buttonCount() == 3, "tg inline keyboard counts")?;

    let send_json = tg.TelegramOutboundBuilder.sendMessage(
        alloc,
        -1001234567890,
        "Deployment *ready*\\!",
        tg.TelegramSendOptions{
            parse_mode: .MarkdownV2,
            reply_to_message_id: 501,
            message_thread_id: 77,
        },
        &kb,
    )?;
    defer send_json.deinit();
    assertValidJson(alloc, send_json.asSlice(), "tg sendMessage")?;
    assertTrue(std.mem.indexOf(u8, send_json.asSlice(), "\"inline_keyboard\"") != null, "tg has inline_keyboard")?;
    assertTrue(std.mem.indexOf(u8, send_json.asSlice(), "\"parse_mode\":\"MarkdownV2\"") != null, "tg has parse_mode")?;

    let edit_json = tg.TelegramOutboundBuilder.editMessageText(
        alloc,
        -1001234567890,
        501,
        "Streaming token 42...",
        .Plain,
        null,
    )?;
    defer edit_json.deinit();
    assertValidJson(alloc, edit_json.asSlice(), "tg editMessageText")?;

    let act_json = tg.TelegramOutboundBuilder.sendChatAction(alloc, -1001234567890, .Typing, 77)?;
    defer act_json.deinit();
    assertValidJson(alloc, act_json.asSlice(), "tg sendChatAction")?;

    let ans_json = tg.TelegramOutboundBuilder.answerCallbackQuery(alloc, "cbq-9988", "Approved!", true, 5)?;
    defer ans_json.deinit();
    assertValidJson(alloc, ans_json.asSlice(), "tg answerCallbackQuery")?;

    // 1.6 HTML & MarkdownV2 escaping
    let html_esc = tg.escapeHtml(alloc, "a < b & \"c\" > d")?;
    defer html_esc.deinit();
    assertStrEq(html_esc.asSlice(), "a &lt; b &amp; &quot;c&quot; &gt; d", "tg escapeHtml")?;

    let md2_esc = tg.escapeMarkdownV2(alloc, "v1.2_beta [ok](x) + 1 = 2!")?;
    defer md2_esc.deinit();
    assertStrEq(md2_esc.asSlice(), "v1\\.2\\_beta \\[ok\\]\\(x\\) \\+ 1 \\= 2\\!", "tg escapeMarkdownV2")?;

    let md2_code = tg.escapeMarkdownV2Code(alloc, "let s = `a\\b`;")?;
    defer md2_code.deinit();
    assertStrEq(md2_code.asSlice(), "let s = \\`a\\\\b\\`;", "tg escapeMarkdownV2Code")?;
    assertTrue(tg.hasRichConstructs("Here is **bold** text"), "tg rich bold detected")?;
    assertTrue(!tg.hasRichConstructs("/goal [condition|clear]"), "tg command stays plain")?;

    // Callback data > 64B guard
    let kb_err_test = tg.InlineKeyboardBuilder.init(alloc);
    defer kb_err_test.deinit();
    const long_cb = "01234567890123456789012345678901234567890123456789012345678901234";
    assertTrue(kb_err_test.addCallbackButton("TooLong", long_cb) == tg.TelegramError.CallbackDataTooLong, "tg >64B callback rejected")?;

    // 1.7 4096-unit UTF-8 + code-fence-aware splitting
    let big = OwnedBytes.init(alloc);
    defer big.deinit();
    big.appendSlice("```python\n")?;
    let i: usize = 0;
    while (i < 120) : (i += 1) {
        big.appendSlice("print('你好世界 CapFlow Telegram chunk test line 0123456789')\n")?;
    }
    big.appendSlice("```\nTail summary.")?;

    let chunks = tg.splitMessage(alloc, big.asSlice(), 4096)?;
    defer chunks.deinit();
    assertTrue(chunks.count() >= 2, "tg split >= 2 chunks")?;
    let c_idx: usize = 0;
    while (c_idx < chunks.count()) : (c_idx += 1) {
        const ch = chunks.at(c_idx);
        assertTrue(ch.len <= 4096, "tg chunk bytes <= 4096")?;
        assertTrue(tg.utf16CodeUnitLen(ch) <= 4096, "tg chunk utf16 <= 4096")?;
        assertTrue(std.unicode.utf8ValidateSlice(ch), "tg chunk valid utf8")?;
    }
    assertTrue(std.mem.endsWith(u8, chunks.at(0), "```"), "tg chunk 0 closes code fence")?;
    assertTrue(std.mem.startsWith(u8, chunks.at(1), "```python\n"), "tg chunk 1 reopens python fence")?;

    let chunk_payloads = tg.TelegramOutboundBuilder.sendChunkedMessages(
        alloc,
        -1001234567890,
        big.asSlice(),
        tg.TelegramSendOptions{ parse_mode: .Plain },
        4096,
        &kb,
    )?;
    defer chunk_payloads.deinit();
    assertTrue(chunk_payloads.count() >= 2, "tg sendChunkedMessages >= 2")?;
    assertValidJson(alloc, chunk_payloads.at(0), "tg chunked payload 0")?;
    assertValidJson(alloc, chunk_payloads.at(chunk_payloads.count() - 1), "tg chunked payload last")?;
    assertTrue(std.mem.indexOf(u8, chunk_payloads.at(0), "\"inline_keyboard\"") == null, "tg kb omitted on non-final chunk")?;
    assertTrue(std.mem.indexOf(u8, chunk_payloads.at(chunk_payloads.count() - 1), "\"inline_keyboard\"") != null, "tg kb attached to final chunk")?;

    // Stream preview ellipsis clip
    let preview = tg.TelegramStreamPacer.buildStreamPreview(alloc, big.asSlice())?;
    defer preview.deinit();
    assertTrue(tg.utf16CodeUnitLen(preview.asSlice()) <= 4096, "tg stream preview <= 4096 utf16")?;
    assertTrue(std.mem.endsWith(u8, preview.asSlice(), "\xE2\x80\xA6"), "tg stream preview ends with ellipsis")?;

    // 1.8 Stream pacer (group 3000ms throttling)
    let pacer = tg.TelegramStreamPacer.init(alloc);
    defer pacer.deinit();
    assertTrue(pacer.evaluateUpdate(-100123, 77, "hello", 1000) == .SendNew, "tg pacer SendNew")?;
    pacer.recordSent(-100123, 77, 501, "hello", 1000)?;
    assertTrue(pacer.evaluateUpdate(-100123, 77, "hello world", 2500) == .SkipThrottled, "tg pacer group throttled")?;
    assertTrue(pacer.evaluateUpdate(-100123, 77, "hello", 5000) == .SkipUnchanged, "tg pacer unchanged")?;
    assertTrue(pacer.evaluateUpdate(-100123, 77, "hello world", 5000) == .EditExisting, "tg pacer EditExisting")?;
    assertTrue((pacer.finalize(-100123, 77) ?? 0) == 501, "tg pacer finalize")?;
}

// ============================================================================
// 2. Slack Production Verification
// ============================================================================

fn testSlack(alloc: std.mem.Allocator)! {
    // 2.1 Official Slack v0 HMAC-SHA256 vector + replay & tamper checks
    const secret = "8f742231b10e8888abcd99yyyzzz85a5";
    const ts = "1531420618";
    const body =
        "token=xyzz0WbapA4vBCDEFasx0q6G&team_id=T1DC2JH3J&team_domain=testteamnow&" ++
        "channel_id=G8PSS9T3V&channel_name=foobar&user_id=U2CERLKJA&user_name=roadrunner&" ++
        "command=%2Fwebhook-collect&text=&response_url=https%3A%2F%2Fhooks.slack.com%2Fcommands%2F" ++
        "T1DC2JH3J%2F397700885554%2F96rGlfmibIGlgcZRskXaIFfN&trigger_id=398738663015.47445629121.803a0bc887a14d10d2c447fce8b6703c";

    let sig = sl.SlackSignatureVerifier.computeSignature(alloc, secret, ts, body)?;
    defer sig.deinit();
    assertStrEq(
        sig.asSlice(),
        "v0=a2114d57b48eac39b9ad189dd8316235a7b4a8d21a10bd27519666489c69b503",
        "slack official RFC v0 HMAC vector",
    )?;

    const verifier = sl.SlackSignatureVerifier.init(secret);
    // Valid within ±300s
    verifier.verify(ts, body, sig.asSlice(), 1531420618 + 120)?;
    assertTrue(verifier.isValid(ts, body, sig.asSlice(), 1531420618 - 299), "slack sig valid -299s")?;

    // Replay rejection (> 300s stale & > 300s future)
    const stale_res = verifier.verify(ts, body, sig.asSlice(), 1531420618 + 301);
    assertTrue(stale_res == sl.SlackError.TimestampExpired, "slack stale replay rejected")?;
    const future_res = verifier.verify(ts, body, sig.asSlice(), 1531420618 - 301);
    assertTrue(future_res == sl.SlackError.TimestampExpired, "slack future replay rejected")?;

    // Tamper rejection
    const tamper_res = verifier.verify(ts, "tampered=body", sig.asSlice(), 1531420618);
    assertTrue(tamper_res == sl.SlackError.InvalidSignature, "slack body tamper rejected")?;
    const bad_sig_res = verifier.verify(ts, body, "v0=0000000000000000000000000000000000000000000000000000000000000000", 1531420618);
    assertTrue(bad_sig_res == sl.SlackError.InvalidSignature, "slack wrong sig rejected")?;

    // Private file URL allowlist
    assertTrue(sl.SlackConfig.isAllowedPrivateFileUrl("https://files.slack.com/files-pri/T1-F1/a.png"), "slack files host ok")?;
    assertTrue(sl.SlackConfig.isAllowedPrivateFileUrl("https://edge.files.slack.com/x"), "slack subdomain ok")?;
    assertTrue(!sl.SlackConfig.isAllowedPrivateFileUrl("https://evilfiles.slack.com/x"), "slack evil host rejected")?;
    assertTrue(!sl.SlackConfig.isAllowedPrivateFileUrl("http://files.slack.com/x"), "slack http rejected")?;

    // 2.2 Events API: url_verification
    const url_ver_json = "{\"type\":\"url_verification\",\"challenge\":\"3eZbrw1aBm2rZgRNFdxV2595E9CY3gmdALWMmHkvFXO7tYXAYM8P\"}";
    let ev_uv = sl.SlackEventParser.parse(alloc, url_ver_json)?;
    defer ev_uv.deinit();
    assertTrue(ev_uv.payload_kind == .UrlVerification, "slack url_verification kind")?;
    assertStrEq(ev_uv.challenge.asSlice(), "3eZbrw1aBm2rZgRNFdxV2595E9CY3gmdALWMmHkvFXO7tYXAYM8P", "slack challenge")?;
    let uv_resp = sl.SlackEventParser.buildUrlVerificationResponse(alloc, ev_uv.challenge.asSlice())?;
    defer uv_resp.deinit();
    assertValidJson(alloc, uv_resp.asSlice(), "slack url_verification response")?;

    // 2.3 Events API: app_mention with mention stripping, entity unescaping & thread_ts
    const mention_json =
        "{\"type\":\"event_callback\",\"team_id\":\"T123\",\"event_id\":\"Ev999\"," ++
        "\"event\":{\"type\":\"app_mention\",\"channel\":\"C01OPS\",\"user\":\"U_ALICE\"," ++
        "\"text\":\"<@U_BOT_9> check a &lt; b &amp; c &gt; d\",\"ts\":\"1700000001.000200\",\"thread_ts\":\"1700000000.000100\"}}";
    let ev_m = sl.SlackEventParser.parseWithBotUserId(alloc, mention_json, "U_BOT_9")?;
    defer ev_m.deinit();
    assertTrue(ev_m.payload_kind == .EventCallback && ev_m.event_kind == .AppMention, "slack app_mention")?;
    assertStrEq(ev_m.clean_text.asSlice(), "check a < b & c > d", "slack stripped & unescaped text")?;
    assertStrEq(ev_m.effective_thread_ts.asSlice(), "1700000000.000100", "slack thread_ts")?;
    assertTrue(!ev_m.shouldIgnore(), "slack user mention accepted")?;

    // Bot self-loop & ignored subtype guards + file_share + reaction_added
    const bot_json = "{\"type\":\"event_callback\",\"event\":{\"type\":\"message\",\"channel\":\"C01\",\"bot_id\":\"B123\",\"text\":\"loop\"}}";
    const bot_err = sl.SlackEventParser.parseFiltered(alloc, bot_json, "U_BOT_9");
    assertTrue(bot_err == sl.SlackError.BotSelfLoop, "slack bot self-loop blocked")?;

    const edit_sub_json = "{\"type\":\"event_callback\",\"event\":{\"type\":\"message\",\"subtype\":\"message_changed\",\"channel\":\"C01\",\"user\":\"U1\",\"text\":\"edited\"}}";
    assertTrue(sl.SlackEventParser.parseFiltered(alloc, edit_sub_json, "U_BOT_9") == sl.SlackError.IgnoredSubtype, "slack message_changed ignored")?;

    const file_share_json =
        "{\"type\":\"event_callback\",\"event\":{\"type\":\"message\",\"subtype\":\"file_share\",\"channel\":\"C01\",\"user\":\"U1\",\"text\":\"attached\"," ++
        "\"ts\":\"1700000010.000100\",\"files\":[{\"id\":\"F1\",\"name\":\"arch.png\",\"mimetype\":\"image/png\",\"size\":2048,\"url_private_download\":\"https://files.slack.com/files-pri/T1-F1/arch.png\"}]}}";
    let ev_fs = sl.SlackEventParser.parseFiltered(alloc, file_share_json, "U_BOT_9")?;
    defer ev_fs.deinit();
    assertTrue(ev_fs.files.len == 1 && ev_fs.files.buf[0].is_image && ev_fs.files.buf[0].isWithinDownloadLimit(), "slack file_share accepted")?;

    const react_json = "{\"type\":\"event_callback\",\"event\":{\"type\":\"reaction_added\",\"user\":\"U1\",\"reaction\":\"rocket\",\"item\":{\"type\":\"message\",\"channel\":\"C01\",\"ts\":\"1700000001.000200\"}}}";
    let ev_rx = sl.SlackEventParser.parse(alloc, react_json)?;
    defer ev_rx.deinit();
    assertTrue(ev_rx.event_kind == .ReactionAdded, "slack reaction_added kind")?;
    assertStrEq(ev_rx.reaction.asSlice(), "rocket", "slack reaction name")?;

    // Block actions interactive callback
    const ba_json =
        "{\"type\":\"block_actions\",\"trigger_id\":\"trig-1\",\"response_url\":\"https://hooks.slack.com/actions/T1/1/abc\"," ++
        "\"team\":{\"id\":\"T123\"},\"user\":{\"id\":\"U_ALICE\"},\"channel\":{\"id\":\"C01OPS\"}," ++
        "\"message\":{\"ts\":\"1700000001.000200\"},\"actions\":[{\"action_id\":\"deploy_approve\",\"block_id\":\"act_row_1\",\"type\":\"button\",\"value\":\"run-42\",\"text\":{\"type\":\"plain_text\",\"text\":\"Approve\"}}]}";
    let ev_ba = sl.SlackEventParser.parse(alloc, ba_json)?;
    defer ev_ba.deinit();
    assertTrue(ev_ba.payload_kind == .BlockActions && ev_ba.actions.len == 1, "slack block_actions")?;
    assertStrEq(ev_ba.actions.buf[0].action_id.asSlice(), "deploy_approve", "slack action_id")?;
    assertStrEq(ev_ba.actions.buf[0].value.asSlice(), "run-42", "slack action value")?;

    // 2.4 Block Kit card builder + mrkdwn escaping + chunking
    let bk = sl.SlackBlockKitBuilder.init(alloc);
    defer bk.deinit();
    bk.addHeader("CapFlow Deployment Approval")?;
    bk.addSectionMrkdwn("*Service:* `agent-gateway`\n*Commit:* `a1b2c3d`")?;
    const fields: [2][]const u8 = ["*Env:*\nProduction", "*Latency:*\n14ms"];
    bk.addSectionFields(fields[0..])?;
    bk.addDivider()?;
    const ctx_elems: [1][]const u8 = ["Triggered by <@U_ALICE>"];
    bk.addContextMrkdwn(ctx_elems[0..])?;
    const buttons: [2]sl.SlackButtonSpec = [
        sl.SlackButtonSpec{
            text: "Approve",
            action_id: "deploy_approve",
            value: "run-42",
            style: .Primary,
        },
        sl.SlackButtonSpec{
            text: "Rollback",
            action_id: "deploy_rollback",
            value: "run-42",
            style: .Danger,
            has_confirm: true,
            confirm: sl.SlackConfirmDialog{
                title: "Confirm Rollback",
                text: "Roll back *agent-gateway* to previous revision?",
                confirm: "Rollback",
                deny: "Cancel",
                style: .Danger,
            },
        },
    ];
    bk.addActionsButtons("act_row_1", buttons[0..])?;
    assertTrue(bk.blockCount() == 6, "slack 6 blocks")?;

    let post_payload = bk.buildPostMessagePayload(alloc, "C01OPS", "Deployment Approval", "1700000000.000100", false)?;
    defer post_payload.deinit();
    assertValidJson(alloc, post_payload.asSlice(), "slack chat.postMessage")?;
    assertTrue(std.mem.indexOf(u8, post_payload.asSlice(), "\"style\":\"danger\"") != null, "slack danger button")?;
    assertTrue(std.mem.indexOf(u8, post_payload.asSlice(), "\"confirm\":{") != null, "slack confirm dialog")?;

    let upd_payload = bk.buildUpdateMessagePayload(alloc, "C01OPS", "1700000001.000200", "Approved")?;
    defer upd_payload.deinit();
    assertValidJson(alloc, upd_payload.asSlice(), "slack chat.update")?;

    let esc_mrk = sl.escapeMrkdwn(alloc, "> quote line\nx < y & z > 0")?;
    defer esc_mrk.deinit();
    assertStrEq(esc_mrk.asSlice(), "> quote line\nx &lt; y &amp; z &gt; 0", "slack escapeMrkdwn preserves blockquote")?;

    let wh_payload = bk.buildWebhookPayload(alloc, "Webhook card")?;
    defer wh_payload.deinit();
    assertValidJson(alloc, wh_payload.asSlice(), "slack webhook payload")?;

    let rx_payload = sl.SlackBlockKitBuilder.buildReactionAddPayload(alloc, "C01OPS", "1700000001.000200", "white_check_mark")?;
    defer rx_payload.deinit();
    assertValidJson(alloc, rx_payload.asSlice(), "slack reaction payload")?;

    let sl_big = OwnedBytes.init(alloc);
    defer sl_big.deinit();
    sl_big.appendSlice("```\n")?;
    let si: usize = 0;
    while (si < 30) : (si += 1) { sl_big.appendSlice("slack chunking line 0123456789\n")?; }
    sl_big.appendSlice("```")?;
    let sl_chunks = sl.splitMessage(alloc, sl_big.asSlice(), 200)?;
    defer sl_chunks.deinit();
    assertTrue(sl_chunks.count() >= 4, "slack split >= 4 chunks")?;
    assertTrue(std.mem.endsWith(u8, sl_chunks.at(0), "```"), "slack chunk 0 closes fence")?;
    assertTrue(std.mem.startsWith(u8, sl_chunks.at(1), "```\n"), "slack chunk 1 reopens fence")?;
}

// ============================================================================
// 3. Discord Production Verification
// ============================================================================

fn testDiscord(alloc: std.mem.Allocator)! {
    // 3.1 Real Ed25519 keypair sign & verify + tamper/replay rejection (ZERO FFI!)
    const seed: [32]u8 = [
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
        0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x01,
        0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80,
        0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0, 0x22,
    ];
    const ts_str = "1735450000";
    const ping_body = "{\"id\":\"1234567890\",\"application_id\":\"9876543210\",\"type\":1,\"token\":\"tok-ping\"}";

    const signed = dc.DiscordSignatureVerifier.signInteractionDeterministic(alloc, seed, ts_str, ping_body)?;
    const verifier = dc.DiscordSignatureVerifier.initFromHex(signed.publicKeyHex())?;

    // Valid signature within ±300s
    verifier.verify(alloc, ts_str, ping_body, signed.signatureHex(), 1735450050)?;
    assertTrue(verifier.isValid(alloc, ts_str, ping_body, signed.signatureHex(), 1735450000), "discord ed25519 valid")?;

    // Tampered body MUST fail
    const bad_body = verifier.verify(alloc, ts_str, "{\"type\":2}", signed.signatureHex(), 1735450000);
    assertTrue(bad_body == dc.DiscordError.SignatureVerificationFailed, "discord tampered body rejected")?;

    // Bit-flipped signature MUST fail
    let bad_sig_buf: [128]u8 = signed.signature_hex;
    bad_sig_buf[0] = if (bad_sig_buf[0] == 'a') 'b' else 'a';
    const bad_sig = verifier.verify(alloc, ts_str, ping_body, bad_sig_buf[0..128], 1735450000);
    assertTrue(bad_sig == dc.DiscordError.SignatureVerificationFailed, "discord tampered sig rejected")?;

    // Expired timestamp MUST fail
    const expired = verifier.verify(alloc, ts_str, ping_body, signed.signatureHex(), 1735450000 + 305);
    assertTrue(expired == dc.DiscordError.TimestampExpired, "discord expired replay rejected")?;

    // CDN allowlist
    assertTrue(dc.DiscordConfig.isDiscordCdnUrl("https://cdn.discordapp.com/attachments/1/2/a.png"), "discord cdn ok")?;
    assertTrue(!dc.DiscordConfig.isDiscordCdnUrl("https://notdiscord.com/x"), "discord non-cdn rejected")?;

    // 3.2 Interaction PING -> PONG, Button Component, Modal Submit, Gateway MESSAGE_CREATE
    let ev_ping = dc.DiscordEventParser.parseInteraction(alloc, ping_body)?;
    defer ev_ping.deinit();
    assertTrue(ev_ping.isPing() && ev_ping.interaction_type == 1, "discord PING parsed")?;
    let pong = dc.DiscordEventParser.buildPongResponse(alloc)?;
    defer pong.deinit();
    assertStrEq(pong.asSlice(), "{\"type\":1}", "discord PONG json")?;

    const btn_body =
        "{\"id\":\"int-2\",\"type\":3,\"guild_id\":\"G100\",\"channel_id\":\"C200\",\"token\":\"tok-btn\"," ++
        "\"member\":{\"user\":{\"id\":\"U300\",\"username\":\"bob\",\"global_name\":\"Bob\",\"bot\":false}}," ++
        "\"data\":{\"custom_id\":\"btn_confirm_run\",\"component_type\":2}}";
    let ev_btn = dc.DiscordEventParser.parseInteraction(alloc, btn_body)?;
    defer ev_btn.deinit();
    assertTrue(ev_btn.kind == .MessageComponent && ev_btn.component_type == 2, "discord button component")?;
    assertStrEq(ev_btn.custom_id.asSlice(), "btn_confirm_run", "discord button custom_id")?;
    assertStrEq(ev_btn.author.displayName(), "Bob", "discord author displayName")?;

    const cmd_body =
        "{\"id\":\"int-cmd\",\"type\":2,\"guild_id\":\"G100\",\"channel_id\":\"C200\"," ++
        "\"data\":{\"name\":\"deploy\",\"options\":[{\"name\":\"env\",\"type\":3,\"value\":\"prod\"},{\"name\":\"dry_run\",\"type\":5,\"value\":false}]}}";
    let ev_cmd = dc.DiscordEventParser.parseInteraction(alloc, cmd_body)?;
    defer ev_cmd.deinit();
    assertTrue(ev_cmd.kind == .ApplicationCommand && ev_cmd.options.len == 2, "discord APPLICATION_COMMAND parsed")?;
    assertStrEq(ev_cmd.command_name.asSlice(), "deploy", "discord cmd name")?;
    assertStrEq(ev_cmd.options.buf[0].value.asSlice(), "prod", "discord cmd opt 0")?;
    assertStrEq(ev_cmd.options.buf[1].value.asSlice(), "false", "discord cmd opt 1")?;

    let reply_json = dc.DiscordEventParser.buildInteractionReplyJson(alloc, .ChannelMessageWithSource, "Deploying...", true)?;
    defer reply_json.deinit();
    assertValidJson(alloc, reply_json.asSlice(), "discord interaction reply")?;

    const modal_body =
        "{\"id\":\"int-3\",\"type\":5,\"data\":{\"custom_id\":\"feedback_modal\"," ++
        "\"components\":[{\"type\":1,\"components\":[{\"type\":4,\"custom_id\":\"reason_input\",\"value\":\"Looks good\"}]}]}}";
    let ev_modal = dc.DiscordEventParser.parseInteraction(alloc, modal_body)?;
    defer ev_modal.deinit();
    assertTrue(ev_modal.kind == .ModalSubmit && ev_modal.modal_inputs.len == 1, "discord modal parsed")?;
    assertStrEq(ev_modal.modal_inputs.buf[0].custom_id.asSlice(), "reason_input", "discord modal field id")?;
    assertStrEq(ev_modal.modal_inputs.buf[0].value.asSlice(), "Looks good", "discord modal field val")?;

    const gw_body =
        "{\"op\":0,\"t\":\"MESSAGE_CREATE\",\"d\":{\"id\":\"M555\",\"guild_id\":\"G100\",\"channel_id\":\"C200\"," ++
        "\"content\":\"<@!999888> summarize PR #42\",\"author\":{\"id\":\"U300\",\"username\":\"bob\",\"bot\":false}," ++
        "\"mentions\":[{\"id\":\"999888\"}]}}";
    let ev_gw = dc.DiscordEventParser.parseGatewayDispatch(alloc, gw_body, "999888")?;
    defer ev_gw.deinit();
    assertTrue(ev_gw.kind == .MessageCreate && ev_gw.bot_mentioned && !ev_gw.is_bot_authored, "discord MESSAGE_CREATE")?;
    assertStrEq(ev_gw.clean_content.asSlice(), "summarize PR #42", "discord mention stripped")?;

    // 3.3 Embed + ActionRow + Message Payload JSON
    let emb = dc.DiscordEmbedBuilder.init(alloc);
    defer emb.deinit();
    emb.setTitle("CapFlow Build Succeeded")?;
    emb.setDescription("All 48 unit tests passed with 0 memory leaks.")?;
    emb.setUrl("https://capflow.dev/builds/108")?;
    emb.setColor(0x57F287)?;
    assertTrue(emb.setColor(0x1000000) == dc.DiscordError.InvalidColor, "discord >24bit color rejected")?;
    emb.addField("Branch", "`main`", true)?;
    emb.addField("Duration", "1.42s", true)?;
    emb.setAuthor("CapFlow CI", "https://capflow.dev", "")?;
    emb.setFooter("Strict-RAII Verified", "")?;
    emb.setTimestamp("2026-12-29T09:35:00Z")?;

    let row = dc.DiscordActionRowBuilder.init(alloc);
    defer row.deinit();
    row.addButton(.Primary, "Deploy", "deploy_108", false)?;
    row.addButton(.Danger, "Cancel", "cancel_108", false)?;
    row.addLinkButton("Logs", "https://capflow.dev/builds/108/logs", false)?;

    let sel_row = dc.DiscordActionRowBuilder.init(alloc);
    defer sel_row.deinit();
    const sel_opts: [2]dc.DiscordSelectOption = [
        dc.DiscordSelectOption{ label: "Production", value: "prod", description: "Live cluster", is_default: true },
        dc.DiscordSelectOption{ label: "Staging", value: "staging", description: "Canary cluster" },
    ];
    sel_row.addStringSelect("env_select", "Select target environment", 1, 1, sel_opts[0..])?;
    let sel_json = sel_row.buildJson(alloc)?;
    defer sel_json.deinit();
    assertValidJson(alloc, sel_json.asSlice(), "discord select menu ActionRow")?;

    let msg_payload = dc.DiscordMessagePayloadBuilder.buildMessagePayload(
        alloc,
        "Build report attached:",
        &emb,
        &row,
        dc.DiscordMessageOptions{
            suppress_mentions: true,
            ephemeral: true,
        },
    )?;
    defer msg_payload.deinit();
    assertValidJson(alloc, msg_payload.asSlice(), "discord message payload")?;
    assertTrue(std.mem.indexOf(u8, msg_payload.asSlice(), "\"color\":5763719") != null, "discord embed color")?;
    assertTrue(std.mem.indexOf(u8, msg_payload.asSlice(), "\"allowed_mentions\":{\"parse\":[]}") != null, "discord allowed_mentions")?;
    assertTrue(std.mem.indexOf(u8, msg_payload.asSlice(), "\"flags\":64") != null, "discord ephemeral flag")?;

    // 3.4 2000-char code-fence-aware splitting
    let big_dc = OwnedBytes.init(alloc);
    defer big_dc.deinit();
    big_dc.appendSlice("```rust\n")?;
    let j: usize = 0;
    while (j < 65) : (j += 1) {
        big_dc.appendSlice("fn step_verify() { println!(\"Discord 分片测试 line 0123456789\"); }\n")?;
    }
    big_dc.appendSlice("```\nDone.")?;

    let dc_chunks = dc.splitMessage(alloc, big_dc.asSlice(), 2000)?;
    defer dc_chunks.deinit();
    assertTrue(dc_chunks.count() >= 2, "discord split >= 2 chunks")?;
    let k: usize = 0;
    while (k < dc_chunks.count()) : (k += 1) {
        const ch = dc_chunks.at(k);
        assertTrue(ch.len <= 2000, "discord chunk <= 2000")?;
        assertTrue(std.unicode.utf8ValidateSlice(ch), "discord chunk valid utf8")?;
    }
    assertTrue(std.mem.endsWith(u8, dc_chunks.at(0), "```"), "discord chunk 0 closes fence")?;
    assertTrue(std.mem.startsWith(u8, dc_chunks.at(1), "```rust\n"), "discord chunk 1 reopens rust fence")?;
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    testTelegram(alloc)?;
    testSlack(alloc)?;
    testDiscord(alloc)?;

    const leak_status = gpa.deinit();
    if (leak_status != .ok) {
        std.debug.print("MEMORY LEAK DETECTED!\n", .{});
        return error.MemoryLeakDetected;
    }

    std.debug.print("ALL GLOBAL IM ADAPTER TESTS PASSED (Telegram + Slack + Discord, 0 leaks)!\n", .{});
}
