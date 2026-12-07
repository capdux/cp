// Source: crates.io/serde-aux@4.7.0 (https://github.com/iddm/serde-aux, MIT) | Upstream LOC: 1789 -> CP LOC: 1578 (88.2%)
// Serde field, container, and introspection deserialization helpers in pure CP (powered by cap:json & cap:ascii).

export {
    SerdeAuxErrorKind,
    SerdeAuxError,
    AuxResult,
} from "./error.cp";

export {
    boolTrue,
    boolFalse,
    defaultU8,
    defaultU16,
    defaultU32,
    defaultU64,
    defaultUsize,
    defaultI8,
    defaultI16,
    defaultI32,
    defaultI64,
    defaultIsize,
    defaultF32,
    defaultF64,
    defaultBool,
    defaultStr,
    TimestampUtc,
    OwnedString,
} from "./defaults.cp";

export {
    parseNumberStr,
    convertF64ToNumber,
    deserializeNumberFromString,
    deserializeNumberFromJson,
    deserializeOptionNumberFromString,
    deserializeBoolFromAnything,
    deserializeBoolFromJson,
    formatNumberToString,
    deserializeStringFromNumber,
    deserializeDatetimeUtcFromMilliseconds,
    deserializeDatetimeUtcFromSeconds,
    deserializeJsonPrimitive,
    deserializeDefaultFromNull,
    deserializeDefaultFromEmptyObject,
    deserializeToTypeOrFallback,
    deserializeToTypeOrNone,
    TypeOrLossyString,
    deserializeToTypeOrStringLossy,
} from "./field_attributes.cp";

export {
    PatternKind,
    Pattern,
    VecResult,
    StringOrVecToVec,
    deserializeVecFromStringOrVec,
    strSlicesEq,
} from "./string_or_vec.cp";

export {
    getFieldCaseInsensitive,
    countFieldCaseInsensitive,
    hasFieldCaseInsensitive,
    deserializeStructCaseInsensitive,
    deserializeStructCaseInsensitiveFromJson,
    enumFromI64,
    deserializeEnumFromNumber,
    deserializeEnumFromNumberOrName,
    serializeEnumToNumber,
    deserializeEnumFromJson,
} from "./container_attributes.cp";

export {
    serdeIntrospect,
    serdeFieldCount,
    serdeHasField,
    serdeHasFieldIgnoreCase,
    serdeFieldIndex,
    getDefaultSerdeRecord,
} from "./serde_introspection.cp";

export {
    fieldNumberFromString,
    fieldOptionNumberFromString,
    fieldBoolFromAnything,
    fieldBoolOrDefault,
    fieldStringFromNumber,
    fieldDefaultFromNull,
    fieldDefaultFromEmptyObject,
    fieldDatetimeFromMillis,
    fieldDatetimeFromSeconds,
    fieldVecFromStringOrVec,
    fieldToTypeOrNone,
    fieldEnumFromNumber,
    fieldNumberFromStringIgnoreCase,
    fieldBoolFromAnythingIgnoreCase,
} from "./object_helpers.cp";
