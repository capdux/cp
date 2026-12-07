// Source: crates.io/serde_cbor@0.11.2 (https://github.com/pyfisch/cbor, MIT/Apache-2.0) | Upstream LOC: 4587 -> CP LOC: 3797 (82.8%)
//
// RFC 7049 / RFC 8949 Concise Binary Object Representation (CBOR) serializer,
// deserializer, dynamic `Value`, packed encoding, semantic tags, IEEE-754 f16
// (via `packages/half`), and streaming decoder in pure CP.

export {
    CborError,
    Category,
    ErrorCode,
    ErrorDetail,
    classifyError,
} from "./error.cp";

export {
    VecWrite,
    SliceWrite,
    CountingWrite,
    IoWrite,
} from "./write.cp";

export {
    EitherLifetime,
    SliceRead,
    SliceReadFixed,
    MutSliceRead,
    IoRead,
} from "./read.cp";

export {
    TAG_DATETIME_STR,
    TAG_EPOCH_TIME,
    TAG_POSITIVE_BIGNUM,
    TAG_NEGATIVE_BIGNUM,
    TAG_DECIMAL_FRACTION,
    TAG_BIGFLOAT,
    TAG_EXPECTED_BASE64URL,
    TAG_EXPECTED_BASE64,
    TAG_EXPECTED_BASE16,
    TAG_ENCODED_CBOR,
    TAG_URI,
    TAG_BASE64URL,
    TAG_BASE64,
    TAG_REGEX,
    TAG_MIME_MESSAGE,
    TAG_SELF_DESCRIBE,
    CBOR_TAG_NEWTYPE_NAME,
    currentCborTag,
    setCurrentCborTag,
    clearCurrentCborTag,
    Tagged,
    tagDescription,
} from "./tags.cp";

export {
    MapEntry,
    TagEntry,
    Value,
    toValue,
    fromValue,
} from "./value.cp";

export {
    MAJOR_UNSIGNED,
    MAJOR_NEGATIVE,
    MAJOR_BYTES,
    MAJOR_TEXT,
    MAJOR_ARRAY,
    MAJOR_MAP,
    MAJOR_TAG,
    MAJOR_SIMPLE_FLOAT,
    CBOR_FALSE,
    CBOR_TRUE,
    CBOR_NULL,
    CBOR_UNDEFINED,
    CBOR_SIMPLE_U8,
    CBOR_F16,
    CBOR_F32,
    CBOR_F64,
    CBOR_BREAK,
    SerializerConfig,
    Serializer,
    toVec,
    toVecPacked,
    toVecSelfDescribed,
    toSlice,
    toWriter,
    encodedSize,
} from "./ser.cp";

export {
    DEFAULT_RECURSION_LIMIT,
    CborHeader,
    Deserializer,
    StreamDeserializer,
    fromSlice,
    fromMutSlice,
    fromSliceWithScratch,
} from "./de.cp";

export {
    CanonicalOrder,
    toVecCanonical,
    validateCbor,
    isCanonical,
} from "./canonical.cp";

export {
    toDiagnosticNotation,
    formatCborBytesDiagnostic,
    toJsonString,
} from "./diagnostic.cp";
