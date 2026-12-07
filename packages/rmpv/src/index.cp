// Source: crates.io/rmpv@1.3.1 (https://github.com/3Hren/msgpack-rust, MIT) | Upstream LOC: 4500 -> CP LOC: 3937 (87.5%)
// Dynamic MessagePack `Value` and zero-copy `ValueRef` encoder/decoder with `ext` and Timestamp support.
// Reuses CP standard library `cap:bin` (SIMD byte comparison & big-endian I/O) and `cap:utf8` (SIMD UTF-8 validation).

const std = @import("std");

export {
    MarkerTag,
    Marker,
    readI8,
    readI16BE,
    readI32BE,
    readI64BE,
    readF32BE,
    readF64BE,
    writeI8,
    writeI16BE,
    writeI32BE,
    writeI64BE,
    writeF32BE,
    writeF64BE,
} from "./marker.cp";

export {
    IntReprTag,
    IntRepr,
    Ordering,
    Integer,
} from "./integer.cp";

export {
    Utf8ErrorInfo,
    findUtf8Error,
    Utf8String,
    Utf8StringRef,
} from "./utf8_string.cp";

export {
    ValueRefTag,
    MapEntryRef,
    ExtValueRef,
    ValueRef,
} from "./value_ref.cp";

export {
    ValueTag,
    MapEntry,
    ExtValue,
    Value,
} from "./value.cp";

export {
    DEFAULT_MAX_DEPTH,
    DecodeError,
    SliceReader,
    readValue,
    readValueWithMaxDepth,
    readValueRef,
    readValueRefWithMaxDepth,
    decodeValueFromSlice,
    decodeValueStrict,
    decodeValueRefFromSlice,
    decodeValueRefStrict,
    ValueStreamDecoder,
} from "./decode.cp";

export {
    EncodeError,
    ByteWriter,
    SliceWriter,
    writeInteger,
    writeStrBytes,
    writeBinBytes,
    writeArrayLen,
    writeMapLen,
    writeExtBytes,
    writeValue,
    writeValueRef,
    encodedSizeValue,
    encodedSizeValueRef,
    encodeValueToVec,
    encodeValueRefToVec,
    encodeValueToSlice,
    encodeValueRefToSlice,
} from "./encode.cp";

export {
    TIMESTAMP_EXT_TYPE,
    MSGPACK_EXT_STRUCT_NAME,
    ExtError,
    Timestamp,
    ArrayBuilder,
    MapBuilder,
    MapFieldReader,
    toValue,
    fromValue,
} from "./ext.cp";
