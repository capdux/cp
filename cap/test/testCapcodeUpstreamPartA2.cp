// Unit & Integration Test Suite for Part A2:
//   1. cap:media/sniff (Magic-byte sniffing PNG/JPEG/GIF/WebP/WAV/PDF/MP3/ICNS/SVG, SVG XSS guards, PNG/image dims, ICNS frame extraction, MediaSniffStore)
//   2. cap:git/patchSplit (Multi-file git diff & unified diff splitting, truncation guard, path extraction, line counting, RAII cleanup)
//   3. cap:agent/dialectBridge (9-provider endpoint resolver, 6-dialect JSON-escaped request builders, incremental SSE/NDJSON bridge, httpLlm offline adapter)
// Strictly uses std.testing.allocator for deterministic 0-byte memory leak verification.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    MediaSniffError,
    SniffedMediaKind,
    SvgSafetyViolation,
    IcnsFrameIter,
    MediaSniffStore,
    sniffMediaKind,
    inspectSvgSafety,
    isSafeSvg,
    sniffSafeMediaKind,
    parsePngDimensions,
    detectImageDimensions,
    extractIcnsPng,
    matchesIfNoneMatch,
} from "cap:media/sniff";
import {
    GitPatchChunkIter,
    countPatchLines,
    extractFileFromPatchChunk,
    splitGitPatchViews,
    splitGitPatch,
} from "cap:git/patchSplit";
import {
    DialectBridgeError,
    DialectWireKind,
    DialectSseChunkKind,
    DialectSseStreamBridge,
    LlmBridgeConfig,
    resolveDialectEndpoint,
    resolveDialectDefaultBaseUrl,
    mapDialectToLlmProviderKind,
    buildDialectMessagesJson,
    buildDialectRequestBody,
    parseDialectSseLine,
    collectDialectSseText,
    parseLlmBridgeSseBuffer,
    executeLlmBridgeTurn,
} from "cap:agent/dialectBridge";
import { LlmProviderKind } from "cap:agent";

fn makeSyntheticPng(width: u32, height: u32): [24]u8 {
    let buf: [24]u8 = [0; 24];
    // 8-byte PNG signature
    buf[0] = 0x89; buf[1] = 0x50; buf[2] = 0x4e; buf[3] = 0x47;
    buf[4] = 0x0d; buf[5] = 0x0a; buf[6] = 0x1a; buf[7] = 0x0a;
    // IHDR length = 13
    buf[11] = 13;
    // "IHDR"
    buf[12] = 'I'; buf[13] = 'H'; buf[14] = 'D'; buf[15] = 'R';
    // Big-endian width & height
    buf[16] = @as(u8, @intCast((width >> 24) & 0xff));
    buf[17] = @as(u8, @intCast((width >> 16) & 0xff));
    buf[18] = @as(u8, @intCast((width >> 8) & 0xff));
    buf[19] = @as(u8, @intCast(width & 0xff));
    buf[20] = @as(u8, @intCast((height >> 24) & 0xff));
    buf[21] = @as(u8, @intCast((height >> 16) & 0xff));
    buf[22] = @as(u8, @intCast((height >> 8) & 0xff));
    buf[23] = @as(u8, @intCast(height & 0xff));
    return buf;
}

fn appendBe32(out: *OwnedBytes, v: u32) {
    let tmp: [4]u8 = [0; 4];
    tmp[0] = @as(u8, @intCast((v >> 24) & 0xff));
    tmp[1] = @as(u8, @intCast((v >> 16) & 0xff));
    tmp[2] = @as(u8, @intCast((v >> 8) & 0xff));
    tmp[3] = @as(u8, @intCast(v & 0xff));
    out.appendSlice(tmp[0..]) catch unreachable;
}

test("1. cap:media/sniff — Magic-byte sniffing for PNG/JPEG/GIF/WebP/WAV/PDF/MP3/ICNS/SVG", () => {
    const png = makeSyntheticPng(128, 64);
    expect(sniffMediaKind(png[0..]) == SniffedMediaKind.Png);
    expect(std.mem.eql(u8, SniffedMediaKind.Png.mimeType(), "image/png"));
    expect(SniffedMediaKind.Png.isInlineImage());

    const jpg: [4]u8 = [0xff, 0xd8, 0xff, 0xe0];
    expect(sniffMediaKind(jpg[0..]) == SniffedMediaKind.Jpeg);

    const gif = "GIF89a\x10\x00\x20\x00";
    expect(sniffMediaKind(gif) == SniffedMediaKind.Gif);

    const webp = "RIFF\x24\x00\x00\x00WEBP";
    expect(sniffMediaKind(webp) == SniffedMediaKind.Webp);

    const wav = "RIFF\x24\x00\x00\x00WAVE";
    expect(sniffMediaKind(wav) == SniffedMediaKind.Wav);
    expect(!SniffedMediaKind.Wav.isInlineImage());
    expect(std.mem.eql(u8, SniffedMediaKind.Wav.responseContentType(), "application/octet-stream"));

    const pdf = "%PDF-1.7\n";
    expect(sniffMediaKind(pdf) == SniffedMediaKind.Pdf);

    const mp3_id3 = "ID3\x03\x00";
    expect(sniffMediaKind(mp3_id3) == SniffedMediaKind.Mp3);
    const mp3_sync: [2]u8 = [0xff, 0xfb];
    expect(sniffMediaKind(mp3_sync[0..]) == SniffedMediaKind.Mp3);

    const icns: [8]u8 = ['i', 'c', 'n', 's', 0, 0, 0, 8];
    expect(sniffMediaKind(icns[0..]) == SniffedMediaKind.Icns);
    expect(std.mem.eql(u8, SniffedMediaKind.Icns.mimeType(), "image/icns"));

    const svg_bom = "\xef\xbb\xbf<?xml version=\"1.0\"?><!-- comment --><svg xmlns=\"http://www.w3.org/2000/svg\"><rect width=\"10\" height=\"10\"/></svg>";
    expect(sniffMediaKind(svg_bom) == SniffedMediaKind.Svg);
    expect(!SniffedMediaKind.Svg.isInlineImage());
    expect(std.mem.eql(u8, SniffedMediaKind.Svg.responseContentType(), "application/octet-stream"));
    expect(sniffMediaKind("plain text hello") == SniffedMediaKind.Unknown);
});

test("2. cap:media/sniff — SVG script, event-handler & URI safety guard + MediaSniffStore 0-leak", () => {
    const alloc = std.testing.allocator;

    const clean_svg = "<svg viewBox=\"0 0 24 24\"><circle cx=\"12\" cy=\"12\" r=\"10\"/></svg>";
    expect(isSafeSvg(clean_svg));
    const ok_kind = sniffSafeMediaKind(clean_svg) catch unreachable;
    expect(ok_kind == SniffedMediaKind.Svg);

    const script_svg = "<svg><ScRiPt>alert(1)</ScRiPt></svg>";
    const rep_script = inspectSvgSafety(script_svg);
    expect(!rep_script.safe);
    expect(rep_script.violation == SvgSafetyViolation.ScriptTag);

    const handler_svg = "<svg><image href=\"a.png\" ONERROR = \"alert(1)\"/></svg>";
    const rep_handler = inspectSvgSafety(handler_svg);
    expect(!rep_handler.safe);
    expect(rep_handler.violation == SvgSafetyViolation.EventHandlerAttr);

    const js_uri_svg = "<svg><a href=\"java\tscript:alert(1)\"><text>x</text></a></svg>";
    const rep_uri = inspectSvgSafety(js_uri_svg);
    expect(!rep_uri.safe);
    expect(rep_uri.violation == SvgSafetyViolation.JavascriptUri);

    const fo_svg = "<svg><foreignObject><div>hi</div></foreignObject></svg>";
    expect(inspectSvgSafety(fo_svg).violation == SvgSafetyViolation.ForeignObject);

    let rejected = false;
    * = sniffSafeMediaKind(script_svg) catch |e| blk: {
        if (e == MediaSniffError.UnsafeSvgPayload) rejected = true;
        break :blk SniffedMediaKind.Unknown;
    };
    expect(rejected);

    // MediaSniffStore dedup, ETag, SVG rejection, and pruning with 0 memory leaks
    let store = MediaSniffStore.init(alloc, 4096);
    defer store.deinit();

    const png = makeSyntheticPng(32, 32);
    const m1 = store.put(png[0..], 1000) catch unreachable;
    expect(!m1.deduplicated);
    expect_eq(m1.ref_count, 1);
    expect_eq(store.blobCount(), 1);

    const m2 = store.put(png[0..], 2000) catch unreachable;
    expect(m2.deduplicated);
    expect_eq(m2.ref_count, 2);
    expect_eq(store.dedupHits(), 1);

    let etag_buf: [20]u8 = [0; 20];
    const etag = m1.formatEtag(etag_buf[0..]);
    expect(matchesIfNoneMatch("*", etag));
    let weak_buf: [24]u8 = [0; 24];
    weak_buf[0] = 'W';
    weak_buf[1] = '/';
    @memcpy(weak_buf[2..20], etag[0..18]);
    expect(matchesIfNoneMatch(weak_buf[0..20], etag));
    const not_mod = store.checkNotModified(m1.hashSlice(), etag) catch unreachable;
    expect(not_mod);

    // Unsafe SVG rejected by store.put
    let store_rejected = false;
    * = store.put(handler_svg, 3000) catch |e| blk: {
        if (e == MediaSniffError.UnsafeSvgPayload) store_rejected = true;
        break :blk m1;
    };
    expect(store_rejected);

    // Release refs and prune
    expect_eq(store.releaseRef(m1.hashSlice()) catch unreachable, 1);
    expect_eq(store.releaseRef(m1.hashSlice()) catch unreachable, 0);
    expect_eq(store.pruneUnreferenced() catch unreachable, 1);
    expect_eq(store.blobCount(), 0);
    expect_eq(store.totalBytes(), 0);
});

test("3. cap:media/sniff — PNG/GIF/WebP dimensions & ICNS frame iteration/extraction", () => {
    const alloc = std.testing.allocator;

    const png64 = makeSyntheticPng(64, 48);
    const d_png = parsePngDimensions(png64[0..]).?;
    expect_eq(d_png.width, 64);
    expect_eq(d_png.height, 48);

    const det_png = detectImageDimensions(png64[0..]).?;
    expect(det_png.kind == SniffedMediaKind.Png);
    expect_eq(det_png.width, 64);
    expect_eq(det_png.height, 48);

    const gif_hdr: [10]u8 = ['G', 'I', 'F', '8', '9', 'a', 0x40, 0x01, 0xf0, 0x00];
    const det_gif = detectImageDimensions(gif_hdr[0..]).?;
    expect(det_gif.kind == SniffedMediaKind.Gif);
    expect_eq(det_gif.width, 320);
    expect_eq(det_gif.height, 240);

    // Build synthetic ICNS with non-PNG frame + ic08 (256x256) + ic07 (128x128)
    const png128 = makeSyntheticPng(128, 128);
    const png256 = makeSyntheticPng(256, 256);

    let icns_buf = OwnedBytes.init(alloc);
    defer icns_buf.deinit();
    const frame_raw_len: u32 = 8 + 4;
    const frame_ic08_len: u32 = 8 + 24;
    const frame_ic07_len: u32 = 8 + 24;
    const total_len: u32 = 8 + frame_raw_len + frame_ic08_len + frame_ic07_len;

    icns_buf.appendSlice("icns") catch unreachable;
    appendBe32(*icns_buf, total_len);
    // Non-PNG TOC/raw frame
    icns_buf.appendSlice("TOC ") catch unreachable;
    appendBe32(*icns_buf, frame_raw_len);
    icns_buf.appendSlice("\x01\x02\x03\x04") catch unreachable;
    // ic08 frame
    icns_buf.appendSlice("ic08") catch unreachable;
    appendBe32(*icns_buf, frame_ic08_len);
    icns_buf.appendSlice(png256[0..]) catch unreachable;
    // ic07 frame (higher priority than ic08)
    icns_buf.appendSlice("ic07") catch unreachable;
    appendBe32(*icns_buf, frame_ic07_len);
    icns_buf.appendSlice(png128[0..]) catch unreachable;

    expect(sniffMediaKind(icns_buf.asSlice()) == SniffedMediaKind.Icns);

    let it = IcnsFrameIter.init(icns_buf.asSlice());
    const f0 = it.next().?;
    expect(std.mem.eql(u8, f0.tagSlice(), "TOC "));
    expect(!f0.is_png);
    const f1 = it.next().?;
    expect(std.mem.eql(u8, f1.tagSlice(), "ic08"));
    expect(f1.is_png);
    expect_eq(f1.width, 256);
    const f2 = it.next().?;
    expect(std.mem.eql(u8, f2.tagSlice(), "ic07"));
    expect(f2.is_png);
    expect_eq(f2.width, 128);
    expect(it.next() == null);

    // Priority order picks ic07 over ic08
    const best = extractIcnsPng(icns_buf.asSlice(), 4096).?;
    const best_dims = parsePngDimensions(best).?;
    expect_eq(best_dims.width, 128);
    expect_eq(best_dims.height, 128);
});

test("4. cap:git/patchSplit — Multi-file git diff & unified diff splitting, truncation & RAII 0-leak", () => {
    const alloc = std.testing.allocator;

    const multi_diff =
        "diff --git a/src/foo.cp b/src/foo.cp\n" ++
        "index 1111111..2222222 100644\n" ++
        "--- a/src/foo.cp\n" ++
        "+++ b/src/foo.cp\n" ++
        "@@ -1,2 +1,3 @@\n" ++
        " const a = 1;\n" ++
        "-const b = 2;\n" ++
        "+const b = 3;\n" ++
        "+const c = 4;\n" ++
        "diff --git a/src/old.cp b/src/new.cp\n" ++
        "similarity index 90%\n" ++
        "rename from src/old.cp\n" ++
        "rename to src/new.cp\n" ++
        "--- a/src/old.cp\n" ++
        "+++ b/src/new.cp\n" ++
        "@@ -1,1 +1,1 @@\n" ++
        "-old\n" ++
        "+new\n" ++
        "diff --git a/assets/logo.png b/assets/logo.png\n" ++
        "new file mode 100644\n" ++
        "Binary files /dev/null and b/assets/logo.png differ\n";

    // Zero-alloc iterator
    let it = GitPatchChunkIter.init(multi_diff, false);
    const v0 = it.next().?;
    expect(std.mem.eql(u8, v0.file_path, "src/foo.cp"));
    expect_eq(v0.additions, 2);
    expect_eq(v0.deletions, 1);
    expect_eq(v0.hunks, 1);

    const v1 = it.next().?;
    expect(std.mem.eql(u8, v1.file_path, "src/new.cp"));
    expect(std.mem.eql(u8, v1.old_path, "src/old.cp"));
    expect(v1.is_renamed);

    const v2 = it.next().?;
    expect(std.mem.eql(u8, v2.file_path, "assets/logo.png"));
    expect(v2.is_new_file);
    expect(v2.is_binary);
    expect(it.next() == null);

    // Truncated mode drops trailing partial chunk
    let views_trunc = splitGitPatchViews(alloc, multi_diff, true) catch unreachable;
    defer views_trunc.deinit();
    expect_eq(views_trunc.length(), 2);

    // RAII owned splitGitPatch
    let owned = splitGitPatch(alloc, multi_diff, false) catch unreachable;
    defer owned.deinit();
    expect_eq(owned.count(), 3);
    expect(std.mem.eql(u8, owned.filePathAt(0).?, "src/foo.cp"));
    expect(std.mem.eql(u8, owned.filePathAt(1).?, "src/new.cp"));
    expect(std.mem.eql(u8, owned.filePathAt(2).?, "assets/logo.png"));

    const extracted = extractFileFromPatchChunk(owned.rawAt(0).?).?;
    expect(std.mem.eql(u8, extracted, "src/foo.cp"));
    const counts = countPatchLines(owned.rawAt(0).?);
    expect_eq(counts.additions, 2);
    expect_eq(counts.deletions, 1);
    expect_eq(counts.hunks, 1);

    // Plain unified diff without `diff --git` headers
    const plain_unified =
        "--- a/alpha.txt\t2026-12-26\n" ++
        "+++ b/alpha.txt\t2026-12-26\n" ++
        "@@ -1 +1 @@\n" ++
        "-x\n" ++
        "+y\n" ++
        "--- a/beta.txt\n" ++
        "+++ /dev/null\n" ++
        "@@ -1 +0,0 @@\n" ++
        "-gone\n";
    let plain_res = splitGitPatch(alloc, plain_unified, false) catch unreachable;
    defer plain_res.deinit();
    expect_eq(plain_res.count(), 2);
    expect(std.mem.eql(u8, plain_res.filePathAt(0).?, "alpha.txt"));
    expect(std.mem.eql(u8, plain_res.filePathAt(1).?, "beta.txt"));
    expect(plain_res.chunkAt(1).?.is_deleted_file);
});

test("5. cap:agent/dialectBridge — 9-provider resolver & 6-dialect JSON-escaped request bodies", () => {
    const alloc = std.testing.allocator;

    const providers: [9][]const u8 = [
        "anthropic",
        "openai",
        "deepseek",
        "ollama",
        "google",
        "openrouter",
        "xai",
        "groq",
        "bedrock",
    ];
    let idx: usize = 0;
    while (idx < 9) : (idx += 1) {
        const ep = resolveDialectEndpoint(providers[idx]) catch unreachable;
        expect(ep.base_url.len > 0);
        expect(ep.path.len > 0);
        expect(ep.auth_header_name.len > 0);
        expect(DialectWireKind.fromStr(ep.dialect.asStr()).? == ep.dialect);
    }

    const ep_anth = resolveDialectEndpoint("anthropic") catch unreachable;
    expect(ep_anth.dialect == DialectWireKind.AnthropicMessages);
    expect(std.mem.eql(u8, ep_anth.auth_header_name, "x-api-key"));
    expect(mapDialectToLlmProviderKind("anthropic") == LlmProviderKind.Anthropic);
    expect(mapDialectToLlmProviderKind("gemini") == LlmProviderKind.Gemini);
    expect(std.mem.eql(u8, resolveDialectDefaultBaseUrl("ollama"), "http://127.0.0.1:11434"));

    let bad_prov = false;
    * = resolveDialectEndpoint("unknown-vendor") catch |e| blk: {
        if (e == DialectBridgeError.InvalidProvider) bad_prov = true;
        break :blk ep_anth;
    };
    expect(bad_prov);

    // Test all 6 dialects with quotes & newlines requiring JSON escaping
    const all_dialects: [6]DialectWireKind = [
        DialectWireKind.OpenAiResponses,
        DialectWireKind.OpenAiChatCompletions,
        DialectWireKind.AnthropicMessages,
        DialectWireKind.OllamaChat,
        DialectWireKind.GoogleGemini,
        DialectWireKind.BedrockConverse,
    ];
    let d: usize = 0;
    while (d < 6) : (d += 1) {
        let body = buildDialectRequestBody(
            alloc,
            all_dialects[d],
            "model-x",
            "sys \"quote\"\nline2",
            "hello\\world",
            256,
        ) catch unreachable;
        defer body.deinit();
        expect(std.mem.indexOf(u8, body.asSlice(), "sys \\\"quote\\\"\\nline2") != null);
        expect(std.mem.indexOf(u8, body.asSlice(), "hello\\\\world") != null);
    }

    let msgs = buildDialectMessagesJson(alloc, "be brief", "ping") catch unreachable;
    defer msgs.deinit();
    expect(std.mem.indexOf(u8, msgs.asSlice(), "\"role\":\"system\"") != null);
    expect(std.mem.indexOf(u8, msgs.asSlice(), "\"content\":\"ping\"") != null);
});

test("6. cap:agent/dialectBridge — Incremental cross-chunk SSE/NDJSON bridge & httpLlm adapter", () => {
    const alloc = std.testing.allocator;

    // Single-line parser across reasoning, tool calls, text deltas, errors & done
    let ch_r = parseDialectSseLine(alloc, "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"think\\n1\"}}]}") catch unreachable;
    defer ch_r.deinit();
    expect(ch_r.kind == DialectSseChunkKind.ReasoningDelta);
    expect(std.mem.eql(u8, ch_r.textSlice(), "think\n1"));

    let ch_t = parseDialectSseLine(alloc, "data: {\"type\":\"content_block_delta\",\"delta\":{\"type\":\"input_json_delta\",\"partial_json\":\"{\\\"a\\\":1}\"}}") catch unreachable;
    defer ch_t.deinit();
    expect(ch_t.kind == DialectSseChunkKind.ToolCallDelta);
    expect(std.mem.eql(u8, ch_t.textSlice(), "{\"a\":1}"));

    let ch_e = parseDialectSseLine(alloc, "data: {\"error\":{\"message\":\"rate limited\"}}") catch unreachable;
    defer ch_e.deinit();
    expect(ch_e.kind == DialectSseChunkKind.Error);
    expect(std.mem.eql(u8, ch_e.textSlice(), "rate limited"));

    // Incremental arbitrary chunk-boundary feeding
    let bridge = DialectSseStreamBridge.init(alloc);
    defer bridge.deinit();

    const full_stream =
        "event: message_start\n" ++
        "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"step1\"}}]}\n" ++
        "data: {\"type\":\"response.output_text.delta\",\"delta\":\"Hel\"}\n" ++
        "data: {\"choices\":[{\"delta\":{\"content\":\"lo\\nWorld\"}}]}\n" ++
        "data: [DONE]\n" ++
        "data: {\"choices\":[{\"delta\":{\"content\":\"IGNORED_AFTER_DONE\"}}]}\n";

    // Feed 7 bytes at a time to stress line reassembly across chunk splits
    let pos: usize = 0;
    while (pos < full_stream.len) {
        const next_pos = if (pos + 7 < full_stream.len) pos + 7 else full_stream.len;
        * = bridge.feed(full_stream[pos..next_pos]) catch unreachable;
        pos = next_pos;
    }
    * = bridge.finish() catch unreachable;

    expect(bridge.isDone());
    expect(!bridge.hasError());
    expect(std.mem.eql(u8, bridge.reasoningSlice(), "step1"));
    expect(std.mem.eql(u8, bridge.textSlice(), "Hello\nWorld"));

    // Ollama NDJSON line without `data:` prefix
    let ollama_text = collectDialectSseText(
        alloc,
        "{\"message\":{\"content\":\"Hi \"},\"done\":false}\n{\"message\":{\"content\":\"Ollama\"},\"done\":false}\n{\"done\":true}\n",
    ) catch unreachable;
    defer ollama_text.deinit();
    expect(std.mem.eql(u8, ollama_text.asSlice(), "Hi Ollama"));

    // Offline httpLlm bridge adapter & disabled live guard
    const openai_sse =
        "data: {\"choices\":[{\"delta\":{\"content\":\"CP \"}}]}\n\n" ++
        "data: {\"choices\":[{\"delta\":{\"content\":\"Ready\"}}]}\n\n" ++
        "data: [DONE]\n\n";
    let parsed = parseLlmBridgeSseBuffer(alloc, "openai", openai_sse) catch unreachable;
    defer parsed.deinit();
    expect(std.mem.eql(u8, parsed.textSlice(), "CP Ready"));
    expect_eq(parsed.http_status, 200);

    let disabled_err = false;
    const cfg = LlmBridgeConfig { enabled: false, provider_id: "openai" };
    let maybe_live = executeLlmBridgeTurn(alloc, cfg, "sys", "usr", "") catch |e| blk: {
        if (e == DialectBridgeError.Disabled) disabled_err = true;
        break :blk LlmBridgeTurnOutput.init(alloc);
    };
    defer maybe_live.deinit();
    expect(disabled_err);
});
