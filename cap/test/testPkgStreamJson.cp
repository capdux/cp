import {
    SjTokenName,
    SjToken,
    SjValueKind,
    SjStreamValue,
    SjParserOptions,
    SjJsoncOptions,
    SjAssemblerOptions,
    SjDisassemblerOptions,
    SjStringerOptions,
    SjVerifierOptions,
    SjJsoncVerifierOptions,
    SjJsonlOptions,
    SjPathMatcher,
    SjFlexAssembler,
    SjFlexAssemblerOptions,
    parseTokens,
    parseJsoncTokens,
    assembleJson,
    disassembleValue,
    stringifyTokens,
    verifyJson,
    verifyJsonc,
    pickJson,
    ignoreJson,
    replaceJson,
    streamArrayJson,
    streamObjectJson,
    streamValuesJson,
    parseJsonl,
    stringifyJsonl,
    parseTokensChunked,
} from "../../packages/stream-json/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Incremental 1-byte chunked streaming parser + assembler + disassembler + stringer roundtrip
    const src = "{\"user\":{\"name\":\"Ada\",\"age\":36,\"tags\":[\"cp\",\"json\"]},\"ok\":true,\"nil\":null}";
    const toks_1b = try parseTokensChunked(alloc, src, 1, SjParserOptions{});
    const roundtrip = try stringifyTokens(alloc, toks_1b, SjStringerOptions{});
    try std.testing.expectEqualStrings(src, roundtrip);

    const val = try assembleJson(alloc, src, SjAssemblerOptions{});
    try std.testing.expectEqual(SjValueKind.object_val, val.kind);
    const user = val.get("user").?;
    try std.testing.expectEqualStrings("Ada", user.get("name").?.str_v);
    try std.testing.expectEqual(@as(f64, 36.0), user.get("age").?.num_v);

    const dis_toks = try disassembleValue(alloc, val, SjDisassemblerOptions{});
    const re_str = try stringifyTokens(alloc, dis_toks, SjStringerOptions{});
    try std.testing.expectEqualStrings(src, re_str);

    // 2. Pick / Ignore / Replace path filters
    const picked = try pickJson(alloc, src, "user.tags");
    try std.testing.expectEqualStrings("[\"cp\",\"json\"]", picked);

    const ignored = try ignoreJson(alloc, src, "user.age");
    try std.testing.expect(std.mem.indexOf(u8, ignored, "\"age\"") == null);
    try std.testing.expect(std.mem.indexOf(u8, ignored, "\"name\":\"Ada\"") != null);

    const repl_tok: [1]SjToken = .{ SjToken.withValue(SjTokenName.stringValue, "REDACTED") };
    const replaced = try replaceJson(alloc, src, "user.name", &repl_tok);
    try std.testing.expect(std.mem.indexOf(u8, replaced, "\"name\":\"REDACTED\"") != null);

    // 3. StreamArray, StreamObject, StreamValues (NDJSON / concatenated JSON)
    const arr_items = try streamArrayJson(alloc, "[10, 20, {\"x\": 30}]");
    try std.testing.expectEqual(@as(usize, 3), arr_items.len);
    try std.testing.expectEqual(@as(f64, 20.0), arr_items[1].value.num_v);
    try std.testing.expectEqual(@as(f64, 30.0), arr_items[2].value.get("x").?.num_v);

    const obj_items = try streamObjectJson(alloc, "{\"a\":1,\"b\":\"two\"}");
    try std.testing.expectEqual(@as(usize, 2), obj_items.len);
    try std.testing.expectEqualStrings("b", obj_items[1].key);
    try std.testing.expectEqualStrings("two", obj_items[1].value.str_v);

    const nd_items = try streamValuesJson(alloc, "{\"k\":1}\n{\"k\":2}\n{\"k\":3}");
    try std.testing.expectEqual(@as(usize, 3), nd_items.len);
    try std.testing.expectEqual(@as(f64, 3.0), nd_items[2].value.get("k").?.num_v);

    // 4. Strict RFC 8259 Verifier + JSONC Verifier & Parser
    const v_ok = try verifyJson(alloc, src, SjVerifierOptions{});
    try std.testing.expect(v_ok.valid);
    const v_bad = try verifyJson(alloc, "{\"a\": 01}", SjVerifierOptions{});
    try std.testing.expect(!v_bad.valid);

    const jsonc_src = "// header\n{ /* block */ \"a\": [1, 2,], \"b\": true, }";
    const jc_rep = try verifyJsonc(alloc, jsonc_src, SjJsoncVerifierOptions{});
    try std.testing.expect(jc_rep.valid);
    try std.testing.expectEqual(@as(usize, 2), jc_rep.comment_count);
    const jc_toks = try parseJsoncTokens(alloc, jsonc_src, SjJsoncOptions{});
    const jc_str = try stringifyTokens(alloc, jc_toks, SjStringerOptions{});
    try std.testing.expectEqualStrings("{\"a\":[1,2],\"b\":true}", jc_str);

    // 5. FlexAssembler with exclude path + JSONL parse/stringify
    const excl = try SjPathMatcher.compile(alloc, "user.tags", '.');
    let flex = SjFlexAssembler.init(SjFlexAssemblerOptions{ .exclude_matcher = excl });
    defer flex.deinit(alloc);
    const flex_vals = try flex.consumeAll(alloc, toks_1b);
    try std.testing.expectEqual(@as(usize, 1), flex_vals.len);
    try std.testing.expect(flex_vals[0].get("user").?.get("tags") == null);

    const jl = try parseJsonl(alloc, "{\"id\":1}\n\n{\"id\":2}\n", SjJsonlOptions{});
    try std.testing.expectEqual(@as(usize, 2), jl.records.len);
    const jl_vals: [2]SjStreamValue = .{ jl.records[0].value, jl.records[1].value };
    const jl_out = try stringifyJsonl(alloc, &jl_vals);
    try std.testing.expectEqualStrings("{\"id\":1}\n{\"id\":2}\n", jl_out);
}
