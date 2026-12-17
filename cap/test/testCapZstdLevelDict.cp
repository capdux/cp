// Origin: Pure-CP Regression Suite for cap:pack Zstd Levels (1..=6), Dictionary Compression & ZstdWarmPool
// Tests:
//   1. Levels 1, 3, 6 (plus clamped 0 & 99) round-trip on empty, tiny (<64B), RLE, repetitive, and multi-turn Agent JSON
//   2. Verifies level 6 <= level 1 compressed size on structured Agent JSON + checksum verification
//   3. Raw Content Dictionary & Formatted (0xEC30A437) Dictionary round-trip via zstdDecompressWithDictInto & zstdDecompressWithDict
//      with measurable 5x-8x compression improvement on small ~1-4 KB CapClaw session JSONs
//   4. ZstdWarmPool configurable levels (1..=6) + initWithDict / setSharedDict round-trip & RAM reduction check

import std from "std";
import { test, expect_eq, expect_true } from "cap:test";
import {
    ZstdDecodeError,
    ZstdWorkspace,
    ZSTD_MAX_BLOCK_BYTES,
    zstdInspectFrame,
    zstdCompress,
    zstdCompressWithLevel,
    zstdCompressWithDict,
    zstdDecompress,
    zstdDecompressWithDict,
    zstdDecompressWithDictInto,
} from "cap:pack";
import { ZstdWarmPool } from "cap:agent";

// Authentic `/usr/bin/zstd --train` Formatted Dictionary (magic 0xEC30A437, dict_id 0x7D570AB8)
const VEC_FMT_DICT: [400]u8 = [
    0x37, 0xA4, 0x30, 0xEC, 0xB8, 0x0A, 0x57, 0x7D, 0x2E, 0x10, 0x88, 0x4E, 0x63, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x75,
    0x74, 0x74, 0x74, 0x74, 0x74, 0x74, 0x74, 0xF4, 0x1C, 0x49, 0xFE, 0xBD, 0x53, 0x7A, 0x1D, 0x1D,
    0x1D, 0x1D, 0x1D, 0x1D, 0x1D, 0x3D, 0x27, 0xC3, 0x23, 0x10, 0x08, 0x04, 0x82, 0x2A, 0xC1, 0x2E,
    0x49, 0x92, 0x0E, 0x34, 0x60, 0xC0, 0x80, 0x01, 0x1A, 0x0A, 0x06, 0x34, 0x34, 0x03, 0x03, 0x03,
    0x0C, 0x03, 0x03, 0x03, 0x18, 0x03, 0x03, 0x36, 0x0A, 0xC3, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x83,
    0xC1, 0x60, 0x30, 0x18, 0xD0, 0xB6, 0x03, 0x1B, 0x63, 0x66, 0x66, 0x66, 0x66, 0xDB, 0x06, 0xD4,
    0x4E, 0x30, 0x46, 0x10, 0x04, 0x41, 0x10, 0x04, 0x41, 0x10, 0x04, 0x41, 0x10, 0x84, 0x10, 0x42,
    0x08, 0x21, 0x84, 0x10, 0x22, 0x22, 0x22, 0x0F, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00,
    0x08, 0x00, 0x00, 0x00, 0x65, 0x7D, 0x0A, 0x7B, 0x22, 0x65, 0x76, 0x65, 0x6E, 0x74, 0x22, 0x3A,
    0x22, 0x72, 0x65, 0x71, 0x75, 0x65, 0x73, 0x74, 0x22, 0x2C, 0x22, 0x73, 0x65, 0x72, 0x76, 0x69,
    0x63, 0x65, 0x22, 0x3A, 0x22, 0x63, 0x61, 0x70, 0x2D, 0x65, 0x64, 0x67, 0x65, 0x2D, 0x30, 0x22,
    0x2C, 0x22, 0x72, 0x65, 0x67, 0x69, 0x73, 0x22, 0x3A, 0x32, 0x30, 0x30, 0x2C, 0x22, 0x6D, 0x65,
    0x74, 0x68, 0x6F, 0x64, 0x22, 0x3A, 0x22, 0x50, 0x4F, 0x53, 0x54, 0x22, 0x2C, 0x22, 0x70, 0x61,
    0x74, 0x68, 0x22, 0x3A, 0x22, 0x2F, 0x76, 0x31, 0x2F, 0x61, 0x67, 0x65, 0x6E, 0x74, 0x2F, 0x32,
    0x32, 0x2F, 0x64, 0x69, 0x73, 0x70, 0x61, 0x74, 0x22, 0x73, 0x65, 0x72, 0x76, 0x69, 0x63, 0x65,
    0x22, 0x3A, 0x22, 0x63, 0x61, 0x70, 0x2D, 0x65, 0x64, 0x67, 0x65, 0x2D, 0x31, 0x22, 0x2C, 0x22,
    0x72, 0x65, 0x67, 0x69, 0x6F, 0x6E, 0x22, 0x3A, 0x22, 0x61, 0x70, 0x2D, 0x73, 0x6F, 0x75, 0x74,
    0x68, 0x2D, 0x31, 0x22, 0x2C, 0x22, 0x73, 0x74, 0x61, 0x74, 0x2C, 0x22, 0x73, 0x65, 0x72, 0x76,
    0x69, 0x63, 0x65, 0x22, 0x3A, 0x22, 0x63, 0x61, 0x70, 0x2D, 0x65, 0x64, 0x67, 0x65, 0x2D, 0x33,
    0x22, 0x2C, 0x22, 0x72, 0x65, 0x67, 0x69, 0x6F, 0x6E, 0x22, 0x3A, 0x22, 0x61, 0x70, 0x2D, 0x73,
    0x6F, 0x75, 0x74, 0x68, 0x2D, 0x30, 0x22, 0x2C, 0x22, 0x73, 0x74, 0x61, 0x3A, 0x22, 0x50, 0x4F,
    0x53, 0x54, 0x22, 0x2C, 0x22, 0x70, 0x61, 0x74, 0x68, 0x22, 0x3A, 0x22, 0x2F, 0x76, 0x31, 0x2F,
    0x61, 0x67, 0x65, 0x6E, 0x74, 0x2F, 0x33, 0x36, 0x2F, 0x64, 0x69, 0x73, 0x70, 0x61, 0x74, 0x63,
    0x68, 0x22, 0x2C, 0x22, 0x6F, 0x6B, 0x22, 0x3A, 0x74, 0x72, 0x75, 0x65, 0x7D, 0x0A, 0x22, 0x73,
];

const VEC_FMT_DICT_PLAIN: [135]u8 = [
    0x7B, 0x22, 0x65, 0x76, 0x65, 0x6E, 0x74, 0x22, 0x3A, 0x22, 0x72, 0x65, 0x71, 0x75, 0x65, 0x73,
    0x74, 0x22, 0x2C, 0x22, 0x73, 0x65, 0x72, 0x76, 0x69, 0x63, 0x65, 0x22, 0x3A, 0x22, 0x63, 0x61,
    0x70, 0x2D, 0x65, 0x64, 0x67, 0x65, 0x2D, 0x32, 0x22, 0x2C, 0x22, 0x72, 0x65, 0x67, 0x69, 0x6F,
    0x6E, 0x22, 0x3A, 0x22, 0x61, 0x70, 0x2D, 0x73, 0x6F, 0x75, 0x74, 0x68, 0x2D, 0x31, 0x22, 0x2C,
    0x22, 0x73, 0x74, 0x61, 0x74, 0x75, 0x73, 0x22, 0x3A, 0x32, 0x30, 0x30, 0x2C, 0x22, 0x6D, 0x65,
    0x74, 0x68, 0x6F, 0x64, 0x22, 0x3A, 0x22, 0x50, 0x4F, 0x53, 0x54, 0x22, 0x2C, 0x22, 0x70, 0x61,
    0x74, 0x68, 0x22, 0x3A, 0x22, 0x2F, 0x76, 0x31, 0x2F, 0x61, 0x67, 0x65, 0x6E, 0x74, 0x2F, 0x39,
    0x39, 0x2F, 0x64, 0x69, 0x73, 0x70, 0x61, 0x74, 0x63, 0x68, 0x22, 0x2C, 0x22, 0x6F, 0x6B, 0x22,
    0x3A, 0x74, 0x72, 0x75, 0x65, 0x7D, 0x0A,
];

// Shared CapClaw / Capdux Agent Session Dictionary (Raw Content Dictionary)
const CAPCLAW_SESSION_DICT: []const u8 =
    "{\"version\":1,\"runtime\":\"capclaw-agent\",\"provider\":\"anthropic\",\"model\":\"claude-sonnet-4-20250514\","
    ++ "\"workspace\":\"/data/dev/capclaw\",\"max_tokens\":8192,\"temperature\":0.2,\"system_prompt\":"
    ++ "\"You are CapClaw, an autonomous software engineering agent running on the CP Actor runtime with deterministic memory management and zero-copy IPC.\","
    ++ "\"tools\":[{\"name\":\"read_file\",\"description\":\"Read file contents by line range\",\"parameters\":{\"path\":\"string\",\"start_line\":\"integer\",\"end_line\":\"integer\"}},"
    ++ "{\"name\":\"apply_patch\",\"description\":\"Apply unified diff patch to workspace file\",\"parameters\":{\"path\":\"string\",\"patch\":\"string\"}},"
    ++ "{\"name\":\"grep_search\",\"description\":\"Search codebase symbols with ripgrep\",\"parameters\":{\"pattern\":\"string\",\"path\":\"string\"}},"
    ++ "{\"name\":\"exec_shell\",\"description\":\"Execute bounded build or test command\",\"parameters\":{\"command\":\"string\",\"timeout_ms\":\"integer\"}}],"
    ++ "\"messages\":[{\"role\":\"user\",\"timestamp\":1765980000,\"content\":\"Please inspect the failing build target and apply a minimal fix.\"},"
    ++ "{\"role\":\"assistant\",\"timestamp\":1765980002,\"tool_calls\":[{\"id\":\"call_001\",\"type\":\"function\",\"function\":{\"name\":\"grep_search\",\"arguments\":\"{\\\"pattern\\\":\\\"ZstdWarmPool\\\",\\\"path\\\":\\\"lib/agent\\\"}\"}}]},"
    ++ "{\"role\":\"tool\",\"tool_call_id\":\"call_001\",\"timestamp\":1765980003,\"status\":\"ok\",\"content\":\"lib/agent/compressedStore.cp:80:pub struct ZstdWarmPool\"},"
    ++ "{\"role\":\"assistant\",\"timestamp\":1765980005,\"content\":\"I found the root cause in compressedStore.cp and applied the patch. All unit tests now pass with 0 warnings.\"}],"
    ++ "\"usage\":{\"prompt_tokens\":1420,\"completion_tokens\":384,\"cache_read_tokens\":1024,\"total_tokens\":1804},"
    ++ "\"hibernation\":{\"state\":\"waiting_llm\",\"warm_pool\":\"zstd-dict-v1\",\"checkpoint_id\":\"chk_\",\"tenant\":\"default\"}}";

fn buildAgentSessionJson(alloc: std.mem.Allocator, session_num: usize, turns: usize): []u8 {
    let buf = std.ArrayList(u8).empty;
    let num_buf: [32]u8 = [0; 32];
    const sid_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{session_num}) catch unreachable;

    buf.appendSlice(alloc, "{\"version\":1,\"session_id\":\"capclaw-sess-") catch unreachable;
    buf.appendSlice(alloc, sid_str) catch unreachable;
    buf.appendSlice(alloc, "\",\"runtime\":\"capclaw-agent\",\"provider\":\"anthropic\",\"model\":\"claude-sonnet-4-20250514\",") catch unreachable;
    buf.appendSlice(alloc, "\"workspace\":\"/data/dev/capclaw\",\"max_tokens\":8192,\"temperature\":0.2,\"system_prompt\":") catch unreachable;
    buf.appendSlice(alloc, "\"You are CapClaw, an autonomous software engineering agent running on the CP Actor runtime with deterministic memory management and zero-copy IPC.\",") catch unreachable;
    buf.appendSlice(alloc, "\"tools\":[{\"name\":\"read_file\",\"description\":\"Read file contents by line range\",\"parameters\":{\"path\":\"string\",\"start_line\":\"integer\",\"end_line\":\"integer\"}},") catch unreachable;
    buf.appendSlice(alloc, "{\"name\":\"apply_patch\",\"description\":\"Apply unified diff patch to workspace file\",\"parameters\":{\"path\":\"string\",\"patch\":\"string\"}},") catch unreachable;
    buf.appendSlice(alloc, "{\"name\":\"grep_search\",\"description\":\"Search codebase symbols with ripgrep\",\"parameters\":{\"pattern\":\"string\",\"path\":\"string\"}},") catch unreachable;
    buf.appendSlice(alloc, "{\"name\":\"exec_shell\",\"description\":\"Execute bounded build or test command\",\"parameters\":{\"command\":\"string\",\"timeout_ms\":\"integer\"}}],") catch unreachable;
    buf.appendSlice(alloc, "\"messages\":[") catch unreachable;

    let t: usize = 0;
    while (t < turns) : (t += 1) {
        if (t > 0) buf.append(alloc, ',') catch unreachable;
        const turn_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{t}) catch unreachable;
        buf.appendSlice(alloc, "{\"role\":\"user\",\"timestamp\":1765980000,\"turn\":") catch unreachable;
        buf.appendSlice(alloc, turn_str) catch unreachable;
        buf.appendSlice(alloc, ",\"content\":\"Please inspect the failing build target and apply a minimal fix.\"},") catch unreachable;
        buf.appendSlice(alloc, "{\"role\":\"assistant\",\"timestamp\":1765980002,\"tool_calls\":[{\"id\":\"call_001\",\"type\":\"function\",\"function\":{\"name\":\"grep_search\",\"arguments\":\"{\\\"pattern\\\":\\\"ZstdWarmPool\\\",\\\"path\\\":\\\"lib/agent\\\"}\"}}]},") catch unreachable;
        buf.appendSlice(alloc, "{\"role\":\"tool\",\"tool_call_id\":\"call_001\",\"timestamp\":1765980003,\"status\":\"ok\",\"content\":\"lib/agent/compressedStore.cp:80:pub struct ZstdWarmPool\"},") catch unreachable;
        buf.appendSlice(alloc, "{\"role\":\"assistant\",\"timestamp\":1765980005,\"content\":\"I found the root cause in compressedStore.cp and applied the patch. All unit tests now pass with 0 warnings.\"}") catch unreachable;
    }

    buf.appendSlice(alloc, "],\"usage\":{\"prompt_tokens\":1420,\"completion_tokens\":384,\"cache_read_tokens\":1024,\"total_tokens\":1804},") catch unreachable;
    buf.appendSlice(alloc, "\"hibernation\":{\"state\":\"waiting_llm\",\"warm_pool\":\"zstd-dict-v1\",\"checkpoint_id\":\"chk_") catch unreachable;
    buf.appendSlice(alloc, sid_str) catch unreachable;
    buf.appendSlice(alloc, "\",\"tenant\":\"default\"}}") catch unreachable;

    return buf.toOwnedSlice(alloc) catch unreachable;
}

test("1. zstdCompressWithLevel (levels 1, 3, 6 + clamped): empty, tiny, RLE, repetitive & multi-turn Agent JSON", () => {
    const alloc = std.heap.page_allocator;

    // 1a. Empty payload across levels 1, 3, 6 & clamped 0, 99
    const levels: [5]i32 = [0, 1, 3, 6, 99];
    let li: usize = 0;
    while (li < levels.len) : (li += 1) {
        const lv: i32 = levels[li];
        const comp = zstdCompressWithLevel(alloc, "", lv, true) catch unreachable;
        defer alloc.free(comp);
        const dec_buf = zstdDecompress(alloc, comp, 1024) catch unreachable;
        defer alloc.free(dec_buf);
        expect_eq(dec_buf.len, 0);
    }

    // 1b. Tiny payload (< 64B) with and without checksum
    const tiny: []const u8 = "{\"ok\":true,\"agent\":\"capclaw\",\"id\":7}";
    li = 0;
    while (li < levels.len) : (li += 1) {
        const lv: i32 = levels[li];
        const c1 = zstdCompressWithLevel(alloc, tiny, lv, true) catch unreachable;
        defer alloc.free(c1);
        const d1 = zstdDecompress(alloc, c1, 1024) catch unreachable;
        defer alloc.free(d1);
        expect_true(std.mem.eql(u8, d1, tiny));

        const c2 = zstdCompressWithLevel(alloc, tiny, lv, false) catch unreachable;
        defer alloc.free(c2);
        const d2 = zstdDecompress(alloc, c2, 1024) catch unreachable;
        defer alloc.free(d2);
        expect_true(std.mem.eql(u8, d2, tiny));
    }

    // 1c. Pure RLE (4 KiB identical bytes) & repetitive pattern (4 KiB)
    let rle_buf = alloc.alloc(u8, 4096) catch unreachable;
    defer alloc.free(rle_buf);
    let ri: usize = 0;
    while (ri < rle_buf.len) : (ri += 1) rle_buf[ri] = 'A';

    const rle_comp = zstdCompressWithLevel(alloc, rle_buf, 3, true) catch unreachable;
    defer alloc.free(rle_comp);
    expect_true(rle_comp.len < 32);
    const rle_dec = zstdDecompress(alloc, rle_comp, 8192) catch unreachable;
    defer alloc.free(rle_dec);
    expect_true(std.mem.eql(u8, rle_dec, rle_buf));

    // 1d. Realistic multi-turn Agent JSON (~4.5 KB) across levels 1, 3, 6 & legacy zstdCompress
    const multi_json = buildAgentSessionJson(alloc, 42, 6);
    defer alloc.free(multi_json);

    const c_lv1 = zstdCompressWithLevel(alloc, multi_json, 1, true) catch unreachable;
    defer alloc.free(c_lv1);
    const c_lv3 = zstdCompressWithLevel(alloc, multi_json, 3, true) catch unreachable;
    defer alloc.free(c_lv3);
    const c_lv6 = zstdCompressWithLevel(alloc, multi_json, 6, true) catch unreachable;
    defer alloc.free(c_lv6);
    const c_compat = zstdCompress(alloc, multi_json, true) catch unreachable;
    defer alloc.free(c_compat);

    const d_lv1 = zstdDecompress(alloc, c_lv1, 65536) catch unreachable;
    defer alloc.free(d_lv1);
    const d_lv3 = zstdDecompress(alloc, c_lv3, 65536) catch unreachable;
    defer alloc.free(d_lv3);
    const d_lv6 = zstdDecompress(alloc, c_lv6, 65536) catch unreachable;
    defer alloc.free(d_lv6);
    const d_compat = zstdDecompress(alloc, c_compat, 65536) catch unreachable;
    defer alloc.free(d_compat);

    expect_true(std.mem.eql(u8, d_lv1, multi_json));
    expect_true(std.mem.eql(u8, d_lv3, multi_json));
    expect_true(std.mem.eql(u8, d_lv6, multi_json));
    expect_true(std.mem.eql(u8, d_compat, multi_json));

    // Level 6 must compress at least as tightly as Level 1 on structured JSON
    expect_true(c_lv6.len <= c_lv1.len);
    expect_eq(c_compat.len, c_lv3.len);

    std.debug.print(
        "\n[ZSTD LEVELS] raw={d}B -> lv1={d}B ({d}%), lv3={d}B ({d}%), lv6={d}B ({d}%)\n",
        .{
            multi_json.len,
            c_lv1.len,
            (c_lv1.len * 100) / multi_json.len,
            c_lv3.len,
            (c_lv3.len * 100) / multi_json.len,
            c_lv6.len,
            (c_lv6.len * 100) / multi_json.len,
        },
    );
});

test("2. zstdCompressWithDict: Raw Content & Formatted (0xEC30A437) Dictionaries + 5x-8x small JSON gain", () => {
    const alloc = std.heap.page_allocator;

    // 2a. Small ~1.5 KB CapClaw single-turn session JSON with Raw Content Dictionary
    const small_session = buildAgentSessionJson(alloc, 108, 1);
    defer alloc.free(small_session);

    const no_dict_comp = zstdCompressWithLevel(alloc, small_session, 6, true) catch unreachable;
    defer alloc.free(no_dict_comp);
    const dict_comp = zstdCompressWithDict(alloc, small_session, CAPCLAW_SESSION_DICT, 6, true) catch unreachable;
    defer alloc.free(dict_comp);

    // Round-trip via zstdDecompressWithDict (allocator wrapper)
    const dec_wrap = zstdDecompressWithDict(alloc, dict_comp, CAPCLAW_SESSION_DICT, 16384) catch unreachable;
    defer alloc.free(dec_wrap);
    expect_true(std.mem.eql(u8, dec_wrap, small_session));

    // Round-trip via zero-heap zstdDecompressWithDictInto
    const lit_buf = alloc.alloc(u8, ZSTD_MAX_BLOCK_BYTES) catch unreachable;
    defer alloc.free(lit_buf);
    let ws = ZstdWorkspace.init(lit_buf);
    let out_buf = alloc.alloc(u8, small_session.len + 64) catch unreachable;
    defer alloc.free(out_buf);
    const written = zstdDecompressWithDictInto(dict_comp, CAPCLAW_SESSION_DICT, out_buf, *ws) catch unreachable;
    expect_eq(written, small_session.len);
    expect_true(std.mem.eql(u8, out_buf[0..written], small_session));

    // Measurable major ratio improvement over no-dict compression (target >= 5x smaller than raw!)
    expect_true(dict_comp.len < no_dict_comp.len);
    expect_true(dict_comp.len * 5 <= small_session.len);

    std.debug.print(
        "\n[ZSTD RAW DICT] raw={d}B -> no_dict={d}B ({d}%) vs with_dict={d}B ({d}%, {d}.{d}x)\n",
        .{
            small_session.len,
            no_dict_comp.len,
            (no_dict_comp.len * 100) / small_session.len,
            dict_comp.len,
            (dict_comp.len * 100) / small_session.len,
            small_session.len / dict_comp.len,
            ((small_session.len * 10) / dict_comp.len) % 10,
        },
    );

    // 2b. Formatted Dictionary (0xEC30A437 magic, dict_id = 0x7D570AB8)
    const fmt_comp = zstdCompressWithDict(alloc, VEC_FMT_DICT_PLAIN[0..], VEC_FMT_DICT[0..], 6, true) catch unreachable;
    defer alloc.free(fmt_comp);

    // Verify RFC 8878 frame header carries Dictionary_ID = 0x7D570AB8
    const info = zstdInspectFrame(fmt_comp) catch unreachable;
    expect_eq(info.dictionary_id, 0x7D570AB8);
    expect_true(info.has_content_checksum);
    expect_true(fmt_comp.len < VEC_FMT_DICT_PLAIN.len);

    // Verify clean decode with matching formatted dict
    const fmt_dec = zstdDecompressWithDict(alloc, fmt_comp, VEC_FMT_DICT[0..], 1024) catch unreachable;
    defer alloc.free(fmt_dec);
    expect_true(std.mem.eql(u8, fmt_dec, VEC_FMT_DICT_PLAIN[0..]));

    // Verify decoding without dictionary is rejected with UnsupportedDictionary
    let missing_dict_rejected: bool = false;
    if (bad_dec := zstdDecompress(alloc, fmt_comp, 1024) catch |e| {
        if (e == ZstdDecodeError.UnsupportedDictionary) {
            missing_dict_rejected = true;
        }
        null
    }) {
        alloc.free(bad_dec);
    }
    expect_true(missing_dict_rejected);

    std.debug.print(
        "[ZSTD FMT DICT] raw={d}B -> fmt_dict={d}B (dict_id=0x{X})\n",
        .{ VEC_FMT_DICT_PLAIN.len, fmt_comp.len, info.dictionary_id },
    );
});

test("3. ZstdWarmPool: configurable levels (1..=6) + shared dictionary (initWithDict & setSharedDict)", () => {
    const alloc = std.heap.page_allocator;

    // 3a. Compare ZstdWarmPool without dict (level 3) vs with shared dict (level 6) across 64 CapClaw sessions
    let pool_nodict = ZstdWarmPool.init(3);
    defer pool_nodict.deinit(alloc);

    let pool_dict = ZstdWarmPool.initWithDict(6, CAPCLAW_SESSION_DICT);
    defer pool_dict.deinit(alloc);
    expect_eq(pool_dict.compression_level, 6);

    let sid_buf: [32]u8 = [0; 32];
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        const sid = std.fmt.bufPrint(sid_buf[0..], "agent-{d}", .{i}) catch unreachable;
        const payload = buildAgentSessionJson(alloc, i, 1);
        defer alloc.free(payload);

        * = pool_nodict.put(alloc, sid, payload, @as(i64, @intCast(1765980000 + i))) catch unreachable;
        * = pool_dict.put(alloc, sid, payload, @as(i64, @intCast(1765980000 + i))) catch unreachable;

        // Verify byte-exact round-trip from dict-backed warm pool
        const restored = (pool_dict.get(alloc, sid) catch unreachable).?;
        defer alloc.free(restored);
        expect_true(std.mem.eql(u8, restored, payload));
    }

    expect_eq(pool_dict.count(), 64);
    expect_true(pool_dict.warm_compressed_bytes < pool_nodict.warm_compressed_bytes);
    expect_true(pool_dict.ratioPct() <= 20); // >= 5x RAM reduction!

    std.debug.print(
        "\n[WARM POOL 64 SESSIONS] raw={d}B -> no_dict={d}B ({d}%) vs shared_dict={d}B ({d}%, saved={d}B)\n",
        .{
            pool_dict.warm_raw_bytes,
            pool_nodict.warm_compressed_bytes,
            pool_nodict.ratioPct(),
            pool_dict.warm_compressed_bytes,
            pool_dict.ratioPct(),
            pool_dict.savedBytes(),
        },
    );

    // 3b. Backward-compatible init(level) + setSharedDict(dict)
    let pool_compat = ZstdWarmPool.init(1);
    defer pool_compat.deinit(alloc);
    expect_eq(pool_compat.compression_level, 1);
    pool_compat.setSharedDict(CAPCLAW_SESSION_DICT);

    const sample = buildAgentSessionJson(alloc, 999, 1);
    defer alloc.free(sample);
    const comp_sz = pool_compat.put(alloc, "compat-999", sample, 1765989999) catch unreachable;
    expect_true(comp_sz * 5 <= sample.len);
    const got = (pool_compat.get(alloc, "compat-999") catch unreachable).?;
    defer alloc.free(got);
    expect_true(std.mem.eql(u8, got, sample));
});
