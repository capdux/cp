// cap/test/testPkgAbGlyph.cp — Tests for ab-glyph package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Point,
    point,
    InvalidFont,
    PxScale,
    GlyphId,
    FontRef,
    FontVec,
    FontArc,
    tagEql,
} from "ab-glyph";

fn appendBe16(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u16) {
    let b: [2]u8 = undefined;
    std.mem.writeInt(u16, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch @panic("oom");
}

fn appendBeI16(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: i16) {
    let b: [2]u8 = undefined;
    std.mem.writeInt(i16, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch @panic("oom");
}

fn appendBe32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u32) {
    let b: [4]u8 = undefined;
    std.mem.writeInt(u32, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch @panic("oom");
}

fn appendBeI32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: i32) {
    let b: [4]u8 = undefined;
    std.mem.writeInt(i32, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch @panic("oom");
}

struct TableBuild {
    pub tag: [4]u8,
    pub data: std.ArrayList(u8),
}

/// Build a valid minimal TrueType SFNT font with 2 glyphs (0=.notdef, 1='A'),
/// unitsPerEm=1000, ascent=800, descent=-200, lineGap=100, advance('A')=600,
/// a 400x700 rectangular outline for 'A', kerning ('A','A')=-50, and a `wght` fvar axis.
fn buildTestTtf(alloc: std.mem.Allocator): std.ArrayList(u8) {
    let tables: [9]TableBuild = undefined;

    // 0: head (54 bytes)
    tables[0] = TableBuild { tag: ['h', 'e', 'a', 'd'], data: .empty };
    for (i of 0..54) {
        * = i;
        tables[0].data.append(alloc, 0) catch @panic("oom");
    }
    std.mem.writeInt(u16, tables[0].data.items[18..20], 1000, std.builtin.Endian.big); // unitsPerEm=1000
    std.mem.writeInt(i16, tables[0].data.items[50..52], 1, std.builtin.Endian.big); // indexToLocFormat=1 (long)

    // 1: hhea (36 bytes)
    tables[1] = TableBuild { tag: ['h', 'h', 'e', 'a'], data: .empty };
    for (i of 0..36) {
        * = i;
        tables[1].data.append(alloc, 0) catch @panic("oom");
    }
    std.mem.writeInt(i16, tables[1].data.items[4..6], 800, std.builtin.Endian.big); // ascender
    std.mem.writeInt(i16, tables[1].data.items[6..8], -200, std.builtin.Endian.big); // descender
    std.mem.writeInt(i16, tables[1].data.items[8..10], 100, std.builtin.Endian.big); // lineGap
    std.mem.writeInt(u16, tables[1].data.items[34..36], 2, std.builtin.Endian.big); // numHMetrics=2

    // 2: maxp (6 bytes)
    tables[2] = TableBuild { tag: ['m', 'a', 'x', 'p'], data: .empty };
    appendBe32(&tables[2].data, alloc, 0x0001_0000);
    appendBe16(&tables[2].data, alloc, 2); // numGlyphs=2

    // 3: hmtx (2 entries * 4 bytes)
    tables[3] = TableBuild { tag: ['h', 'm', 't', 'x'], data: .empty };
    appendBe16(&tables[3].data, alloc, 500); // gid 0 advance
    appendBeI16(&tables[3].data, alloc, 0);
    appendBe16(&tables[3].data, alloc, 600); // gid 1 ('A') advance
    appendBeI16(&tables[3].data, alloc, 50); // lsb=50

    // 4: cmap (Format 4 mapping 'A' (65) -> gid 1)
    tables[4] = TableBuild { tag: ['c', 'm', 'a', 'p'], data: .empty };
    appendBe16(&tables[4].data, alloc, 0); // version
    appendBe16(&tables[4].data, alloc, 1); // numSubtables
    appendBe16(&tables[4].data, alloc, 3); // platformID=Windows
    appendBe16(&tables[4].data, alloc, 1); // encodingID=Unicode BMP
    appendBe32(&tables[4].data, alloc, 12); // offset=12
    // Subtable format 4 (2 segments: ['A'..'A'] and [0xffff..0xffff])
    appendBe16(&tables[4].data, alloc, 4); // format=4
    appendBe16(&tables[4].data, alloc, 32); // length
    appendBe16(&tables[4].data, alloc, 0); // language
    appendBe16(&tables[4].data, alloc, 4); // segCountX2=4 (2 segments)
    appendBe16(&tables[4].data, alloc, 4); // searchRange
    appendBe16(&tables[4].data, alloc, 1); // entrySelector
    appendBe16(&tables[4].data, alloc, 0); // rangeShift
    appendBe16(&tables[4].data, alloc, 65); // endCode[0] = 'A'
    appendBe16(&tables[4].data, alloc, 0xffff); // endCode[1]
    appendBe16(&tables[4].data, alloc, 0); // reservedPad
    appendBe16(&tables[4].data, alloc, 65); // startCode[0] = 'A'
    appendBe16(&tables[4].data, alloc, 0xffff); // startCode[1]
    appendBeI16(&tables[4].data, alloc, -64); // idDelta[0]: 65 + (-64) = 1
    appendBeI16(&tables[4].data, alloc, 1); // idDelta[1]
    appendBe16(&tables[4].data, alloc, 0); // idRangeOffset[0]
    appendBe16(&tables[4].data, alloc, 0); // idRangeOffset[1]

    // 5: glyf (gid 0 empty; gid 1 is a 4-point rectangle (50,0)-(450,0)-(450,700)-(50,700))
    tables[5] = TableBuild { tag: ['g', 'l', 'y', 'f'], data: .empty };
    appendBeI16(&tables[5].data, alloc, 1); // numberOfContours=1
    appendBeI16(&tables[5].data, alloc, 50); // xMin
    appendBeI16(&tables[5].data, alloc, 0); // yMin
    appendBeI16(&tables[5].data, alloc, 450); // xMax
    appendBeI16(&tables[5].data, alloc, 700); // yMax
    appendBe16(&tables[5].data, alloc, 3); // endPtsOfContours[0]=3 (4 points)
    appendBe16(&tables[5].data, alloc, 0); // instructionLength=0
    // 4 flags: all on-curve (0x01), 16-bit deltas (no short/same flags)
    const ones: [4]u8 = [1, 1, 1, 1];
    tables[5].data.appendSlice(alloc, &ones) catch @panic("oom");
    // x deltas: +50, +400, 0, -400
    appendBeI16(&tables[5].data, alloc, 50);
    appendBeI16(&tables[5].data, alloc, 400);
    appendBeI16(&tables[5].data, alloc, 0);
    appendBeI16(&tables[5].data, alloc, -400);
    // y deltas: 0, 0, +700, 0
    appendBeI16(&tables[5].data, alloc, 0);
    appendBeI16(&tables[5].data, alloc, 0);
    appendBeI16(&tables[5].data, alloc, 700);
    appendBeI16(&tables[5].data, alloc, 0);

    // 6: loca (long format: 3 * u32: [0, 0, glyf.len])
    tables[6] = TableBuild { tag: ['l', 'o', 'c', 'a'], data: .empty };
    appendBe32(&tables[6].data, alloc, 0);
    appendBe32(&tables[6].data, alloc, 0);
    appendBe32(&tables[6].data, alloc, @as(u32, @intCast(tables[5].data.items.len)));

    // 7: kern (Format 0, 1 pair: (1, 1) -> -50)
    tables[7] = TableBuild { tag: ['k', 'e', 'r', 'n'], data: .empty };
    appendBe16(&tables[7].data, alloc, 0); // version=0
    appendBe16(&tables[7].data, alloc, 1); // nTables=1
    appendBe16(&tables[7].data, alloc, 0); // subtable version
    appendBe16(&tables[7].data, alloc, 20); // subtable length
    appendBe16(&tables[7].data, alloc, 1); // coverage: format 0, horizontal
    appendBe16(&tables[7].data, alloc, 1); // nPairs=1
    appendBe16(&tables[7].data, alloc, 6); // searchRange
    appendBe16(&tables[7].data, alloc, 0); // entrySelector
    appendBe16(&tables[7].data, alloc, 0); // rangeShift
    appendBe16(&tables[7].data, alloc, 1); // left=1
    appendBe16(&tables[7].data, alloc, 1); // right=1
    appendBeI16(&tables[7].data, alloc, -50); // value=-50

    // 8: fvar (1 axis: 'wght', min=100, default=400, max=900)
    tables[8] = TableBuild { tag: ['f', 'v', 'a', 'r'], data: .empty };
    appendBe16(&tables[8].data, alloc, 1); // major
    appendBe16(&tables[8].data, alloc, 0); // minor
    appendBe16(&tables[8].data, alloc, 16); // axesArrayOffset=16
    appendBe16(&tables[8].data, alloc, 2); // reserved
    appendBe16(&tables[8].data, alloc, 1); // axisCount=1
    appendBe16(&tables[8].data, alloc, 20); // axisSize=20
    appendBe16(&tables[8].data, alloc, 0); // instanceCount
    appendBe16(&tables[8].data, alloc, 0); // instanceSize
    tables[8].data.appendSlice(alloc, "wght") catch @panic("oom");
    appendBeI32(&tables[8].data, alloc, 100 * 65536);
    appendBeI32(&tables[8].data, alloc, 400 * 65536);
    appendBeI32(&tables[8].data, alloc, 900 * 65536);
    appendBe16(&tables[8].data, alloc, 0); // flags (not hidden)
    appendBe16(&tables[8].data, alloc, 256); // axisNameID

    // Assemble SFNT header + table directory + table payloads
    let out: std.ArrayList(u8) = .empty;
    appendBe32(&out, alloc, 0x0001_0000);
    appendBe16(&out, alloc, 9);
    appendBe16(&out, alloc, 128);
    appendBe16(&out, alloc, 3);
    appendBe16(&out, alloc, 16);

    let data_off: u32 = 12 + 9 * 16;
    for (i of 0..9) {
        out.appendSlice(alloc, &tables[i].tag) catch @panic("oom");
        appendBe32(&out, alloc, 0); // checksum
        appendBe32(&out, alloc, data_off);
        const tlen: u32 = @as(u32, @intCast(tables[i].data.items.len));
        appendBe32(&out, alloc, tlen);
        data_off += tlen;
    }
    for (i of 0..9) {
        out.appendSlice(alloc, tables[i].data.items) catch @panic("oom");
        tables[i].data.deinit(alloc);
    }
    return out;
}

struct RasterStats {
    pub pixels: usize,
    pub covered: usize,
}

fn countPixel(raw_ctx: *anyopaque, _x: u32, _y: u32, alpha: f32) {
    const st: *RasterStats = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    st.pixels += 1;
    if (alpha > 0.5) st.covered += 1;
}

test("ab-glyph FontRef metrics, scaling, outline, rasterization, kerning, and fvar", () => {
    const alloc = std.testing.allocator;
    let ttf = buildTestTtf(alloc);
    defer ttf.deinit(alloc);

    let font = switch (FontRef.tryFromSlice(ttf.items)) {
        .ok => |f| f,
        .err => {
            expect(false).toBe(true);
            return;
        },
    };

    expect(font.unitsPerEm().?).toBe(1000.0);
    expect(font.ascentUnscaled()).toBe(800.0);
    expect(font.descentUnscaled()).toBe(-200.0);
    expect(font.heightUnscaled()).toBe(1000.0);
    expect(font.lineGapUnscaled()).toBe(100.0);
    expect(font.glyphCount()).toBe(2);

    const gid_a = font.glyphId('A');
    expect(gid_a.id).toBe(1);
    expect(font.hAdvanceUnscaled(gid_a)).toBe(600.0);
    expect(font.hSideBearingUnscaled(gid_a)).toBe(50.0);
    expect(font.kernUnscaled(gid_a, gid_a)).toBe(-50.0);

    // Codepoint iterator
    let cp_it = font.codepointIds(alloc);
    defer cp_it.deinit(alloc);
    const pair = cp_it.next().?;
    expect(pair.glyph_id.id).toBe(1);
    expect(pair.codepoint).toBe('A');

    // PxScaleFont
    const scaled = font.asScaled(PxScale.from(50.0));
    expect(scaled.height()).toBe(50.0);
    expect(scaled.ascent()).toBe(40.0);
    expect(scaled.descent()).toBe(-10.0);
    expect(scaled.hAdvance(gid_a)).toBe(30.0);
    expect(scaled.kern(gid_a, gid_a)).toBe(-2.5);

    // Outline and rasterize 'A' at 50px -> x=[50..450]*0.05=[2.5..22.5] -> floor/ceil=[2..23] (21px) x y=[0..700]*0.05=35px
    const glyph = gid_a.withUniformScaleAndPosition(50.0, point(0.0, 40.0));
    let outlined = font.outlineGlyph(alloc, glyph).?;
    defer outlined.deinit(alloc);
    const bounds = outlined.pxBounds();
    expect(bounds.width()).toBe(21.0);
    expect(bounds.height()).toBe(35.0);

    let stats = RasterStats { pixels: 0, covered: 0 };
    outlined.draw(alloc, unsafe { @ptrCast(&stats) }, countPixel) catch @panic("draw failed");
    expect(stats.pixels).toBe(735);
    expect(stats.covered > 500).toBe(true);

    // Variable font axes
    let axes = font.variations(alloc);
    defer {
        for (i of 0..axes.items.len) axes.items[i].deinit(alloc);
        axes.deinit(alloc);
    }
    expect(axes.items.len).toBe(1);
    expect(tagEql(axes.items[0].tag, ['w', 'g', 'h', 't'])).toBe(true);
    expect(axes.items[0].default_value).toBe(400.0);
    const tag_wght: [4]u8 = ['w', 'g', 'h', 't'];
    const tag_foob: [4]u8 = ['f', 'o', 'o', 'b'];
    expect(font.setVariation(tag_wght, 700.0)).toBe(true);
    expect(font.setVariation(tag_foob, 200.0)).toBe(false);
});

test("ab-glyph FontVec, FontArc cloning, and InvalidFont handling", () => {
    const alloc = std.testing.allocator;
    let ttf = buildTestTtf(alloc);
    defer ttf.deinit(alloc);

    // FontVec
    const owned_copy = alloc.dupe(u8, ttf.items) catch @panic("oom");
    let fvec = switch (FontVec.tryFromVec(owned_copy)) {
        .ok => |f| f,
        .err => {
            alloc.free(owned_copy);
            expect(false).toBe(true);
            return;
        },
    };
    defer fvec.deinit(alloc);
    expect(fvec.glyphId('A').id).toBe(1);
    expect(fvec.asSlice().len).toBe(ttf.items.len);

    // FontArc with clone
    let farc1 = switch (FontArc.tryFromSlice(alloc, ttf.items)) {
        .ok => |f| f,
        .err => {
            expect(false).toBe(true);
            return;
        },
    };
    let farc2 = farc1.clone();
    expect(farc2.glyphId('A').id).toBe(1);
    farc1.deinit(alloc);
    expect(farc2.hAdvanceUnscaled(GlyphId.new(1))).toBe(600.0);
    farc2.deinit(alloc);

    // Invalid font data
    switch (FontRef.tryFromSlice("not a font")) {
        .ok => expect(false).toBe(true),
        .err => |e| expect(e == InvalidFont.InvalidFontData).toBe(true),
    }
});
