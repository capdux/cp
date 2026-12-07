// cap/test/testPkgFontTypes.cp — Comprehensive tests for font-types package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BeU16,
    BeU32,
    TableDataRef,
    Tag,
    TTC_HEADER_TAG,
    TT_SFNT_VERSION,
    CFF_SFNT_VERSION,
    Fixed,
    F2Dot14,
    F4Dot12,
    F6Dot10,
    F26Dot6,
    F48Dot16,
    formatFixedShortest,
    FWord,
    UfWord,
    Uint24,
    Int24,
    LongDateTime,
    Offset16,
    Offset24,
    Offset32,
    NullableOffset16,
    GlyphId,
    GlyphId16,
    GlyphId24,
    NameId,
    PREDEFINED_NAME_IDS,
    Version16Dot16,
    MajorMinor,
    BoundingBoxI32,
    PointF32,
    PointI32,
    MatrixF32,
} from "font-types";

test("font-types: Tag validation, padding, and SFNT constants", () => {
    expect(TTC_HEADER_TAG.eqlStr("ttcf")).toBe(true);
    expect(TT_SFNT_VERSION == 0x00010000).toBe(true);
    expect(CFF_SFNT_VERSION == 0x4F54544F).toBe(true);

    const t1 = Tag.newChecked("bc") catch unreachable;
    expect(t1.eqlStr("bc  ")).toBe(true);
    expect(t1.validate() catch false).toBe(true);

    const emptyErr = Tag.newChecked("");
    expect(emptyErr == error.InvalidLength).toBe(true);

    const leadSpaceErr = Tag.newChecked(" bc");
    expect(leadSpaceErr == error.InvalidByte).toBe(true);

    const headTag = Tag.fromU32(0x68656164);
    expect(headTag.eqlStr("head")).toBe(true);
});

test("font-types: Fixed, F2Dot14, F26Dot6, F48Dot16 arithmetic and conversions", () => {
    expect(F2Dot14.fromF32(1.75).bits == 0x7000).toBe(true);
    expect(F2Dot14.fromF32(-2.0).bits == -32768).toBe(true);
    expect(F2Dot14.fromBits(0x4000).eql(F2Dot14.ONE)).toBe(true);

    const a = Fixed.fromI32(3);
    const b = Fixed.fromI32(4);
    const prod = a.mul(b);
    expect(prod.toI32() == 12).toBe(true);
    expect(prod.div(a).toI32() == 4).toBe(true);
    expect(Fixed.fromI32(6).mulDiv(Fixed.fromI32(10), Fixed.fromI32(3)).toI32() == 20).toBe(true);

    const f26 = F26Dot6.fromI32(5);
    expect(f26.mul(F26Dot6.fromI32(2)).toI32() == 10).toBe(true);

    const f48 = Fixed.fromI32(10).mulI32(5);
    expect(f48.toI32() == 50).toBe(true);

    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const s = formatFixedShortest(arena.allocator(), Fixed.fromF64(1.5).bits, 16) catch unreachable;
    expect(std.mem.eql(u8, s, "1.5")).toBe(true);
});

test("font-types: Uint24, Int24, FWord, UfWord, Offsets, LongDateTime, BigEndian", () => {
    expect(Uint24.new(0xFFFFFFFF).eql(Uint24.MAX)).toBe(true);
    expect(Uint24.checkedNew(0x1000000) == null).toBe(true);
    const u24Bytes: [3]u8 = [0xFF, 0xAA, 0xCC];
    const u24 = Uint24.fromBeBytes(u24Bytes);
    const u24Back = u24.toBeBytes();
    expect(u24Back[0] == 0xFF && u24Back[1] == 0xAA && u24Back[2] == 0xCC).toBe(true);

    const i24Neg = Int24.new(-123456);
    const i24Back = Int24.fromBeBytes(i24Neg.toBeBytes());
    expect(i24Back.toI32() == -123456).toBe(true);

    expect(FWord.new(100).applyDelta(F48Dot16.fromF64(2.5)) == 102.5).toBe(true);
    expect(UfWord.new(1000).applyDelta(F48Dot16.fromF64(-1.5)) == 998.5).toBe(true);

    expect(Offset16.NULL.isNull()).toBe(true);
    expect(NullableOffset16.NULL.isNull()).toBe(true);
    expect(Offset24.new(Uint24.new(42)).toU32() == 42).toBe(true);
    expect(Offset32.new(1024).toU32() == 1024).toBe(true);

    const dt = LongDateTime.new(3600);
    expect(LongDateTime.fromBeBytes(dt.toBeBytes()).asSecs() == 3600).toBe(true);

    const rawBytes: [7]u8 = [0, 1, 0, 0, 0, 2, 0xFF];
    const tbl = TableDataRef.new(&rawBytes, 6) ?? unreachable;
    expect((tbl.readU16At(0) ?? 0) == 1).toBe(true);
    expect((tbl.readU32At(2) ?? 0) == 2).toBe(true);
    expect(BeU16.fromVal(0x1234).get() == 0x1234).toBe(true);
    expect(BeU32.fromVal(0x12345678).get() == 0x12345678).toBe(true);
});

test("font-types: GlyphId, NameId, Version16Dot16, MajorMinor, Geometry", () => {
    const g16 = GlyphId16.new(42);
    const g32 = g16.toGlyphId();
    expect(g32.eqlGlyphId16(g16)).toBe(true);
    const back16 = g32.tryToGlyphId16() catch unreachable;
    expect(back16.toU16() == 42).toBe(true);
    expect(GlyphId24.NOTDEF.toU32() == 0).toBe(true);

    expect(NameId.FAMILY_NAME.isReserved()).toBe(true);
    expect(PREDEFINED_NAME_IDS.len == 25).toBe(true);
    expect(NameId.LAST_ALLOWED_NAME_ID.checkedAdd(1) == null).toBe(true);

    expect(Version16Dot16.VERSION_1_1.compatible(Version16Dot16.VERSION_1_0)).toBe(true);
    expect(Version16Dot16.new(1, 99).toMajorMinor().minor == 9).toBe(true);
    expect(MajorMinor.VERSION_1_3.compatible(MajorMinor.VERSION_1_1)).toBe(true);

    const bbox = BoundingBoxI32.new(10, 20, 5, 15);
    expect(bbox.isNormalized()).toBe(false);
    const norm = bbox.normalize();
    expect(norm.isNormalized()).toBe(true);
    expect(norm.xMin == 5 && norm.yMin == 15 && norm.xMax == 10 && norm.yMax == 20).toBe(true);

    const p1 = PointI32.new(1, 2).add(PointI32.new(3, 4));
    expect(p1.eql(PointI32.new(4, 6))).toBe(true);

    const translate = MatrixF32.fromElements([1.0, 0.0, 0.0, 1.0, 10.0, 20.0]);
    const scale = MatrixF32.fromElements([2.0, 0.0, 0.0, 3.0, 0.0, 0.0]);
    const p = PointF32.new(5.0, -22.0);
    expect(translate.transformPoint(p).eql(PointF32.new(15.0, -2.0))).toBe(true);
    expect(translate.mul(scale).transformPoint(p).eql(PointF32.new(20.0, -46.0))).toBe(true);
});
