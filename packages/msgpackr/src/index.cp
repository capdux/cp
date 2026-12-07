// Source: npm/msgpackr@2.1.4 (https://github.com/kriszyp/msgpackr, MIT) | Upstream LOC: 3476 -> CP LOC: 2975 (85.6%)
export {
    NEVER,
    ALWAYS,
    DECIMAL_ROUND,
    DECIMAL_FIT,
    FLOAT32_OPTIONS,
    REUSE_BUFFER_MODE,
    RESET_BUFFER_MODE,
    RESERVE_START_SPACE,
    DEFAULT_MAX_INCOMPLETE_BUFFER_SIZE,
    MAX_DEPTH,
    C1_TOKEN,
    TIMESTAMP_EXT_TYPE,
    UNDEFINED_EXT_TYPE,
    BIGINT_EXT_TYPE,
    BUNDLED_STRINGS_EXT_TYPE,
    ERROR_EXT_TYPE,
    REF_DEF_EXT_TYPE,
    MAP_EXT_TYPE,
    REF_EXT_TYPE,
    RECORD_EXT_TYPE,
    SET_EXT_TYPE,
    REGEXP_EXT_TYPE,
    isNativeAccelerationEnabled,
    MsgpackrError,
    Int64Mode,
    Options,
    UnpackOptions,
    Timestamp,
    ExtValue,
    RegExpValue,
    ErrorValue,
    ValueKind,
    MapEntry,
    Value,
    ExtensionDef,
    roundFloat32,
    canEncodeAsFloat32,
} from "./types.cp";

export {
    RecordStructure,
    StructureTable,
    StringBundle,
    decodeRecordTokenId,
    encodeRecordTokenId,
} from "./structures.cp";

export {
    Packr,
    Encoder,
    pack,
    encode,
} from "./pack.cp";

export {
    Unpackr,
    Decoder,
    unpack,
    decode,
    unpackMultiple,
} from "./unpack.cp";

export {
    StructureScanner,
    ScanFrame,
    FRAME_ITEMS,
    FRAME_DEFINITION,
    FRAME_BUNDLE,
} from "./scan.cp";

export {
    ChunkState,
    PackIterator,
    UnpackIterator,
    unpackChunk,
    encodeIter,
    decodeIter,
} from "./iterators.cp";

export {
    PackrStream,
    EncoderStream,
    UnpackrStream,
    DecoderStream,
} from "./stream.cp";

export {
    TYPED_ARRAY_EXT_TYPE,
    TypedArrayKind,
    TypedArrayData,
    typedArrayTagByte,
    typedArrayKindFromTag,
    typedArrayElementSize,
    encodeTypedArrayExt,
    decodeTypedArrayExt,
    encodeFloat64Array,
    decodeFloat64Array,
    encodeInt32Array,
    decodeInt32Array,
    encodeBundledStrings,
    decodeBundledStrings,
    serializeStructures,
    deserializeStructures,
    RefTable,
    tokenName,
} from "./extensions.cp";

pub const useRecords: bool = false;
pub const mapsAsObjects: bool = true;
