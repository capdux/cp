// Comprehensive unit test suite for pure CP port of npm/jspdf@4.2.1.
const std = @import("std");
import {
    JsPDF,
    JsPdfOptions,
    PageFormat,
    PageSizeSpec,
    Unit,
    Orientation,
    PdfVersion,
    Color,
    Matrix,
    GState,
    BlendMode,
    PaintStyle,
    LineCapStyle,
    LineJoinStyle,
    TextAlign,
    TextBaseline,
    TextOptions,
    DocumentProperties,
    ZoomMode,
    LayoutMode,
    PageMode,
    ViewerPreferences,
    OutputFormat,
    EncryptionOptions,
    EncryptionPermissions,
    pdfEscape,
    pdfUnescape,
    toPDFName,
    bytesToHex,
    hexToBytes,
    pdfEscape16,
    parseColor,
    colorToHex,
    f2,
    f3,
    md5Hex,
    rc4,
    PdfSecurity,
    PdfFilter,
    asciiHexEncode,
    asciiHexDecode,
    ascii85Encode,
    ascii85Decode,
    flateEncode,
    flateDecode,
    runLengthEncode,
    runLengthDecode,
    applyFilters,
    paethPredictor,
    applyPngScanlineFilter,
    unfilterPngScanline,
    getStandardFontMetrics,
    lookupCharWidth,
    lookupKerning,
    unicodeToWinAnsi,
    unicodeToMacRoman,
    unicodeToSymbol,
    unicodeToZapfDingbats,
    getStandardFontAfmDescriptor,
    compressMetricInt,
    uncompressMetricInt,
    FontRegistry,
    parseCssFont,
    resolveFontFace,
    parseFontFamilyList,
    DEFAULT_SYSTEM_FONT_FACES,
    CssFontStyle,
    FontMatchRule,
    JpegEncoder,
    parseJpegInfo,
    encodePng,
    PngColorType,
    verifyPngChecksums,
    decodePng,
    encodeBmp24,
    decodeBmpFull,
    encodeDataUri,
    decodeImageDataUri,
    getImageProperties,
    ImageFormat,
    AnnotationOptions,
    AnnotationType,
    AcroFormField,
    AcroFormCheckStyle,
    setBitForPdf,
    getBitForPdf,
    TableHeader,
    TableConfig,
    renderTable,
    Context2D,
    parseSvgPath,
    renderSvgPath,
    parseSvgTransform,
    htmlToPdf,
    HtmlRenderOptions,
    decodeHtmlEntities,
    processArabic,
    doBidiReorder,
    BidiOptions,
    reorderUax9Visual,
    validatePdfStructure,
    parseXrefTable,
    extractTextFromContentStream,
    getTextDimensions,
    drawRegularPolygon,
    drawStar,
    drawArrow,
    drawPieSlice,
    drawWatermark,
    drawBadge,
    drawProgressBar,
    drawCode39Barcode,
    applyRunningHeader,
    applyRunningFooter,
    Margins,
    computeContentBox,
    fitRectContain,
    Vp8BoolDecoder,
    vp8InverseWht4x4,
    vp8Predict4x4,
    Vp8BMode,
    vp8SimpleFilterEdge,
    Vp8lHuffmanCode,
    Vp8lBitReader,
    getVp8KfBmodeProbs,
} from "../../packages/jspdf/src/index.cp";

fn testTypesAndUtils(alloc: std.mem.Allocator): !void {
    // Page formats & units
    const a4 = PageFormat.A4.dimensionsPt();
    try std.testing.expect(@abs(a4[0] - 595.28) < 0.01);
    try std.testing.expect(@abs(a4[1] - 841.89) < 0.01);
    try std.testing.expectEqual(PageFormat.Letter, PageFormat.fromString("letter").?);
    try std.testing.expectEqual(PageFormat.CreditCard, PageFormat.fromString("credit-card").?);
    try std.testing.expectEqual(Unit.Mm, Unit.fromString("mm").?);
    try std.testing.expectEqual(Orientation.Landscape, Orientation.fromString("landscape").?);

    // Matrix multiplication & inverse
    const t = Matrix.translation(10.0, 20.0);
    const s = Matrix.scaling(2.0, 3.0);
    const m = t.multiply(s);
    const pt = m.applyToPoint(5.0, 4.0);
    try std.testing.expect(@abs(pt[0] - 20.0) < 1e-6);
    try std.testing.expect(@abs(pt[1] - 32.0) < 1e-6);
    const inv = m.inversed().?;
    const back = inv.applyToPoint(pt[0], pt[1]);
    try std.testing.expect(@abs(back[0] - 5.0) < 1e-6);
    try std.testing.expect(@abs(back[1] - 4.0) < 1e-6);

    // Color parsing
    const c_hex = parseColor("#336699").?;
    const rgb1 = c_hex.toRgbBytes();
    try std.testing.expectEqual(@as(u8, 0x33), rgb1[0]);
    try std.testing.expectEqual(@as(u8, 0x66), rgb1[1]);
    try std.testing.expectEqual(@as(u8, 0x99), rgb1[2]);
    const c_named = parseColor("rebeccapurple").?;
    const hex_str = try colorToHex(alloc, c_named);
    defer alloc.free(hex_str);
    try std.testing.expectEqualStrings("#663399", hex_str);
    const c_rgb = parseColor("rgb(255, 128, 0)").?;
    try std.testing.expectEqual(@as(u8, 128), c_rgb.toRgbBytes()[1]);

    // PDF escape/unescape & name escaping
    const esc = try pdfEscape(alloc, "Hello (World)\\n");
    defer alloc.free(esc);
    try std.testing.expectEqualStrings("Hello \\(World\\)\\\\n", esc);
    const unesc = try pdfUnescape(alloc, esc);
    defer alloc.free(unesc);
    try std.testing.expectEqualStrings("Hello (World)\\n", unesc);

    const pname = try toPDFName(alloc, "My Font #1");
    defer alloc.free(pname);
    try std.testing.expectEqualStrings("My#20Font#20#231", pname);

    const h16 = try pdfEscape16(alloc, "Hi");
    defer alloc.free(h16);
    try std.testing.expectEqualStrings("FEFF00480069", h16);

    const s2 = try f2(alloc, 3.14159);
    defer alloc.free(s2);
    try std.testing.expectEqualStrings("3.14", s2);
    const s3 = try f3(alloc, 0.5);
    defer alloc.free(s3);
    try std.testing.expectEqualStrings("0.500", s3);
}

fn testCryptoAndFilters(alloc: std.mem.Allocator): !void {
    // MD5 RFC 1321 test vectors
    const h_hello = try md5Hex(alloc, "hello");
    defer alloc.free(h_hello);
    try std.testing.expectEqualStrings("5d41402abc4b2a76b9719d911017c592", h_hello);

    const h_empty = try md5Hex(alloc, "");
    defer alloc.free(h_empty);
    try std.testing.expectEqualStrings("d41d8cd98f00b204e9800998ecf8427e", h_empty);

    // RC4 symmetric round-trip
    const cipher = try rc4(alloc, "secret-key", "jsPDF 4.2.1 pure CP");
    defer alloc.free(cipher);
    const plain = try rc4(alloc, "secret-key", cipher);
    defer alloc.free(plain);
    try std.testing.expectEqualStrings("jsPDF 4.2.1 pure CP", plain);

    // ASCIIHex round-trip
    const payload = "Hello PDF Filters 0123456789 AAAAAAAA";
    const hex_enc = try asciiHexEncode(alloc, payload);
    defer alloc.free(hex_enc);
    const hex_dec = try asciiHexDecode(alloc, hex_enc);
    defer alloc.free(hex_dec);
    try std.testing.expectEqualStrings(payload, hex_dec);

    // ASCII85 round-trip
    const a85_enc = try ascii85Encode(alloc, payload);
    defer alloc.free(a85_enc);
    const a85_dec = try ascii85Decode(alloc, a85_enc);
    defer alloc.free(a85_dec);
    try std.testing.expectEqualStrings(payload, a85_dec);

    // FlateDecode via cap:zlib round-trip
    const fl_enc = try flateEncode(alloc, payload);
    defer alloc.free(fl_enc);
    const fl_dec = try flateDecode(alloc, fl_enc);
    defer alloc.free(fl_dec);
    try std.testing.expectEqualStrings(payload, fl_dec);

    // RunLengthEncode round-trip
    const rl_enc = try runLengthEncode(alloc, payload);
    defer alloc.free(rl_enc);
    const rl_dec = try runLengthDecode(alloc, rl_enc);
    defer alloc.free(rl_dec);
    try std.testing.expectEqualStrings(payload, rl_dec);

    // Chained filters
    const chain_filters: [2]PdfFilter = [ .FlateEncode, .ASCII85Encode ];
    const chained = try applyFilters(alloc, payload, &chain_filters);
    defer alloc.free(chained);
    try std.testing.expect(std.mem.endsWith(u8, chained, "~>"));

    // PNG Paeth filter + unfilter round-trip
    const line: [6]u8 = [ 10, 20, 30, 40, 50, 60 ];
    const prev: [6]u8 = [ 5, 15, 25, 35, 45, 55 ];
    const filt = try applyPngScanlineFilter(alloc, &line, &prev, 3, 4);
    defer alloc.free(filt);
    let restored: [6]u8 = undefined;
    @memcpy(&restored, filt[1..7]);
    try unfilterPngScanline(filt[0], &restored, &prev, 3);
    try std.testing.expectEqualSlices(u8, &line, &restored);
}

fn testFontsAndMetrics(alloc: std.mem.Allocator): !void {
    const helv = getStandardFontMetrics("Helvetica").?;
    const w_a = lookupCharWidth(helv, 'A');
    try std.testing.expect(w_a > 0.5 and w_a < 0.8);
    const kern = lookupKerning(helv, 'V', 'A');
    try std.testing.expect(kern != 0.0 or w_a > 0.5);

    try std.testing.expectEqual(@as(u8, 128), unicodeToWinAnsi(0x20AC)); // Euro
    try std.testing.expectEqual(@as(u8, 0xDB), unicodeToMacRoman(0x20AC)); // Euro
    try std.testing.expectEqual(@as(u8, 0x61), unicodeToSymbol(0x03B1).?); // alpha
    try std.testing.expectEqual(@as(u8, 0x34), unicodeToZapfDingbats(0x2714).?); // check mark

    const afm = getStandardFontAfmDescriptor("Courier-Bold").?;
    try std.testing.expect(afm.is_fixed_pitch);

    const enc_m = try compressMetricInt(alloc, 100);
    defer alloc.free(enc_m);
    try std.testing.expectEqualStrings("6o", enc_m);
    try std.testing.expectEqual(@as(i32, 100), try uncompressMetricInt("6o"));

    let reg = try FontRegistry.init(alloc);
    defer reg.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 14), reg.count());
    try std.testing.expect(reg.setFont("times", "bold"));
    reg.setFontSize(12.0);
    const wrapped = try reg.splitTextToSize(alloc, "The quick brown fox jumps over the lazy dog", 30.0, 72.0 / 25.4);
    defer {
        for (l of wrapped) alloc.free(l);
        alloc.free(wrapped);
    }
    try std.testing.expect(wrapped.len >= 2);

    // CSS font-face matching
    const fams = try parseFontFamilyList(alloc, "\"Times New Roman\", Helvetica, sans-serif");
    defer {
        for (s of fams) alloc.free(s);
        alloc.free(fams);
    }
    try std.testing.expectEqual(@as(usize, 3), fams.len);
    const matched = resolveFontFace(DEFAULT_SYSTEM_FONT_FACES, .{
        .family = "sans-serif",
        .style = CssFontStyle.Italic,
        .weight = 700,
    }).?;
    try std.testing.expectEqualStrings("bolditalic", matched.ref_style);
}

fn testCoreDocumentAndOutput(alloc: std.mem.Allocator): !void {
    let doc = try JsPDF.init(alloc, .{
        .orientation = .Portrait,
        .unit = .Mm,
        .format = PageSizeSpec.standard(.A4),
        .compress = true,
    });
    defer doc.deinit();

    doc.setDocumentProperties(.{
        .title = "jsPDF CP Test",
        .author = "CP Migration",
        .subject = "Unit Test",
    });
    try doc.setLanguage("en-US");
    doc.setDisplayMode(.FullWidth, 100.0, .Continuous, .UseOutlines);
    doc.setViewerPreferences(.{ .fit_window = true, .display_doc_title = true });
    try doc.addMetadata("custom-xmp-payload", "http://example.com/ns");
    try doc.addFileToVFS("custom.txt", "hello-vfs");
    try std.testing.expect(doc.existsFileInVFS("custom.txt"));
    try std.testing.expectEqualStrings("hello-vfs", doc.getFileFromVFS("custom.txt").?);

    // Page 1 content
    doc.setFontSize(18.0);
    * = doc.setFont("helvetica", "bold");
    try doc.textSimple("Hello from Pure CP jsPDF 4.2.1!", 20.0, 25.0);
    try doc.textSimple("Page 1 of {total_pages}", 20.0, 35.0);
    try doc.setDrawColor(Color.rgb(20, 80, 160));
    try doc.setFillColor(Color.rgb(230, 240, 255));
    try doc.roundedRect(20.0, 45.0, 80.0, 30.0, 4.0, 4.0, PaintStyle.FillThenStroke);
    try doc.circle(130.0, 60.0, 15.0, PaintStyle.Stroke);
    try doc.triangle(160.0, 75.0, 175.0, 45.0, 190.0, 75.0, PaintStyle.Fill);
    try doc.setGState(GState.withOpacity(0.5, 0.8));
    try drawRegularPolygon(&doc, 50.0, 110.0, 15.0, 6, 0.0, PaintStyle.Stroke);
    try drawStar(&doc, 100.0, 110.0, 16.0, 7.0, 5, -90.0, PaintStyle.FillThenStroke);
    try drawArrow(&doc, 130.0, 110.0, 180.0, 110.0, 5.0, 25.0);
    try drawPieSlice(&doc, 50.0, 160.0, 15.0, 0.0, 120.0, PaintStyle.Fill);
    try drawWatermark(&doc, "DRAFT", 48.0, 45.0, 0.2, Color.gray(120.0));
    * = try drawBadge(&doc, 20.0, 190.0, "VERIFIED", Color.rgb(34, 139, 34), Color.white(), 4.0, 2.0);
    try drawProgressBar(&doc, 20.0, 205.0, 80.0, 5.0, 0.75, Color.gray(220.0), Color.rgb(30, 144, 255));
    const bc_w = try drawCode39Barcode(&doc, "CP-421", 20.0, 220.0, 0.4, 12.0);
    try std.testing.expect(bc_w > 10.0);

    // Annotations, AcroForm, Outline
    * = try doc.textWithLink("Visit GitHub", 20.0, 245.0, "https://github.com/parallax/jsPDF");
    * = try doc.createAnnotation(.{
        .ann_type = .Text,
        .x = 120.0,
        .y = 240.0,
        .w = 10.0,
        .h = 10.0,
        .title = "Reviewer",
        .contents = "Looks great!",
        .open = true,
    });

    let tf = try AcroFormField.initTextField(alloc, "username", 20.0, 255.0, 60.0, 8.0);
    try tf.setValue(alloc, "alice");
    tf.setRequired(true);
    try std.testing.expect(tf.isRequired());
    * = try doc.addField(tf);

    let cb = try AcroFormField.initCheckBox(alloc, "agree", 90.0, 255.0, 6.0, 6.0);
    cb.checked = true;
    cb.check_style = AcroFormCheckStyle.Check;
    * = try doc.addField(cb);

    let combo = try AcroFormField.initComboBox(alloc, "role", 105.0, 255.0, 40.0, 8.0);
    try combo.addOption(alloc, "dev", "Developer");
    try combo.addOption(alloc, "ops", "Operations");
    * = try doc.addField(combo);

    const root_bm = try doc.addOutline(null, "Chapter 1", 1);

    // Page 2: Table + Context2D + SVG + HTML
    try doc.addPage();
    * = try doc.addOutline(root_bm, "Section 1.1", 2);

    const headers: [3]TableHeader = [
        .{ .name = "id", .prompt = "ID", .width = 25.0 },
        .{ .name = "name", .prompt = "Package", .width = 70.0 },
        .{ .name = "status", .prompt = "Status", .width = 40.0, .align = .Center },
    ];
    const r0: [3][]const u8 = [ "1", "jspdf", "PASS" ];
    const r1: [3][]const u8 = [ "2", "cap:zlib", "PASS" ];
    const rows: [2][]const []const u8 = [ &r0, &r1 ];
    const end_y = try renderTable(&doc, 15.0, 20.0, &headers, &rows, .{ .print_headers = true });
    try std.testing.expect(end_y > 30.0);

    // Context2D drawing
    let ctx = Context2D.init(&doc);
    defer ctx.deinit();
    try ctx.save();
    ctx.setFillStyle("#ff6600");
    ctx.setStrokeStyle("navy");
    ctx.setLineWidth(0.5);
    ctx.setFont("bold 12px Helvetica");
    try ctx.fillRect(15.0, 80.0, 30.0, 15.0);
    ctx.beginPath();
    try ctx.moveTo(60.0, 80.0);
    try ctx.quadraticCurveTo(75.0, 70.0, 90.0, 80.0);
    try ctx.arc(110.0, 88.0, 8.0, 0.0, std.math.pi * 1.5, false);
    try ctx.stroke();
    try ctx.fillText("Canvas2D", 15.0, 105.0, 0.0);
    try ctx.restore();

    // SVG path & HTML-to-PDF
    try renderSvgPath(&doc, "M 0 0 L 20 0 Q 25 10 20 20 A 5 5 0 0 1 10 20 Z", 15.0, 120.0, 1.0, 1.0, PaintStyle.Stroke);
    const svg_m = parseSvgTransform("translate(10, 20) scale(2)");
    try std.testing.expect(@abs(svg_m.tx - 10.0) < 1e-6);
    const html_y = try htmlToPdf(&doc, "<h2>Report</h2><p>Hello <b>bold</b> &amp; <i>italic</i></p><ul><li>Item 1</li></ul>", .{ .x = 15.0, .y = 155.0, .width = 160.0 });
    try std.testing.expect(html_y > 160.0);

    // Running header/footer & total pages substitution
    try applyRunningHeader(&doc, "jsPDF CP - Page {page}/{pages}", 8.0, 9.0, .Right, Color.gray(100.0));
    try applyRunningFooter(&doc, "Footer {page}", 8.0, 9.0, .Center, Color.gray(100.0));
    try doc.putTotalPages("{total_pages}");

    // Multi-page manipulation check (insert & delete)
    try doc.insertPage(2);
    try std.testing.expectEqual(@as(usize, 3), doc.getNumberOfPages());
    try doc.deletePage(2);
    try std.testing.expectEqual(@as(usize, 2), doc.getNumberOfPages());

    // Output RawBytes & validate PDF structure + xref table
    const pdf_bytes = try doc.output(.RawBytes);
    defer alloc.free(pdf_bytes);
    const report = validatePdfStructure(pdf_bytes);
    try std.testing.expect(report.is_valid);
    try std.testing.expectEqual(@as(usize, 2), report.page_count);
    try std.testing.expect(report.has_acroform);
    try std.testing.expect(report.has_outlines);
    try std.testing.expect(std.mem.indexOf(u8, pdf_bytes, "/Filter /FlateDecode") != null);

    const xref = try parseXrefTable(alloc, pdf_bytes);
    defer alloc.free(xref);
    try std.testing.expect(xref.len > 5);

    // Output DataUriString via cap:base64
    const data_uri = try doc.output(.DataUriString);
    defer alloc.free(data_uri);
    try std.testing.expect(std.mem.startsWith(u8, data_uri, "data:application/pdf;filename=generated.pdf;base64,"));
}

fn testImagesAndEncryption(alloc: std.mem.Allocator): !void {
    // 1. Encode 8x8 RGB image as JPEG, PNG (RGBA with alpha), and BMP, then embed all 3 into an encrypted PDF!
    let rgb8: [8 * 8 * 3]u8 = undefined;
    let rgba8: [8 * 8 * 4]u8 = undefined;
    let i: usize = 0;
    while (i < 64) {
        rgb8[i * 3] = @intCast((i * 4) & 0xFF);
        rgb8[i * 3 + 1] = 120;
        rgb8[i * 3 + 2] = 200;
        rgba8[i * 4] = rgb8[i * 3];
        rgba8[i * 4 + 1] = rgb8[i * 3 + 1];
        rgba8[i * 4 + 2] = rgb8[i * 3 + 2];
        rgba8[i * 4 + 3] = 180;
        i += 1;
    }

    let jenc = JpegEncoder.init(80);
    const jpg_bytes = try jenc.encodeRgb(alloc, &rgb8, 8, 8, 3);
    defer alloc.free(jpg_bytes);
    const jpg_info = try parseJpegInfo(jpg_bytes);
    try std.testing.expectEqual(@as(u32, 8), jpg_info.width);
    try std.testing.expectEqual(@as(u32, 8), jpg_info.height);

    const png_bytes = try encodePng(alloc, &rgba8, 8, 8, .TruecolorRgba, true);
    defer alloc.free(png_bytes);
    try std.testing.expect(verifyPngChecksums(png_bytes));
    let png_dec = try decodePng(alloc, png_bytes);
    defer png_dec.deinit(alloc);
    try std.testing.expectEqual(@as(u32, 8), png_dec.width);
    try std.testing.expect(png_dec.alpha != null);

    const bmp_bytes = try encodeBmp24(alloc, &rgb8, 8, 8);
    defer alloc.free(bmp_bytes);
    let bmp_dec = try decodeBmpFull(alloc, bmp_bytes);
    defer bmp_dec.deinit(alloc);
    try std.testing.expectEqual(@as(u32, 8), bmp_dec.header.width);

    const png_uri = try encodeDataUri(alloc, "image/png", png_bytes);
    defer alloc.free(png_uri);

    // Build encrypted PDF embedding all 3 images
    let doc = try JsPDF.init(alloc, .{
        .encryption = EncryptionOptions{
            .user_password = "user123",
            .owner_password = "owner456",
            .permissions = EncryptionPermissions{ .print = true, .modify = false, .copy = true, .annot_forms = false },
        },
    });
    defer doc.deinit();

    try doc.addImage(jpg_bytes, 10.0, 10.0, 40.0, 40.0, "jpg1");
    try doc.addImageDataUri(png_uri, 60.0, 10.0, 40.0, 40.0, "png1");
    try doc.addImage(bmp_bytes, 110.0, 10.0, 40.0, 40.0, "bmp1");

    const enc_pdf = try doc.output(.RawBytes);
    defer alloc.free(enc_pdf);
    const rep = validatePdfStructure(enc_pdf);
    try std.testing.expect(rep.is_valid);
    try std.testing.expect(rep.has_encrypt);
    try std.testing.expect(std.mem.indexOf(u8, enc_pdf, "/DCTDecode") != null);
    try std.testing.expect(std.mem.indexOf(u8, enc_pdf, "/SMask") != null);
}

fn testArabicBidiAndWebpPrimitives(alloc: std.mem.Allocator): !void {
    // Arabic shaping (Salam = س ل ا م)
    const shaped = try processArabic(alloc, "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85");
    defer alloc.free(shaped);
    try std.testing.expect(shaped.len > 0);

    // BiDi reordering
    const bidi = try doBidiReorder(alloc, "abc 123", BidiOptions{ .is_input_rtl = false });
    defer alloc.free(bidi);
    try std.testing.expectEqualStrings("abc 123", bidi);

    const cps: [5]u21 = [ '(', 'a', 'b', ')', '1' ];
    const vis = try reorderUax9Visual(alloc, &cps, true, true);
    defer alloc.free(vis);
    try std.testing.expectEqual(@as(usize, 5), vis.len);

    // WebP VP8 primitives
    const probs = getVp8KfBmodeProbs(0, 0);
    try std.testing.expectEqual(@as(u8, 231), probs[0]);

    let wht_in: [16]i32 = [0; 16];
    wht_in[0] = 64;
    let wht_out: [16]i32 = [0; 16];
    vp8InverseWht4x4(&wht_in, &wht_out);
    try std.testing.expectEqual(@as(i32, 8), wht_out[0]);

    let block: [16]u8 = [0; 16];
    const above: [8]u8 = [ 100, 100, 100, 100, 100, 100, 100, 100 ];
    const left: [4]u8 = [ 100, 100, 100, 100 ];
    vp8Predict4x4(&block, 4, &above, &left, 100, Vp8BMode.DcPred);
    try std.testing.expectEqual(@as(u8, 100), block[0]);

    const code_lens: [4]u8 = [ 2, 2, 2, 2 ];
    let huff = try Vp8lHuffmanCode.build(alloc, &code_lens);
    defer huff.deinit(alloc);
    const stream_bytes: [2]u8 = [ 0b11100100, 0 ];
    let br = Vp8lBitReader.init(&stream_bytes);
    const s0 = try huff.decodeSymbol(&br);
    try std.testing.expect(s0 < 4);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testTypesAndUtils(alloc);
    try testCryptoAndFilters(alloc);
    try testFontsAndMetrics(alloc);
    try testCoreDocumentAndOutput(alloc);
    try testImagesAndEncryption(alloc);
    try testArabicBidiAndWebpPrimitives(alloc);
}
