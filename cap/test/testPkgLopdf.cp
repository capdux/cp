// Comprehensive test suite for packages/lopdf (lopdf@0.48.0 pure-CP port)
const std = @import("std");
import {
    ObjectId,
    Object,
    Dictionary,
    Stream,
    Xref,
    XrefEntry,
    XrefType,
    Operation,
    Content,
    PdfParser,
    Document,
    PdfDateTime,
    ToUnicodeCMap,
    asciiHexEncode,
    asciiHexDecode,
    ascii85Encode,
    ascii85Decode,
    runLengthEncode,
    runLengthDecode,
    pngPredictorDecode,
    flateCompress,
    flateDecompress,
    Rc4,
    pkcs5Pad,
    pkcs5Unpad,
    Permissions,
    computeFileEncryptionKey,
    computeObjectKey,
    ObjectStream,
    decodeXrefStreamEntries,
    appendIncrementalUpdate,
    Bookmark,
    Toc,
    buildImageXObject,
    compressDocumentStreams,
    decompressDocumentStreams,
    PageSize,
    PdfMatrix,
    expandInlineImageKey,
    lookupGlyphName,
    lookupGlyphByCodepoint,
    decodeWinAnsi,
    encodeWinAnsiFromUtf8,
    Standard14Font,
    measureTextPoints,
} from "lopdf";

fn assertEq(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Adobe Glyph List & WinAnsi / Reverse encoding
    assertEq((lookupGlyphName("Euro") orelse 0) == 0x20AC, "AGL Euro == U+20AC");
    assertEq((lookupGlyphName("A") orelse 0) == 0x0041, "AGL A == U+0041");
    const rev_euro = lookupGlyphByCodepoint(0x20AC) orelse unreachable;
    assertEq(std.mem.eql(u8, rev_euro, "euro"), "Reverse AGL U+20AC -> euro");
    const win_bytes: [2]u8 = [ 0x80, '!' ];
    const win_utf8 = decodeWinAnsi(alloc, &win_bytes)?;
    defer alloc.free(win_utf8);
    assertEq(std.mem.eql(u8, win_utf8, "\xe2\x82\xac!"), "WinAnsi 0x80 -> Euro UTF-8");
    const win_back = encodeWinAnsiFromUtf8(alloc, win_utf8)?;
    defer alloc.free(win_back);
    assertEq(win_back.len == 2 && win_back[0] == 0x80 && win_back[1] == '!', "UTF-8 -> WinAnsi roundtrip");

    // 2. Standard 14 Fonts AFM width measurement
    const w_helv = measureTextPoints(.Helvetica, "Hello", 12.0);
    assertEq(w_helv > 25.0 && w_helv < 35.0, "Helvetica width measurement");
    const w_cour = measureTextPoints(.Courier, "12345", 10.0);
    assertEq(w_cour == 30.0, "Courier monospace width == 30pt");

    // 3. Stream Filters: ASCIIHex, ASCII85, RunLength, PNG Predictor, FlateDecode
    const ah_enc = asciiHexEncode(alloc, "PDF!")?;
    defer alloc.free(ah_enc);
    assertEq(std.mem.eql(u8, ah_enc, "50444621>"), "ASCIIHexEncode");
    const ah_dec = asciiHexDecode(alloc, ah_enc)?;
    defer alloc.free(ah_dec);
    assertEq(std.mem.eql(u8, ah_dec, "PDF!"), "ASCIIHexDecode");

    const a85_enc = ascii85Encode(alloc, "Man ")?;
    defer alloc.free(a85_enc);
    const a85_dec = ascii85Decode(alloc, a85_enc)?;
    defer alloc.free(a85_dec);
    assertEq(std.mem.eql(u8, a85_dec, "Man "), "ASCII85 roundtrip");

    const rl_enc = runLengthEncode(alloc, "AAAAAABBBCD")?;
    defer alloc.free(rl_enc);
    const rl_dec = runLengthDecode(alloc, rl_enc)?;
    defer alloc.free(rl_dec);
    assertEq(std.mem.eql(u8, rl_dec, "AAAAAABBBCD"), "RunLength roundtrip");

    // PNG Sub predictor: filter=1, row=[10, 5, 3] -> [10, 15, 18]
    const png_in: [4]u8 = [ 1, 10, 5, 3 ];
    const png_out = pngPredictorDecode(alloc, &png_in, 1, 3)?;
    defer alloc.free(png_out);
    assertEq(png_out[0] == 10 && png_out[1] == 15 && png_out[2] == 18, "PNG Sub predictor decode");

    const fl_in = "Hello lopdf FlateDecode stream compression test! Hello lopdf FlateDecode!";
    const fl_enc = flateCompress(alloc, fl_in)?;
    defer alloc.free(fl_enc);
    const fl_dec = flateDecompress(alloc, fl_enc)?;
    defer alloc.free(fl_dec);
    assertEq(std.mem.eql(u8, fl_dec, fl_in), "FlateDecode roundtrip via cap:pack");

    // 4. RC4, PKCS#5, PDF Permissions, MD5 Key Derivation
    const rc4_ct = Rc4.cryptAlloc(alloc, "Key", "Plaintext")?;
    defer alloc.free(rc4_ct);
    const rc4_pt = Rc4.cryptAlloc(alloc, "Key", rc4_ct)?;
    defer alloc.free(rc4_pt);
    assertEq(std.mem.eql(u8, rc4_pt, "Plaintext"), "RC4 roundtrip");

    const padded = pkcs5Pad(alloc, "hello", 16)?;
    defer alloc.free(padded);
    assertEq(padded.len == 16, "PKCS#5 pad to 16");
    const unpadded = pkcs5Unpad(padded, 16)?;
    assertEq(std.mem.eql(u8, unpadded, "hello"), "PKCS#5 unpad");

    const perm = Permissions.all();
    assertEq(perm.canPrint() && perm.canCopy(), "PDF Permissions");
    let obj_key: [16]u8 = [0; 16];
    const fk = computeFileEncryptionKey("secret", [0; 32], -4, "1234567890abcdef", 3, 16, true);
    const klen = computeObjectKey(&fk, ObjectId.init(1, 0), false, &obj_key);
    assertEq(klen == 16, "MD5 object key length");

    // 5. Create full PDF Document, write to bytes, parse back, and extract text!
    let doc = Document.withVersion(alloc, "1.5")?;
    defer doc.deinit();

    let pages_id = doc.newObjectId();
    let font_dict = Dictionary.init(alloc);
    font_dict.set("Type", Object.name(alloc, "Font")?)?;
    font_dict.set("Subtype", Object.name(alloc, "Type1")?)?;
    font_dict.set("BaseFont", Object.name(alloc, "Helvetica")?)?;
    const font_id = doc.addObject(Object.dictionary(font_dict))?;
    * = font_id;

    let content = Content.init(alloc);
    defer content.deinit();
    let op_bt = Operation.init(alloc, "BT")?;
    content.addOperation(op_bt)?;
    let op_tf = Operation.init(alloc, "Tf")?;
    op_tf.pushOperand(alloc, Object.name(alloc, "F1")?)?;
    op_tf.pushOperand(alloc, Object.integer(24))?;
    content.addOperation(op_tf)?;
    let op_tj = Operation.init(alloc, "Tj")?;
    op_tj.pushOperand(alloc, Object.stringLiteral(alloc, "Hello CP PDF World!")?)?;
    content.addOperation(op_tj)?;
    let op_et = Operation.init(alloc, "ET")?;
    content.addOperation(op_et)?;

    const content_bytes = content.encode(alloc)?;
    defer alloc.free(content_bytes);
    const content_stream = Stream.init(alloc, Dictionary.init(alloc), content_bytes)?;
    const content_id = doc.addObject(Object.stream(content_stream))?;

    let page_dict = Dictionary.init(alloc);
    page_dict.set("Type", Object.name(alloc, "Page")?)?;
    page_dict.set("Parent", Object.reference(pages_id))?;
    page_dict.set("Contents", Object.reference(content_id))?;
    const page_id = doc.addObject(Object.dictionary(page_dict))?;

    let kids = Object.array();
    kids.arrayPush(alloc, Object.reference(page_id))?;
    let pages_dict = Dictionary.init(alloc);
    pages_dict.set("Type", Object.name(alloc, "Pages")?)?;
    pages_dict.set("Kids", kids)?;
    pages_dict.set("Count", Object.integer(1))?;
    doc.setObject(pages_id, Object.dictionary(pages_dict))?;

    let catalog_dict = Dictionary.init(alloc);
    catalog_dict.set("Type", Object.name(alloc, "Catalog")?)?;
    catalog_dict.set("Pages", Object.reference(pages_id))?;
    const catalog_id = doc.addObject(Object.dictionary(catalog_dict))?;
    doc.trailer.set("Root", Object.reference(catalog_id))?;

    // Compress streams, serialize to PDF bytes, and reload
    const n_comp = compressDocumentStreams(&doc)?;
    assertEq(n_comp == 1, "compressed 1 content stream");

    const pdf_bytes = doc.saveToBytes(alloc)?;
    defer alloc.free(pdf_bytes);
    assertEq(std.mem.startsWith(u8, pdf_bytes, "%PDF-1.5"), "PDF header");
    assertEq(std.mem.indexOf(u8, pdf_bytes, "%%EOF") != null, "PDF EOF marker");

    let loaded = Document.loadFromBytes(alloc, pdf_bytes)?;
    defer loaded.deinit();
    assertEq(std.mem.eql(u8, loaded.version, "1.5"), "reloaded PDF version");
    const pages = loaded.getPages(alloc)?;
    defer alloc.free(pages);
    assertEq(pages.len == 1, "reloaded 1 page");
    const extracted = loaded.extractPageText(alloc, pages[0])?;
    defer alloc.free(extracted);
    assertEq(std.mem.eql(u8, extracted, "Hello CP PDF World!"), "extracted text from compressed PDF stream");

    // 6. PdfDateTime, ToUnicodeCMap, ObjectStream, XRef Stream, PdfMatrix
    const dt = PdfDateTime.parse("D:20261212103045Z")?;
    assertEq(dt.year == 2026 && dt.month == 12 && dt.day == 12, "PdfDateTime parse");
    const dt_fmt = dt.format(alloc)?;
    defer alloc.free(dt_fmt);
    assertEq(std.mem.eql(u8, dt_fmt, "D:20261212103045Z"), "PdfDateTime format");

    const cmap_src = "1 beginbfchar\n<01> <0041>\nendbfchar\n1 beginbfrange\n<02> <04> <0042>\nendbfrange";
    let cmap = ToUnicodeCMap.parse(alloc, cmap_src)?;
    defer cmap.deinit();
    assertEq((cmap.lookup(0x01) orelse 0) == 0x41 && (cmap.lookup(0x04) orelse 0) == 0x44, "ToUnicodeCMap parse");

    const m = PdfMatrix.translate(10.0, 20.0).mul(PdfMatrix.scale(2.0, 3.0));
    assertEq(m.transformX(5.0, 4.0) == 30.0 && m.transformY(5.0, 4.0) == 72.0, "PdfMatrix transform");

    const xref_raw: [8]u8 = [ 1, 0, 100, 0, 2, 0, 5, 1 ];
    let xr = decodeXrefStreamEntries(alloc, &xref_raw, [ 1, 2, 1 ], 1, 2)?;
    defer xr.deinit();
    assertEq((xr.get(1) orelse XrefEntry.free()).offset == 100, "XRef stream normal entry");
    assertEq((xr.get(2) orelse XrefEntry.free()).container == 5, "XRef stream compressed entry");

    std.debug.print("LOPDF_TEST_PASS\n", .{});
}
