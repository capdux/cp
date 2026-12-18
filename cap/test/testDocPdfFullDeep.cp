// Source: cp/cap/test/testDocPdfFullDeep.cp
// Comprehensive Print-Grade PDF 1.4 Verification Suite for lib/doc/pdfWriter.cp, pdfCmap.cp & pdfImage.cp
// Covers:
//   1. TrueType Type0/CIDFontType2 + ToUnicode CMap + Unicode/CJK/Emoji UTF-8 text rendering
//   2. @page margins, MediaBox/CropBox, content-area clipping (`re W n`) & multi-page CSS->PDF `cm` transforms
//   3. External URI + Internal `/Dest [page_ref /XYZ 0 y null]` link annotations & CSS top-down coord conversion
//   4. Vector path operators (`moveTo`/`lineTo`/`curveTo`/`closePath`/`fillPath`/`strokePath`/`fillRoundedRect`)
//      & Image XObject embedding (JPEG `/DCTDecode`, Raw RGB, Raw RGB + `/SMask` Alpha)
//   5. Closed-loop structural verification via `PdfInspector`, `PdfXrefTable.parse`, and `collectPdfPages`

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import {
    PdfError,
    PdfFont,
    PageSize,
    PageBoxConfig,
    PdfUnicodeGlyphEntry,
    PdfPage,
    PdfDocument,
    PdfInspector,
    PdfXrefEntry,
    PdfXrefTable,
    PdfObjRef,
    PdfPageInfo,
    collectPdfPages,
    buildToUnicodeCmapStream,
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

/// Builds a minimal valid TrueType SFNT binary with `head` and `hhea` tables for PDF font embedding tests.
fn buildMinimalSfnt(alloc: std.mem.Allocator): ([]u8) ! anyerror {
    // 2 tables: head (56 bytes padded), hhea (36 bytes)
    const dir_end: usize = 12 + 2 * 16; // 44
    const off_head: usize = dir_end;
    const off_hhea: usize = off_head + 56;
    const total: usize = off_hhea + 36;

    let buf = try alloc.alloc(u8, total);
    @memset(buf, 0);

    // SFNT header
    writeU32BE(buf, 0, 0x00010000);
    writeU16BE(buf, 4, 2);

    // Table 0: head
    buf[12] = 'h';
    buf[13] = 'e';
    buf[14] = 'a';
    buf[15] = 'd';
    writeU32BE(buf, 20, off_head as u32);
    writeU32BE(buf, 24, 54);

    // Table 1: hhea
    buf[28] = 'h';
    buf[29] = 'h';
    buf[30] = 'e';
    buf[31] = 'a';
    writeU32BE(buf, 36, off_hhea as u32);
    writeU32BE(buf, 40, 36);

    // head payload: unitsPerEm=1000, bbox=[-100,-220,1100,900]
    writeU32BE(buf, off_head + 0, 0x00010000);
    writeU32BE(buf, off_head + 12, 0x5F0F3CF5);
    writeU16BE(buf, off_head + 18, 1000);
    writeI16BE(buf, off_head + 36, -100);
    writeI16BE(buf, off_head + 38, -220);
    writeI16BE(buf, off_head + 40, 1100);
    writeI16BE(buf, off_head + 42, 900);

    // hhea payload: ascent=880, descent=-120
    writeU32BE(buf, off_hhea + 0, 0x00010000);
    writeI16BE(buf, off_hhea + 4, 880);
    writeI16BE(buf, off_hhea + 6, -120);

    return buf;
}

/// Validates every in-use object in `pdf_bytes` via `PdfXrefTable.parse` and `locateObjectBody`.
fn verifyAllXrefObjects(pdf_bytes: []const u8, expected_min_objs: usize) {
    let entries: [128]PdfXrefEntry = [PdfXrefEntry{}; 128];
    const xref = PdfXrefTable.parse(pdf_bytes, entries[0..]) catch {
        expect_true(false);
        return;
    };
    expect_true(xref.trailer.size >= expected_min_objs);
    let obj_id: u32 = 1;
    while ((obj_id as usize) < xref.trailer.size) : (obj_id += 1) {
        const body = xref.locateObjectBody(pdf_bytes, PdfObjRef{ obj_num: obj_id, gen_num: 0 });
        expect_true(body != null);
    }
}

test("PDF Type0/CIDFontType2 + ToUnicode CMap + CJK/Unicode UTF-8 text rendering", () => {
    const alloc = std.testing.allocator;
    const ttf = buildMinimalSfnt(alloc) catch { expect_true(false); return; };
    defer alloc.free(ttf);

    // Map CJK (Chinese/Japanese/Korean), ASCII, and non-BMP Emoji to GIDs + widths
    const glyph_map: [9]PdfUnicodeGlyphEntry = [
        PdfUnicodeGlyphEntry{ codepoint: 0x4F60, gid: 1, width: 1000 }, // 你
        PdfUnicodeGlyphEntry{ codepoint: 0x597D, gid: 2, width: 1000 }, // 好
        PdfUnicodeGlyphEntry{ codepoint: 0x4E16, gid: 3, width: 1000 }, // 世
        PdfUnicodeGlyphEntry{ codepoint: 0x754C, gid: 4, width: 1000 }, // 界
        PdfUnicodeGlyphEntry{ codepoint: 0x6771, gid: 5, width: 1000 }, // 東
        PdfUnicodeGlyphEntry{ codepoint: 0x4EAC, gid: 6, width: 1000 }, // 京
        PdfUnicodeGlyphEntry{ codepoint: 0xD55C, gid: 10, width: 950 }, // 한
        PdfUnicodeGlyphEntry{ codepoint: 0x0043, gid: 11, width: 650 }, // C
        PdfUnicodeGlyphEntry{ codepoint: 0x1F680, gid: 20, width: 1000 }, // 🚀 (non-BMP surrogate pair)
    ];

    // Unit-check standalone CMap stream generation
    const cmap = buildToUnicodeCmapStream(alloc, glyph_map[0..]) orelse {
        expect_true(false);
        return;
    };
    defer alloc.free(cmap);
    expect_true(containsBytes(cmap, "1 begincodespacerange\n<0000> <FFFF>\nendcodespacerange"));
    expect_true(containsBytes(cmap, "9 beginbfchar"));
    expect_true(containsBytes(cmap, "<0001> <4F60>"));
    expect_true(containsBytes(cmap, "<0002> <597D>"));
    expect_true(containsBytes(cmap, "<000A> <D55C>"));
    expect_true(containsBytes(cmap, "<0014> <D83DDE80>"));
    expect_true(containsBytes(cmap, "endbfchar"));

    let doc = PdfDocument.init(alloc);
    defer doc.deinit();
    doc.setTitle("CJK Type0 Unicode Test") catch { expect_true(false); return; };

    // Add page BEFORE embedding Unicode font to verify registry back-propagation
    const p0 = doc.addPage(PageSize.a4()) catch { expect_true(false); return; };
    const cjk_res = doc.embedUnicodeTrueTypeFont("NotoSansCJK-Subset", ttf, glyph_map[0..]) catch {
        expect_true(false);
        return;
    };
    expect_true(std.mem.eql(u8, cjk_res, "/F5"));

    p0.drawUnicodeText(72.0, 740.0, cjk_res, 16.0, "你好世界") catch { expect_true(false); return; };
    p0.drawUnicodeText(72.0, 700.0, cjk_res, 14.0, "東京한C🚀") catch { expect_true(false); return; };

    const pdf = doc.build(alloc) catch { expect_true(false); return; };
    defer alloc.free(pdf);

    // Verify full Type0 -> CIDFontType2 -> FontDescriptor -> FontFile2 -> ToUnicode CMap chain
    expect_true(PdfInspector.isValidPdf(pdf));
    expect_true(containsBytes(pdf, "/F5 9 0 R"));
    expect_true(containsBytes(pdf, "/Subtype /Type0 /BaseFont /NotoSansCJK-Subset /Encoding /Identity-H /DescendantFonts [10 0 R] /ToUnicode 13 0 R"));
    expect_true(containsBytes(pdf, "/Subtype /CIDFontType2 /BaseFont /NotoSansCJK-Subset"));
    expect_true(containsBytes(pdf, "/CIDToGIDMap /Identity /DW 1000 /W [1 [1000 1000 1000 1000 1000 1000] 10 [950 650] 20 [1000]]"));
    expect_true(containsBytes(pdf, "/FontDescriptor 11 0 R"));
    expect_true(containsBytes(pdf, "/FontBBox [-100 -220 1100 900]"));
    expect_true(containsBytes(pdf, "/Ascent 880 /Descent -120"));
    expect_true(containsBytes(pdf, "/FontFile2 12 0 R"));
    expect_true(containsBytes(pdf, "beginbfchar"));
    expect_true(containsBytes(pdf, "<0001> <4F60>"));
    expect_true(containsBytes(pdf, "<0014> <D83DDE80>"));

    // Verify big-endian 16-bit hex CID encoding in page content stream
    // "你好世界" -> gid 1, 2, 3, 4 -> <0001000200030004>
    expect_true(containsBytes(pdf, "<0001000200030004> Tj"));
    // "東京한C🚀" -> gid 5, 6, 10(000A), 11(000B), 20(0014) -> <00050006000A000B0014>
    expect_true(containsBytes(pdf, "<00050006000A000B0014> Tj"));

    const info = PdfInspector.inspect(pdf) catch { expect_true(false); return; };
    expect_eq(info.page_count, @as(usize, 1));
    expect_true(info.has_xref);
    expect_true(info.has_eof);
    // Objects: 1(Cat)+2(Pages)+3..6(Base14)+7..8(Page0+Stream)+9..13(Type0 5 objs)+14(Info) => size=15
    verifyAllXrefObjects(pdf, 15);
});

test("PDF @page margins, CropBox, content-area clipping & multi-page CSS->PDF pagination", () => {
    const alloc = std.testing.allocator;
    const cfg = PageBoxConfig.a4(40.0, 30.0, 50.0, 35.0);
    expect_true(cfg.isValid());
    // printableWidth = 595.28 - 35 - 30 = 530.28, printableHeight = 841.89 - 40 - 50 = 751.89
    expect_true(@abs(cfg.printableWidth() - 530.28) < 0.01);
    expect_true(@abs(cfg.printableHeight() - 751.89) < 0.01);

    // At scale 0.75, each page holds 751.89 / 0.75 = 1002.52 CSS px. 2500 CSS px -> 3 pages.
    const num_pages = cfg.uniformPageCount(2500.0);
    expect_eq(num_pages, @as(usize, 3));

    let doc = PdfDocument.init(alloc);
    defer doc.deinit();

    let pi: usize = 0;
    while (pi < num_pages) : (pi += 1) {
        const page = doc.addPageWithConfig(cfg) catch { expect_true(false); return; };
        const band_y = cfg.pageBandStartCssY(pi);
        page.beginCssPageBand(cfg, band_y) catch { expect_true(false); return; };
        page.setFillColorRgb(0.1, 0.2, 0.3) catch { expect_true(false); return; };
        page.fillRect(0.0, band_y + 20.0, 200.0, 40.0) catch { expect_true(false); return; };
        page.endCssPageBand() catch { expect_true(false); return; };
    }

    const pdf = doc.build(alloc) catch { expect_true(false); return; };
    defer alloc.free(pdf);

    expect_true(PdfInspector.isValidPdf(pdf));
    expect_true(containsBytes(pdf, "/MediaBox [0 0 595.28 841.89]"));
    expect_true(containsBytes(pdf, "/CropBox [35 50 565.28 801.89]"));
    // Content-area clipping operator + top-down CSS px -> bottom-up PDF pt matrix
    expect_true(containsBytes(pdf, "q\n35 50 530.28 751.89 re W n\n0.75 0 0 -0.75 35 801.89 cm\n"));
    // Page 1 band_start_y * 0.75 = 751.89 -> ty = 801.89 + 751.89 = 1553.78
    expect_true(containsBytes(pdf, "0.75 0 0 -0.75 35 1553.78 cm\n"));
    expect_true(containsBytes(pdf, "Q\n"));

    let entries: [64]PdfXrefEntry = [PdfXrefEntry{}; 64];
    const xref = PdfXrefTable.parse(pdf, entries[0..]) catch { expect_true(false); return; };
    let page_stack: [16]PdfObjRef = [PdfObjRef{}; 16];
    let pages_info: [8]PdfPageInfo = [PdfPageInfo{}; 8];
    const n_pages = collectPdfPages(pdf, xref, page_stack[0..], pages_info[0..]) catch { expect_true(false); return; };
    expect_eq(n_pages, @as(usize, 3));
    verifyAllXrefObjects(pdf, 13);
});

test("PDF external URI & internal /Dest link annotations + CSS coordinate conversion", () => {
    const alloc = std.testing.allocator;
    const cfg = PageBoxConfig{
        page_width: 600.0,
        page_height: 800.0,
        margin_top: 50.0,
        margin_right: 40.0,
        margin_bottom: 50.0,
        margin_left: 40.0,
        scale: 1.0,
        use_crop_box: true,
    };

    let doc = PdfDocument.init(alloc);
    defer doc.deinit();

    const p0 = doc.addPageWithConfig(cfg) catch { expect_true(false); return; };
    const p1 = doc.addPageWithConfig(cfg) catch { expect_true(false); return; };
    p0.drawText(40.0, 730.0, PdfFont.HelveticaBold, 14.0, "TOC Page") catch { expect_true(false); return; };
    p1.drawText(40.0, 700.0, PdfFont.HelveticaBold, 14.0, "Chapter 2 Anchor") catch { expect_true(false); return; };

    // 1. CSS top-down external URI link on page 0:
    //    css=(100, 40, 200, 24) => pdf x1=40+100=140, x2=340, y_top=800-50-40=710, y_bottom=686
    doc.addLinkAnnotationCss(0, 100.0, 40.0, 200.0, 24.0, "https://capsurf.dev/docs") catch {
        expect_true(false);
        return;
    };

    // 2. Explicit PDF-coord internal anchor jump from page 0 -> page 1 (y=720)
    //    Page 0 obj = 7, Content 0 = 8, Page 1 obj = 9
    doc.addInternalLinkAnnotation(0, 40.0, 620.0, 150.0, 20.0, 1, 720.0) catch {
        expect_true(false);
        return;
    };

    // 3. CSS-coord internal anchor jump from page 0 -> page 1 (target_css_y = 100 => pdf_y = 800-50-100 = 650)
    doc.addInternalLinkAnnotationCss(0, 10.0, 200.0, 120.0, 18.0, 1, 100.0) catch {
        expect_true(false);
        return;
    };

    // 4. Boundary check: out-of-range target_page_idx must fail
    let bad_internal = false;
    doc.addInternalLinkAnnotation(0, 0.0, 0.0, 10.0, 10.0, 5, 100.0) catch {
        bad_internal = true;
    };
    expect_true(bad_internal);

    const pdf = doc.build(alloc) catch { expect_true(false); return; };
    defer alloc.free(pdf);

    expect_true(PdfInspector.isValidPdf(pdf));
    // Verify CSS->PDF converted URI link Rect
    expect_true(containsBytes(pdf, "/Subtype /Link /Rect [140 686 340 710] /Border [0 0 0] /A << /S /URI /URI (https://capsurf.dev/docs) >>"));
    // Verify internal /Dest referencing page 1 object (9 0 R)
    expect_true(containsBytes(pdf, "/Subtype /Link /Rect [40 620 190 640] /Border [0 0 0] /Dest [9 0 R /XYZ 0 720 null]"));
    // Verify CSS-coord internal /Dest: x=[50..170], y=[800-50-218..800-50-200]=[532..550], target_y=650
    expect_true(containsBytes(pdf, "/Subtype /Link /Rect [50 532 170 550] /Border [0 0 0] /Dest [9 0 R /XYZ 0 650 null]"));
    expect_true(containsBytes(pdf, "/Annots [11 0 R 12 0 R 13 0 R]"));

    verifyAllXrefObjects(pdf, 14);
});

test("PDF vector Bezier paths + JPEG/RawRGB/SMask Image XObjects & exact xref offsets", () => {
    const alloc = std.testing.allocator;
    let doc = PdfDocument.init(alloc);
    defer doc.deinit();
    doc.setCreator("CapSurf Print Engine") catch { expect_true(false); return; };

    const p0 = doc.addPage(PageSize.a4()) catch { expect_true(false); return; };

    // 1. Vector path API: moveTo, lineTo, curveTo, closePath, fillPath, strokePath, fillRoundedRect
    p0.setFillColorRgb(0.2, 0.45, 0.85) catch { expect_true(false); return; };
    p0.setStrokeColorRgb(0.1, 0.1, 0.1) catch { expect_true(false); return; };
    p0.setLineWidth(1.5) catch { expect_true(false); return; };

    p0.moveTo(50.0, 500.0) catch { expect_true(false); return; };
    p0.lineTo(150.0, 500.0) catch { expect_true(false); return; };
    p0.curveTo(180.0, 500.0, 200.0, 550.0, 150.0, 580.0) catch { expect_true(false); return; };
    p0.closePath() catch { expect_true(false); return; };
    p0.fillPath() catch { expect_true(false); return; };

    p0.moveTo(50.0, 450.0) catch { expect_true(false); return; };
    p0.lineTo(250.0, 450.0) catch { expect_true(false); return; };
    p0.strokePath() catch { expect_true(false); return; };

    p0.fillRoundedRect(60.0, 300.0, 120.0, 60.0, 12.0) catch { expect_true(false); return; };

    // 2. Embed JPEG Image XObject (minimal SOI..EOI stream)
    const fake_jpeg: [8]u8 = [0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x02, 0xFF, 0xD9];
    const im_jpeg = doc.embedJpegImage(fake_jpeg[0..], 16, 12) catch { expect_true(false); return; };
    expect_true(std.mem.eql(u8, im_jpeg, "/Im1"));

    // 3. Embed Raw 24-bit RGB 2x2 image
    const rgb_2x2: [12]u8 = [
        255, 0, 0,   0, 255, 0,
        0, 0, 255,   255, 255, 0,
    ];
    const im_rgb = doc.embedRawRgbImage(rgb_2x2[0..], 2, 2) catch { expect_true(false); return; };
    expect_true(std.mem.eql(u8, im_rgb, "/Im2"));

    // 4. Embed Raw 24-bit RGB 2x2 image WITH 8-bit grayscale SMask alpha channel
    const alpha_2x2: [4]u8 = [255, 192, 128, 64];
    const im_rgba = doc.embedRawRgbImageWithAlpha(rgb_2x2[0..], alpha_2x2[0..], 2, 2) catch {
        expect_true(false);
        return;
    };
    expect_true(std.mem.eql(u8, im_rgba, "/Im3"));

    // Draw all three images onto the page
    p0.drawImage(im_jpeg, 72.0, 600.0, 160.0, 120.0) catch { expect_true(false); return; };
    p0.drawImage(im_rgb, 260.0, 600.0, 64.0, 64.0) catch { expect_true(false); return; };
    p0.drawImage(im_rgba, 350.0, 600.0, 64.0, 64.0) catch { expect_true(false); return; };

    // Boundary checks for invalid JPEG & mismatched RGB buffer
    const not_jpeg: [4]u8 = [0x89, 0x50, 0x4E, 0x47];
    const bad_jpeg_res = doc.embedJpegImage(not_jpeg[0..], 4, 4) catch "";
    expect_eq(bad_jpeg_res.len, @as(usize, 0));

    const bad_rgb_res = doc.embedRawRgbImage(rgb_2x2[0..6], 2, 2) catch "";
    expect_eq(bad_rgb_res.len, @as(usize, 0));

    const pdf = doc.build(alloc) catch { expect_true(false); return; };
    defer alloc.free(pdf);

    expect_true(PdfInspector.isValidPdf(pdf));
    // Verify vector operators
    expect_true(containsBytes(pdf, "0.2 0.45 0.85 rg\n"));
    expect_true(containsBytes(pdf, "0.1 0.1 0.1 RG\n"));
    expect_true(containsBytes(pdf, "1.5 w\n"));
    expect_true(containsBytes(pdf, "50 500 m\n150 500 l\n180 500 200 550 150 580 c\nh\nf\n"));
    expect_true(containsBytes(pdf, "50 450 m\n250 450 l\nS\n"));
    // Verify Image XObject resource table & Do operators
    // Objects: 1..6(base) + 7..8(page0) + 9(/Im1 JPEG) + 10(/Im2 RGB) + 11(/Im3 RGB) + 12(SMask) + 13(Info)
    expect_true(containsBytes(pdf, "/XObject << /Im1 9 0 R /Im2 10 0 R /Im3 11 0 R >>"));
    expect_true(containsBytes(pdf, "160 0 0 120 72 600 cm\n/Im1 Do\nQ\n"));
    expect_true(containsBytes(pdf, "64 0 0 64 260 600 cm\n/Im2 Do\nQ\n"));
    expect_true(containsBytes(pdf, "64 0 0 64 350 600 cm\n/Im3 Do\nQ\n"));
    // Verify JPEG /DCTDecode, Raw RGB, and SMask XObjects
    expect_true(containsBytes(pdf, "9 0 obj\n<< /Type /XObject /Subtype /Image /Width 16 /Height 12 /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length 8 >>"));
    expect_true(containsBytes(pdf, "10 0 obj\n<< /Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceRGB /BitsPerComponent 8 /Length 12 >>"));
    expect_true(containsBytes(pdf, "11 0 obj\n<< /Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceRGB /BitsPerComponent 8 /SMask 12 0 R /Length 12 >>"));
    expect_true(containsBytes(pdf, "12 0 obj\n<< /Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceGray /BitsPerComponent 8 /Length 4 >>"));

    // Exact xref verification for all 13 objects (size = 14)
    verifyAllXrefObjects(pdf, 14);
});
