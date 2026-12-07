// Tests for muggle-string (npm/muggle-string@1.0.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MuggleError,
    Source,
    RangePiece,
    Piece,
    Code,
    CutOptions,
    DecodedSegment,
    DecodedLine,
    createSourceRewrite,
    encodeMappings,
    decodeMappings,
    renderWithSourceMap,
    renderWithDecodedSourceMap,
    rewritePieceText,
} from "muggle-string";

test("muggle-string: VLQ encodeMappings / decodeMappings round-trip", () => {
    const alloc = std.testing.allocator;
    const raw = "AAAA,SAAS,CAAC;AACT,IAAI,EAAE";
    const decoded = try decodeMappings(alloc, raw);
    defer {
        for (l of decoded) alloc.free(l.segments);
        alloc.free(decoded);
    }

    expect(decoded.len).toBe(2);
    expect(decoded[0].segments.len).toBe(3);
    expect(decoded[1].segments.len).toBe(2);

    const reencoded = try encodeMappings(alloc, decoded);
    defer alloc.free(reencoded);
    expect(std.mem.eql(u8, reencoded, raw)).toBe(true);

    // Invalid VLQ and empty segment errors
    let empty_seg_err = false;
    * = decodeMappings(alloc, ",AAAA") catch |e| {
        empty_seg_err = e == MuggleError.EmptySegment;
    };
    expect(empty_seg_err).toBe(true);
});

test("muggle-string: SourceRewrite insertBefore, insertAfter, replace, and ranked writers", () => {
    const alloc = std.testing.allocator;
    const src = Source{ name: "app.ts", content: "const x = 1;" };

    let rw = try createSourceRewrite(alloc, &src);
    defer rw.deinit();

    try rw.insertBefore(0, Code{ .text = "// header\n" });
    try rw.replace(6, 7, Code{ .text = "value" });
    try rw.insertAfter(src.content.len, Code{ .text = "\n// footer" });

    // Ranked writer (lower rank is inner before-text, higher rank is outer before-text)
    const w0 = try rw.writer(0);
    try w0.insertBefore(0, Code{ .text = "/* inner */" });

    let res = try renderWithSourceMap(alloc, rw.fullProducer(), null);
    defer res.deinit(alloc);

    expect(std.mem.eql(u8, res.text, "// header\n/* inner */const value = 1;\n// footer")).toBe(true);
    expect(res.map.version).toBe(3);
    expect(res.map.sources.len).toBe(1);
    expect(std.mem.eql(u8, res.map.sources[0], "app.ts")).toBe(true);
    expect(res.map.mappings.len > 0).toBe(true);

    // Verify decoded source map matches encoded mappings
    let dec_res = try renderWithDecodedSourceMap(alloc, rw.fullProducer(), null);
    defer dec_res.deinit(alloc);
    expect(std.mem.eql(u8, dec_res.text, res.text)).toBe(true);
    const enc_from_dec = try encodeMappings(alloc, dec_res.map.mappings);
    defer alloc.free(enc_from_dec);
    expect(std.mem.eql(u8, enc_from_dec, res.map.mappings)).toBe(true);
});

test("muggle-string: cut, relocate slice, unrendered tracking, and cycle detection", () => {
    const alloc = std.testing.allocator;
    const src = Source{ name: "mod.ts", content: "abcdef" };

    let rw = try createSourceRewrite(alloc, &src);
    defer rw.deinit();

    // Cut "cd" (2..4) with placeholder "XX" and move it to the end
    const cut_cd = try rw.cut(2, 4, CutOptions{ placeholder: Code{ .text = "XX" } });
    const un1 = try rw.unrendered(alloc);
    defer alloc.free(un1);
    expect(un1.len).toBe(1);

    // Attempting to place cut_cd inside itself must fail with CyclicCutPlacement
    let cyclic = false;
    rw.insertBefore(3, Code{ .slice = cut_cd }) catch |e| {
        cyclic = e == MuggleError.CyclicCutPlacement;
    };
    expect(cyclic).toBe(true);

    try rw.insertAfter(6, Code{ .slice = cut_cd });

    let res = try renderWithSourceMap(alloc, rw.fullProducer(), null);
    defer res.deinit(alloc);
    expect(std.mem.eql(u8, res.text, "abXXefcd")).toBe(true);

    const un2 = try rw.unrendered(alloc);
    defer alloc.free(un2);
    expect(un2.len).toBe(0);

    // rewritePieceText check
    const kept = try rewritePieceText(Piece{ .range = RangePiece{ source: &src, start: 1, end: 4 } });
    expect(std.mem.eql(u8, kept, "bcd")).toBe(true);
});
