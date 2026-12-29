// Origin: Pure-CP Zero-FFI Production Verification Suite for @agent/channel CN IM Adapters
// Verifies DingTalk (dingtalk.cp) & WeCom (wecom.cp) under std.heap.DebugAllocator (0-leak check):
//   1. DingTalk HMAC-SHA256 + Base64 + URL-encode signing, constant-time verify, ±3600s replay & tamper rejection
//   2. DingTalk inbound DM/Group/richText/picture/audio/file parsing, @mention stripping, dedup ring, markdown adapt
//   3. DingTalk outbound Webhook, ActionCard (single & multi), FeedCard, AI Card streaming, UTF-8 chunking & TokenCache
//   4. WeCom SHA-1 sorted-args signature & constant-time GET echostr / POST callback verification
//   5. WeCom XML/CDATA/XXE-guarded & JSON/AI-Bot envelope parsing, CDATA-safe passive reply & dedup ring
//   6. WeCom Webhook Bot & Enterprise App text/markdown/markdown_v2/news/template_card, 2048B/4096B chunking,
//      TokenCache & multi-tenant WeComAccountRegistry

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    DINGTALK_REPLAY_WINDOW_MS,
    DingTalkError,
    DingTalkConversationType,
    DingTalkMsgType,
    DingTalkBtnOrientation,
    DingTalkCardFlowStatus,
    DingTalkConfig,
    DingTalkSigner,
    DingTalkInboundParser,
    DingTalkDedupRing,
    DingTalkActionButton,
    DingTalkFeedLink,
    DingTalkOutboundBuilder,
    DingTalkAiCardTracker,
    DingTalkTokenCache,
    stripLeadingAtMentions,
    adaptMarkdownForDingTalk,
} from "../../packages/@agent/channel/src/im/dingtalk.cp";
import {
    WECOM_MAX_TEXT_BYTES,
    WECOM_MAX_MARKDOWN_BYTES,
    WECOM_TOKEN_PLACEHOLDER,
    WECOM_SECRET_PLACEHOLDER,
    WeComError,
    WeComMsgType,
    WeComTemplateCardType,
    WeComChatType,
    WeComConfig,
    WeComSignature,
    extractXmlTagValue,
    WeComCallbackParser,
    WeComDedupRing,
    WeComNewsArticle,
    WeComKvItem,
    WeComCardButton,
    WeComCardAction,
    WeComTemplateCard,
    WeComOutboundBuilder,
    WeComTokenCache,
    WeComAccountRegistry,
} from "../../packages/@agent/channel/src/im/wecom.cp";

fn assertCond(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        @panic(msg);
    }
}

fn contains(haystack: string, needle: string): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn isValidUtf8(s: string): bool {
    return std.unicode.utf8ValidateSlice(s);
}

fn testDingTalkSigner(alloc: std.mem.Allocator)! {
    const secret = "SEC_test_dingtalk_secret_2026";
    const ts_ms: i64 = 1767000000000;

    // Cross-verify against independent std.crypto HMAC-SHA256 + Base64
    let sign_input = OwnedBytes.init(alloc);
    sign_input.appendFmt("{d}\n{s}", .{ ts_ms, secret }) catch unreachable;
    let ref_mac: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&ref_mac, sign_input.asSlice(), secret);
    let ref_b64: [44]u8 = undefined;
    const ref_b64_slice = std.base64.standard.Encoder.encode(&ref_b64, &ref_mac);

    let b64_sig = DingTalkSigner.signBase64(alloc, secret, ts_ms)?;
    assertCond(std.mem.eql(u8, b64_sig.asSlice(), ref_b64_slice), "DingTalk Base64 HMAC matches std.crypto");

    let url_sig = DingTalkSigner.signWebhookQuery(alloc, secret, ts_ms)?;
    assertCond(url_sig.len >= 44, "DingTalk URL-encoded query sig non-empty");
    // Ensure '+' '/' '=' are percent-encoded
    assertCond(std.mem.indexOfScalar(u8, url_sig.asSlice(), '+') == null, "No raw '+' in URL sig");
    assertCond(std.mem.indexOfScalar(u8, url_sig.asSlice(), '/') == null, "No raw '/' in URL sig");
    assertCond(std.mem.indexOfScalar(u8, url_sig.asSlice(), '=') == null, "No raw '=' in URL sig");

    let signed_url = DingTalkSigner.buildSignedWebhookUrl(
        alloc,
        "https://oapi.dingtalk.com/robot/send?access_token=abc123",
        secret,
        ts_ms,
    )?;
    assertCond(contains(signed_url.asSlice(), "&timestamp=1767000000000&sign="), "Signed webhook URL contains timestamp & sign");

    // Valid constant-time verification within ±3600s window
    DingTalkSigner.verifyHeaderSign(secret, ts_ms, ts_ms + DINGTALK_REPLAY_WINDOW_MS, b64_sig.asSlice(), DINGTALK_REPLAY_WINDOW_MS)?;
    DingTalkSigner.verifyWebhookSign(secret, ts_ms, ts_ms - DINGTALK_REPLAY_WINDOW_MS, url_sig.asSlice(), DINGTALK_REPLAY_WINDOW_MS)?;
    DingTalkSigner.verifyCallback(secret, ts_ms, ts_ms + 5000, b64_sig.asSlice(), DINGTALK_REPLAY_WINDOW_MS)?;
    DingTalkSigner.verifyCallback(secret, ts_ms, ts_ms + 5000, url_sig.asSlice(), DINGTALK_REPLAY_WINDOW_MS)?;

    // Replay rejection beyond ±3600s
    let replay_past_rejected = false;
    DingTalkSigner.verifyCallback(secret, ts_ms, ts_ms + DINGTALK_REPLAY_WINDOW_MS + 1, b64_sig.asSlice(), DINGTALK_REPLAY_WINDOW_MS) catch |e| {
        replay_past_rejected = (e == DingTalkError.TimestampExpired);
    };
    assertCond(replay_past_rejected, "DingTalk rejects timestamp > +3600s");

    let replay_future_rejected = false;
    DingTalkSigner.verifyCallback(secret, ts_ms, ts_ms - DINGTALK_REPLAY_WINDOW_MS - 1, url_sig.asSlice(), DINGTALK_REPLAY_WINDOW_MS) catch |e| {
        replay_future_rejected = (e == DingTalkError.TimestampExpired);
    };
    assertCond(replay_future_rejected, "DingTalk rejects timestamp < -3600s");

    // Tamper rejection (wrong secret & mutated signature)
    let bad_secret_rejected = false;
    DingTalkSigner.verifyCallback("SEC_wrong", ts_ms, ts_ms, b64_sig.asSlice(), DINGTALK_REPLAY_WINDOW_MS) catch |e| {
        bad_secret_rejected = (e == DingTalkError.InvalidSignature);
    };
    assertCond(bad_secret_rejected, "DingTalk rejects wrong secret");

    let tampered = OwnedBytes.fromSlice(alloc, b64_sig.asSlice()) catch unreachable;
    tampered.asMutSlice()[0] = if (tampered.asSlice()[0] == 'A') 'B' else 'A';
    let tamper_rejected = false;
    DingTalkSigner.verifyHeaderSign(secret, ts_ms, ts_ms, tampered.asSlice(), DINGTALK_REPLAY_WINDOW_MS) catch |e| {
        tamper_rejected = (e == DingTalkError.InvalidSignature);
    };
    assertCond(tamper_rejected, "DingTalk rejects tampered signature");
}

fn testDingTalkInboundAndDedup(alloc: std.mem.Allocator)! {
    // 1. DM text callback
    const dm_json = "{\"msgId\":\"msg_dm_001\",\"conversationId\":\"cid_p2p_1\",\"conversationType\":\"1\",\"senderStaffId\":\"staff_alice\",\"senderNick\":\"Alice\",\"msgtype\":\"text\",\"text\":{\"content\":\"  Hello DingTalk!\\nLine 2  \"},\"sessionWebhook\":\"https://oapi.dingtalk.com/robot/sendBySession?session=xyz\",\"sessionWebhookExpiredTime\":1767003600000,\"createAt\":1767000000000,\"isInAtList\":false}";
    let dm = DingTalkInboundParser.parse(alloc, dm_json)?;
    assertCond(dm.conversation_type == DingTalkConversationType.DirectMessage, "DM conv type == 1");
    assertCond(std.mem.eql(u8, dm.chatId(), "staff_alice"), "DM chatId == senderStaffId");
    assertCond(std.mem.eql(u8, dm.topicId(), ""), "DM topicId empty");
    assertCond(std.mem.eql(u8, dm.sender_nick.asSlice(), "Alice"), "DM senderNick");
    assertCond(std.mem.eql(u8, dm.clean_text.asSlice(), "Hello DingTalk!\nLine 2"), "DM unescaped clean_text");
    assertCond(dm.isSessionWebhookValid(1767001000000), "sessionWebhook valid before expiry");
    assertCond(!dm.isSessionWebhookValid(1767003600001), "sessionWebhook expired after expiry");
    assertCond(!dm.is_command, "DM greeting is not slash command");

    // 2. Group callback with numeric conversationType=2 and leading @mention + slash command
    const grp_json = "{\"msgId\":\"msg_grp_002\",\"conversationId\":\"cid_group_99\",\"conversationType\":2,\"conversationTitle\":\"Core Eng\",\"senderStaffId\":\"staff_bob\",\"senderNick\":\"Bob\",\"msgtype\":\"text\",\"text\":{\"content\":\"@CapBot /new project\"},\"isInAtList\":true}";
    let grp = DingTalkInboundParser.parse(alloc, grp_json)?;
    assertCond(grp.conversation_type == DingTalkConversationType.Group, "Group conv type == 2");
    assertCond(std.mem.eql(u8, grp.chatId(), "cid_group_99"), "Group chatId == conversationId");
    assertCond(std.mem.eql(u8, grp.topicId(), "msg_grp_002"), "Group topicId == msgId");
    assertCond(std.mem.eql(u8, grp.clean_text.asSlice(), "/new project"), "@mention stripped cleanly");
    assertCond(grp.is_command, "Slash command detected after @mention");
    assertCond(grp.is_in_at_list, "isInAtList true");

    // 3. RichText with inline picture downloadCode
    const rt_json = "{\"msgId\":\"msg_rt_003\",\"conversationId\":\"cid_group_99\",\"conversationType\":\"2\",\"senderStaffId\":\"staff_bob\",\"msgtype\":\"richText\",\"content\":{\"richText\":[{\"text\":\"Look at\"},{\"downloadCode\":\"dl_img_42\"},{\"text\":\"this chart\"}]}}";
    let rt = DingTalkInboundParser.parse(alloc, rt_json)?;
    assertCond(rt.msg_type == DingTalkMsgType.RichText, "richText msgtype");
    assertCond(std.mem.eql(u8, rt.clean_text.asSlice(), "Look at this chart"), "richText segments joined");
    assertCond(rt.attachmentCount() == 1, "richText extracted 1 inline image");
    assertCond(std.mem.eql(u8, rt.attachments.items[0].download_code.asSlice(), "dl_img_42"), "richText downloadCode");

    // 4. Audio & File messages
    const audio_json = "{\"msgId\":\"msg_aud_004\",\"conversationId\":\"cid_1\",\"conversationType\":\"1\",\"senderStaffId\":\"u1\",\"msgtype\":\"audio\",\"content\":{\"downloadCode\":\"dl_aud_1\",\"recognition\":\"deploy staging now\",\"duration\":3200}}";
    let aud = DingTalkInboundParser.parse(alloc, audio_json)?;
    assertCond(aud.msg_type == DingTalkMsgType.Audio, "audio msgtype");
    assertCond(std.mem.eql(u8, aud.clean_text.asSlice(), "deploy staging now"), "audio recognition text");
    assertCond(aud.attachmentCount() == 1 and aud.attachments.items[0].duration_ms == 3200, "audio attachment metadata");

    const file_json = "{\"msgId\":\"msg_file_005\",\"conversationId\":\"cid_1\",\"conversationType\":\"1\",\"senderStaffId\":\"u1\",\"msgtype\":\"file\",\"content\":{\"downloadCode\":\"dl_pdf_9\",\"fileName\":\"report.pdf\"}}";
    let fmsg = DingTalkInboundParser.parse(alloc, file_json)?;
    assertCond(fmsg.msg_type == DingTalkMsgType.File and fmsg.attachmentCount() == 1, "file msgtype + attachment");
    assertCond(std.mem.eql(u8, fmsg.attachments.items[0].filename.asSlice(), "report.pdf"), "file filename");

    const pic_json = "{\"msgId\":\"msg_pic_006\",\"conversationId\":\"cid_1\",\"conversationType\":\"1\",\"senderStaffId\":\"u1\",\"msgtype\":\"picture\",\"content\":{\"downloadCode\":\"dl_pic_7\"}}";
    let pmsg = DingTalkInboundParser.parse(alloc, pic_json)?;
    assertCond(pmsg.msg_type == DingTalkMsgType.Picture and pmsg.attachmentCount() == 1, "picture msgtype + attachment");
    let src_key = grp.cardSourceKey(alloc)?;
    assertCond(std.mem.eql(u8, src_key.asSlice(), "2:staff_bob:cid_group_99:msg_grp_002"), "cardSourceKey format");

    // 5. Fullwidth mention strip + Markdown adaptation + ACK validation
    assertCond(std.mem.eql(u8, stripLeadingAtMentions("＠小助手 /status"), "/status"), "Fullwidth @ mention stripped");
    let md_adapted = adaptMarkdownForDingTalk(alloc, "Use `cap run`:\n```cp\nfn hi() {}\n```\n---")?;
    assertCond(contains(md_adapted.asSlice(), "**cap run**"), "Inline code converted to bold");
    assertCond(contains(md_adapted.asSlice(), "> **cp**\n> fn hi() {}"), "Code fence converted to blockquote");
    assertCond(contains(md_adapted.asSlice(), "───────────"), "Horizontal rule adapted");

    DingTalkInboundParser.validateRobotSendResponse("{\"processQueryKey\":\"pqk_123\"}", "u1")?;
    let ack_rejected = false;
    DingTalkInboundParser.validateRobotSendResponse("{\"processQueryKey\":\"pqk_123\",\"invalidStaffIdList\":[\"u1\"]}", "u1") catch |e| {
        ack_rejected = (e == DingTalkError.ApiRejected);
    };
    assertCond(ack_rejected, "Robot send ACK rejects invalidStaffIdList recipient");

    // 6. Dedup ring
    let dedup = DingTalkDedupRing.init(alloc, 4, 60_000);
    assertCond(!(dedup.checkAndInsert("m1", 1000)?), "First m1 not dup");
    assertCond(dedup.checkAndInsert("m1", 2000)?, "Second m1 within TTL is dup");
    assertCond(!(dedup.checkAndInsert("m1", 70_000)?), "m1 after TTL not dup");
}

fn testDingTalkOutboundCardsAndToken(alloc: std.mem.Allocator)! {
    const at_users: [1]string = .{"staff_alice"};
    const empty_list: []const string = at_users[0..0];
    let txt_json = DingTalkOutboundBuilder.buildWebhookText(alloc, "Build passed!", empty_list, &at_users, false)?;
    assertCond(contains(txt_json.asSlice(), "\"msgtype\":\"text\"") and contains(txt_json.asSlice(), "\"atUserIds\":[\"staff_alice\"]"), "Webhook text JSON");

    let md_json = DingTalkOutboundBuilder.buildWebhookMarkdown(alloc, "Release", "### v1.0\nAll green", empty_list, empty_list, true)?;
    assertCond(contains(md_json.asSlice(), "\"msgtype\":\"markdown\"") and contains(md_json.asSlice(), "\"isAtAll\":true"), "Webhook markdown JSON");

    let ac_single = DingTalkOutboundBuilder.buildActionCardSingle(alloc, "Deploy", "Ready?", "Open", "https://example.com/deploy", DingTalkBtnOrientation.Horizontal)?;
    assertCond(contains(ac_single.asSlice(), "\"singleTitle\":\"Open\"") and contains(ac_single.asSlice(), "\"btnOrientation\":\"1\""), "ActionCard single JSON");

    const btns: [2]DingTalkActionButton = .{
        DingTalkActionButton{ title: "Approve", action_url: "https://example.com/ok" },
        DingTalkActionButton{ title: "Reject", action_url: "https://example.com/no" },
    };
    let ac_multi = DingTalkOutboundBuilder.buildActionCardMulti(alloc, "Approval", "Please review", &btns, DingTalkBtnOrientation.Vertical)?;
    assertCond(contains(ac_multi.asSlice(), "\"btns\":[{\"title\":\"Approve\"") and contains(ac_multi.asSlice(), "\"btnOrientation\":\"0\""), "ActionCard multi JSON");

    const links: [2]DingTalkFeedLink = .{
        DingTalkFeedLink{ title: "Item 1", message_url: "https://a.test/1", pic_url: "https://a.test/1.png" },
        DingTalkFeedLink{ title: "Item 2", message_url: "https://a.test/2", pic_url: "https://a.test/2.png" },
    };
    let fc_json = DingTalkOutboundBuilder.buildFeedCard(alloc, &links)?;
    assertCond(contains(fc_json.asSlice(), "\"msgtype\":\"feedCard\"") and contains(fc_json.asSlice(), "\"picURL\":\"https://a.test/2.png\""), "FeedCard JSON");

    // Robot OpenAPI P2P / Group markdown & media payloads
    let p2p_md = DingTalkOutboundBuilder.buildRobotP2pMarkdown(alloc, "bot_01", "staff_alice", "Alert", "CPU 95%")?;
    assertCond(contains(p2p_md.asSlice(), "\"msgKey\":\"sampleMarkdown\"") and contains(p2p_md.asSlice(), "\"userIds\":[\"staff_alice\"]"), "Robot P2P markdown");
    let grp_md = DingTalkOutboundBuilder.buildRobotGroupMarkdown(alloc, "bot_01", "cid_grp", "Alert", "OK")?;
    assertCond(contains(grp_md.asSlice(), "\"openConversationId\":\"cid_grp\""), "Robot Group markdown");
    let img_media = DingTalkOutboundBuilder.buildRobotMediaPayload(alloc, "bot_01", DingTalkConversationType.DirectMessage, "staff_alice", "media_img_1", "", 0, true)?;
    assertCond(contains(img_media.asSlice(), "\"msgKey\":\"sampleImageMsg\""), "Robot image payload");
    let file_media = DingTalkOutboundBuilder.buildRobotMediaPayload(alloc, "bot_01", DingTalkConversationType.Group, "cid_grp", "media_f_1", "spec.pdf", 4096, false)?;
    assertCond(contains(file_media.asSlice(), "\"msgKey\":\"sampleFile\"") and contains(file_media.asSlice(), "spec.pdf"), "Robot file payload");

    // AI Card streaming lifecycle (DM & Group, PROCESSING -> INPUTING -> FINISHED / FAILED)
    let card_create_dm = DingTalkOutboundBuilder.buildAiCardCreateAndDeliver(
        alloc, "tpl_ai_001", "track_dm_1", DingTalkConversationType.DirectMessage, "staff_alice", "",
        "Working...", DingTalkCardFlowStatus.Processing,
    )?;
    assertCond(contains(card_create_dm.asSlice(), "dtv1.card//IM_ROBOT.staff_alice"), "AI Card DM openSpaceId");

    let card_create = DingTalkOutboundBuilder.buildAiCardCreateAndDeliver(
        alloc, "tpl_ai_001", "track_abc123", DingTalkConversationType.Group, "cid_group_99", "ding_robot_01",
        "Thinking...", DingTalkCardFlowStatus.Processing,
    )?;
    assertCond(contains(card_create.asSlice(), "\"cardTemplateId\":\"tpl_ai_001\""), "AI Card templateId");
    assertCond(contains(card_create.asSlice(), "\"outTrackId\":\"track_abc123\""), "AI Card outTrackId");
    assertCond(contains(card_create.asSlice(), "\"flowStatus\":\"1\""), "AI Card PROCESSING status");
    assertCond(contains(card_create.asSlice(), "dtv1.card//IM_GROUP.cid_group_99"), "AI Card group openSpaceId");

    let card_stream = DingTalkOutboundBuilder.buildAiCardStreamUpdate(
        alloc, "track_abc123", "guid-001", "content", "Partial answer...", DingTalkCardFlowStatus.Inputing, true, false, false,
    )?;
    assertCond(contains(card_stream.asSlice(), "\"flowStatus\":\"2\"") and contains(card_stream.asSlice(), "\"isFinalize\":false"), "AI Card INPUTING stream chunk");

    let card_finish = DingTalkOutboundBuilder.buildAiCardStreamUpdate(
        alloc, "track_abc123", "guid-002", "content", "Final answer!", DingTalkCardFlowStatus.Finished, true, true, false,
    )?;
    assertCond(contains(card_finish.asSlice(), "\"flowStatus\":\"3\"") and contains(card_finish.asSlice(), "\"isFinalize\":true"), "AI Card FINISHED stream");

    let card_fail = DingTalkOutboundBuilder.buildAiCardStatusUpdate(alloc, "track_abc123", "Upstream timeout", DingTalkCardFlowStatus.Failed)?;
    assertCond(contains(card_fail.asSlice(), "\"flowStatus\":\"5\""), "AI Card FAILED status update");

    let tracker = DingTalkAiCardTracker.init(alloc);
    tracker.register("2:bob:cid_group_99:msg_1", "track_abc123")?;
    assertCond(std.mem.eql(u8, tracker.lookupTrackId("2:bob:cid_group_99:msg_1").?, "track_abc123"), "Tracker lookupTrackId");
    assertCond(tracker.lookupStatus("2:bob:cid_group_99:msg_1").? == DingTalkCardFlowStatus.Processing, "Tracker initial PROCESSING");
    const tid = tracker.transition("2:bob:cid_group_99:msg_1", DingTalkCardFlowStatus.Inputing)?;
    assertCond(std.mem.eql(u8, tid, "track_abc123"), "Tracker transition returns track_id");
    assertCond(tracker.activeCount() == 1 and tracker.remove("2:bob:cid_group_99:msg_1") and tracker.activeCount() == 0, "Tracker cleanup");

    // UTF-8 byte-budget + code-fence chunking
    let big_md = OwnedBytes.init(alloc);
    big_md.appendSlice("```cp\n") catch unreachable;
    let i: usize = 0;
    while (i < 12) : (i += 1) {
        big_md.appendSlice("const msg = \"你好钉钉AI流式卡片测试数据\";\n") catch unreachable;
    }
    big_md.appendSlice("```\n") catch unreachable;

    let chunks = DingTalkOutboundBuilder.chunkUtf8(alloc, big_md.asSlice(), 160)?;
    assertCond(chunks.count() >= 3, "DingTalk chunker produced multiple chunks");
    let c_idx: usize = 0;
    while (c_idx < chunks.count()) : (c_idx += 1) {
        const ch = chunks.at(c_idx);
        assertCond(ch.len <= 160, "DingTalk chunk respects max_bytes");
        assertCond(isValidUtf8(ch), "DingTalk chunk is valid UTF-8");
        assertCond(contains(ch, "```"), "DingTalk chunk preserves code fence");
    }

    // Config & TokenCache
    let cfg = DingTalkConfig.init(alloc)?;
    cfg.setAppKeySecret("ding_key_1", "ding_sec_1")?;
    cfg.setWebhook("https://oapi.dingtalk.com/robot/send?access_token=abc", "SEC_wh_1")?;
    cfg.setRobotCode("robot_code_99")?;
    cfg.setCardTemplateId("tpl_ai_001")?;
    cfg.addAllowedUser("staff_alice")?;
    cfg.validateForStream()?;
    cfg.validateForWebhook()?;
    assertCond(std.mem.eql(u8, cfg.effectiveRobotCode(), "robot_code_99"), "effectiveRobotCode override");
    assertCond(cfg.supportsStreaming() and cfg.isUserAllowed("staff_alice") and !cfg.isUserAllowed("staff_eve"), "DingTalkConfig allowlist & streaming");

    let req_body = DingTalkTokenCache.buildTokenRequestBody(alloc, cfg.client_id.asSlice(), cfg.client_secret.asSlice())?;
    assertCond(contains(req_body.asSlice(), "\"appKey\":\"ding_key_1\""), "OAuth2 token request body");

    let cache = DingTalkTokenCache.init(alloc, 300);
    assertCond(cache.needsRefresh(1000), "Empty token cache needs refresh");
    cache.updateFromJson("{\"accessToken\":\"tok_dt_xyz\",\"expireIn\":7200}", 1000)?;
    assertCond(std.mem.eql(u8, cache.getValidToken(5000).?, "tok_dt_xyz"), "Valid token returned before margin");
    assertCond(cache.remainingTtlSec(5000) == 3200, "DingTalk token remainingTtlSec");
    assertCond(cache.needsRefresh(7900), "Token needs refresh inside 300s margin");
    cache.invalidate();
    assertCond(cache.getValidToken(1001) == null, "Invalidated token returns null");
}

fn testWeComSignature(alloc: std.mem.Allocator)! {
    const token = "wecom_cb_token_2026";
    const ts = "1767000123";
    const nonce = "987654321";
    const enc = "ENCRYPTED_ECHOSTR_PAYLOAD==";

    // Independent SHA-1 reference: sorted(["1767000123", "987654321", "ENCRYPTED_ECHOSTR_PAYLOAD==", "wecom_cb_token_2026"])
    let hasher = std.crypto.hash.Sha1.init(.{});
    hasher.update("1767000123");
    hasher.update("987654321");
    hasher.update("ENCRYPTED_ECHOSTR_PAYLOAD==");
    hasher.update("wecom_cb_token_2026");
    let ref_digest: [20]u8 = undefined;
    hasher.final(&ref_digest);
    const ref_hex = std.fmt.bytesToHex(ref_digest, .lower);

    let sig = WeComSignature.computeHex(alloc, token, ts, nonce, enc)?;
    assertCond(std.mem.eql(u8, sig.asSlice(), ref_hex[0..40]), "WeCom SHA-1 sorted-args matches std.crypto");

    // GET echostr verification & POST callback verification (case-insensitive hex)
    WeComSignature.verifyUrlEcho(token, ts, nonce, enc, sig.asSlice())?;
    WeComSignature.verifyCallbackPost(token, ts, nonce, enc, sig.asSlice())?;

    let upper_sig = OwnedBytes.fromSlice(alloc, sig.asSlice()) catch unreachable;
    let i: usize = 0;
    while (i < upper_sig.len) : (i += 1) {
        const c = upper_sig.asMutSlice()[i];
        if (c >= 'a' and c <= 'f') upper_sig.asMutSlice()[i] = c - 32;
    }
    assertCond(WeComSignature.verify(token, ts, nonce, enc, upper_sig.asSlice()), "WeCom uppercase hex signature verified");

    // Tamper rejection
    upper_sig.asMutSlice()[0] = if (upper_sig.asSlice()[0] == '0') '1' else '0';
    let rejected = false;
    WeComSignature.verifyUrlEcho(token, ts, nonce, enc, upper_sig.asSlice()) catch |e| {
        rejected = (e == WeComError.InvalidSignature);
    };
    assertCond(rejected, "WeCom rejects tampered signature");

    // 3-arg plaintext mode (empty msg_encrypt)
    let sig3 = WeComSignature.computeHex(alloc, token, ts, nonce, "")?;
    assertCond(WeComSignature.verify(token, ts, nonce, "", sig3.asSlice()), "WeCom 3-arg signature verified");
}

fn testWeComParsingAndDedup(alloc: std.mem.Allocator)! {
    // 1. Decrypted XML callback with CDATA containing fake XML tags
    const xml_msg = "<xml><ToUserName><![CDATA[ww_corp_01]]></ToUserName><FromUserName><![CDATA[zhangsan]]></FromUserName><CreateTime>1767000200</CreateTime><MsgType><![CDATA[text]]></MsgType><Content><![CDATA[Hello <FromUserName>spoof</FromUserName> WeCom!]]></Content><MsgId>1234567890123456</MsgId><AgentID>1000002</AgentID></xml>";
    let env = WeComCallbackParser.parseAuto(alloc, xml_msg)?;
    assertCond(!env.is_encrypted, "Decrypted XML is_encrypted == false");
    assertCond(std.mem.eql(u8, env.to_user_name.asSlice(), "ww_corp_01"), "XML ToUserName");
    assertCond(std.mem.eql(u8, env.from_user_name.asSlice(), "zhangsan"), "XML FromUserName not spoofed by CDATA");
    assertCond(env.msg_type == WeComMsgType.Text and env.create_time_sec == 1767000200, "XML MsgType & CreateTime");
    assertCond(std.mem.eql(u8, env.msg_id.asSlice(), "1234567890123456"), "XML MsgId");
    assertCond(std.mem.eql(u8, env.agent_id.asSlice(), "1000002"), "XML AgentID");
    assertCond(contains(env.content.asSlice(), "Hello <FromUserName>spoof</FromUserName> WeCom!"), "XML CDATA content preserved");

    // 2. Event XML & Encrypted wrapper XML
    const xml_ev = "<xml><ToUserName><![CDATA[ww_corp_01]]></ToUserName><FromUserName><![CDATA[lisi]]></FromUserName><CreateTime>1767000300</CreateTime><MsgType><![CDATA[event]]></MsgType><Event><![CDATA[template_card_event]]></Event><EventKey><![CDATA[btn_approve]]></EventKey><AgentID>1000002</AgentID></xml>";
    let ev_env = WeComCallbackParser.parseXml(alloc, xml_ev)?;
    assertCond(ev_env.msg_type == WeComMsgType.Event, "Event MsgType");
    assertCond(std.mem.eql(u8, ev_env.content.asSlice(), "event:template_card_event:btn_approve"), "Event key formatted");

    const xml_enc = "<xml><ToUserName><![CDATA[ww_corp_01]]></ToUserName><AgentID><![CDATA[1000002]]></AgentID><Encrypt><![CDATA[BASE64_CIPHERTEXT_BLOB]]></Encrypt></xml>";
    let enc_env = WeComCallbackParser.parseXml(alloc, xml_enc)?;
    assertCond(enc_env.is_encrypted and std.mem.eql(u8, enc_env.encrypt.asSlice(), "BASE64_CIPHERTEXT_BLOB"), "Encrypted wrapper XML parsed");

    // 3. XXE rejection
    const xxe_xml = "<!DOCTYPE foo [<!ENTITY xxe SYSTEM \"file:///etc/passwd\">]><xml><ToUserName>a</ToUserName></xml>";
    let xxe_rejected = false;
    * = WeComCallbackParser.parseXml(alloc, xxe_xml) catch |e| {
        xxe_rejected = (e == WeComError.InvalidXml);
    };
    assertCond(xxe_rejected, "XXE DOCTYPE/ENTITY rejected");

    // 4. JSON AI Bot callback (DeerFlow WS frame format) with quote, mixed, image, file & @mention command
    const ws_json = "{\"body\":{\"msgid\":\"wc_msg_77\",\"aibotid\":\"aibot_9\",\"chattype\":\"group\",\"chatid\":\"wr_grp_88\",\"from\":{\"userid\":\"wangwu\"},\"msgtype\":\"text\",\"text\":{\"content\":\"@Agent /status\"},\"quote\":{\"text\":{\"content\":\"previous msg\"}}}}";
    let jenv = WeComCallbackParser.parseAuto(alloc, ws_json)?;
    assertCond(jenv.chat_type == WeComChatType.Group and std.mem.eql(u8, jenv.effectiveChatId(), "wr_grp_88"), "JSON group chatid");
    assertCond(std.mem.eql(u8, jenv.from_user_name.asSlice(), "wangwu"), "JSON from.userid");
    assertCond(jenv.is_command and contains(jenv.clean_content.asSlice(), "/status"), "JSON @mention slash command");
    assertCond(contains(jenv.content.asSlice(), "Quote message: previous msg"), "JSON quote content preserved");

    const ws_mixed = "{\"msgid\":\"wc_mix_1\",\"from\":{\"userid\":\"u2\"},\"msgtype\":\"mixed\",\"mixed\":{\"msg_item\":[{\"msgtype\":\"text\",\"text\":{\"content\":\"part A\"}},{\"msgtype\":\"image\",\"image\":{\"url\":\"https://cos.qq.com/a.png\"}},{\"msgtype\":\"text\",\"text\":{\"content\":\"part B\"}}]}}";
    let menv = WeComCallbackParser.parseJsonCallback(alloc, ws_mixed)?;
    assertCond(menv.msg_type == WeComMsgType.Mixed and contains(menv.content.asSlice(), "part A\n\npart B"), "JSON mixed text join");
    assertCond(std.mem.eql(u8, menv.media_url.asSlice(), "https://cos.qq.com/a.png"), "JSON mixed image url");

    const ws_file = "{\"msgid\":\"wc_f_1\",\"from\":{\"userid\":\"u2\"},\"msgtype\":\"file\",\"file\":{\"url\":\"https://cos.qq.com/doc.pdf\",\"aeskey\":\"aes_k_1\"}}";
    let fenv = WeComCallbackParser.parseJsonCallback(alloc, ws_file)?;
    assertCond(fenv.msg_type == WeComMsgType.File and std.mem.eql(u8, fenv.aes_key.asSlice(), "aes_k_1"), "JSON file url + aeskey");

    // 5. CDATA-safe passive reply XML with embedded ']]>'
    let reply_xml = WeComCallbackParser.buildPassiveTextReplyXml(alloc, "zhangsan", "ww_corp_01", 1767000201, "safe ]]> breakout")?;
    assertCond(contains(reply_xml.asSlice(), "]]]]><![CDATA[>"), "Passive XML splits embedded ]]> safely");
    assertCond(std.mem.eql(u8, extractXmlTagValue(reply_xml.asSlice(), "ToUserName").?, "zhangsan"), "Passive XML ToUserName");

    // 6. Dedup ring
    let dedup = WeComDedupRing.init(alloc, 4, 60_000);
    let dk = env.dedupKey(alloc)?;
    assertCond(!(dedup.checkAndInsert(dk.asSlice(), 1000)?), "WeCom dedup first insert false");
    assertCond(dedup.checkAndInsert(dk.asSlice(), 2000)?, "WeCom dedup duplicate true");
}

fn testWeComOutboundChunkingTokenAndRegistry(alloc: std.mem.Allocator)! {
    // 1. Webhook Bot payloads: text, markdown, markdown_v2, news, template_card (all 3 types)
    const mentions: [1]string = .{"@all"};
    const mobiles: [1]string = .{"13800138000"};
    let wh_txt = WeComOutboundBuilder.buildWebhookText(alloc, "Deploy complete!", &mentions, &mobiles)?;
    assertCond(contains(wh_txt.asSlice(), "\"mentioned_list\":[\"@all\"]"), "Webhook text mentioned_list");

    let wh_md = WeComOutboundBuilder.buildWebhookMarkdown(alloc, "**Status**: <font color=\"info\">OK</font>")?;
    assertCond(contains(wh_md.asSlice(), "\"msgtype\":\"markdown\""), "Webhook markdown JSON");

    let wh_md2 = WeComOutboundBuilder.buildWebhookMarkdownV2(alloc, "| Col1 | Col2 |\n|---|---|\n| A | B |")?;
    assertCond(contains(wh_md2.asSlice(), "\"msgtype\":\"markdown_v2\""), "Webhook markdown_v2 JSON");

    const arts: [1]WeComNewsArticle = .{ WeComNewsArticle{ title: "Weekly", description: "Summary", url: "https://x.test", picurl: "https://x.test/p.png" } };
    let wh_news = WeComOutboundBuilder.buildWebhookNews(alloc, &arts)?;
    assertCond(contains(wh_news.asSlice(), "\"msgtype\":\"news\"") and contains(wh_news.asSlice(), "\"picurl\":\"https://x.test/p.png\""), "Webhook news JSON");

    const kvs: [2]WeComKvItem = .{
        WeComKvItem{ keyname: "Service", value: "capflow-gateway" },
        WeComKvItem{ keyname: "Latency", value: "12ms" },
    };
    const btn_list: [2]WeComCardButton = .{
        WeComCardButton{ text: "Approve", style: 1, key: "ok" },
        WeComCardButton{ text: "Deny", style: 2, key: "no" },
    };

    let tc_text = WeComOutboundBuilder.buildWebhookTemplateCard(alloc, WeComTemplateCard{
        card_type: .TextNotice, source_desc: "CapFlow", main_title: "Release Ready", emphasis_title: "99.9%",
        emphasis_desc: "SLO", kv_items: &kvs, card_action: WeComCardAction{ action_type: 1, url: "https://x.test/rel" },
    })?;
    assertCond(contains(tc_text.asSlice(), "\"card_type\":\"text_notice\"") and contains(tc_text.asSlice(), "\"emphasis_content\""), "Template card text_notice");

    let tc_news = WeComOutboundBuilder.buildWebhookTemplateCard(alloc, WeComTemplateCard{
        card_type: .NewsNotice, main_title: "Incident Digest", card_image_url: "https://x.test/img.png",
        card_action: WeComCardAction{ action_type: 1, url: "https://x.test/inc" },
    })?;
    assertCond(contains(tc_news.asSlice(), "\"card_type\":\"news_notice\"") and contains(tc_news.asSlice(), "\"card_image\""), "Template card news_notice");

    let tc_btn = WeComOutboundBuilder.buildWebhookTemplateCard(alloc, WeComTemplateCard{
        card_type: .ButtonInteraction, main_title: "Confirm Rollout", task_id: "task_99", buttons: &btn_list,
    })?;
    assertCond(contains(tc_btn.asSlice(), "\"card_type\":\"button_interaction\"") and contains(tc_btn.asSlice(), "\"button_list\""), "Template card button_interaction");

    // 2. Enterprise App /cgi-bin/message/send payloads + safe flag + zero-trust URLs
    let app_txt = WeComOutboundBuilder.buildAppText(alloc, 1000002, "zhangsan", "dept_1", "", "Confidential report", true)?;
    assertCond(contains(app_txt.asSlice(), "\"agentid\":1000002") and contains(app_txt.asSlice(), "\"safe\":1"), "Enterprise App text with safe=1");

    let app_md = WeComOutboundBuilder.buildAppMarkdown(alloc, 1000002, "zhangsan", "", "", "### Hello App")?;
    assertCond(contains(app_md.asSlice(), "\"msgtype\":\"markdown\"") and contains(app_md.asSlice(), "\"touser\":\"zhangsan\""), "Enterprise App markdown");

    let app_tc = WeComOutboundBuilder.buildAppTemplateCard(alloc, 1000002, "zhangsan", "2", "", WeComTemplateCard{
        card_type: .ButtonInteraction, main_title: "Approval", task_id: "t_1", buttons: &btn_list,
    }, true)?;
    assertCond(contains(app_tc.asSlice(), "\"enable_id_trans\":1") and contains(app_tc.asSlice(), "\"toparty\":\"2\""), "Enterprise App template_card");

    let app_url = WeComOutboundBuilder.buildAppSendUrl(alloc, "")?;
    assertCond(contains(app_url.asSlice(), WECOM_TOKEN_PLACEHOLDER), "Zero-trust token placeholder URL");

    let stream_json = WeComOutboundBuilder.buildBotStreamReply(alloc, "stream_001", "Streaming chunk", false)?;
    assertCond(contains(stream_json.asSlice(), "\"msgtype\":\"stream\"") and contains(stream_json.asSlice(), "\"finish\":false"), "WeCom AI Bot stream reply");

    // 3. 2048B text chunking & 4096B markdown code-block-preserving chunking
    let big_text = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < 160) : (i += 1) {
        big_text.appendSlice("企业微信超长中文文本分段测试行数据0123456789\n") catch unreachable;
    }
    let text_chunks = WeComOutboundBuilder.chunkText(alloc, big_text.asSlice())?;
    assertCond(text_chunks.count() >= 3, "2048B text chunker splits long UTF-8 text");
    let t_idx: usize = 0;
    while (t_idx < text_chunks.count()) : (t_idx += 1) {
        assertCond(text_chunks.at(t_idx).len <= WECOM_MAX_TEXT_BYTES, "Each text chunk <= 2048 bytes");
        assertCond(isValidUtf8(text_chunks.at(t_idx)), "Each text chunk is valid UTF-8");
    }

    let big_md = OwnedBytes.init(alloc);
    big_md.appendSlice("```rust\n") catch unreachable;
    let j: usize = 0;
    while (j < 180) : (j += 1) {
        big_md.appendSlice("let x = \"企业微信Markdown代码块保真测试数据\";\n") catch unreachable;
    }
    big_md.appendSlice("```\n") catch unreachable;
    let md_chunks = WeComOutboundBuilder.chunkMarkdown(alloc, big_md.asSlice())?;
    assertCond(md_chunks.count() >= 2, "4096B markdown chunker splits long code block");
    let m_idx: usize = 0;
    while (m_idx < md_chunks.count()) : (m_idx += 1) {
        const ch = md_chunks.at(m_idx);
        assertCond(ch.len <= WECOM_MAX_MARKDOWN_BYTES, "Each markdown chunk <= 4096 bytes");
        assertCond(isValidUtf8(ch), "Each markdown chunk is valid UTF-8");
        assertCond(contains(ch, "```"), "Each markdown chunk preserves code fence");
    }

    // 4. Config, TokenCache & Multi-Tenant AccountRegistry
    let cfg = WeComConfig.init(alloc);
    cfg.setAppCredentials("ww_corp_01", 1000002, "corp_secret_xyz")?;
    cfg.setCallback("cb_tok_123", "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFG")?;
    cfg.setWebhookKey("wh_key_789")?;
    cfg.setBotCredentials("aibot_01", "aibot_secret_01")?;
    cfg.validateForApp()?;
    cfg.validateForCallback()?;
    cfg.validateForWebhook()?;
    let tok_url = cfg.buildGetTokenUrl(alloc, true)?;
    assertCond(contains(tok_url.asSlice(), WECOM_SECRET_PLACEHOLDER), "Zero-trust gettoken placeholder URL");
    let wh_url = cfg.effectiveWebhookUrl(alloc)?;
    assertCond(contains(wh_url.asSlice(), "key=wh_key_789"), "Effective webhook URL from key");
    cfg.setWebhookUrl("https://proxy.example.com/wecom/hook")?;
    let wh_url2 = cfg.effectiveWebhookUrl(alloc)?;
    assertCond(std.mem.eql(u8, wh_url2.asSlice(), "https://proxy.example.com/wecom/hook"), "Explicit webhook URL override");

    let tcache = WeComTokenCache.init(alloc, 300);
    tcache.updateFromJson("{\"errcode\":0,\"errmsg\":\"ok\",\"access_token\":\"wc_tok_abc\",\"expires_in\":7200}", 2000)?;
    assertCond(std.mem.eql(u8, tcache.getValidToken(4000).?, "wc_tok_abc"), "WeCom token cache valid");
    assertCond(tcache.remainingTtlSec(4000) == 5200, "WeCom token remainingTtlSec");
    assertCond(tcache.needsRefresh(8950), "WeCom token needs refresh inside margin");
    tcache.invalidate();
    assertCond(tcache.getValidToken(4000) == null, "WeCom invalidated token returns null");
    let api_err_rejected = false;
    tcache.updateFromJson("{\"errcode\":40013,\"errmsg\":\"invalid corpid\"}", 4000) catch |e| {
        api_err_rejected = (e == WeComError.ApiRejected);
    };
    assertCond(api_err_rejected, "WeCom token cache rejects non-zero errcode");

    let reg = WeComAccountRegistry.init(alloc);
    reg.registerAccount("tenant_a", "ww_corp_01", 1000002, "tok_a")?;
    reg.registerAccount("tenant_a", "ww_corp_01", 1000003, "tok_a2")?;
    assertCond(reg.tenantAccountCount("tenant_a") == 1, "Same-tenant update keeps count == 1");
    assertCond(std.mem.eql(u8, reg.resolveTenantByCorpId("ww_corp_01").?, "tenant_a"), "Registry resolves tenant");
    let conflict = false;
    reg.registerAccount("tenant_b", "ww_corp_01", 1000002, "tok_b") catch |e| {
        conflict = (e == WeComError.AccountConflict);
    };
    assertCond(conflict, "Registry prevents cross-tenant corp_id hijacking");
    let sig_a = WeComSignature.computeHex(alloc, "tok_a2", "1700000000", "n1", "enc1")?;
    assertCond(reg.verifyCallbackSignature("ww_corp_01", "1700000000", "n1", "enc1", sig_a.asSlice()), "Registry verifies rotated tenant callback");
    assertCond(reg.removeTenant("tenant_a") and reg.accountCount() == 0, "Registry removes tenant cleanly");
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        testDingTalkSigner(alloc)?;
        testDingTalkInboundAndDedup(alloc)?;
        testDingTalkOutboundCardsAndToken(alloc)?;
        testWeComSignature(alloc)?;
        testWeComParsingAndDedup(alloc)?;
        testWeComOutboundChunkingTokenAndRegistry(alloc)?;
    }

    const leak_status = gpa.deinit();
    assertCond(leak_status == .ok, "DebugAllocator detected memory leak!");
    std.debug.print("PASS: testAgentChannelCnIm (DingTalk + WeCom, 0 leaks)\n", .{});
}
