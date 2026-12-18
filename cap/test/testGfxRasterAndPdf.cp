// Source: cp/cap/test/testGfxRasterAndPdf.cp
// Comprehensive unit tests for:
//   1. lib/gfx/raster2d.cp: Canvas2D AA circle, rounded rect, Xiaolin Wu line, scanline polygon,
//      Porter-Duff source-over alpha blending, clip rect, TrueType quadratic Bezier outline rasterizer,
//      built-in 8x8 fallback glyphs, and TextShaper advance/kerning/drawText.
//   2. lib/doc/pdfWriter.cp: clickable URI link annotations (/Annots /Subtype /Link /URI) and
//      embedded TrueType subset font (/Subtype /TrueType + /FontDescriptor + /FontFile2 + /Widths)
//      with closed-loop PdfInspector & PdfXrefTable validation.

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import {
    ColorRgba,
    Point2F,
    QuadSegment,
    Canvas2D,
    GlyphRasterizer,
    TextShaper,
    extractTtfSimpleGlyphOutline,
} from "cap:gfx";
import {
    PdfFont,
    PageSize,
    PdfDocument,
    PdfInspector,
    PdfXrefEntry,
    PdfXrefTable,
    PdfObjRef,
    PdfPageInfo,
    collectPdfPages,
} from "cap:doc";

fn containsBytes(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn writeU16BE(buf: []u8, off: usize, v: u16) {
    buf[off] = @as(u8, @intCast((v >> 8) & 0xFF));
    buf[off + 1] = @as(u8, @intCast(v & 0xFF));
}

fn writeI16BE(buf: []u8, off: usize, v: i16) {
    const raw: u16 = @bitCast(v);
    writeU16BE(buf, off, raw);
}

fn writeU32BE(buf: []u8, off: usize, v: u32) {
    buf[off] = @as(u8, @intCast((v >> 24) & 0xFF));
    buf[off + 1] = @as(u8, @intCast((v >> 16) & 0xFF));
    buf[off + 2] = @as(u8, @intCast((v >> 8) & 0xFF));
    buf[off + 3] = @as(u8, @intCast(v & 0xFF));
}

/// Builds a minimal valid TrueType SFNT binary in memory containing:
///   cmap (Format 4 mapping 'A' -> gid 1, 'V' -> gid 2)
///   glyf (gid 1 = simple triangle outline, gid 2 = simple diamond outline)
///   head (unitsPerEm = 1000, indexToLocFormat = 0)
///   hhea (ascender = 800, descender = -200, numberOfHMetrics = 3)
///   hmtx (gid 0 adv=500, gid 1 adv=600, gid 2 adv=600)
///   kern (Format 0 pair: gid 1 + gid 2 => -100)
///   loca (short format)
///   maxp (numGlyphs = 3)
fn buildMinimalTestTtf(alloc: std.mem.Allocator): ([]u8) ! anyerror {
    // 8 tables: cmap, glyf, head, hhea, hmtx, kern, loca, maxp (alphabetical)
    const num_tables: usize = 8;
    const dir_end: usize = 12 + num_tables * 16; // 140

    // Table payloads:
    // 1. cmap (Format 4, 1 segment for 'A'..'A' + 1 segment for 'V'..'V' + 0xFFFF sentinel)
    // Header (4) + 1 encoding record (8) = 12
    // Subtable: format(2)+len(2)+lang(2)+segCountX2(2)+searchRange(2)+entrySel(2)+rangeShift(2) = 14
    // segCount = 3 -> endCode(6)+reservedPad(2)+startCode(6)+idDelta(6)+idRangeOffset(6) = 26 -> sub_len = 40
    // Total cmap = 52 bytes
    let cmap: [52]u8 = [0; 52];
    writeU16BE(cmap[0..], 0, 0); // version
    writeU16BE(cmap[0..], 2, 1); // numTables
    writeU16BE(cmap[0..], 4, 3); // platformID = Windows
    writeU16BE(cmap[0..], 6, 1); // encodingID = Unicode BMP
    writeU32BE(cmap[0..], 8, 12); // subtable offset
    writeU16BE(cmap[0..], 12, 4); // format 4
    writeU16BE(cmap[0..], 14, 40); // length
    writeU16BE(cmap[0..], 18, 6); // segCountX2 = 3 * 2
    // endCodes at 12 + 14 = 26
    writeU16BE(cmap[0..], 26, 65); // 'A'
    writeU16BE(cmap[0..], 28, 86); // 'V'
    writeU16BE(cmap[0..], 30, 0xFFFF);
    // reservedPad at 32 = 0
    // startCodes at 34
    writeU16BE(cmap[0..], 34, 65);
    writeU16BE(cmap[0..], 36, 86);
    writeU16BE(cmap[0..], 38, 0xFFFF);
    // idDelta at 40: 'A'(65) + (-64) = 1; 'V'(86) + (-84) = 2; 0xFFFF + 1 = 0
    writeI16BE(cmap[0..], 40, -64);
    writeI16BE(cmap[0..], 42, -84);
    writeI16BE(cmap[0..], 44, 1);
    // idRangeOffset at 46..52 = 0

    // 2. glyf:
    // gid 0: empty (offset 0..0)
    // gid 1: simple 1-contour 3-point triangle: (0,0), (250,700), (500,0) -> all on-curve
    //   header(10) + endPts(2) + instrLen(2) + flags(3) + dx(6 i16) + dy(6 i16) = 29 -> pad to 32 bytes
    //   Wait: use 2-byte signed deltas (flag = 0x01: on-curve, not short, not same)
    //   gid 1 occupies [0..32], gid 2 occupies [32..64]
    let glyf: [64]u8 = [0; 64];
    // gid 1 at 0..32
    writeI16BE(glyf[0..], 0, 1); // numberOfContours = 1
    writeI16BE(glyf[0..], 2, 0); // xMin
    writeI16BE(glyf[0..], 4, 0); // yMin
    writeI16BE(glyf[0..], 6, 500); // xMax
    writeI16BE(glyf[0..], 8, 700); // yMax
    writeU16BE(glyf[0..], 10, 2); // endPtsOfContours[0] = 2 (3 points)
    writeU16BE(glyf[0..], 12, 0); // instructionLength = 0
    glyf[14] = 0x01; // pt0 on-curve
    glyf[15] = 0x01; // pt1 on-curve
    glyf[16] = 0x01; // pt2 on-curve
    // x deltas: 0, +250, +250
    writeI16BE(glyf[0..], 17, 0);
    writeI16BE(glyf[0..], 19, 250);
    writeI16BE(glyf[0..], 21, 250);
    // y deltas: 0, +700, -700
    writeI16BE(glyf[0..], 23, 0);
    writeI16BE(glyf[0..], 25, 700);
    writeI16BE(glyf[0..], 27, -700);

    // gid 2 at 32..64 (inverted triangle: (0,700), (500,700), (250,0))
    writeI16BE(glyf[0..], 32, 1);
    writeI16BE(glyf[0..], 34, 0);
    writeI16BE(glyf[0..], 36, 0);
    writeI16BE(glyf[0..], 38, 500);
    writeI16BE(glyf[0..], 40, 700);
    writeU16BE(glyf[0..], 42, 2);
    writeU16BE(glyf[0..], 44, 0);
    glyf[46] = 0x01;
    glyf[47] = 0x01;
    glyf[48] = 0x01;
    writeI16BE(glyf[0..], 49, 0);
    writeI16BE(glyf[0..], 51, 500);
    writeI16BE(glyf[0..], 53, -250);
    writeI16BE(glyf[0..], 55, 700);
    writeI16BE(glyf[0..], 57, 0);
    writeI16BE(glyf[0..], 59, -700);

    // 3. head (56 bytes padded)
    let head: [56]u8 = [0; 56];
    writeU32BE(head[0..], 0, 0x00010000);
    writeU32BE(head[0..], 12, 0x5F0F3CF5); // magicNumber
    writeU16BE(head[0..], 18, 1000); // unitsPerEm
    writeI16BE(head[0..], 36, 0); // xMin
    writeI16BE(head[0..], 38, -200); // yMin
    writeI16BE(head[0..], 40, 600); // xMax
    writeI16BE(head[0..], 42, 800); // yMax
    writeI16BE(head[0..], 50, 0); // indexToLocFormat = short

    // 4. hhea (36 bytes)
    let hhea: [36]u8 = [0; 36];
    writeU32BE(hhea[0..], 0, 0x00010000);
    writeI16BE(hhea[0..], 4, 800); // ascender
    writeI16BE(hhea[0..], 6, -200); // descender
    writeI16BE(hhea[0..], 8, 100); // lineGap
    writeU16BE(hhea[0..], 10, 600); // advanceWidthMax
    writeU16BE(hhea[0..], 34, 3); // numberOfHMetrics

    // 5. hmtx (12 bytes: 3 glyphs * 4 bytes)
    let hmtx: [12]u8 = [0; 12];
    writeU16BE(hmtx[0..], 0, 500);
    writeU16BE(hmtx[0..], 4, 600); // 'A'
    writeU16BE(hmtx[0..], 8, 600); // 'V'

    // 6. kern (24 bytes: header 4 + subtable 20 with 1 pair (gid 1, gid 2) = -100)
    let kern: [24]u8 = [0; 24];
    writeU16BE(kern[0..], 0, 0); // version
    writeU16BE(kern[0..], 2, 1); // nTables
    writeU16BE(kern[0..], 4, 0); // subtable version
    writeU16BE(kern[0..], 6, 20); // subtable length
    writeU16BE(kern[0..], 8, 1); // coverage (format 0, horizontal)
    writeU16BE(kern[0..], 10, 1); // nPairs = 1
    writeU16BE(kern[0..], 18, 1); // left gid = 1 ('A')
    writeU16BE(kern[0..], 20, 2); // right gid = 2 ('V')
    writeI16BE(kern[0..], 22, -100); // kerning = -100 units

    // 7. loca (short format, numGlyphs+1 = 4 entries = 8 bytes): [0, 0, 16, 32] (units of 2 bytes)
    let loca: [8]u8 = [0; 8];
    writeU16BE(loca[0..], 0, 0);
    writeU16BE(loca[0..], 2, 0);
    writeU16BE(loca[0..], 4, 16); // 32 / 2
    writeU16BE(loca[0..], 6, 32); // 64 / 2

    // 8. maxp (8 bytes padded, length 6)
    let maxp: [8]u8 = [0; 8];
    writeU32BE(maxp[0..], 0, 0x00010000);
    writeU16BE(maxp[0..], 4, 3); // numGlyphs = 3

    const off_cmap: usize = dir_end;
    const off_glyf: usize = off_cmap + 52;
    const off_head: usize = off_glyf + 64;
    const off_hhea: usize = off_head + 56;
    const off_hmtx: usize = off_hhea + 36;
    const off_kern: usize = off_hmtx + 12;
    const off_loca: usize = off_kern + 24;
    const off_maxp: usize = off_loca + 8;
    const total_len: usize = off_maxp + 8;

    let buf = try alloc.alloc(u8, total_len);
    @memset(buf, 0);

    // Offset Table
    writeU32BE(buf, 0, 0x00010000);
    writeU16BE(buf, 4, num_tables as u16);

    const tags: [8][]const u8 = ["cmap", "glyf", "head", "hhea", "hmtx", "kern", "loca", "maxp"];
    const offs: [8]usize = [off_cmap, off_glyf, off_head, off_hhea, off_hmtx, off_kern, off_loca, off_maxp];
    const lens: [8]usize = [52, 64, 54, 36, 12, 24, 8, 6];

    let ti: usize = 0;
    while (ti < 8) : (ti += 1) {
        const rec = 12 + ti * 16;
        buf[rec] = tags[ti][0];
        buf[rec + 1] = tags[ti][1];
        buf[rec + 2] = tags[ti][2];
        buf[rec + 3] = tags[ti][3];
        writeU32BE(buf, rec + 4, 0);
        writeU32BE(buf, rec + 8, offs[ti] as u32);
        writeU32BE(buf, rec + 12, lens[ti] as u32);
    }

    @memcpy(buf[off_cmap .. off_cmap + 52], cmap[0..]);
    @memcpy(buf[off_glyf .. off_glyf + 64], glyf[0..]);
    @memcpy(buf[off_head .. off_head + 56], head[0..]);
    @memcpy(buf[off_hhea .. off_hhea + 36], hhea[0..]);
    @memcpy(buf[off_hmtx .. off_hmtx + 12], hmtx[0..]);
    @memcpy(buf[off_kern .. off_kern + 24], kern[0..]);
    @memcpy(buf[off_loca .. off_loca + 8], loca[0..]);
    @memcpy(buf[off_maxp .. off_maxp + 8], maxp[0..]);

    return buf;
}

test("Canvas2D: AA circle, rounded rect, Xiaolin Wu diagonal line, polygon & strokeRect", () => {
    const alloc = std.testing.allocator;
    let canvas = Canvas2D.init(alloc, 64, 64) catch { expect_true(false); return; };
    defer canvas.deinit();

    // 1. AA Circle
    canvas.clear(ColorRgba.transparent());
    canvas.fillCircleAA(32.0, 32.0, 12.0, ColorRgba.rgb(255, 40, 20));
    const center = canvas.pixel(32, 32);
    expect_eq(center.r, @as(u8, 255));
    expect_eq(center.a, @as(u8, 255));
    const outside = canvas.pixel(2, 2);
    expect_eq(outside.a, @as(u8, 0));
    // Verify AA fringe exists around circle boundary
    let aa_fringe_count: usize = 0;
    let y: i32 = 18;
    while (y <= 46) : (y += 1) {
        let x: i32 = 18;
        while (x <= 46) : (x += 1) {
            const p = canvas.pixel(x, y);
            if (p.a > 0 && p.a < 255) aa_fringe_count += 1;
        }
    }
    expect_true(aa_fringe_count > 8);

    // 2. AA Rounded Rect
    canvas.clear(ColorRgba.transparent());
    canvas.fillRoundedRect(10.0, 10.0, 40.0, 30.0, 8.0, ColorRgba.rgb(20, 180, 90));
    // Interior is opaque
    expect_eq(canvas.pixel(30, 25).a, @as(u8, 255));
    expect_eq(canvas.pixel(30, 25).g, @as(u8, 180));
    // Sharp outer corner of bounding box is clipped out by radius=8
    expect_eq(canvas.pixel(10, 10).a, @as(u8, 0));
    // Rounded arc produces AA pixels
    let rr_aa: usize = 0;
    let ry: i32 = 10;
    while (ry < 20) : (ry += 1) {
        let rx: i32 = 10;
        while (rx < 20) : (rx += 1) {
            const p = canvas.pixel(rx, ry);
            if (p.a > 0 && p.a < 255) rr_aa += 1;
        }
    }
    expect_true(rr_aa > 2);

    // 3. Xiaolin Wu AA Diagonal Line (non-45 deg shallow + steep)
    canvas.clear(ColorRgba.transparent());
    canvas.drawLineAA(4.0, 6.0, 56.0, 22.0, ColorRgba.white());
    let line_lit: usize = 0;
    let line_aa: usize = 0;
    let ly: i32 = 0;
    while (ly < 64) : (ly += 1) {
        let lx: i32 = 0;
        while (lx < 64) : (lx += 1) {
            const p = canvas.pixel(lx, ly);
            if (p.a > 0) line_lit += 1;
            if (p.a > 0 && p.a < 255) line_aa += 1;
        }
    }
    expect_true(line_lit >= 50);
    expect_true(line_aa >= 20);

    // 4. Scanline AA Polygon (triangle)
    canvas.clear(ColorRgba.transparent());
    const tri: [3]Point2F = [
        Point2F.init(32.0, 8.0),
        Point2F.init(54.0, 52.0),
        Point2F.init(10.0, 52.0),
    ];
    canvas.fillPolygonAA(tri[0..], ColorRgba.rgb(40, 100, 240)) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(32, 36).a, @as(u8, 255));
    expect_eq(canvas.pixel(32, 36).b, @as(u8, 240));
    expect_eq(canvas.pixel(5, 5).a, @as(u8, 0));

    // 5. strokeRect (interior stays untouched, corners not double-blended)
    canvas.clear(ColorRgba.transparent());
    canvas.strokeRect(10.0, 10.0, 20.0, 20.0, 2.0, ColorRgba.rgba(200, 0, 0, 128));
    expect_eq(canvas.pixel(20, 20).a, @as(u8, 0));
    expect_eq(canvas.pixel(10, 10).a, @as(u8, 128));
    expect_eq(canvas.pixel(15, 10).a, @as(u8, 128));
});

test("Canvas2D: Porter-Duff source-over alpha blending & clip rect", () => {
    const alloc = std.testing.allocator;
    let canvas = Canvas2D.init(alloc, 32, 32) catch { expect_true(false); return; };
    defer canvas.deinit();

    // Base opaque blue
    canvas.clear(ColorRgba.rgb(0, 0, 255));
    // 50% red (a=128) over opaque blue => r ~ 128, g = 0, b ~ 127, a = 255
    canvas.fillRect(0.0, 0.0, 32.0, 32.0, ColorRgba.rgba(255, 0, 0, 128));
    const blended = canvas.pixel(16, 16);
    expect_true(blended.r >= 125 && blended.r <= 131);
    expect_eq(blended.g, @as(u8, 0));
    expect_true(blended.b >= 124 && blended.b <= 130);
    expect_eq(blended.a, @as(u8, 255));

    // Clipping test
    canvas.clear(ColorRgba.black());
    canvas.setClip(8, 8, 10, 10);
    canvas.fillRect(0.0, 0.0, 32.0, 32.0, ColorRgba.white());
    // Inside clip [8..18)
    expect_eq(canvas.pixel(8, 8).r, @as(u8, 255));
    expect_eq(canvas.pixel(17, 17).r, @as(u8, 255));
    // Outside clip stays black
    expect_eq(canvas.pixel(7, 8).r, @as(u8, 0));
    expect_eq(canvas.pixel(18, 17).r, @as(u8, 0));

    // Reset clip restores full canvas drawing
    canvas.resetClip();
    canvas.fillRect(0.0, 0.0, 4.0, 4.0, ColorRgba.rgb(0, 255, 0));
    expect_eq(canvas.pixel(2, 2).g, @as(u8, 255));
});

test("GlyphRasterizer & TextShaper: quadratic Bezier outline, TTF glyph, fallback 8x8 & kerning", () => {
    const alloc = std.testing.allocator;
    const rast = GlyphRasterizer.init();

    // 1. Quadratic Bezier closed lens outline rasterization
    const segs: [2]QuadSegment = [
        QuadSegment.quad(4.0, 16.0, 16.0, 2.0, 28.0, 16.0),
        QuadSegment.quad(28.0, 16.0, 16.0, 30.0, 4.0, 16.0),
    ];
    let qbmp = rast.rasterizeOutline(alloc, segs[0..], 32, 32, 1.0, 0.0, 0.0) catch { expect_true(false); return; };
    defer qbmp.deinit(alloc);
    // Center of lens should be covered
    expect_true(qbmp.coverageAt(16, 16) > 200);
    // Corner outside lens should be empty
    expect_eq(qbmp.coverageAt(1, 1), @as(u8, 0));

    // 2. Built-in 8x8 fallback glyph
    let fbmp = rast.rasterizeFallbackGlyph(alloc, 'A', 16.0) catch { expect_true(false); return; };
    defer fbmp.deinit(alloc);
    expect_true(fbmp.width > 0 && fbmp.height >= 16);
    let fb_nonzero: usize = 0;
    for (px of fbmp.pixels) {
        if (px > 0) fb_nonzero += 1;
    }
    expect_true(fb_nonzero > 20);

    // 3. Minimal real TrueType binary: outline extraction + rasterizeTtfGlyph + TextShaper kerning
    const ttf_bytes = buildMinimalTestTtf(alloc) catch { expect_true(false); return; };
    defer alloc.free(ttf_bytes);

    let outline_a = extractTtfSimpleGlyphOutline(alloc, ttf_bytes, 1) catch { expect_true(false); return; };
    defer outline_a.deinit(alloc);
    expect_eq(outline_a.segments.items.len, @as(usize, 3));

    let ttf_bmp = rast.rasterizeTtfGlyph(alloc, ttf_bytes, 1, 20.0) catch { expect_true(false); return; };
    defer ttf_bmp.deinit(alloc);
    expect_true(ttf_bmp.width > 0 && ttf_bmp.height > 0);
    let ttf_ink: usize = 0;
    for (px of ttf_bmp.pixels) {
        if (px > 0) ttf_ink += 1;
    }
    expect_true(ttf_ink > 15);

    // TextShaper with TTF: 'A'(adv=600) + 'V'(adv=600) + kern(-100) = 1100 units -> at 20px = 22.0px
    let shaper = TextShaper.initWithTtf(alloc, ttf_bytes);
    defer shaper.deinit();

    const m_av = shaper.measureText("AV", 20.0);
    expect_eq(m_av.glyph_count, @as(usize, 2));
    expect_true(m_av.width > 21.9 && m_av.width < 22.1);

    let run = shaper.shapeText(alloc, "AV", 20.0) catch { expect_true(false); return; };
    defer run.deinit(alloc);
    expect_eq(run.glyphs.items.len, @as(usize, 2));
    expect_eq(run.glyphs.items[0].glyph_id, @as(u16, 1));
    expect_eq(run.glyphs.items[1].glyph_id, @as(u16, 2));
    // Second glyph x_pos = 12.0 (adv 'A') - 2.0 (kern) = 10.0
    expect_true(run.glyphs.items[1].x_pos > 9.9 && run.glyphs.items[1].x_pos < 10.1);

    // Draw shaped text onto Canvas2D
    let canvas = Canvas2D.init(alloc, 64, 32) catch { expect_true(false); return; };
    defer canvas.deinit();
    shaper.drawText(&canvas, 4.0, 24.0, "AV!", 20.0, ColorRgba.rgb(255, 255, 255)) catch {
        expect_true(false);
        return;
    };
    let drawn_pixels: usize = 0;
    let py: i32 = 0;
    while (py < 32) : (py += 1) {
        let px: i32 = 0;
        while (px < 64) : (px += 1) {
            if (canvas.pixel(px, py).a > 0) drawn_pixels += 1;
        }
    }
    expect_true(drawn_pixels > 30);
});

test("PdfDocument: clickable link annotations & embedded TrueType subset font with xref validation", () => {
    const alloc = std.testing.allocator;
    const ttf_bytes = buildMinimalTestTtf(alloc) catch { expect_true(false); return; };
    defer alloc.free(ttf_bytes);

    let doc = PdfDocument.init(alloc);
    defer doc.deinit();

    doc.setTitle("CapSurf Enhanced PDF") catch { expect_true(false); return; };
    let p0 = doc.addPage(PageSize.a4()) catch { expect_true(false); return; };
    let p1 = doc.addPage(PageSize.letter()) catch { expect_true(false); return; };

    // Embed TrueType subset font with glyph widths (ASCII 32..68)
    const widths: [5]u16 = [278, 500, 600, 600, 556];
    const font_res = doc.embedTrueTypeFont("CapSubsetSans", ttf_bytes, widths[0..]) catch {
        expect_true(false);
        return;
    };
    expect_true(std.mem.eql(u8, font_res, "/F5"));

    // Use both Base14 and embedded TrueType font on page 0
    p0.drawText(72.0, 760.0, PdfFont.HelveticaBold, 16.0, "Embedded Font & Links") catch { expect_true(false); return; };
    p0.drawTextWithFont(72.0, 730.0, font_res, 14.0, "AV") catch { expect_true(false); return; };
    p1.drawText(72.0, 720.0, PdfFont.Helvetica, 12.0, "Second page link") catch { expect_true(false); return; };

    // Add clickable URI link annotations (including parentheses escaping)
    doc.addLinkAnnotation(0, 72.0, 720.0, 140.0, 20.0, "https://cp-lang.dev/docs(v1)") catch {
        expect_true(false);
        return;
    };
    doc.addLinkAnnotation(1, 72.0, 710.0, 120.0, 18.0, "https://example.org/page2") catch {
        expect_true(false);
        return;
    };

    const pdf_bytes = doc.build(alloc) catch { expect_true(false); return; };
    defer alloc.free(pdf_bytes);

    // 1. Validate PDF structural integrity and exact 10-digit xref offsets via PdfInspector
    expect_true(PdfInspector.isValidPdf(pdf_bytes));
    let xentries: [32]PdfXrefEntry = [PdfXrefEntry{}; 32];
    const xref = PdfXrefTable.parse(pdf_bytes, xentries[0..]) catch { expect_true(false); return; };
    let stack: [8]PdfObjRef = [PdfObjRef{}; 8];
    let pinfo: [4]PdfPageInfo = [PdfPageInfo{}; 4];
    const np = collectPdfPages(pdf_bytes, xref, stack[0..], pinfo[0..]) catch { expect_true(false); return; };
    expect_eq(np, @as(usize, 2));

    // 2. Verify link annotation dictionary & page /Annots references
    expect_true(containsBytes(pdf_bytes, "/Annots ["));
    expect_true(containsBytes(pdf_bytes, "/Type /Annot /Subtype /Link /Rect [72 720 212 740] /Border [0 0 0] /A << /S /URI /URI (https://cp-lang.dev/docs\\(v1\\)) >>"));
    expect_true(containsBytes(pdf_bytes, "/Type /Annot /Subtype /Link /Rect [72 710 192 728] /Border [0 0 0] /A << /S /URI /URI (https://example.org/page2) >>"));

    // 3. Verify embedded TrueType font dictionary, FontDescriptor, FontFile2 & resource registration
    expect_true(containsBytes(pdf_bytes, "/F5 "));
    expect_true(containsBytes(pdf_bytes, "/F5 14 Tf"));
    expect_true(containsBytes(pdf_bytes, "/Type /Font /Subtype /TrueType /BaseFont /CapSubsetSans /FirstChar 32 /LastChar 36 /Widths [278 500 600 600 556]"));
    expect_true(containsBytes(pdf_bytes, "/Type /FontDescriptor /FontName /CapSubsetSans"));
    expect_true(containsBytes(pdf_bytes, "/FontBBox [0 -200 600 800]"));
    expect_true(containsBytes(pdf_bytes, "/Ascent 800 /Descent -200"));
    expect_true(containsBytes(pdf_bytes, "/FontFile2 "));
    expect_true(containsBytes(pdf_bytes, "/Length1 "));
    // Raw TTF bytes are embedded verbatim inside the FontFile2 stream
    expect_true(containsBytes(pdf_bytes, ttf_bytes));
});
