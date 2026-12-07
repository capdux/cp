// Source: crates.io/interpolator@0.5.0 (https://github.com/ModProg/interpolator, MIT OR Apache-2.0) | Upstream LOC: 3704 -> CP LOC: 3004 (81.1%)
// Runtime format string interpolator supporting std::fmt specs, named/positional args, and :i iter.

export {
    InterpolatorError,
    Trait,
    ParseErrorKind,
    ParseError,
    ErrorDetail,
    recordDetail,
} from "./error.cp";

export {
    Formattable,
    Entry,
    Context,
} from "./formattable.cp";

export {
    Alignment,
    Sign,
    Count,
    IterRange,
    IterSpec,
    TraitSpec,
    FormatSpec,
    FormatSegment,
    Placeholder,
    FormatParser,
} from "./parser.cp";

export {
    ResolvedSpec,
    utf8CharCount,
    truncateUtf8Chars,
    appendCodepoint,
    appendFill,
    writeAligned,
    writeNumericAligned,
    formatDisplay,
    formatSignedDecimal,
    formatUnsignedDecimal,
    formatFloatDecimal,
    formatFixedFloat,
    formatU128Radix,
    formatDebug,
} from "./fmt_display.cp";

export {
    formatBinary,
    formatOctal,
    formatLowerHex,
    formatUpperHex,
    formatPointer,
    formatLowerExp,
    formatUpperExp,
} from "./fmt_number.cp";

export {
    format,
    formatWithDetails,
    writeTo,
    writeToWithDetails,
    formatEntries,
    formatPositional,
    Template,
} from "./engine.cp";

export {
    FormatOptions,
    validateFormatString,
    formatWithOptions,
    writeLineTo,
    formatToBuf,
    ContextBuilder,
    ListBuilder,
    escapeBraces,
    unescapeBraces,
    extractIdentifiers,
    formatStringPairs,
} from "./builder.cp";

export {
    FormatFlags,
    traitForSpec,
    describePlaceholder,
    PlaceholderRequirement,
    inspectTemplate,
    checkContextForTemplate,
    formatValueDisplay,
    formatValueDebug,
    formatValueLowerHexDebug,
    formatValueUpperHexDebug,
    formatValueBinary,
    formatValueOctal,
    formatValueLowerHex,
    formatValueUpperHex,
    formatValueLowerExp,
    formatValueUpperExp,
    formatValuePointer,
} from "./fmt_dispatch.cp";
