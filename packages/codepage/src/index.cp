// Source: npm/codepage@1.15.0 (https://github.com/SheetJS/js-codepage, Apache-2.0) | Upstream LOC: 5179 -> CP LOC: 4687 (90.5%)
export {
    VERSION,
    EncodeOptions,
    CodepageAlias,
    CP_ALIASES,
    lookupSbcsTable,
    hascp,
    resolveCodepageName,
    sbcsDecode,
    sbcsEncode,
    decode,
    encode,
    decodeByName,
    encodeByName,
} from "./cputils.cp";

export {
    CP_UTF16LE,
    CP_UTF16BE,
    CP_UTF32LE,
    CP_UTF32BE,
    CP_US_ASCII,
    CP_UTF7,
    CP_UTF8,
    isUtfCodepage,
    decodeUtf8,
    encodeUtf8,
    decodeUtf16,
    encodeUtf16,
    decodeUtf32,
    encodeUtf32,
    decodeUsAscii,
    encodeUsAscii,
    decodeUtf7,
    encodeUtf7,
} from "./utf.cp";

export {
    CP_SHIFT_JIS,
    CP_GBK,
    CP_EUC_KR,
    CP_BIG5,
    DbcsPair,
    isDbcsCodepage,
    decodeDbcs,
    encodeDbcs,
} from "./dbcs.cp";
