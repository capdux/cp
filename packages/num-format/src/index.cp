// Source: crates.io/num-format@0.4.4 (https://github.com/bcmyers/num-format, MIT/Apache-2.0) | Upstream LOC: 9793 -> CP LOC: 7962 (81.3%)
//
// Locale-aware integer formatting in pure CP with all 542 CLDR locales,
// ported 1:1 from `num-format` (`bcmyers/num-format`).
//
// Features:
// - `Locale` enum with all 542 CLDR locales (`en`, `fr`, `de`, `hi`, `zh`, `ar`, `ja`, ...)
// - `localeFromName()` supporting all 542 canonical BCP-47 names and underscore aliases
// - `CustomFormat` and `CustomFormatBuilder` for arbitrary UTF-8 separators & signs
// - `Grouping` (`Standard`, `Indian`, `Posix`)
// - `Buffer`: zero-allocation 191-byte stack buffer for `u8..u128`, `i8..i128`, `usize`, `isize`
// - `writeFormattedInt`, `writeFormattedIntLocale`, `toFormattedString`, `toFormattedStringLocale`
// - `parseFormattedI64`, `parseFormattedU64` for locale-aware integer parsing

export { Grouping } from "./grouping.cp";

export {
    MAX_DEC_LEN,
    MAX_INF_LEN,
    MAX_MIN_LEN,
    MAX_NAN_LEN,
    MAX_PLUS_LEN,
    MAX_SEP_LEN,
    MAX_ERR_LEN,
    MAX_BUF_LEN,
    DIGIT_TABLE,
    U8_MAX_LEN,
    U16_MAX_LEN,
    U32_MAX_LEN,
    USIZE_MAX_LEN,
    U64_MAX_LEN,
    U128_MAX_LEN,
    I8_MAX_LEN,
    I16_MAX_LEN,
    I32_MAX_LEN,
    ISIZE_MAX_LEN,
    I64_MAX_LEN,
    I128_MAX_LEN,
} from "./constants.cp";

export {
    ErrorKind,
    NumFormatError,
} from "./error.cp";

export {
    SmallFmtString,
    NanFmtString,
    InfFmtString,
    validateDecimal,
    validateInfinity,
    validateMinusSign,
    validateNan,
    validatePlusSign,
    validateSeparator,
} from "./strings.cp";

export {
    FormatSpec,
    Format,
} from "./format.cp";

export {
    LOCALE_COUNT,
    AVAILABLE_NAMES,
    Locale,
    localeName,
    localeGrouping,
} from "./locale_enum.cp";

export {
    localeDecimal,
    localeInfinity,
    localeMinusSign,
    localeNan,
} from "./locale_symbols.cp";

export {
    localePlusSign,
    localeSeparator,
    localeToFormatSpec,
} from "./locale_signs.cp";

export {
    LocaleResult,
    localeFromName,
} from "./locale_lookup.cp";

export {
    CustomFormat,
    CustomFormatResult,
    CustomFormatBuilder,
} from "./custom_format.cp";

export {
    FormattedString,
    Buffer,
    writeFormattedInt,
    writeFormattedIntLocale,
    toFormattedString,
    toFormattedStringLocale,
    toFormattedStringU64,
    toFormattedStringU128,
    toFormattedStringI128,
} from "./buffer.cp";

export {
    ParseI64Result,
    ParseU64Result,
    parseFormattedI64,
    parseFormattedU64,
} from "./parsing.cp";

export {
    SystemLocaleResult,
    GroupingParseResult,
    parsePosixGrouping,
    SystemLocale,
} from "./system_locale.cp";
