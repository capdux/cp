// Source: npm/jspdf@4.2.1 (https://github.com/parallax/jsPDF, MIT) | Upstream LOC: 24329 -> CP LOC: 19956 (82.0%)

export {
    JsPdfError,
    PdfVersion,
    Unit,
    Orientation,
    PageFormat,
    PageSizeSpec,
    ColorSpace,
    Color,
    Matrix,
    MatrixDecomposition,
    BlendMode,
    GState,
    ColorStop,
    ShadingType,
    ShadingPattern,
    TilingPattern,
    TextAlign,
    TextBaseline,
    TextRenderingMode,
    TextOptions,
    DocumentProperties,
    ZoomMode,
    LayoutMode,
    PageMode,
    DisplayMode,
    NonFullScreenPageMode,
    ReadingDirection,
    PrintScaling,
    DuplexMode,
    ViewerPreferences,
    OutputFormat,
    LineCapStyle,
    LineJoinStyle,
    PaintStyle,
    EncryptionPermissions,
    EncryptionOptions,
    JsPdfOptions,
    Point2D,
    Rect2D,
    clampF64,
    optF64Eql,
} from "./types.cp";

export {
    f2,
    f3,
    f5,
    hpf,
    appendF2,
    appendF3,
    appendF5,
    pdfEscape,
    pdfUnescape,
    toPDFName,
    bytesToHex,
    bytesToHexUpper,
    hexNibble,
    hexToBytes,
    pdfEscape16,
    hasNonAscii,
    formatPdfDate,
    unixSecondsToPdfDate,
    padd2,
    padd10,
    NamedColorEntry,
    CSS_NAMED_COLORS,
    lookupCssColor,
    parseColor,
    hslToRgb,
    colorToHex,
    colorToRgbString,
    transformY,
    scaleToPt,
    ptToUserUnit,
    escapeXml,
    generateFileIdHex,
    PubSubTopic,
    PubSubCallback,
    PubSubSubscription,
    PubSub,
} from "./utils.cp";

export {
    PDF_ENCRYPTION_PADDING,
    Md5,
    md5Bytes,
    md5Hex,
    rc4,
    rc4InPlace,
    padPdfPassword,
    PdfSecurity,
} from "./encryption.cp";

export {
    PdfFilter,
    asciiHexEncode,
    asciiHexDecode,
    ascii85Encode,
    ascii85Decode,
    flateEncode,
    flateEncodeWithLevel,
    flateDecode,
    flateDecodeMax,
    computeCrc32,
    computeAdler32,
    runLengthEncode,
    runLengthDecode,
    applyFilters,
    paethPredictor,
    applyPngScanlineFilter,
    unfilterPngScanline,
} from "./filters.cp";

export {
    CharWidthEntry,
    KerningPair,
    EncodingMapEntry,
    StandardFontMetrics,
    WIN_ANSI_ENCODING_MAP,
    MAC_ROMAN_ENCODING_MAP,
    HELVETICA_WIDTHS,
    HELVETICA_KERNING,
    HELVETICA_BOLD_WIDTHS,
    HELVETICA_BOLD_KERNING,
    TIMES_ROMAN_WIDTHS,
    TIMES_ROMAN_KERNING,
    TIMES_BOLD_WIDTHS,
    TIMES_BOLD_KERNING,
} from "./standardFontsMetricsA.cp";

export {
    TIMES_ITALIC_WIDTHS,
    TIMES_ITALIC_KERNING,
    TIMES_BOLD_ITALIC_WIDTHS,
    TIMES_BOLD_ITALIC_KERNING,
    COURIER_WIDTHS,
    COURIER_KERNING,
    SYMBOL_WIDTHS,
    SYMBOL_KERNING,
    ZAPF_DINGBATS_WIDTHS,
    ZAPF_DINGBATS_KERNING,
    unicodeToWinAnsi,
    unicodeToMacRoman,
    encodeWinAnsi,
    lookupCharWidth,
    lookupKerning,
    getStandardFontMetrics,
} from "./standardFontsMetricsB.cp";

export {
    StandardFontAfmDescriptor,
    STANDARD_14_AFM_DESCRIPTORS,
    getStandardFontAfmDescriptor,
    PDF_DOC_ENCODING_TO_UNICODE,
    STANDARD_ENCODING_TO_UNICODE,
    AdobeGlyphEntry,
    ADOBE_GLYPH_LIST,
    glyphNameToUnicode,
    compressMetricInt,
    uncompressMetricInt,
} from "./standardFontsMetricsC.cp";

export {
    HELVETICA_OBLIQUE_WIDTHS,
    HELVETICA_OBLIQUE_KERNING,
    HELVETICA_BOLD_OBLIQUE_WIDTHS,
    HELVETICA_BOLD_OBLIQUE_KERNING,
    getHelveticaObliqueMetrics,
    getHelveticaBoldObliqueMetrics,
} from "./standardFontsMetricsD.cp";

export {
    GlyphCodeMapping,
    SYMBOL_ENCODING_TABLE,
    ZAPF_DINGBATS_ENCODING_TABLE,
    unicodeToSymbol,
    unicodeToZapfDingbats,
    encodeSymbolFont,
    encodeZapfDingbatsFont,
} from "./standardFontsUnicode.cp";

export {
    FontEncoding,
    PdfFont,
    StandardFontDef,
    STANDARD_FONT_DEFS,
    FontRegistry,
    canonicalFontFamily,
    normalizeFontStyleName,
    normalizeFontWeight,
    ParsedCssFont,
    parseCssFont,
    SfntTableRecord,
    TtfHeadTable,
    TtfHheaTable,
    TtfMaxpTable,
    TtfOs2Table,
    TtfPostTable,
    TtfFontInfo,
    findSfntTable,
    parseTtfInfo,
    buildToUnicodeCMap,
} from "./font.cp";

export {
    TtfDataReader,
    TtfDataWriter,
    computeSfntChecksum,
    CmapFormat4Segment,
    TtfCmapTable,
    HMetric,
    parseHmtxTable,
    parseLocaTable,
    CompoundGlyphComponent,
    parseCompoundGlyphComponents,
    TtfSubset,
} from "./ttfSubset.cp";

export {
    FontStretch,
    CssFontStyle,
    CssFontFace,
    FontMatchRule,
    cssNormalizeFontWeight,
    parseFontFamilyList,
    resolveGenericFamily,
    resolveFontFace,
    DEFAULT_SYSTEM_FONT_FACES,
} from "./cssFontFace.cp";

export {
    BEZIER_ARC_KAPPA,
    PathOpKind,
    PathOp,
    GraphicsStateSnapshot,
    GraphicsWriter,
    FormXObject,
    serializeShadingPatternDict,
    serializeTilingPatternDict,
} from "./graphics.cp";

export {
    ImageFormat,
    ImageColorSpace,
    ImageCompression,
    ImageProperties,
    ImageResource,
    detectImageFormat,
    decodeImageDataUri,
    encodeDataUri,
    parseJpegInfo,
    DecodedPng,
    parsePngInfo,
    decodePng,
    parseBmpInfo,
    decodeBmpRgb,
    parseGifInfo,
    decodeGifLzw,
    parseWebpInfo,
    getImageProperties,
    prepareImageResource,
} from "./images.cp";

export {
    JPEG_ZIGZAG,
    STD_Y_QUANT_TABLE,
    STD_UV_QUANT_TABLE,
    HuffCode,
    JpegEncoder,
} from "./jpegEncoder.cp";

export {
    GifFrameInfo,
    GifReader,
} from "./gifDecoder.cp";

export {
    BmpCompression,
    BmpHeader,
    DecodedBmp,
    parseBmpHeader,
    decodeBmpFull,
    encodeBmp24,
} from "./bmpDecoder.cp";

export {
    PNG_SIGNATURE,
    PngColorType,
    selectBestPngFilter,
    encodePng,
    convert16BitTo8Bit,
    verifyPngChecksums,
} from "./pngEncoder.cp";

export {
    VP8_ZIGZAG,
    VP8_COEFF_BANDS,
    VP8_DC_QLOOKUP,
    VP8_AC_QLOOKUP,
    VP8_KF_YMODE_PROBS,
    VP8_KF_UVMODE_PROBS,
    VP8_KF_YMODE_TREE,
    VP8_UVMODE_TREE,
    VP8_BMODE_TREE,
    VP8_COEFF_TREE,
    VP8L_DISTANCE_MAP,
    VP8L_CODE_LENGTH_ORDER,
    clampU8,
    yuvToRgb,
} from "./webpVp8Tables.cp";

export {
    VP8_KF_BMODE_PROBS,
    VP8_COEFF_UPDATE_PROBS,
    getVp8KfBmodeProbs,
    getVp8CoeffUpdateProb,
} from "./webpVp8BmodeProbs.cp";

export {
    Vp8BoolDecoder,
    vp8InverseWht4x4,
    vp8InverseDct4x4,
    vp8Predict16x16,
    Vp8lBitReader,
    vp8lInverseSubtractGreen,
    vp8lPredictPixel,
    yuv420ToRgba,
    vp8lPlaneCodeToDistance,
} from "./webpDecoder.cp";

export {
    Vp8BMode,
    vp8Predict4x4,
    vp8SimpleFilterEdge,
    Vp8lHuffmanCode,
} from "./webpVp8Full.cp";

export {
    AnnotationType,
    Annotation,
    AnnotationOptions,
    AnnotationRegistry,
    serializeAnnotationDict,
} from "./annotations.cp";

export {
    setBit,
    clearBit,
    getBit,
    getBitForPdf,
    setBitForPdf,
    clearBitForPdf,
    AcroFormFieldKind,
    AcroFormTextAlign,
    AcroFormCheckStyle,
    ChoiceOption,
    RadioButtonOption,
    AcroFormField,
    buildCheckBoxAppearanceOn,
    buildCheckBoxAppearanceOff,
    buildPushButtonAppearance,
    buildTextFieldAppearance,
    AcroFormRegistry,
} from "./acroform.cp";

export {
    OutlineItem,
    Outline,
} from "./outline.cp";

export {
    ArabicFormEntry,
    ARABIC_SUBSTITUTION_TABLE,
    ArabicLigature2,
    ARABIC_LIGATURES_2,
    lookupArabicForm,
    isArabicLetter,
    isArabicEndLetter,
    isArabicAlfLetter,
    isArabicDiacritic,
    getCorrectArabicForm,
    resolveArabicLigatures,
    processArabic,
    BidiClass,
    classifyBidiChar,
    mirrorBidiChar,
    BidiOptions,
    doBidiReorder,
} from "./arabicBidi.cp";

export {
    Uax9Type,
    BidiRangeEntry,
    BIDI_RANGE_TABLE,
    BidiMirrorPair,
    BIDI_MIRROR_PAIRS,
    getUax9Type,
    getUax9Mirror,
    resolveUax9Levels,
    reorderUax9Visual,
} from "./bidiTables.cp";

export {
    PdfPage,
    VfsEntry,
    RegisteredGState,
    PdfObjectWriter,
    JsPDF,
} from "./pdfCore.cp";

export {
    TableHeader,
    TableConfig,
    CellLayoutState,
    renderTable,
} from "./table.cp";

export {
    TextMetrics,
    Context2DState,
    Context2D,
} from "./context2d.cp";

export {
    parseSvgPath,
    renderSvgPath,
    parseSvgTransform,
    HtmlRenderOptions,
    decodeHtmlEntities,
    htmlToPdf,
    buildXmpMetadataPacket,
} from "./svgAndHtml.cp";

export {
    PdfIndirectRef,
    PdfDictEntry,
    PdfDictBuilder,
    PdfArrayBuilder,
    PdfValidationReport,
    validatePdfStructure,
} from "./pdfObjectModel.cp";

export {
    PdfTokenKind,
    PdfToken,
    XrefEntry,
    tokenizePdfContentStream,
    extractTextFromContentStream,
    parseXrefTable,
    extractIndirectObjectAt,
} from "./pdfStreamParser.cp";

export {
    TextDimensions,
    getTextDimensions,
    RegisteredPattern,
    PatternRegistry,
    FormXObjectRecorder,
    doFormObject,
    setFillPattern,
    setStrokePattern,
    buildAdvancedApiTransform,
    enterAdvancedApi,
    exitAdvancedApi,
} from "./pdfAdvancedApi.cp";

export {
    cubicBezierPoint,
    cubicBezierDerivative,
    quadraticBezierPoint,
    splitCubicBezier,
    flattenCubicBezier,
    cubicBezierArcLength,
    computePointsBoundingBox,
    drawRegularPolygon,
    drawStar,
    drawArrow,
    drawPieSlice,
    drawWatermark,
    drawGrid,
    drawMultiColumnText,
} from "./pdfCanvasPrimitives.cp";

export {
    Margins,
    computeContentBox,
    fitRectContain,
    centerRect,
    applyRunningHeader,
    applyRunningFooter,
    drawBadge,
    drawProgressBar,
    Code39Entry,
    CODE39_TABLE,
    drawCode39Barcode,
} from "./pdfLayoutHelpers.cp";
