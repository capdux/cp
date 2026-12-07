// Source: crates.io/byte-unit@5.2.6 (https://github.com/magiclen/byte-unit, MIT) | Upstream LOC: 5565 -> CP LOC: 4512 (81.1%)

//! # byte-unit
//!
//! Pure CP 1:1 port of `crates.io/byte-unit@5.2.6` — a library for interacting
//! with units of bytes and bits up to Yottabytes / Yobibytes (`u128` precision)
//! as well as compact 64-bit `Byte64` / `Bit64` modes (up to Exabytes / Exbibytes).
//!
//! Includes:
//! - `Unit` (all 34 bit/byte decimal & binary IEC units) + `UnitType`
//! - `Byte` & `AdjustedByte` (`u128`-backed, up to `YB`/`YiB`)
//! - `Bit` & `AdjustedBit` (`u128`-backed, up to `Yb`/`Yib`)
//! - `Byte64`, `AdjustedByte64`, `Bit64`, `AdjustedBit64` (`u64`-backed, up to `EB`/`EiB`)
//! - Exact `Decimal` arithmetic, `getExactUnit`, `getRecoverableUnit`, `getAdjustedUnit`, `getAppropriateUnit`
//! - Full Rust-compatible `DisplaySpec` formatting (alignment, width, fill, `#`, `.precision`)
//! - JSON serde, binary encoding, JSON Schema descriptors, and HTTP param/form parsers
//! - Rich error hierarchy (`ExceededBoundsError`, `ValueParseError`, `UnitParseError`, `ParseError`)

export {
    MAX_DECIMAL_SCALE,
    MAX_DECIMAL_MANTISSA,
    pow10U128,
    Decimal,
} from "./decimal.cp";

export {
    decodeUtf8CharAt,
    trimAsciiWhitespace,
    ceilF64,
    ceilF32,
    roundFractionalPartF64,
    isZeroRemainderDecimal,
    formatF64Buf,
    FormatOptions,
} from "./common.cp";

export {
    ExceededBoundsError,
    ValueParseError,
    UnitParseError,
    ParseError,
} from "./errors.cp";

export {
    UnitType,
    UnitParseResult,
    Unit,
    readXib,
    MULTIPLES,
    MULTIPLES_BYTES,
    MULTIPLES_BITS,
    ALL_UNITS,
} from "./unit.cp";

export {
    RONNABYTE,
    ExactUnit,
    RecoverableUnit,
    ByteParseResult,
    AdjustedByteParseResult,
    ByteBoundsResult,
    Byte,
    AdjustedByte,
} from "./byte.cp";

export {
    RONNABIT,
    BitParseResult,
    AdjustedBitParseResult,
    BitBoundsResult,
    Bit,
    AdjustedBit,
} from "./bit.cp";

export {
    MULTIPLES_U64,
    MULTIPLES_BYTES_U64,
    Byte64ParseResult,
    AdjustedByte64ParseResult,
    Byte64BoundsResult,
    Byte64,
    AdjustedByte64,
} from "./byte64.cp";

export {
    MULTIPLES_BITS_U64,
    Bit64ParseResult,
    AdjustedBit64ParseResult,
    Bit64BoundsResult,
    Bit64,
    AdjustedBit64,
} from "./bit64.cp";

export {
    Alignment,
    DisplaySpec,
    padToBuf,
    formatByte,
    formatAdjustedByte,
    formatBit,
    formatAdjustedBit,
    formatByte64,
    formatAdjustedByte64,
    formatBit64,
    formatAdjustedBit64,
    formatUnit,
    allocFormatByte,
    allocFormatAdjustedByte,
    allocFormatBit,
    allocFormatAdjustedBit,
} from "./format.cp";

export {
    JsonSchemaInfo,
    byteJsonSchema,
    adjustedByteJsonSchema,
    bitJsonSchema,
    adjustedBitJsonSchema,
    unitJsonSchema,
    unitFromParam,
    byteFromParam,
    byteFromFormField,
    adjustedByteFromParam,
    bitFromParam,
    adjustedBitFromParam,
    byte64FromParam,
    bit64FromParam,
    encodeByteBinary,
    decodeByteBinary,
    encodeBitBinary,
    decodeBitBinary,
    encodeByte64Binary,
    decodeByte64Binary,
    encodeBit64Binary,
    decodeBit64Binary,
    deserializeByteFlexible,
    deserializeBitFlexible,
} from "./serde_schema.cp";

export {
    byteToBit,
    bitToByteCeil,
    bitToByteFloor,
    bitToByteExact,
    byte64ToBit64,
    bit64ToByte64Ceil,
    bit64ToByte64Floor,
    bit64ToByte64Exact,
    adjustedByteToBit,
    adjustedBitToByte,
    unitPrefix,
    unitTier,
    unitToDecimalCounterpart,
    unitToBinaryCounterpart,
    unitToByteCounterpart,
    unitToBitCounterpart,
    unitAsByte,
    unitAsBit,
    convertUnitValue,
    unitRatio,
    sumBytesChecked,
    sumBytesSaturating,
    sumBitsChecked,
    sumBitsSaturating,
    minBytes,
    maxBytes,
    averageBytes,
    transferDurationSeconds,
    formatByteRateBuf,
    formatBitRateBuf,
} from "./convert.cp";
