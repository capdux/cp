// Source: npm/is-what@5.5.7 (https://github.com/mesqueeb/is-what, MIT) | Upstream LOC: 356 -> CP LOC: 418 (117.4%)
const std = @import("std");
import { JsonValue, JsonTag, JsonField } from "cap:json";

/// Runtime JavaScript value kind tags matching `Object.prototype.toString.call(v).slice(8, -1)`.
pub enum JsTag {
    Undefined,
    Null,
    Boolean,
    Number,
    BigInt,
    String,
    Symbol,
    Array,
    PlainObject,
    ClassObject,
    Function,
    Date,
    RegExp,
    Map,
    Set,
    WeakMap,
    WeakSet,
    Promise,
    Error,
    Blob,
    File,
}

/// Key-value property entry for structured JS objects.
pub struct JsProp {
    pub key: []const u8 = "",
    pub value: JsValue = .{},
}

/// Runtime value model supporting all JS primitives, built-in objects, class instances, and JSON values.
pub struct JsValue {
    pub tag: JsTag = .Undefined,
    pub bool_val: bool = false,
    pub num_val: f64 = 0.0,
    pub bigint_val: i128 = 0,
    pub str_val: []const u8 = "",
    pub arr_val: []const JsValue = [],
    pub obj_val: []const JsProp = [],
    pub class_name: []const u8 = "Object",
    pub has_symbol_iterator: bool = false,
    pub valid_date: bool = true,

    pub static fn undef(): JsValue {
        return JsValue { tag: .Undefined };
    }

    pub static fn nullVal(): JsValue {
        return JsValue { tag: .Null };
    }

    pub static fn boolean(v: bool): JsValue {
        return JsValue { tag: .Boolean, bool_val: v };
    }

    pub static fn number(v: f64): JsValue {
        return JsValue { tag: .Number, num_val: v };
    }

    pub static fn bigInt(v: i128): JsValue {
        return JsValue { tag: .BigInt, bigint_val: v };
    }

    pub static fn str(v: []const u8): JsValue {
        return JsValue { tag: .String, str_val: v, has_symbol_iterator: true };
    }

    pub static fn symbol(desc: []const u8): JsValue {
        return JsValue { tag: .Symbol, str_val: desc };
    }

    pub static fn array(items: []const JsValue): JsValue {
        return JsValue { tag: .Array, arr_val: items, has_symbol_iterator: true };
    }

    pub static fn plainObject(props: []const JsProp): JsValue {
        return JsValue { tag: .PlainObject, obj_val: props, class_name: "Object" };
    }

    pub static fn classObject(cls: []const u8, props: []const JsProp): JsValue {
        return JsValue { tag: .ClassObject, obj_val: props, class_name: cls };
    }

    pub static fn func(name: []const u8): JsValue {
        return JsValue { tag: .Function, str_val: name };
    }

    pub static fn date(epoch_ms: f64, valid: bool): JsValue {
        return JsValue { tag: .Date, num_val: epoch_ms, valid_date: valid, class_name: "Date" };
    }

    pub static fn regExp(pattern: []const u8): JsValue {
        return JsValue { tag: .RegExp, str_val: pattern, class_name: "RegExp" };
    }

    pub static fn mapVal(entries: []const JsProp): JsValue {
        return JsValue { tag: .Map, obj_val: entries, class_name: "Map", has_symbol_iterator: true };
    }

    pub static fn setVal(items: []const JsValue): JsValue {
        return JsValue { tag: .Set, arr_val: items, class_name: "Set", has_symbol_iterator: true };
    }

    pub static fn weakMap(): JsValue {
        return JsValue { tag: .WeakMap, class_name: "WeakMap" };
    }

    pub static fn weakSet(): JsValue {
        return JsValue { tag: .WeakSet, class_name: "WeakSet" };
    }

    pub static fn promise(): JsValue {
        return JsValue { tag: .Promise, class_name: "Promise" };
    }

    pub static fn errVal(msg: []const u8): JsValue {
        return JsValue { tag: .Error, str_val: msg, class_name: "Error" };
    }

    pub static fn blob(bytes: []const u8): JsValue {
        return JsValue { tag: .Blob, str_val: bytes, class_name: "Blob" };
    }

    pub static fn file(name: []const u8): JsValue {
        return JsValue { tag: .File, str_val: name, class_name: "File" };
    }
}

/// Returns the object type string matching `Object.prototype.toString.call(payload).slice(8, -1)`.
pub fn getType(payload: JsValue): []const u8 {
    return switch (payload.tag) {
        .Undefined => "Undefined",
        .Null => "Null",
        .Boolean => "Boolean",
        .Number => "Number",
        .BigInt => "BigInt",
        .String => "String",
        .Symbol => "Symbol",
        .Array => "Array",
        .PlainObject => "Object",
        .ClassObject => "Object",
        .Function => "Function",
        .Date => "Date",
        .RegExp => "RegExp",
        .Map => "Map",
        .Set => "Set",
        .WeakMap => "WeakMap",
        .WeakSet => "WeakSet",
        .Promise => "Promise",
        .Error => "Error",
        .Blob => "Blob",
        .File => "File",
    };
}

/// Returns whether the payload is `undefined`.
pub fn isUndefined(payload: JsValue): bool {
    return payload.tag == .Undefined;
}

/// Returns whether the payload is `null`.
pub fn isNull(payload: JsValue): bool {
    return payload.tag == .Null;
}

/// Returns whether the payload is `null` or `undefined`.
pub fn isNullOrUndefined(payload: JsValue): bool {
    return isNull(payload) || isUndefined(payload);
}

/// Returns whether the payload is a boolean.
pub fn isBoolean(payload: JsValue): bool {
    return payload.tag == .Boolean;
}

/// Returns whether the payload is a number (excluding `NaN`).
pub fn isNumber(payload: JsValue): bool {
    return payload.tag == .Number && !std.math.isNan(payload.num_val);
}

/// Returns whether the payload is `NaN`.
pub fn isNaNValue(payload: JsValue): bool {
    return payload.tag == .Number && std.math.isNan(payload.num_val);
}

/// Returns whether the payload is a finite integer number.
pub fn isInteger(payload: JsValue): bool {
    if (!isNumber(payload) || !std.math.isFinite(payload.num_val)) return false;
    return @trunc(payload.num_val) == payload.num_val;
}

/// Returns whether the payload is a strictly positive number (`> 0`).
pub fn isPositiveNumber(payload: JsValue): bool {
    return isNumber(payload) && payload.num_val > 0.0;
}

/// Returns whether the payload is a strictly negative number (`< 0`).
pub fn isNegativeNumber(payload: JsValue): bool {
    return isNumber(payload) && payload.num_val < 0.0;
}

/// Returns whether the payload is a strictly positive integer (`> 0`).
pub fn isPositiveInteger(payload: JsValue): bool {
    return isInteger(payload) && payload.num_val > 0.0;
}

/// Returns whether the payload is a strictly negative integer (`< 0`).
pub fn isNegativeInteger(payload: JsValue): bool {
    return isInteger(payload) && payload.num_val < 0.0;
}

/// Returns whether the payload is a BigInt.
pub fn isBigInt(payload: JsValue): bool {
    return payload.tag == .BigInt;
}

/// Returns whether the payload is a string.
pub fn isString(payload: JsValue): bool {
    return payload.tag == .String;
}

/// Returns whether the payload is an empty string (`""`).
pub fn isEmptyString(payload: JsValue): bool {
    return payload.tag == .String && payload.str_val.len == 0;
}

/// Returns whether the payload is a non-empty string.
pub fn isFullString(payload: JsValue): bool {
    return payload.tag == .String && payload.str_val.len > 0;
}

/// Returns whether the payload is a valid hexadecimal string (`^[0-9a-fA-F]+$`).
pub fn isHexDecimal(payload: JsValue): bool {
    if (!isFullString(payload)) return false;
    for (b of payload.str_val) {
        const is_digit = b >= '0' && b <= '9';
        const is_lower = b >= 'a' && b <= 'f';
        const is_upper = b >= 'A' && b <= 'F';
        if (!is_digit && !is_lower && !is_upper) return false;
    }
    return true;
}

/// Returns whether the payload is a Symbol.
pub fn isSymbol(payload: JsValue): bool {
    return payload.tag == .Symbol;
}

/// Returns whether the payload is a JS primitive (`boolean | null | undefined | number | string | symbol | bigint`).
pub fn isPrimitive(payload: JsValue): bool {
    return switch (payload.tag) {
        .Boolean, .Null, .Undefined, .Number, .String, .Symbol, .BigInt => true,
        else => false,
    };
}

/// Returns whether the payload is an Array.
pub fn isArray(payload: JsValue): bool {
    return payload.tag == .Array;
}

/// Returns whether the payload is an empty Array (`[]`).
pub fn isEmptyArray(payload: JsValue): bool {
    return payload.tag == .Array && payload.arr_val.len == 0;
}

/// Returns whether the payload is a non-empty Array.
pub fn isFullArray(payload: JsValue): bool {
    return payload.tag == .Array && payload.arr_val.len > 0;
}

/// Returns whether the payload is a plain JavaScript object (`{}`).
pub fn isPlainObject(payload: JsValue): bool {
    return payload.tag == .PlainObject;
}

/// Alias for `isPlainObject` (matching `is-what` `isObject`).
pub fn isObject(payload: JsValue): bool {
    return isPlainObject(payload);
}

/// Returns whether the payload is a plain object or custom class object (`getType(v) === 'Object'`).
pub fn isAnyObject(payload: JsValue): bool {
    return payload.tag == .PlainObject || payload.tag == .ClassObject;
}

/// Returns whether the payload is object-like (non-primitive, excluding functions).
pub fn isObjectLike(payload: JsValue): bool {
    return !isPrimitive(payload) && payload.tag != .Function;
}

/// Returns whether the payload is an empty plain object (`{}`).
pub fn isEmptyObject(payload: JsValue): bool {
    return isPlainObject(payload) && payload.obj_val.len == 0;
}

/// Returns whether the payload is a non-empty plain object.
pub fn isFullObject(payload: JsValue): bool {
    return isPlainObject(payload) && payload.obj_val.len > 0;
}

/// Returns whether the payload is a Function.
pub fn isFunction(payload: JsValue): bool {
    return payload.tag == .Function;
}

/// Returns whether the payload is a valid Date instance.
pub fn isDate(payload: JsValue): bool {
    return payload.tag == .Date && payload.valid_date && !std.math.isNan(payload.num_val);
}

/// Returns whether the payload is a RegExp instance.
pub fn isRegExp(payload: JsValue): bool {
    return payload.tag == .RegExp;
}

/// Returns whether the payload is a Map instance.
pub fn isMap(payload: JsValue): bool {
    return payload.tag == .Map;
}

/// Returns whether the payload is a Set instance.
pub fn isSet(payload: JsValue): bool {
    return payload.tag == .Set;
}

/// Returns whether the payload is a WeakMap instance.
pub fn isWeakMap(payload: JsValue): bool {
    return payload.tag == .WeakMap;
}

/// Returns whether the payload is a WeakSet instance.
pub fn isWeakSet(payload: JsValue): bool {
    return payload.tag == .WeakSet;
}

/// Returns whether the payload is a Promise instance.
pub fn isPromise(payload: JsValue): bool {
    return payload.tag == .Promise;
}

/// Returns whether the payload is an Error instance.
pub fn isError(payload: JsValue): bool {
    return payload.tag == .Error;
}

/// Returns whether the payload is a Blob instance.
pub fn isBlob(payload: JsValue): bool {
    return payload.tag == .Blob || payload.tag == .File;
}

/// Returns whether the payload is a File instance.
pub fn isFile(payload: JsValue): bool {
    return payload.tag == .File;
}

/// Returns whether the payload implements the iterable protocol (`Symbol.iterator`).
pub fn isIterable(payload: JsValue): bool {
    return payload.has_symbol_iterator;
}

/// Returns whether the payload's runtime type matches `type_name` (equivalent to `isType(payload, Type)`).
pub fn isType(payload: JsValue, type_name: []const u8): bool {
    return std.mem.eql(u8, getType(payload), type_name);
}

/// Returns whether the payload is an instance of the named class/constructor.
pub fn isInstanceOf(payload: JsValue, ctor_name: []const u8): bool {
    if (isPrimitive(payload)) return false;
    if (std.mem.eql(u8, ctor_name, "Object")) return true;
    if (std.mem.eql(u8, ctor_name, "Blob") && payload.tag == .File) return true;
    return std.mem.eql(u8, payload.class_name, ctor_name) || std.mem.eql(u8, getType(payload), ctor_name);
}

/// Returns whether `payload` matches at least one runtime type name in `type_names`.
pub fn isOneOf(payload: JsValue, type_names: []const []const u8): bool {
    const actual = getType(payload);
    for (t of type_names) {
        if (std.mem.eql(u8, actual, t)) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Direct `cap:json` (`JsonValue`) Type Predicates
// ---------------------------------------------------------------------------

pub fn getJsonType(v: JsonValue): []const u8 {
    return switch (v.tag) {
        .Null => "Null",
        .Bool => "Boolean",
        .Number => "Number",
        .String => "String",
        .Array => "Array",
        .Object => "Object",
    };
}

pub fn isJsonNull(v: JsonValue): bool { return v.tag == .Null; }
pub fn isJsonBoolean(v: JsonValue): bool { return v.tag == .Bool; }
pub fn isJsonNumber(v: JsonValue): bool { return v.tag == .Number && !std.math.isNan(v.num_val); }
pub fn isJsonString(v: JsonValue): bool { return v.tag == .String; }
pub fn isJsonEmptyString(v: JsonValue): bool { return v.tag == .String && v.str_val.len == 0; }
pub fn isJsonFullString(v: JsonValue): bool { return v.tag == .String && v.str_val.len > 0; }
pub fn isJsonArray(v: JsonValue): bool { return v.tag == .Array; }
pub fn isJsonEmptyArray(v: JsonValue): bool { return v.tag == .Array && v.arr_val.len == 0; }
pub fn isJsonFullArray(v: JsonValue): bool { return v.tag == .Array && v.arr_val.len > 0; }
pub fn isJsonPlainObject(v: JsonValue): bool { return v.tag == .Object; }
pub fn isJsonEmptyObject(v: JsonValue): bool { return v.tag == .Object && v.obj_val.len == 0; }
pub fn isJsonFullObject(v: JsonValue): bool { return v.tag == .Object && v.obj_val.len > 0; }
pub fn isJsonPrimitive(v: JsonValue): bool {
    return v.tag == .Null || v.tag == .Bool || v.tag == .Number || v.tag == .String;
}
