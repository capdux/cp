// Source: npm/asn1js@4.1.0 (https://github.com/PeculiarVentures/ASN1.js, BSD-3-Clause) | Upstream LOC: 4036 -> CP LOC: 4830 (119.7%)
// Unified public entry point for pure-CP ASN.1 BER/DER encoder, decoder, and schema validator.

pub const VERSION: string = "4.1.0";

export {
    DEFAULT_MAX_DEPTH, DEFAULT_MAX_NODES, DEFAULT_MAX_CONTENT_LENGTH,
    MAX_DEPTH_EXCEEDED_ERROR, MAX_NODES_EXCEEDED_ERROR, MAX_CONTENT_LENGTH_EXCEEDED_ERROR,
    END_OF_CONTENT_NAME, OCTET_STRING_NAME, BIT_STRING_NAME,
    TAG_CLASS_UNKNOWN, TAG_CLASS_UNIVERSAL, TAG_CLASS_APPLICATION,
    TAG_CLASS_CONTEXT_SPECIFIC, TAG_CLASS_PRIVATE,
    TAG_END_OF_CONTENT, TAG_BOOLEAN, TAG_INTEGER, TAG_BIT_STRING, TAG_OCTET_STRING,
    TAG_NULL, TAG_OBJECT_IDENTIFIER, TAG_ENUMERATED, TAG_UTF8_STRING, TAG_RELATIVE_OID,
    TAG_TIME, TAG_RESERVED_15, TAG_SEQUENCE, TAG_SET, TAG_NUMERIC_STRING,
    TAG_PRINTABLE_STRING, TAG_TELETEX_STRING, TAG_VIDEOTEX_STRING, TAG_IA5_STRING,
    TAG_UTC_TIME, TAG_GENERALIZED_TIME, TAG_GRAPHIC_STRING, TAG_VISIBLE_STRING,
    TAG_GENERAL_STRING, TAG_UNIVERSAL_STRING, TAG_CHARACTER_STRING, TAG_BMP_STRING,
    TAG_DATE, TAG_TIME_OF_DAY, TAG_DATE_TIME, TAG_DURATION,
    MAX_SAFE_SID, MAX_CODE_POINT, REPLACEMENT_CODE_POINT,
    Asn1Error, EncodingRules, BlockKind, blockKindName, ViewWriter,
    concatBuffers, bytesEqual, bytesToHex, bytesToHexUpper, hexToBytes,
    checkBufferParams, decodeBase128, encodeBase128, decodeUintBE, encodeUintBE,
    isMinimalSignedInt, bytesToSignedI64, signedI64ToBytes,
    bytesToBigIntDecimal, bigIntDecimalToBytes,
    isLeapYear, daysInMonth, checkCalendarTime, indentLines, writeZeroPadded,
} from "./common.cp";

export {
    DerForm, DerIssueCode, derIssueCodeName, DerIssue, DerDiagnostic,
    universalDerForm, checkDerHeader, checkDerForm, checkInteger, checkBitString,
    checkOid, checkUtf8, checkAlphabet, checkWideString, checkTime,
    checkPrimitiveEncoding, compareSetOfElements, checkSetOfOrder,
    compareIdentifiers, checkSetOrder,
} from "./der.cp";

export {
    ParseOptions, NodePosition, HeuristicState, ParseContext,
    LocalBaseBlock, HexBlock, LocalIdentificationBlock, LocalLengthBlock,
    LocalValueBlock, ValueBlock, BaseBlock, BaseStringBlock, RawData,
} from "./blocks.cp";

export {
    LocalPrimitiveValueBlock, Primitive, LocalEndOfContentValueBlock, EndOfContent, Null,
    LocalBooleanValueBlock, Boolean, LocalIntegerValueBlock, Integer, Enumerated,
    LocalSidValueBlock, LocalObjectIdentifierValueBlock, ObjectIdentifier,
    LocalRelativeSidValueBlock, LocalRelativeObjectIdentifierValueBlock, RelativeObjectIdentifier,
} from "./primitives.cp";

export {
    LocalStringValueBlock, LocalSimpleStringValueBlock, LocalSimpleStringBlock,
    LocalUtf8StringValueBlock, Utf8String, LocalBmpStringValueBlock, BmpString,
    LocalUniversalStringValueBlock, UniversalString,
    NumericString, PrintableString, TeletexString, VideotexString, IA5String,
    GraphicString, VisibleString, GeneralString, CharacterString,
} from "./strings.cp";

export {
    UtcDateTime, UTCTime, GeneralizedTime,
    DATE, TimeOfDay, DateTime, Duration, TIME,
} from "./time.cp";

export {
    LocalConstructedValueBlock, Constructed, Sequence, Asn1Set, Asn1Set as Set,
    LocalOctetStringValueBlock, OctetString, LocalBitStringValueBlock, BitString,
    Asn1Node,
} from "./constructed.cp";

export {
    FromBerResult, localFromBER, localFromBERWithChildContext,
    fromBER, fromBERWithOptions, fromBERWithContext,
    fromDER, fromDERWithOptions, toBER,
} from "./parser.cp";

export {
    Any, Choice, Repeated, SchemaBlock, SchemaNodeKind, SchemaNode,
    NamedCapture, RepeatedCapture, SchemaMatchMap,
    CompareSchemaResult, VerifySchemaResult,
    compareSchemaWithContext, compareSchema, verifySchema, verifySchemaWithOptions,
} from "./schema.cp";
