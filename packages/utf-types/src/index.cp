// Source: crates.io/utf_types@1.0.0 (https://github.com/hsivonen/utf_types, Apache-2.0 OR MIT) | Upstream LOC: 2250 -> CP LOC: 1842 (81.9%)
// Types for UTF-8 and UTF-16 code units and code unit sequences.

export {
    Utf16CodeUnitError,
    utf16ErrorMessage,
    TypedSurrogatePair,
    Bmp,
    Surrogate,
    HighSurrogate,
    LowSurrogate,
    SurrogatePair,
    BmpOrSurrogate,
    Utf16CodeUnitSequence,
    Utf16Decoder,
} from "./utf16";

export {
    Utf8ByteError,
    utf8ErrorMessage,
    utf8DataLookup,
    Ascii,
    NonAscii,
    UnconstrainedContinuation,
    LeadForMultiByte,
    LeadForTwoByte,
    LeadForThreeByte,
    LeadForFourByte,
} from "./utf8_bytes";

export {
    TypedTwoBytes,
    TypedThreeBytes,
    TypedFourBytes,
    PreparedTwoBytes,
    PreparedThreeBytes,
    TwoByteSequence,
    ThreeByteSequence,
    FourByteSequence,
    Utf8ByteSequence,
    Utf8Decoder,
    validateUtf8,
} from "./utf8";
