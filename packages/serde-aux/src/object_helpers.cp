// packages/serde-aux/src/object_helpers.cp — Ergonomic JSON object field extractors combining cap:json with serde-aux coercions
const std = @import("std");
import { JsonValue } from "cap:json";
import { SerdeAuxError, AuxResult } from "./error.cp";
import { TimestampUtc, OwnedString } from "./defaults.cp";
import {
    deserializeNumberFromString,
    deserializeOptionNumberFromString,
    deserializeBoolFromAnything,
    deserializeStringFromNumber,
    deserializeDefaultFromNull,
    deserializeDefaultFromEmptyObject,
    deserializeDatetimeUtcFromMilliseconds,
    deserializeDatetimeUtcFromSeconds,
    deserializeToTypeOrNone,
} from "./field_attributes.cp";
import { VecResult, deserializeVecFromStringOrVec } from "./string_or_vec.cp";
import { getFieldCaseInsensitive, deserializeEnumFromNumber } from "./container_attributes.cp";

/// Extract a numeric field from a JSON object (accepting either JSON number or numeric string).
pub fn fieldNumberFromString(comptime T: type, obj: JsonValue, key: []const u8): AuxResult(T) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeNumberFromString(T, val);
    }
    return AuxResult(T).errVal(SerdeAuxError.missingField(key));
}

/// Extract an optional numeric field from a JSON object (missing, null, or "" -> null).
pub fn fieldOptionNumberFromString(comptime T: type, obj: JsonValue, key: []const u8): AuxResult(T?) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeOptionNumberFromString(T, val);
    }
    return AuxResult(T?).okVal(null);
}

/// Extract a boolean field from a JSON object using `deserializeBoolFromAnything`.
pub fn fieldBoolFromAnything(obj: JsonValue, key: []const u8): AuxResult(bool) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeBoolFromAnything(val);
    }
    return AuxResult(bool).errVal(SerdeAuxError.missingField(key));
}

/// Extract a boolean field with a default value when the key is missing or null.
pub fn fieldBoolOrDefault(obj: JsonValue, key: []const u8, default_val: bool): AuxResult(bool) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        if (val.isNull()) return AuxResult(bool).okVal(default_val);
        return deserializeBoolFromAnything(val);
    }
    return AuxResult(bool).okVal(default_val);
}

/// Extract a string field from a JSON object, automatically formatting numeric JSON values to strings.
pub fn fieldStringFromNumber(
    allocator: std.mem.Allocator,
    obj: JsonValue,
    key: []const u8,
): AuxResult(OwnedString) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeStringFromNumber(allocator, val);
    }
    return AuxResult(OwnedString).errVal(SerdeAuxError.missingField(key));
}

/// Extract a field from a JSON object, falling back to `default_val` if missing or null.
pub fn fieldDefaultFromNull(
    comptime T: type,
    obj: JsonValue,
    key: []const u8,
    default_val: T,
): AuxResult(T) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeDefaultFromNull(T, val, default_val);
    }
    return AuxResult(T).okVal(default_val);
}

/// Extract a field from a JSON object, falling back to `default_val` if missing, null, or `{}`.
pub fn fieldDefaultFromEmptyObject(
    comptime T: type,
    obj: JsonValue,
    key: []const u8,
    default_val: T,
): AuxResult(T) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeDefaultFromEmptyObject(T, val, default_val);
    }
    return AuxResult(T).okVal(default_val);
}

/// Extract a `TimestampUtc` field encoded in Unix milliseconds (number or string).
pub fn fieldDatetimeFromMillis(obj: JsonValue, key: []const u8): AuxResult(TimestampUtc) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeDatetimeUtcFromMilliseconds(val);
    }
    return AuxResult(TimestampUtc).errVal(SerdeAuxError.missingField(key));
}

/// Extract a `TimestampUtc` field encoded in Unix seconds (number or string).
pub fn fieldDatetimeFromSeconds(obj: JsonValue, key: []const u8): AuxResult(TimestampUtc) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeDatetimeUtcFromSeconds(val);
    }
    return AuxResult(TimestampUtc).errVal(SerdeAuxError.missingField(key));
}

/// Extract a list field from either a comma-separated string or JSON array.
pub fn fieldVecFromStringOrVec(
    comptime T: type,
    allocator: std.mem.Allocator,
    obj: JsonValue,
    key: []const u8,
): AuxResult(VecResult(T)) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeVecFromStringOrVec(T, allocator, val);
    }
    return AuxResult(VecResult(T)).errVal(SerdeAuxError.missingField(key));
}

/// Extract a typed field or return `null` if missing or conversion fails.
pub fn fieldToTypeOrNone(comptime T: type, obj: JsonValue, key: []const u8): T? {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeToTypeOrNone(T, val);
    }
    return null;
}

/// Extract an enum field encoded as a signed integer discriminant.
pub fn fieldEnumFromNumber(comptime E: type, obj: JsonValue, key: []const u8): AuxResult(E) {
    const val_opt = obj.get(key);
    if (val := val_opt) {
        return deserializeEnumFromNumber(E, val);
    }
    return AuxResult(E).errVal(SerdeAuxError.missingField(key));
}

/// Case-insensitive variant of `fieldNumberFromString`.
pub fn fieldNumberFromStringIgnoreCase(comptime T: type, obj: JsonValue, key: []const u8): AuxResult(T) {
    const val_opt = getFieldCaseInsensitive(obj, key);
    if (val := val_opt) {
        return deserializeNumberFromString(T, val);
    }
    return AuxResult(T).errVal(SerdeAuxError.missingField(key));
}

/// Case-insensitive variant of `fieldBoolFromAnything`.
pub fn fieldBoolFromAnythingIgnoreCase(obj: JsonValue, key: []const u8): AuxResult(bool) {
    const val_opt = getFieldCaseInsensitive(obj, key);
    if (val := val_opt) {
        return deserializeBoolFromAnything(val);
    }
    return AuxResult(bool).errVal(SerdeAuxError.missingField(key));
}
