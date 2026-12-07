// Type definitions for CP

import { JsonValue, JsonTag, JsonField } from "cap:json";
export enum JsTag {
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
    File
}

export class JsProp {
    key: &[]u8,
    value: JsValue,
}

export class JsValue {
    tag: JsTag,
    bool_val: bool,
    num_val: f64,
    bigint_val: i128,
    str_val: &[]u8,
    arr_val: &[]JsValue,
    obj_val: &[]JsProp,
    class_name: &[]u8,
    has_symbol_iterator: bool,
    valid_date: bool,
    fn undef(): JsValue;
    fn nullVal(): JsValue;
    fn boolean(v: bool): JsValue;
    fn number(v: f64): JsValue;
    fn bigInt(v: i128): JsValue;
    fn str(v: &[]u8): JsValue;
    fn symbol(desc: &[]u8): JsValue;
    fn array(items: &[]JsValue): JsValue;
    fn plainObject(props: &[]JsProp): JsValue;
    fn classObject(cls: &[]u8, props: &[]JsProp): JsValue;
    fn func(name: &[]u8): JsValue;
    fn date(epoch_ms: f64, valid: bool): JsValue;
    fn regExp(pattern: &[]u8): JsValue;
    fn mapVal(entries: &[]JsProp): JsValue;
    fn setVal(items: &[]JsValue): JsValue;
    fn weakMap(): JsValue;
    fn weakSet(): JsValue;
    fn promise(): JsValue;
    fn errVal(msg: &[]u8): JsValue;
    fn blob(bytes: &[]u8): JsValue;
    fn file(name: &[]u8): JsValue;
}

export fn getType(payload: JsValue): &[]u8;
export fn isUndefined(payload: JsValue): bool;
export fn isNull(payload: JsValue): bool;
export fn isNullOrUndefined(payload: JsValue): bool;
export fn isBoolean(payload: JsValue): bool;
export fn isNumber(payload: JsValue): bool;
export fn isNaNValue(payload: JsValue): bool;
export fn isInteger(payload: JsValue): bool;
export fn isPositiveNumber(payload: JsValue): bool;
export fn isNegativeNumber(payload: JsValue): bool;
export fn isPositiveInteger(payload: JsValue): bool;
export fn isNegativeInteger(payload: JsValue): bool;
export fn isBigInt(payload: JsValue): bool;
export fn isString(payload: JsValue): bool;
export fn isEmptyString(payload: JsValue): bool;
export fn isFullString(payload: JsValue): bool;
export fn isHexDecimal(payload: JsValue): bool;
export fn isSymbol(payload: JsValue): bool;
export fn isPrimitive(payload: JsValue): bool;
export fn isArray(payload: JsValue): bool;
export fn isEmptyArray(payload: JsValue): bool;
export fn isFullArray(payload: JsValue): bool;
export fn isPlainObject(payload: JsValue): bool;
export fn isObject(payload: JsValue): bool;
export fn isAnyObject(payload: JsValue): bool;
export fn isObjectLike(payload: JsValue): bool;
export fn isEmptyObject(payload: JsValue): bool;
export fn isFullObject(payload: JsValue): bool;
export fn isFunction(payload: JsValue): bool;
export fn isDate(payload: JsValue): bool;
export fn isRegExp(payload: JsValue): bool;
export fn isMap(payload: JsValue): bool;
export fn isSet(payload: JsValue): bool;
export fn isWeakMap(payload: JsValue): bool;
export fn isWeakSet(payload: JsValue): bool;
export fn isPromise(payload: JsValue): bool;
export fn isError(payload: JsValue): bool;
export fn isBlob(payload: JsValue): bool;
export fn isFile(payload: JsValue): bool;
export fn isIterable(payload: JsValue): bool;
export fn isType(payload: JsValue, type_name: &[]u8): bool;
export fn isInstanceOf(payload: JsValue, ctor_name: &[]u8): bool;
export fn isOneOf(payload: JsValue, type_names: &[]&[]u8): bool;
export fn getJsonType(v: JsonValue): &[]u8;
export fn isJsonNull(v: JsonValue): bool;
export fn isJsonBoolean(v: JsonValue): bool;
export fn isJsonNumber(v: JsonValue): bool;
export fn isJsonString(v: JsonValue): bool;
export fn isJsonEmptyString(v: JsonValue): bool;
export fn isJsonFullString(v: JsonValue): bool;
export fn isJsonArray(v: JsonValue): bool;
export fn isJsonEmptyArray(v: JsonValue): bool;
export fn isJsonFullArray(v: JsonValue): bool;
export fn isJsonPlainObject(v: JsonValue): bool;
export fn isJsonEmptyObject(v: JsonValue): bool;
export fn isJsonFullObject(v: JsonValue): bool;
export fn isJsonPrimitive(v: JsonValue): bool;
