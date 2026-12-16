// End-to-end test suite for @cap/edge-tts (Microsoft Edge Neural TTS WebSocket protocol)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import { sha256Raw } from "cap:crypto";
import {
    DEFAULT_VOICE,
    DEFAULT_OUTPUT_FORMAT,
    EdgeTtsError,
    EdgeTtsConfig,
    EdgeBinaryFrame,
    escapeXml,
    buildSsml,
    buildSpeechConfigFrame,
    buildSsmlRequestFrame,
    computeSecMsGec,
    parseBinaryAudioFrame,
    isTurnEndFrame,
} from "@cap/edge-tts";

test("1. @cap/edge-tts — escapeXml escapes all 5 XML special characters and preserves UTF-8", () => {
    let alloc = std.heap.page_allocator;
    const escaped = escapeXml(alloc, "A & B <tag attr=\"1\" k='2'>你好")?;
    defer alloc.free(escaped);
    expect(std.mem.eql(u8, escaped, "A &amp; B &lt;tag attr=&quot;1&quot; k=&apos;2&apos;&gt;你好")).toBe(true);
});

test("2. @cap/edge-tts — buildSsml generates valid SSML with defaults and rejects empty text / invalid voice", () => {
    let alloc = std.heap.page_allocator;
    const cfg = EdgeTtsConfig {};
    expect(std.mem.eql(u8, cfg.voice, DEFAULT_VOICE)).toBe(true);
    expect(std.mem.eql(u8, cfg.output_format, DEFAULT_OUTPUT_FORMAT)).toBe(true);

    const ssml = buildSsml(alloc, "Hello & <world>", cfg)?;
    defer alloc.free(ssml);
    const expected =
        "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='zh-CN'>" ++
        "<voice name='zh-CN-XiaoxiaoNeural'>" ++
        "<prosody pitch='+0Hz' rate='+0%' volume='+0%'>Hello &amp; &lt;world&gt;</prosody>" ++
        "</voice></speak>";
    expect(std.mem.eql(u8, ssml, expected)).toBe(true);

    // Reject empty text
    let empty_err = false;
    let _e1 = buildSsml(alloc, "", cfg) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "EmptyText")) {
            empty_err = true;
        }
        alloc.alloc(u8, 0) catch unreachable
    };
    expect(empty_err).toBe(true);

    // Reject invalid voice name
    let bad_voice_cfg = EdgeTtsConfig { voice: "bad<voice>" };
    let voice_err = false;
    let _e2 = buildSsml(alloc, "hello", bad_voice_cfg) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidVoice")) {
            voice_err = true;
        }
        alloc.alloc(u8, 0) catch unreachable
    };
    expect(voice_err).toBe(true);
});

test("3. @cap/edge-tts — buildSpeechConfigFrame & buildSsmlRequestFrame emit exact CRLF wire frames", () => {
    let alloc = std.heap.page_allocator;

    const cfg_frame = buildSpeechConfigFrame(
        alloc,
        "audio-24khz-48kbitrate-mono-mp3",
        "2025-01-01T00:00:00.000Z",
    )?;
    defer alloc.free(cfg_frame);
    const expected_cfg =
        "X-Timestamp:2025-01-01T00:00:00.000Z\r\n" ++
        "Content-Type:application/json; charset=utf-8\r\n" ++
        "Path:speech.config\r\n\r\n" ++
        "{\"context\":{\"synthesis\":{\"audio\":{\"metadataoptions\":{\"sentenceBoundaryEnabled\":\"false\",\"wordBoundaryEnabled\":\"false\"},\"outputFormat\":\"audio-24khz-48kbitrate-mono-mp3\"}}}}";
    expect(std.mem.eql(u8, cfg_frame, expected_cfg)).toBe(true);

    const req_frame = buildSsmlRequestFrame(
        alloc,
        "req1234567890abcdef",
        "2025-01-01T00:00:00.000Z",
        "<speak>hi</speak>",
    )?;
    defer alloc.free(req_frame);
    const expected_req =
        "X-RequestId:req1234567890abcdef\r\n" ++
        "Content-Type:application/ssml+xml\r\n" ++
        "X-Timestamp:2025-01-01T00:00:00.000Z\r\n" ++
        "Path:ssml\r\n\r\n" ++
        "<speak>hi</speak>";
    expect(std.mem.eql(u8, req_frame, expected_req)).toBe(true);
});

test("4. @cap/edge-tts — computeSecMsGec produces deterministic 64-hex uppercase SHA-256 with 5-minute bucketing", () => {
    const token = "6A5AA1D4EAFF4E9FB37E23D68491D6F4";
    // 1735689600 is 2025-01-01T00:00:00Z (exact multiple of 300s)
    // 1735689899 is 4m59s later — must round down to the exact same 5-minute bucket!
    const gec_a = computeSecMsGec(1735689600, token);
    const gec_b = computeSecMsGec(1735689899, token);
    const gec_next = computeSecMsGec(1735689900, token);

    expect_eq(gec_a.len, 64 as usize);
    expect(std.mem.eql(u8, &gec_a, &gec_b)).toBe(true);
    expect(!std.mem.eql(u8, &gec_a, &gec_next)).toBe(true);

    // Verify every char is uppercase hex [0-9A-F]
    let i: usize = 0;
    while (i < gec_a.len) {
        let c = gec_a[i];
        let is_upper_hex = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
        expect(is_upper_hex).toBe(true);
        i += 1;
    }

    // Cross-check directly against expected preimage:
    // (1735689600 + 11644473600) = 13380163200 -> * 10000000 = 133801632000000000
    const preimage = "1338016320000000006A5AA1D4EAFF4E9FB37E23D68491D6F4";
    let digest: [32]u8 = undefined;
    sha256Raw(&digest, preimage);
    const hex_chars = "0123456789ABCDEF";
    let expected_hex: [64]u8 = undefined;
    let k: usize = 0;
    while (k < 32) {
        expected_hex[k * 2] = hex_chars[((digest[k] >> 4) & 0x0F) as usize];
        expected_hex[k * 2 + 1] = hex_chars[(digest[k] & 0x0F) as usize];
        k += 1;
    }
    expect(std.mem.eql(u8, &gec_a, &expected_hex)).toBe(true);
});

test("5. @cap/edge-tts — parseBinaryAudioFrame zero-copy MP3 extraction & isTurnEndFrame detection", () => {
    const hdr = "X-RequestId:abc123\r\nContent-Type:audio/mpeg\r\nPath:audio\r\n";
    const mp3_payload: [6]u8 = [0xFF as u8, 0xFB as u8, 0x90 as u8, 0x64 as u8, 0x00 as u8, 0x01 as u8];

    let raw: [2 + hdr.len + 6]u8 = undefined;
    raw[0] = ((hdr.len >> 8) & 0xFF) as u8;
    raw[1] = (hdr.len & 0xFF) as u8;
    @memcpy(raw[2..(2 + hdr.len)], hdr);
    @memcpy(raw[(2 + hdr.len)..raw.len], &mp3_payload);

    const frame = parseBinaryAudioFrame(&raw)?;
    expect(std.mem.eql(u8, frame.header_text, hdr)).toBe(true);
    expect(std.mem.eql(u8, frame.path, "audio")).toBe(true);
    expect(std.mem.eql(u8, frame.request_id, "abc123")).toBe(true);
    expect_eq(frame.audio_bytes.len, 6 as usize);
    expect(std.mem.eql(u8, frame.audio_bytes, &mp3_payload)).toBe(true);

    // Reject truncated binary frame
    let truncated: [4]u8 = [0x00 as u8, 0x20 as u8, 'X', '-'];
    let bad_trunc = false;
    let _et = parseBinaryAudioFrame(&truncated) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "MalformedFrame")) {
            bad_trunc = true;
        }
        EdgeBinaryFrame {}
    };
    expect(bad_trunc).toBe(true);

    // Reject non-audio Path
    const bad_hdr = "Path:turn.start\r\n";
    let bad_raw: [2 + bad_hdr.len]u8 = undefined;
    bad_raw[0] = 0;
    bad_raw[1] = bad_hdr.len as u8;
    @memcpy(bad_raw[2..bad_raw.len], bad_hdr);
    let bad_path = false;
    let _ep = parseBinaryAudioFrame(&bad_raw) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "MalformedFrame")) {
            bad_path = true;
        }
        EdgeBinaryFrame {}
    };
    expect(bad_path).toBe(true);

    // isTurnEndFrame checks
    const turn_end = "X-RequestId:abc123\r\nContent-Type:application/json; charset=utf-8\r\nPath:turn.end\r\n\r\n{}";
    const turn_start = "X-RequestId:abc123\r\nPath:turn.start\r\n\r\n{}";
    const body_fake = "X-RequestId:abc123\r\nPath:audio.metadata\r\n\r\nPath:turn.end";
    expect(isTurnEndFrame(turn_end)).toBe(true);
    expect(isTurnEndFrame(turn_start)).toBe(false);
    expect(isTurnEndFrame(body_fake)).toBe(false);
});
