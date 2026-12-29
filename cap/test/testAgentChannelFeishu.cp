// Origin: Absorbed from DeerFlow 2.0 feishu.py & feishu_card_interaction.py (MIT, bytedance/deer-flow)
// Standalone 0-leak test suite for @agent/channel Feishu (Lark) Bot/Webhook & Interactive Card v2 engine.

const std = @import("std");
import { validateJsonStrict } from "cap:json";
import {
    FEISHU_CN_API_BASE,
    LARK_INTL_API_BASE,
    FEISHU_WEBHOOK_REPLAY_WINDOW_SECS,
    FEISHU_CARD_MAX_BYTES,
    FeishuError,
    FeishuDomain,
    FeishuChatType,
    FeishuReceiveIdType,
    FeishuMsgType,
    FeishuEventKind,
    FeishuConfig,
    FeishuWebhookSigner,
    FeishuEventDedupCache,
    FeishuEventHeadersInput,
    FeishuEventVerifier,
    FeishuTokenState,
    parseInboundMessageEvent,
    stripLeadingMentions,
    cardTextBodyBytes,
    rewriteFeishuCardMarkdown,
    chunkFeishuMarkdown,
    clipCardText,
    FeishuOutboundBuilder,
} from "../../packages/@agent/channel/src/im/feishu.cp";
import {
    FeishuCardError,
    CardTemplateColor,
    CardButtonType,
    CardToastType,
    CardStreamStatus,
    ApprovalRiskLevel,
    ApprovalDecisionKind,
    CardConfirmModal,
    CardButtonSpec,
    CardSelectOption,
    CardInputSpec,
    CardDivField,
    FeishuCardBuilder,
    FeishuCardCallbackParser,
    FeishuCardCallbackResponse,
    PendingCardInput,
    PendingCardRegistry,
    ApprovalCardSpec,
    buildApprovalCard,
    handleApprovalAction,
} from "../../packages/@agent/channel/src/im/feishuCard.cp";

fn assertCond(cond: bool, label: []const u8): ! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{label});
        return error.TestAssertionFailed;
    }
}

fn assertStrEq(actual: []const u8, expected: []const u8, label: []const u8): ! {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT STR EQ FAILED [{s}]:\n  actual:   {s}\n  expected: {s}\n", .{ label, actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, label: []const u8): ! {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("ASSERT CONTAINS FAILED [{s}]: missing '{s}' in:\n  {s}\n", .{ label, needle, haystack });
        return error.TestAssertionFailed;
    }
}

// ============================================================================
// 1. Config & Domain Endpoints
// ============================================================================

fn testConfigAndEndpoints(alloc: std.mem.Allocator): ! {
    const cn_cfg = FeishuConfig{
        app_id: "cli_a1b2c3",
        app_secret: "sec_xyz",
        domain: .FeishuCn,
    };
    cn_cfg.validate()?;
    assertStrEq(cn_cfg.apiBaseUrl(), FEISHU_CN_API_BASE, "cn base url")?;

    const lark_cfg = FeishuConfig{
        app_id: "cli_intl",
        app_secret: "sec_intl",
        domain: FeishuDomain.parse("lark"),
    };
    assertStrEq(lark_cfg.apiBaseUrl(), LARK_INTL_API_BASE, "lark base url")?;

    let tok_url = lark_cfg.tokenEndpointUrl(alloc)?;
    defer tok_url.deinit();
    assertStrEq(tok_url.asSlice(), "https://open.larksuite.com/open-apis/auth/v3/tenant_access_token/internal", "lark token url")?;

    let msg_url = cn_cfg.createMessageUrl(alloc, .ChatId)?;
    defer msg_url.deinit();
    assertStrEq(msg_url.asSlice(), "https://open.feishu.cn/open-apis/im/v1/messages?receive_id_type=chat_id", "create msg url")?;

    let reply_url = cn_cfg.replyMessageUrl(alloc, "om_123")?;
    defer reply_url.deinit();
    assertStrEq(reply_url.asSlice(), "https://open.feishu.cn/open-apis/im/v1/messages/om_123/reply", "reply url")?;

    let patch_url = cn_cfg.patchMessageUrl(alloc, "om_123")?;
    defer patch_url.deinit();
    assertStrEq(patch_url.asSlice(), "https://open.feishu.cn/open-apis/im/v1/messages/om_123", "patch url")?;

    const bad_cfg = FeishuConfig{ app_id: "", app_secret: "x" };
    let bad_err = false;
    bad_cfg.validate() catch e => { bad_err = (e == FeishuError.EmptyAppId); };
    assertCond(bad_err, "empty app_id rejected")?;
}

// ============================================================================
// 2. Webhook HMAC-SHA256 Sign / Verify + Tamper & Replay Rejection
// ============================================================================

fn testWebhookSigner(alloc: std.mem.Allocator): ! {
    const signer = FeishuWebhookSigner.init("feishu-test-secret-key-2026")?;
    const ts: i64 = 1700000000;

    // Cross-verified against Python hmac.new(b"1700000000\nfeishu-test-secret-key-2026", b"", hashlib.sha256)
    const expected_sig = "cT4mUzEx7uqgFFpPYxGve0pQ0+v1IhaSW4tzTMUKFHo=";
    let sig = signer.signAlloc(alloc, ts)?;
    defer sig.deinit();
    assertStrEq(sig.asSlice(), expected_sig, "webhook hmac ground truth")?;

    // Valid within ±300s replay window (exact match & boundaries)
    signer.verify(ts, ts, sig.asSlice())?;
    signer.verify(ts, ts + FEISHU_WEBHOOK_REPLAY_WINDOW_SECS, sig.asSlice())?;
    signer.verify(ts, ts - FEISHU_WEBHOOK_REPLAY_WINDOW_SECS, sig.asSlice())?;
    signer.verifyStr("1700000000", ts + 100, sig.asSlice())?;
    assertCond(signer.verifyBool(ts, ts + 50, sig.asSlice()), "verifyBool ok")?;

    // Replay rejection (> 300s in past)
    let expired_rejected = false;
    signer.verify(ts, ts + 301, sig.asSlice()) catch e => { expired_rejected = (e == FeishuError.TimestampExpired); };
    assertCond(expired_rejected, "expired timestamp rejected")?;

    // Future skew rejection (> 300s in future)
    let skewed_rejected = false;
    signer.verify(ts, ts - 301, sig.asSlice()) catch e => { skewed_rejected = (e == FeishuError.TimestampSkewed); };
    assertCond(skewed_rejected, "skewed future timestamp rejected")?;

    // Tampered signature rejection
    let tampered = "dT4mUzEx7uqgFFpPYxGve0pQ0+v1IhaSW4tzTMUKFHo=";
    let mismatch_rejected = false;
    signer.verify(ts, ts, tampered) catch e => { mismatch_rejected = (e == FeishuError.SignatureMismatch); };
    assertCond(mismatch_rejected, "tampered webhook sign rejected")?;

    // Wrong secret rejection
    const other_signer = FeishuWebhookSigner.init("wrong-secret")?;
    assertCond(!other_signer.verifyBool(ts, ts, sig.asSlice()), "wrong secret rejected")?;
}

// ============================================================================
// 3. Event v2 SHA-256 Verify, URL Challenge & LRU Dedup
// ============================================================================

fn testEventVerifierAndDedup(alloc: std.mem.Allocator): ! {
    let verifier = FeishuEventVerifier.init(alloc, "enc-key-999", "vtok-secret-42", 3, 600)?;
    defer verifier.deinit();

    const ev_ts = "1700000123";
    const ev_nonce = "abc987xyz";
    const ev_body = "{\"schema\":\"2.0\",\"header\":{\"event_id\":\"ev_001\"}}";
    // Cross-verified against Python hashlib.sha256((ev_ts + ev_nonce + "enc-key-999" + ev_body).encode()).hexdigest()
    const expected_hex = "763581c5244761a08ce3d4815fdea6e66dca835db45aa52c3ef3befbb1203b85";

    let computed = verifier.computeSignatureAlloc(alloc, ev_ts, ev_nonce, ev_body)?;
    defer computed.deinit();
    assertStrEq(computed.asSlice(), expected_hex, "event v2 sha256 ground truth")?;

    // Verify valid signature (lowercase and uppercase hex)
    verifier.verifySignature(ev_ts, ev_nonce, ev_body, expected_hex, 1700000200)?;
    verifier.verifySignature(ev_ts, ev_nonce, ev_body, "763581C5244761A08CE3D4815FDEA6E66DCA835DB45AA52C3EF3BEFBB1203B85", 1700000200)?;

    // Tampered body must fail
    let body_tampered = false;
    verifier.verifySignature(ev_ts, ev_nonce, "{\"schema\":\"2.0\",\"header\":{\"event_id\":\"ev_002\"}}", expected_hex, 1700000200) catch e => {
        body_tampered = (e == FeishuError.SignatureMismatch);
    };
    assertCond(body_tampered, "tampered event body rejected")?;

    // URL verification challenge parse & response
    const ch_json = "{\"challenge\":\"ajls384kdjx98XX\",\"token\":\"vtok-secret-42\",\"type\":\"url_verification\"}";
    let ch_resp = verifier.handleChallengeJson(alloc, ch_json)?;
    defer ch_resp.deinit();
    assertStrEq(ch_resp.asSlice(), "{\"challenge\":\"ajls384kdjx98XX\"}", "challenge response")?;
    assertCond(validateJsonStrict(ch_resp.asSlice()), "challenge response valid json")?;

    // Wrong verification token rejected
    assertCond(expectChallengeTokenErr(alloc, &verifier), "challenge wrong token rejected")?;
}

fn expectChallengeTokenErr(alloc: std.mem.Allocator, verifier: *const FeishuEventVerifier): bool {
    let ch = verifier.handleChallengeJson(alloc, "{\"challenge\":\"x\",\"token\":\"wrong\",\"type\":\"url_verification\"}") catch e => {
        return e == FeishuError.VerificationTokenMismatch;
    };
    ch.deinit();
    return false;
}

fn expectDuplicateEventErr(alloc: std.mem.Allocator, verifier: *FeishuEventVerifier, hdrs: FeishuEventHeadersInput, body: []const u8, now: i64): bool {
    let res = verifier.verifyAndCheckEvent(alloc, hdrs, body, now) catch e => {
        return e == FeishuError.DuplicateEvent;
    };
    res.deinit();
    return false;
}

fn testEventDedupPipeline(alloc: std.mem.Allocator): ! {
    let verifier = FeishuEventVerifier.init(alloc, "enc-key-999", "vtok-1", 2, 60)?;
    defer verifier.deinit();

    const body1 = "{\"schema\":\"2.0\",\"header\":{\"event_id\":\"evt-1\",\"event_type\":\"im.message.receive_v1\",\"token\":\"vtok-1\",\"app_id\":\"cli_1\",\"tenant_key\":\"tk_1\"}}";
    let sig1 = verifier.computeSignatureAlloc(alloc, "1700001000", "n1", body1)?;
    defer sig1.deinit();
    const hdrs1 = FeishuEventHeadersInput{ timestamp: "1700001000", nonce: "n1", signature: sig1.asSlice() };

    let parsed1 = verifier.verifyAndCheckEvent(alloc, hdrs1, body1, 1700001010)?;
    defer parsed1.deinit();
    assertStrEq(parsed1.event_id.asSlice(), "evt-1", "event_id parsed")?;
    assertCond(parsed1.kind == .MessageReceiveV1, "event kind parsed")?;

    // Replay same event_id -> DuplicateEvent
    assertCond(expectDuplicateEventErr(alloc, &verifier, hdrs1, body1, 1700001015), "duplicate event_id rejected")?;

    // Capacity=2 LRU eviction check: record evt-2, touch evt-1? No, record evt-3 -> evt-1 evicted!
    assertCond(verifier.checkAndRecordEventId("evt-2", 1700001020)?, "evt-2 fresh")?;
    assertCond(!verifier.checkAndRecordEventId("evt-1", 1700001021)?, "evt-1 touched as MRU")?;
    assertCond(verifier.checkAndRecordEventId("evt-3", 1700001022)?, "evt-3 evicts evt-2 (LRU)")?;
    assertCond(verifier.dedupCount() == 2, "dedup count capped at 2")?;
    // evt-2 was evicted so it is fresh again, while evt-1 was preserved!
    assertCond(!verifier.checkAndRecordEventId("evt-1", 1700001023)?, "evt-1 still duplicate")?;
    assertCond(verifier.checkAndRecordEventId("evt-2", 1700001024)?, "evt-2 re-admitted after LRU eviction")?;

    // TTL pruning
    const pruned = verifier.pruneExpiredDedup(1700001200);
    assertCond(pruned == 2 && verifier.dedupCount() == 0, "ttl prune clears expired")?;
}

// ============================================================================
// 4. Token Lifecycle Cache
// ============================================================================

fn testTokenState(alloc: std.mem.Allocator): ! {
    let ts = FeishuTokenState.init(alloc, 300);
    defer ts.deinit();

    assertCond(!ts.isValid(1000) && ts.needsRefresh(1000), "initial token empty")?;

    const resp_json = "{\"code\":0,\"msg\":\"ok\",\"tenant_access_token\":\"t-g104abc999\",\"expire\":7200}";
    ts.updateFromResponseJson(resp_json, 1000)?;
    assertCond(ts.isValid(1000) && !ts.needsRefresh(1000), "fresh token valid")?;
    assertCond(ts.remainingSecs(2000) == 6200, "remaining secs accurate")?;
    assertCond(!ts.needsRefresh(7899), "just before margin no refresh")?;
    assertCond(ts.needsRefresh(7900), "within 300s margin needs refresh")?;
    assertCond(ts.isValid(8199) && !ts.isValid(8200), "hard expiry boundary")?;

    let auth = ts.buildAuthHeader(alloc, 2000)?;
    defer auth.deinit();
    assertStrEq(auth.asSlice(), "Bearer t-g104abc999", "bearer auth header")?;

    ts.invalidate();
    assertCond(!ts.isValid(2000) && ts.needsRefresh(2000), "invalidated token cleared")?;

    let req = FeishuTokenState.buildTokenRequestJson(alloc, "cli_a", "sec_b")?;
    defer req.deinit();
    assertStrEq(req.asSlice(), "{\"app_id\":\"cli_a\",\"app_secret\":\"sec_b\"}", "token req json")?;
}

// ============================================================================
// 5. `im.message.receive_v1` Inbound Parsing & Mention Stripping
// ============================================================================

fn testInboundMessageParser(alloc: std.mem.Allocator): ! {
    // 5a. Group text message with @_user_1 bot mention + thread tracking
    const text_event =
        "{\"schema\":\"2.0\",\"header\":{\"event_id\":\"ev_msg_1\",\"event_type\":\"im.message.receive_v1\",\"app_id\":\"cli_app\",\"tenant_key\":\"tk_1\"}," ++
        "\"event\":{\"sender\":{\"sender_id\":{\"open_id\":\"ou_alice\",\"user_id\":\"u_alice\"},\"sender_type\":\"user\"}," ++
        "\"message\":{\"message_id\":\"om_msg_1\",\"chat_id\":\"oc_grp_1\",\"chat_type\":\"group\",\"root_id\":\"om_root_0\",\"parent_id\":\"om_parent_0\"," ++
        "\"thread_id\":\"omt_thread_9\",\"message_type\":\"text\",\"create_time\":\"1700001234567\"," ++
        "\"content\":\"{\\\"text\\\":\\\"@_user_1  帮我总结一下 @_user_2 的PR\\\"}\"," ++
        "\"mentions\":[{\"key\":\"@_user_1\",\"id\":{\"open_id\":\"ou_bot_99\"},\"name\":\"CapBot\"},{\"key\":\"@_user_2\",\"id\":{\"open_id\":\"ou_bob\"},\"name\":\"Bob\"}]}}}";

    let msg = parseInboundMessageEvent(alloc, text_event, "ou_bot_99", "CapBot")?;
    defer msg.deinit();
    assertStrEq(msg.event_id.asSlice(), "ev_msg_1", "inbound event_id")?;
    assertStrEq(msg.message_id.asSlice(), "om_msg_1", "inbound message_id")?;
    assertStrEq(msg.chat_id.asSlice(), "oc_grp_1", "inbound chat_id")?;
    assertCond(msg.chat_type == .Group && msg.isGroup(), "group chat type")?;
    assertCond(msg.is_reply && msg.is_bot_mentioned, "reply & bot mention detected")?;
    assertStrEq(msg.root_id.asSlice(), "om_root_0", "root_id")?;
    assertStrEq(msg.parent_id.asSlice(), "om_parent_0", "parent_id")?;
    assertStrEq(msg.resolveThreadTopicId(), "omt_thread_9", "thread_id priority")?;
    assertStrEq(msg.sender_open_id.asSlice(), "ou_alice", "sender open_id")?;
    assertStrEq(msg.clean_text.asSlice(), "帮我总结一下 的PR", "mentions stripped cleanly")?;
    assertStrEq(stripLeadingMentions("@_user_1 /reset"), "/reset", "stripLeadingMentions cmd")?;

    // 5b. Rich-text post message with title, link, code_block, inline img, and top-level files (folder skipped + dedup)
    const post_event =
        "{\"schema\":\"2.0\",\"header\":{\"event_id\":\"ev_post_1\",\"event_type\":\"im.message.receive_v1\"}," ++
        "\"event\":{\"sender\":{\"sender_id\":{\"open_id\":\"ou_bob\"}}," ++
        "\"message\":{\"message_id\":\"om_post_1\",\"chat_id\":\"oc_p2p_1\",\"chat_type\":\"p2p\",\"message_type\":\"post\"," ++
        "\"content\":\"{\\\"title\\\":\\\"周报摘要\\\",\\\"content\\\":[[{\\\"tag\\\":\\\"text\\\",\\\"text\\\":\\\"请看文档\\\"},{\\\"tag\\\":\\\"a\\\",\\\"text\\\":\\\"Design[v2]\\\",\\\"href\\\":\\\"https://docs.example.com/a(1)\\\"}],[{\\\"tag\\\":\\\"code_block\\\",\\\"language\\\":\\\"Rust\\\",\\\"text\\\":\\\"fn hi() {}\\\\n\\\"}],[{\\\"tag\\\":\\\"img\\\",\\\"image_key\\\":\\\"img_k1\\\"}]],\\\"files\\\":[{\\\"file_key\\\":\\\"file_f1\\\",\\\"file_name\\\":\\\"spec.pdf\\\"},{\\\"file_key\\\":\\\"file_dir\\\",\\\"is_folder\\\":true},{\\\"file_key\\\":\\\"file_f1\\\",\\\"file_name\\\":\\\"dup.pdf\\\"}]}\"}}}";

    let post = parseInboundMessageEvent(alloc, post_event, "", "")?;
    defer post.deinit();
    assertCond(post.chat_type == .P2p && !post.isGroup(), "p2p chat type")?;
    assertStrEq(post.resolveThreadTopicId(), "", "p2p topic id empty")?;
    assertStrEq(post.post_title.asSlice(), "周报摘要", "post title")?;
    assertContains(post.text.asSlice(), "[Design\\[v2\\]](<https://docs.example.com/a(1)>)", "post link escaped")?;
    assertContains(post.text.asSlice(), "```rust\nfn hi() {}\n```", "post code_block fenced")?;
    assertCond(post.attachments.length() == 2, "1 img + 1 deduped non-folder file")?;
    assertCond(post.post_file_count == 1, "post_file_count == 1")?;
    assertStrEq(post.attachments.buf[0].key.asSlice(), "img_k1", "img key")?;
    assertStrEq(post.attachments.buf[1].key.asSlice(), "file_f1", "file key")?;
}

// ============================================================================
// 6. Markdown Image Rewrite, UTF-8 Code-Fence Chunker & Outbound Builders
// ============================================================================

fn testMarkdownChunkerAndOutbound(alloc: std.mem.Allocator): ! {
    // 6a. Image rewrite preserves inline code & fenced code blocks (DeerFlow test_feishu_card_size parity)
    const md_in = "see ![chart](https://x.io/a.png \"t\") and `![inline](b)`\n```md\n![fenced](c)\n```\ntail ![d](https://x.io/d.png)";
    let md_out = rewriteFeishuCardMarkdown(alloc, md_in)?;
    defer md_out.deinit();
    assertContains(md_out.asSlice(), "see [chart](https://x.io/a.png) and `![inline](b)`", "outside rewritten, inline kept")?;
    assertContains(md_out.asSlice(), "```md\n![fenced](c)\n```", "fenced image kept literal")?;
    assertContains(md_out.asSlice(), "tail [d](https://x.io/d.png)", "tail image rewritten")?;

    // 6b. UTF-8 Chinese + fenced code block chunking
    let src = "第一段中文说明，包含多字节汉字与标点。\n\n```rust\nfn alpha() { println!(\"你好世界 1\"); }\nfn beta() { println!(\"你好世界 2\"); }\nfn gamma() { println!(\"你好世界 3\"); }\nfn delta() { println!(\"你好世界 4\"); }\n```\n\n结尾说明文字。";
    let chunks = chunkFeishuMarkdown(alloc, src, 120)?;
    defer chunks.deinit();
    assertCond(chunks.length() >= 3, "chunked into >= 3 chunks")?;

    let saw_reopen = false;
    let ci: usize = 0;
    while (ci < chunks.length()) : (ci += 1) {
        const seg = chunks.get(ci) ?? "";
        assertCond(std.unicode.utf8ValidateSlice(seg), "each chunk valid UTF-8")?;
        assertCond(seg.len <= 130, "chunk respects size budget")?;
        if (ci > 0 && std.mem.startsWith(u8, seg, "```rust\n")) saw_reopen = true;
    }
    assertCond(saw_reopen, "code fence reopened with rust language tag")?;

    // 6c. Card body byte budget & streaming clip
    assertCond(cardTextBodyBytes("\"\\") == 8, "double-escaped quote/backslash cost == 8")?;
    let clipped = clipCardText(alloc, "中文测试字符串非常长需要截断处理", 24, true)?;
    defer clipped.deinit();
    assertCond(std.unicode.utf8ValidateSlice(clipped.asSlice()), "clipped text valid UTF-8")?;
    assertCond(std.mem.endsWith(u8, clipped.asSlice(), "\n\n…"), "streaming clip marker")?;

    // 6d. Outbound Webhook & OpenAPI builders
    const signer = FeishuWebhookSigner.init("feishu-test-secret-key-2026")?;
    let wh_text = FeishuOutboundBuilder.buildWebhookText(alloc, "你好 \"飞书\"", 1700000000, signer)?;
    defer wh_text.deinit();
    assertCond(validateJsonStrict(wh_text.asSlice()), "webhook text valid json")?;
    assertContains(wh_text.asSlice(), "cT4mUzEx7uqgFFpPYxGve0pQ0+v1IhaSW4tzTMUKFHo=", "webhook includes hmac sign")?;

    const post_lines: [2][]const u8 = ["第一行", "第二行"];
    let wh_post = FeishuOutboundBuilder.buildWebhookPost(alloc, "通知标题", post_lines[0..], "zh_cn", null, null)?;
    defer wh_post.deinit();
    assertCond(validateJsonStrict(wh_post.asSlice()), "webhook post valid json")?;

    let create_req = FeishuOutboundBuilder.buildCreateTextMessage(alloc, "oc_chat_1", "Hello", "uuid-1")?;
    defer create_req.deinit();
    assertCond(validateJsonStrict(create_req.asSlice()), "openapi create msg valid json")?;

    let patch_req = FeishuOutboundBuilder.buildPatchCardMessage(alloc, "{\"schema\":\"2.0\"}")?;
    defer patch_req.deinit();
    assertCond(validateJsonStrict(patch_req.asSlice()), "openapi patch msg valid json")?;
}

// ============================================================================
// 7. Interactive Card Schema 2.0 Builder & Streaming Patch Card
// ============================================================================

fn testInteractiveCardBuilder(alloc: std.mem.Allocator): ! {
    // Verify all 12 official template colors round-trip
    const colors: [12]CardTemplateColor = [
        .Blue, .Wathet, .Turquoise, .Green, .Yellow, .Orange,
        .Red, .Carmine, .Violet, .Purple, .Indigo, .Grey,
    ];
    let i: usize = 0;
    while (i < colors.len) : (i += 1) {
        const parsed_c = CardTemplateColor.parse(colors[i].asStr()) ?? return error.TestAssertionFailed;
        assertCond(parsed_c == colors[i], "template color round-trip")?;
    }

    let builder = FeishuCardBuilder.init(alloc);
    defer builder.deinit();

    builder.setHeader("部署发布确认", "prod-us-east-1", .Indigo)?;
    builder.addHeaderTag("v2.4.0", .Turquoise)?;
    builder.setBodyPadding("12px 16px 12px 16px")?;
    builder.setSummary("待确认部署")?;
    builder.addMarkdown("变更预览：![graph](https://cdn.example.com/g.png)")?;
    builder.addPlainDiv("纯文本摘要")?;
    builder.addLarkMdDiv("**状态**: 就绪")?;
    const div_fields: [2]CardDivField = [
        CardDivField{ content_md: "**服务**\ngateway", is_short: true },
        CardDivField{ content_md: "**副本**\n6", is_short: true },
    ];
    builder.addDivWithFields(div_fields[0..])?;
    builder.addDivider()?;
    builder.addCollapsiblePanel("SQL 迁移详情", "```sql\nALTER TABLE sessions ADD COLUMN tier INT;\n```", false, .Orange)?;

    const opts: [2]CardSelectOption = [
        CardSelectOption{ label: "灰度 10%", value: "canary_10" },
        CardSelectOption{ label: "全量发布", value: "full" },
    ];
    builder.addSelectDropdown("rollout_mode", "选择发布策略", opts[0..], "canary_10", "{\"k\":\"v\"}")?;

    const inputs: [1]CardInputSpec = [
        CardInputSpec{ name: "deploy_note", placeholder: "输入发布说明", label: "说明", required: false, max_length: 120 },
    ];
    builder.addFormSection(
        "deploy_form",
        inputs[0..],
        CardButtonSpec{ label: "立即发布", btn_type: .Primary, value_json: "{\"action\":\"deploy\"}", name: "submit_deploy" },
        CardButtonSpec{ label: "重置", btn_type: .Default, value_json: "{}", name: "reset_deploy" },
    )?;

    const btns: [2]CardButtonSpec = [
        CardButtonSpec{ label: "批准", btn_type: .Primary, value_json: "{\"ok\":true}" },
        CardButtonSpec{
            label: "终止",
            btn_type: .Danger,
            value_json: "{\"ok\":false}",
            confirm: CardConfirmModal{ title: "确认终止？", text: "将取消本次发布" },
        },
    ];
    builder.addButtonRow(btns[0..])?;
    builder.addStreamingFooter(.Streaming, "正在检查健康状态", 1280)?;

    let card_json = builder.build(alloc)?;
    defer card_json.deinit();
    assertCond(validateJsonStrict(card_json.asSlice()), "full schema 2.0 card valid json")?;
    assertContains(card_json.asSlice(), "\"schema\":\"2.0\"", "schema 2.0 marker")?;
    assertContains(card_json.asSlice(), "\"template\":\"indigo\"", "indigo header template")?;
    assertContains(card_json.asSlice(), "[graph](https://cdn.example.com/g.png)", "card image rewritten to link")?;
    assertContains(card_json.asSlice(), "\"tag\":\"collapsible_panel\"", "collapsible panel present")?;
    assertContains(card_json.asSlice(), "\"tag\":\"select_static\"", "select dropdown present")?;
    assertContains(card_json.asSlice(), "\"tag\":\"form\"", "form section present")?;
    assertContains(card_json.asSlice(), "\"confirm\":{", "confirm modal present")?;

    // Streaming patch card + OpenAPI patch envelope
    let stream_card = FeishuCardBuilder.buildStreamingPatchCard(alloc, "Agent 回复", "正在分析日志...", .Streaming, "step 2/4", 840)?;
    defer stream_card.deinit();
    assertCond(validateJsonStrict(stream_card.asSlice()), "streaming card valid json")?;
    assertContains(stream_card.asSlice(), "\"streaming_mode\":true", "streaming mode enabled")?;

    let patch_body = FeishuOutboundBuilder.buildPatchCardMessage(alloc, stream_card.asSlice())?;
    defer patch_body.deinit();
    assertCond(validateJsonStrict(patch_body.asSlice()), "streaming patch envelope valid json")?;
}

// ============================================================================
// 8. Card Callback Parser (v2 & v1), PendingCardRegistry & Approval Workflow
// ============================================================================

fn testCardCallbacksAndApprovalWorkflow(alloc: std.mem.Allocator): ! {
    // 8a. Build approval card
    let approval_card = buildApprovalCard(alloc, ApprovalCardSpec{
        request_id: "req-shell-007",
        callback_token: "tok-one-time-xyz",
        title: "Shell 命令执行审批",
        tool_name: "bash.exec",
        summary: "请求执行 `kubectl rollout restart deploy/api`",
        details_markdown: "```bash\nkubectl -n prod rollout restart deploy/api\n```",
        requester: "ou_originator",
        risk_level: .Critical,
        include_reason_input: true,
    })?;
    defer approval_card.deinit();
    assertCond(validateJsonStrict(approval_card.asSlice()), "approval card valid json")?;
    assertContains(approval_card.asSlice(), "\"template\":\"red\"", "critical risk uses red header")?;
    assertContains(approval_card.asSlice(), "tok-one-time-xyz", "callback_token embedded")?;

    // 8b. Register one-time originator-bound pending card
    let reg = PendingCardRegistry.init(alloc, 1800, 100)?;
    defer reg.deinit();
    const allowed: [2][]const u8 = ["approve", "reject"];
    reg.register(PendingCardInput{
        callback_token: "tok-one-time-xyz",
        request_id: "req-shell-007",
        thread_id: "thr-1",
        chat_id: "oc_chat_1",
        originator_open_id: "ou_originator",
        card_message_id: "om_card_1",
        allowed_actions: allowed[0..],
        created_at_secs: 1000,
    })?;

    // 8c. Non-originator click -> NotOriginator toast (entry kept intact!)
    const intruder_cb_json =
        "{\"schema\":\"2.0\",\"header\":{\"event_id\":\"ev_cb_0\",\"event_type\":\"card.action.trigger\",\"token\":\"htok\",\"app_id\":\"cli_1\",\"tenant_key\":\"tk_1\"}," ++
        "\"event\":{\"operator\":{\"open_id\":\"ou_intruder\"},\"token\":\"c-tok-0\"," ++
        "\"action\":{\"tag\":\"button\",\"name\":\"btn_approve\",\"value\":{\"workflow\":\"approval\",\"decision\":\"approve\",\"request_id\":\"req-shell-007\",\"callback_token\":\"tok-one-time-xyz\",\"title\":\"Shell 命令执行审批\"}," ++
        "\"form_value\":{\"approval_reason\":\"unauthorized\"}}," ++
        "\"context\":{\"open_message_id\":\"om_card_1\",\"open_chat_id\":\"oc_chat_1\"}}}";

    let cb_intruder = FeishuCardCallbackParser.parse(alloc, intruder_cb_json)?;
    defer cb_intruder.deinit();
    assertCond(cb_intruder.is_v2, "parsed as v2 callback")?;
    assertStrEq(cb_intruder.operator_open_id.asSlice(), "ou_intruder", "operator open_id")?;
    assertStrEq(cb_intruder.open_message_id.asSlice(), "om_card_1", "open_message_id")?;
    assertStrEq(cb_intruder.open_chat_id.asSlice(), "oc_chat_1", "open_chat_id")?;
    assertStrEq(cb_intruder.getFormValue("approval_reason") ?? "", "unauthorized", "form_value extracted")?;

    let intruder_res = handleApprovalAction(alloc, &cb_intruder, &reg, 1050)?;
    defer intruder_res.deinit();
    assertCond(intruder_res.decision == .NotOriginator, "intruder rejected as NotOriginator")?;
    assertCond(reg.count() == 1, "pending card preserved after intruder click")?;
    assertCond(validateJsonStrict(intruder_res.response_json.asSlice()), "intruder toast valid json")?;

    // 8d. Real originator approves -> Approved + toast + Schema 2.0 in-place replacement card!
    const approve_cb_json =
        "{\"schema\":\"2.0\",\"header\":{\"event_id\":\"ev_cb_1\",\"event_type\":\"card.action.trigger\"}," ++
        "\"event\":{\"operator\":{\"open_id\":\"ou_originator\"},\"token\":\"c-tok-1\"," ++
        "\"action\":{\"tag\":\"button\",\"name\":\"btn_approve\",\"value\":{\"workflow\":\"approval\",\"decision\":\"approve\",\"request_id\":\"req-shell-007\",\"callback_token\":\"tok-one-time-xyz\",\"title\":\"Shell 命令执行审批\"}," ++
        "\"form_value\":{\"approval_reason\":\"LGTM prod verified\"}}," ++
        "\"context\":{\"open_message_id\":\"om_card_1\",\"open_chat_id\":\"oc_chat_1\"}}}";

    let cb_ok = FeishuCardCallbackParser.parse(alloc, approve_cb_json)?;
    defer cb_ok.deinit();
    let ok_res = handleApprovalAction(alloc, &cb_ok, &reg, 1100)?;
    defer ok_res.deinit();
    assertCond(ok_res.decision == .Approved, "originator approved")?;
    assertStrEq(ok_res.reason.asSlice(), "LGTM prod verified", "approval reason captured")?;
    assertCond(reg.count() == 0, "one-time token consumed")?;
    assertCond(validateJsonStrict(ok_res.response_json.asSlice()), "approval response valid json")?;
    assertContains(ok_res.response_json.asSlice(), "\"type\":\"success\"", "success toast")?;
    assertContains(ok_res.response_json.asSlice(), "\"type\":\"raw\",\"data\":", "v2 raw in-place replacement card")?;
    assertContains(ok_res.response_json.asSlice(), "LGTM prod verified", "reason rendered in terminal card")?;

    // 8e. Replay of same callback fails closed (ExpiredOrUnknown)
    let replay_res = handleApprovalAction(alloc, &cb_ok, &reg, 1105)?;
    defer replay_res.deinit();
    assertCond(replay_res.decision == .ExpiredOrUnknown, "replay rejected")?;

    // 8f. Legacy v1 callback parsing & response
    const v1_cb_json =
        "{\"open_id\":\"ou_legacy\",\"open_message_id\":\"om_v1\",\"open_chat_id\":\"oc_v1\",\"token\":\"v1_tok\"," ++
        "\"action\":{\"tag\":\"button\",\"value\":{\"workflow\":\"approval\",\"decision\":\"reject\",\"request_id\":\"req-v1\",\"callback_token\":\"\"},\"form_value\":{\"approval_reason\":\"too risky\"}}}";
    let cb_v1 = FeishuCardCallbackParser.parse(alloc, v1_cb_json)?;
    defer cb_v1.deinit();
    assertCond(!cb_v1.is_v2, "legacy v1 detected")?;
    assertStrEq(cb_v1.token.asSlice(), "v1_tok", "v1 token")?;
    let v1_res = handleApprovalAction(alloc, &cb_v1, null, 1200)?;
    defer v1_res.deinit();
    assertCond(v1_res.decision == .Rejected, "legacy v1 reject handled")?;
    assertCond(validateJsonStrict(v1_res.response_json.asSlice()), "legacy v1 response valid json")?;

    let err_toast = FeishuCardCallbackResponse.toast(alloc, .Error, "操作失败")?;
    defer err_toast.deinit();
    assertStrEq(err_toast.asSlice(), "{\"toast\":{\"type\":\"error\",\"content\":\"操作失败\"}}", "error toast")?;
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    testConfigAndEndpoints(alloc)?;
    testWebhookSigner(alloc)?;
    testEventVerifierAndDedup(alloc)?;
    testEventDedupPipeline(alloc)?;
    testTokenState(alloc)?;
    testInboundMessageParser(alloc)?;
    testMarkdownChunkerAndOutbound(alloc)?;
    testInteractiveCardBuilder(alloc)?;
    testCardCallbacksAndApprovalWorkflow(alloc)?;

    const leak_status = gpa.deinit();
    if (leak_status != .ok) {
        std.debug.print("MEMORY LEAK DETECTED!\n", .{});
        return error.MemoryLeak;
    }
    std.debug.print("ALL FEISHU & INTERACTIVE CARD V2 TESTS PASSED (0 LEAKS)\n", .{});
}
