// Source: crates.io/lopdf@0.48.0 (https://github.com/J-F-Liu/lopdf.git, MIT) | Upstream LOC: 25704 -> CP LOC: 21279 (82.8%)
// Complete pure-CP port of crates.io/lopdf

export {
    PdfErr, ObjectId, StringFormat, ObjectKind, DictEntry, Dictionary, Stream, Object,
} from "./object.cp";

export {
    XrefEntryKind, XrefEntry, XrefType, Xref,
} from "./xref.cp";

export {
    asciiHexEncode, asciiHexDecode, ascii85Encode, ascii85Decode,
    runLengthDecode, runLengthEncode, pngPredictorDecode,
    flateCompress, flateDecompress,
} from "./filters.cp";

export {
    PDF_PASSWORD_PADDING, Rc4, pkcs5Pad, pkcs5Unpad, Permissions,
    padPdfPassword, computeFileEncryptionKey, computeObjectKey,
} from "./encryption.cp";

export {
    Operation, Content, writeInlineObject,
} from "./content.cp";

export {
    isPdfWhitespace, isPdfDelimiter, PdfParser,
} from "./parser.cp";

export {
    SaveOptions, Document, PdfDateTime, ToUnicodeCMap,
} from "./document.cp";

export {
    ObjectStreamHeaderEntry, ObjectStream, readBeVarUint,
    decodeXrefStreamEntries, LinearizationInfo, appendIncrementalUpdate,
} from "./object_stream.cp";

export {
    Bookmark, TocEntry, Toc, buildImageXObject, buildFormXObject,
    compressDocumentStreams, decompressDocumentStreams,
} from "./outlines_toc.cp";

export {
    PageSize, PdfMatrix, GraphicsState, expandInlineImageKey, expandInlineImageValue,
} from "./graphics.cp";

export {
    GlyphEntry, GLYPH_NAMES_PART_A,
} from "./glyphnames_a.cp";

export {
    GLYPH_NAMES_PART_B,
} from "./glyphnames_b.cp";

export {
    GLYPH_NAMES_PART_C,
} from "./glyphnames_c.cp";

export {
    ReverseGlyphEntry, GLYPH_REV_PART_A,
} from "./glyph_reverse_a.cp";

export {
    GLYPH_REV_PART_B, lookupGlyphByCodepoint,
} from "./glyph_reverse_b.cp";

export {
    MAC_ROMAN_ENCODING, MAC_EXPERT_ENCODING, WIN_ANSI_ENCODING,
    STANDARD_ENCODING, EXPERT_ENCODING, SYMBOL_ENCODING, PDF_DOC_ENCODING,
    lookupGlyphName, decodeWithTable, decodeWinAnsi, decodeMacRoman, decodePdfDoc,
} from "./encoding_mappings.cp";

export {
    CodepointByte, MAC_ROMAN_ENCODING_REV, MAC_EXPERT_ENCODING_REV,
    WIN_ANSI_ENCODING_REV, STANDARD_ENCODING_REV, EXPERT_ENCODING_REV,
    SYMBOL_ENCODING_REV, PDF_DOC_ENCODING_REV,
    lookupReverseEncoding, encodeWinAnsiFromUtf8,
} from "./encoding_reverse.cp";

export {
    Standard14Font, HELVETICA_WIDTHS, HELVETICA_BOLD_WIDTHS,
    HELVETICA_OBLIQUE_WIDTHS, HELVETICA_BOLD_OBLIQUE_WIDTHS,
    TIMES_ROMAN_WIDTHS, TIMES_BOLD_WIDTHS, TIMES_ITALIC_WIDTHS,
    standardFontCharWidth, measureTextPoints,
} from "./afm_metrics.cp";

export {
    COURIER_WIDTHS, COURIER_BOLD_WIDTHS, COURIER_OBLIQUE_WIDTHS,
    SYMBOL_WIDTHS, ZAPFDINGBATS_WIDTHS,
} from "./afm_symbol_courier.cp";

export {
    CP1250_TABLE, CP1251_TABLE, CP1252_TABLE, CP1253_TABLE,
    CP1254_TABLE, CP1255_TABLE, CP1256_TABLE, CP1257_TABLE,
    lookupWinCodepage,
} from "./codepages_win.cp";

export {
    CP1258_TABLE, ISO8859_2_TABLE, ISO8859_5_TABLE, ISO8859_7_TABLE,
    ISO8859_9_TABLE, ISO8859_15_TABLE, KOI8_R_TABLE, MAC_CYRILLIC_TABLE,
    lookupIsoCodepage,
} from "./codepages_iso.cp";

export {
    MAC_GREEK_TABLE, MAC_TURKISH_TABLE, lookupMacCodepage,
} from "./codepages_mac.cp";
