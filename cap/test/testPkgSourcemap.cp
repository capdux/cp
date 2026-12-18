// Tests for sourcemap (crates.io/sourcemap@9.3.2)
const std = @import("std");
import { test, expect, expectEqual } from "cap:test";
import {
    DebugId,
    SourceMap,
    SourceMapBuilder,
    SourceMapIndex,
    DecodedMap,
    RewriteOptions,
    ReverseLookupIndex,
    StackFrame,
    RamBundle,
    decodeSlice,
    decodeRegularSlice,
    decodeDataUrl,
    encodeSourceMap,
    encodeDataUrl,
    locateSourceMapReferenceSlice,
    isSourceMapSlice,
    inspectSourceMapJson,
    validateSourceMapJson,
    symbolicateFrame,
    appendInlineSourceMapComment,
    stripSourceMapComments,
    buildIndexedRamBundle,
    isRamBundleSlice,
} from "../../packages/sourcemap/src/index.cp";

test("sourcemap: SourceMapBuilder -> VLQ JSON encode/decode -> lookupToken & ReverseLookupIndex", () => {
    const alloc = std.testing.allocator;
    let b = try SourceMapBuilder.init(alloc, "bundle.min.js");
    defer b.deinit(alloc);

    try b.setSourceRoot(alloc, "https://example.com/src/");
    b.setDebugId(DebugId.parse("12345678-1234-5678-1234-567812345678"));
    const src0 = try b.addSource(alloc, "app.ts");
    try b.setSourceContents(alloc, src0, "export function greet(name) {\n  return 'hi ' + name;\n}\n");
    try b.addToIgnoreList(alloc, src0);

    * = try b.add(alloc, 0, 0, 0, 16, "app.ts", "greet");
    * = try b.add(alloc, 0, 14, 1, 2, "app.ts", null);

    let sm = try b.intoSourceMap(alloc);
    defer sm.deinit(alloc);

    const json = try encodeSourceMap(alloc, &sm);
    defer alloc.free(json);
    expect(isSourceMapSlice(alloc, json)).toBe(true);

    const vrep = validateSourceMapJson(alloc, json);
    expect(vrep.is_valid).toBe(true);

    let summary = try inspectSourceMapJson(alloc, json);
    defer summary.deinit(alloc);
    expect(summary.isValidV3()).toBe(true);
    expectEqual(summary.source_count, @as(usize, 1));
    expectEqual(summary.name_count, @as(usize, 1));

    let sm2 = try decodeRegularSlice(alloc, json);
    defer sm2.deinit(alloc);
    expect(sm2.isIgnoredSource(0)).toBe(true);

    const tok = sm2.lookupToken(0, 5).?;
    expectEqual(tok.getSrcLine(), @as(u32, 0));
    expectEqual(tok.getSrcCol(), @as(u32, 16));
    expect(std.mem.eql(u8, tok.getSource().?, "app.ts")).toBe(true);
    expect(std.mem.eql(u8, tok.getName().?, "greet")).toBe(true);

    // Reverse lookup: original line 1 -> generated (0, 14)
    let rev = try ReverseLookupIndex.build(alloc, &sm2);
    defer rev.deinit(alloc);
    const rev_tok = rev.lookupBySourceName("app.ts", 1, 2).?;
    expectEqual(rev_tok.getDstLine(), @as(u32, 0));
    expectEqual(rev_tok.getDstCol(), @as(u32, 14));

    // Inline data URL roundtrip via cap:base64 + locateSourceMapReferenceSlice
    const js_with_map = try appendInlineSourceMapComment(alloc, "function a(){return 1}", &sm2);
    defer alloc.free(js_with_map);

    let sm_ref = (try locateSourceMapReferenceSlice(alloc, js_with_map)).?;
    defer sm_ref.deinit(alloc);
    let embedded = (try sm_ref.getEmbeddedSourceMap(alloc)).?;
    defer embedded.deinit(alloc);

    let frame = (try symbolicateFrame(alloc, &embedded, StackFrame.new(0, 5, "a"), 1)).?;
    defer frame.deinit(alloc);
    expect(std.mem.eql(u8, frame.function_name.?, "greet")).toBe(true);
    expect(std.mem.eql(u8, frame.context_line.?, "export function greet(name) {")).toBe(true);

    const stripped = try stripSourceMapComments(alloc, js_with_map);
    defer alloc.free(stripped);
    expect(std.mem.indexOf(u8, stripped, "sourceMappingURL") == null).toBe(true);
});

test("sourcemap: SourceMapIndex flatten, Hermes x_facebook_sources, and Indexed RAM bundle", () => {
    const alloc = std.testing.allocator;

    // Indexed sourcemap with 2 sections
    const idx_json =
        ")]}'\n{\"version\":3,\"file\":\"out.js\",\"sections\":[" ++
        "{\"offset\":{\"line\":0,\"column\":0},\"map\":{\"version\":3,\"sources\":[\"a.js\"],\"names\":[\"foo\"],\"mappings\":\"AAAAA\"}}," ++
        "{\"offset\":{\"line\":10,\"column\":0},\"map\":{\"version\":3,\"sources\":[\"b.js\"],\"names\":[\"bar\"],\"mappings\":\"AAAAA\"}}" ++
        "]}";

    let dec_idx = try decodeSlice(alloc, idx_json);
    defer dec_idx.deinit(alloc);
    const t_b = dec_idx.lookupToken(10, 0).?;
    expect(std.mem.eql(u8, t_b.getSource().?, "b.js")).toBe(true);
    expect(std.mem.eql(u8, t_b.getName().?, "bar")).toBe(true);

    let flat = try dec_idx.index.flatten(alloc);
    defer flat.deinit(alloc);
    expectEqual(flat.getSourceCount(), @as(usize, 2));
    expect(std.mem.eql(u8, flat.lookupToken(10, 0).?.getName().?, "bar")).toBe(true);

    // Hermes x_facebook_sources scope lookup
    const hermes_json =
        "{\"version\":3,\"sources\":[\"index.js\"],\"names\":[],\"mappings\":\"AAAA;AAEC\"," ++
        "\"x_facebook_sources\":[[{\"names\":[\"<global>\",\"myHermesFn\"],\"mappings\":\"AAA,ACC\"}]]}";
    let dec_h = try decodeSlice(alloc, hermes_json);
    defer dec_h.deinit(alloc);
    const h_tok = dec_h.lookupToken(1, 0).?;
    expect(std.mem.eql(u8, dec_h.hermes.getScopeForToken(h_tok).?, "myHermesFn")).toBe(true);

    // Indexed RAM Bundle build + parse
    const mods: [3](([]const u8)?) = ["module0();", null, "line0\nmodule2();"];
    const ram_bytes = try buildIndexedRamBundle(alloc, "startup();", &mods);
    defer alloc.free(ram_bytes);
    expect(isRamBundleSlice(ram_bytes)).toBe(true);

    const bundle = try RamBundle.parseIndexed(ram_bytes);
    expectEqual(bundle.getModuleCount(), @as(usize, 3));
    expect(std.mem.eql(u8, bundle.getStartupCode(), "startup();")).toBe(true);
    expect(std.mem.eql(u8, (try bundle.getModule(0)).?, "module0();")).toBe(true);
    expect((try bundle.getModule(1)) == null).toBe(true);
    expect(std.mem.eql(u8, (try bundle.getModuleLine(2, 1)).?, "module2();")).toBe(true);
});
