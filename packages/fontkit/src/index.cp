// Source: npm/fontkit@3.0.0 (https://github.com/foliojs/fontkit, MIT) | Upstream LOC: 31968 -> CP LOC: 27738 (86.8%)
//
// Pure CP port of fontkit@3.0.0: TrueType, OpenType, WOFF, WOFF2, TTC, and DFont
// font parser, glyph outline decoder, OpenType/AAT layout engine, script shapers,
// variation processor, and subsetter.

export {
    FontkitError,
    tagToU32,
    u32ToTag,
    tagEquals,
    binarySearchU32,
    binarySearchU16,
    rangeU32,
    decodeBase64,
    encodeBase64,
    DecodeStream,
    EncodeStream,
    computeTableChecksum,
    utf8ToCodePoints,
    utf16beToUtf8,
    appendCodePointUtf8,
    DfaMatch,
    StateMachine,
    UnicodeTrie,
} from "./utils.cp";

export {
    PLATFORM_UNICODE,
    PLATFORM_MACINTOSH,
    PLATFORM_ISO,
    PLATFORM_WINDOWS,
    PLATFORM_CUSTOM,
    getEncoding,
    isSingleByteEncoding,
    MAC_ROMAN_HIGH,
    getLanguageTag,
    decodeNameString,
} from "./encodings.cp";

export {
    STANDARD_NAMES,
    CFF_STANDARD_STRINGS,
    getStandardGlyphName,
    getCffStandardString,
} from "./standard_names.cp";

export {
    CFF_STANDARD_ENCODING,
    CFF_EXPERT_ENCODING,
    CFF_ISO_ADOBE_CHARSET,
    CFF_EXPERT_CHARSET,
    CFF_EXPERT_SUBSET_CHARSET,
} from "./cff_data.cp";

export {
    BBox,
    Point,
    PathCommandKind,
    PathCommand,
    Path,
} from "./bbox_path.cp";

export {
    TableEntry,
    Directory,
    HeadTable,
    HheaTable,
    MaxpTable,
    HmtxEntry,
    HmtxTable,
    VheaTable,
    OS2Table,
    NameRecord,
    NameTable,
    PostTable,
    LocaTable,
    CmapSubtableHeader,
    CmapTable,
    KernPair,
    KernSubtableData,
    KernTable,
    ColorRGBA,
    CpalTable,
    BaseGlyphRecord,
    LayerRecord,
    ColrTable,
    GaspRange,
    GaspTable,
} from "./tables_core.cp";

export {
    CoverageRange,
    Coverage,
    ClassRange,
    ClassDef,
    GDEFTable,
    LangSysRecord,
    ScriptRecord,
    FeatureRecord,
    LookupHeader,
    OTLayoutTable,
    VariationAxis,
    VariationInstance,
    FvarTable,
    AxisValueMap,
    SegmentMap,
    AvarTable,
    GvarTable,
    HvarTable,
} from "./tables_ot.cp";

export {
    START_OF_TEXT_STATE,
    END_OF_TEXT_CLASS,
    OUT_OF_BOUNDS_CLASS,
    DELETED_GLYPH_CLASS,
    AATFeatureSetting,
    AATFeatureName,
    FeatTable,
    MorxFeatureEntry,
    MorxSubtableHeader,
    MorxChain,
    MorxTable,
    AATFeaturePair,
    OT_TO_AAT_MAP,
    mapOTToAAT,
    mapAATToOT,
    AATLookupTable,
} from "./tables_aat.cp";

export {
    CFFIndex,
    decodeCFFOperand,
    CFFTopDict,
    CFFPrivateDict,
    CFFFont,
} from "./cff.cp";

export {
    GlyphMetrics,
    Glyph,
    TTFGlyphData,
    decodeTTFGlyph,
    ttfPointsToPath,
    decodeCFFCharString,
    ColorLayer,
    resolveColrLayers,
    GlyphVariationProcessor,
} from "./glyph.cp";

export {
    CmapProcessor,
    KernProcessor,
} from "./cmap_kern.cp";

export {
    GlyphPosition,
    GlyphInfo,
    GlyphRun,
    ShapingPlan,
    GSUBProcessor,
    GPOSProcessor,
} from "./layout.cp";

export {
    ShaperKind,
    VARIATION_FEATURES,
    COMMON_FEATURES,
    FRACTIONAL_FEATURES,
    HORIZONTAL_FEATURES,
    LTR_FEATURES,
    RTL_FEATURES,
    isRtlScript,
    directionForScript,
    scriptForCodePoint,
    scriptForCodePoints,
    chooseShaper,
    DefaultShaper,
} from "./shaper_default.cp";

export {
    ARABIC_NONE,
    ARABIC_ISOL,
    ARABIC_FINA,
    ARABIC_MEDI,
    ARABIC_INIT,
    JOIN_U,
    JOIN_L,
    JOIN_R,
    JOIN_D,
    JOIN_C,
    JOIN_T,
    ArabicStateEntry,
    ARABIC_STATE_TABLE,
    getArabicJoiningClass,
    arabicActionFeature,
    ARABIC_FEATURES,
    ArabicShaper,
    composeHebrewPair,
    isHebrewPatahOrQamats,
    isHebrewShevaOrHiriq,
    isHebrewMetegOrBelow,
    HebrewShaper,
} from "./shaper_arabic_hebrew.cp";

export {
    HANGUL_BASE,
    HANGUL_END,
    L_BASE,
    V_BASE,
    T_BASE,
    L_COUNT,
    V_COUNT,
    T_COUNT,
    L_END,
    V_END,
    T_END,
    DOTTED_CIRCLE,
    HANGUL_X,
    HANGUL_L,
    HANGUL_V,
    HANGUL_T,
    HANGUL_LV,
    HANGUL_LVT,
    HANGUL_M,
    getHangulType,
    HangulDecomposed,
    decomposeHangulSyllable,
    composeHangulSyllable,
    HANGUL_FEATURES,
    HangulShaper,
    isThaiSaraAm,
    nikhahitFromSaraAm,
    saraAaFromSaraAm,
    isThaiAboveBaseMark,
    THAI_NOP,
    THAI_SD,
    THAI_SL,
    THAI_SDL,
    THAI_RD,
    getThaiConsonantType,
    thaiPuaMap,
    ThaiShaper,
} from "./shaper_hangul_thai.cp";

export {
    INDIC_FEATURES,
    IndicConfig,
    INDIC_CONFIGS,
    getIndicConfig,
    IndicShaper,
    MYANMAR_FEATURES,
    lookupMyanmarCategory,
    MyanmarShaper,
    USE_FEATURES,
    UniversalShaper,
} from "./shaper_indic_myanmar_use.cp";

export {
    defaultLanguage,
    setDefaultLanguage,
    TTFFont,
} from "./ttf_font.cp";

export {
    SerializedTable,
    TTFGlyphEncoder,
    TTFSubset,
    assembleSfnt,
    CFFSubset,
} from "./subset.cp";

export {
    FontFormatKind,
    detectFormat,
    TrueTypeCollection,
    WOFFTableEntry,
    WOFFFont,
    WOFF2_KNOWN_TAGS,
    WOFF2TableDirEntry,
    WOFF2Header,
    WOFF2Font,
    DFont,
    create,
} from "./formats.cp";
