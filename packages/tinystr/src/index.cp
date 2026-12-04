// Source: crates.io/tinystr (https://github.com/unicode-org/icu4x)
// packages/@cap/tinystr/src/index.cp
// Zero-allocation stack-inline fixed-capacity ASCII strings in pure CP.
// 1:1 parity with ICU4X tinystr v0.8.3:
// - `TinyAsciiStr(N)` generic + `TinyAsciiStr4/8/16` (`TinyStr4/8/16`)
// - `UnvalidatedTinyAsciiStr(N)` + `UnvalidatedTinyAsciiStr4/8/16`
// - `AsciiByte` 7-bit enum + SWAR `Aligned4` / `Aligned8` / SIMD `Aligned16`
// - `ParseError` / `ParseErrorKind` / `UleError` + `TinyStrDisplay` / `TinyStrOps` / `BakeSize` / `AsUle`
// - Migrated Rust macros: `tinystr!` (`tinystr` / `tinystr4` / `tinystr8` / `tinystr16`),
//   `check_is!` (`checkIsAsciiBytes`), `to!` (`transformAsciiCaseInPlace`),
//   and `deserialize!` (`deserializeUnvalidated` / `deserializeUnvalidated4/8/16`).

export {
    TINYSTR_OK,
    TINYSTR_ERR_TOO_LONG,
    TINYSTR_ERR_NON_ASCII,
    TINYSTR_ERR_CONTAINS_NUL,
    TinyStrDisplay,
    ParseErrorKind,
    ParseError,
    UleError,
} from "./error.cp";

export {
    AsciiByte,
    asciiByteFromU8,
    asciiByteFromU8Unchecked,
    asciiByteToU8,
    asciiByteFromDecimalDigit,
    isAsciiByteUpper,
    isAsciiByteLower,
    isAsciiByteAlphabetic,
    isAsciiByteDigit,
    isAsciiByteAlphanumeric,
    u8ToAsciiUppercase,
    u8ToAsciiLowercase,
    asciiByteToUppercase,
    asciiByteToLowercase,
    toAsciiByteArray4,
    fromAsciiByteArray4,
    toAsciiByteArray8,
    fromAsciiByteArray8,
    toAsciiByteArray16,
    fromAsciiByteArray16,
} from "./asciibyte.cp";

export {
    isLittleEndian,
    Aligned4,
    Aligned8,
    Aligned16,
} from "./int_ops.cp";

export {
    TinyStrOps,
    BakeSize,
    AsUle,
    AsciiCheckKind,
    AsciiCaseMode,
    checkIsAsciiBytes,
    transformAsciiCaseInPlace,
    tsValidateBytes,
    tsValidateUtf16,
    tsValidatePacked,
    tsSliceLen,
    tsCopyOut,
    tsSliceCmp,
    TinyAsciiStr,
    TinyAsciiStr4,
    TinyAsciiStr4Result,
    TinyAsciiStr8,
    TinyAsciiStr8Result,
    TinyAsciiStr16,
    TinyAsciiStr16Result,
    TinyStr4,
    TinyStr8,
    TinyStr16,
    tinystr4,
    tinystr8,
    tinystr16,
    tinystr,
} from "./ascii.cp";

export {
    UnvalidatedTinyAsciiStr,
    UnvalidatedTinyAsciiStr4,
    UnvalidatedTinyAsciiStr8,
    UnvalidatedTinyAsciiStr16,
    toUnvalidated4,
    toUnvalidated8,
    toUnvalidated16,
} from "./unvalidated.cp";
