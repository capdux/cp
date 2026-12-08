const std = @import("std");

pub enum JsValueKind {
    Undefined,
    Null,
    Boolean,
    Number,
    String,
    Symbol,
    BigInt,
    Array,
    Object,
    Function,
    AsyncFunction,
    GeneratorFunction,
    GeneratorObject,
    RegExp,
    Date,
    Error,
    Buffer,
    Promise,
    Arguments,
    Map,
    Set,
    WeakMap,
    WeakSet,
    MapIterator,
    SetIterator,
    ArrayBuffer,
    SharedArrayBuffer,
    DataView,
    Int8Array,
    Uint8Array,
    Uint8ClampedArray,
    Int16Array,
    Uint16Array,
    Int32Array,
    Uint32Array,
    Float32Array,
    Float64Array,
    BigInt64Array,
    BigUint64Array,
    BoxedNumber,
    BoxedString,
    BoxedBoolean,
    BoxedBigInt,
    BoxedSymbol,
    WebAssemblyModule,
}

pub struct JsProp {
    pub key: []const u8,
    pub value: JsValue,
    pub enumerable: bool = true,
    pub has_getter: bool = false,
    pub has_setter: bool = false,
}

pub struct JsValue {
    pub kind: JsValueKind = JsValueKind.Undefined,
    pub id: usize = 0,
    pub bool_val: bool = false,
    pub num_val: f64 = 0.0,
    pub str_val: []const u8 = "",
    pub name_val: []const u8 = "",
    pub items: []const JsValue = &.{},
    pub props: []const JsProp = &.{},
    pub bytes: []const u8 = &.{},

    pub static fn undef(): JsValue { return JsValue{ kind: JsValueKind.Undefined }; }
    pub static fn nullVal(): JsValue { return JsValue{ kind: JsValueKind.Null }; }
    pub static fn boolean(v: bool): JsValue { return JsValue{ kind: JsValueKind.Boolean, bool_val: v }; }
    pub static fn number(v: f64): JsValue { return JsValue{ kind: JsValueKind.Number, num_val: v }; }
    pub static fn string(s: []const u8): JsValue { return JsValue{ kind: JsValueKind.String, str_val: s }; }
    pub static fn symbol(desc: []const u8): JsValue { return JsValue{ kind: JsValueKind.Symbol, str_val: desc }; }
    pub static fn regexp(pattern: []const u8): JsValue { return JsValue{ kind: JsValueKind.RegExp, str_val: pattern }; }
    pub static fn date(str: []const u8): JsValue { return JsValue{ kind: JsValueKind.Date, str_val: str }; }
    pub static fn errVal(name: []const u8, msg: []const u8): JsValue {
        return JsValue{ kind: JsValueKind.Error, name_val: name, str_val: msg };
    }
    pub static fn func(name: []const u8): JsValue { return JsValue{ kind: JsValueKind.Function, name_val: name }; }
    pub static fn array(id: usize, items: []const JsValue): JsValue {
        return JsValue{ kind: JsValueKind.Array, id: id, items: items };
    }
    pub static fn object(id: usize, props: []const JsProp): JsValue {
        return JsValue{ kind: JsValueKind.Object, id: id, props: props };
    }
    pub static fn buffer(bytes: []const u8): JsValue {
        return JsValue{ kind: JsValueKind.Buffer, bytes: bytes };
    }
}

// --- Core util type predicates ---

pub fn isArray(v: JsValue): bool { return v.kind == JsValueKind.Array; }
pub fn isBoolean(v: JsValue): bool { return v.kind == JsValueKind.Boolean; }
pub fn isNull(v: JsValue): bool { return v.kind == JsValueKind.Null; }
pub fn isNullOrUndefined(v: JsValue): bool { return v.kind == JsValueKind.Null || v.kind == JsValueKind.Undefined; }
pub fn isNumber(v: JsValue): bool { return v.kind == JsValueKind.Number; }
pub fn isString(v: JsValue): bool { return v.kind == JsValueKind.String; }
pub fn isSymbol(v: JsValue): bool { return v.kind == JsValueKind.Symbol; }
pub fn isUndefined(v: JsValue): bool { return v.kind == JsValueKind.Undefined; }
pub fn isRegExp(v: JsValue): bool { return v.kind == JsValueKind.RegExp; }
pub fn isDate(v: JsValue): bool { return v.kind == JsValueKind.Date; }
pub fn isError(v: JsValue): bool { return v.kind == JsValueKind.Error; }
pub fn isNativeError(v: JsValue): bool { return v.kind == JsValueKind.Error; }
pub fn isBuffer(v: JsValue): bool { return v.kind == JsValueKind.Buffer; }

pub fn isFunction(v: JsValue): bool {
    return v.kind == JsValueKind.Function ||
        v.kind == JsValueKind.AsyncFunction ||
        v.kind == JsValueKind.GeneratorFunction;
}

pub fn isPrimitive(v: JsValue): bool {
    return v.kind == JsValueKind.Null ||
        v.kind == JsValueKind.Boolean ||
        v.kind == JsValueKind.Number ||
        v.kind == JsValueKind.String ||
        v.kind == JsValueKind.Symbol ||
        v.kind == JsValueKind.BigInt ||
        v.kind == JsValueKind.Undefined;
}

pub fn isObject(v: JsValue): bool {
    return !isPrimitive(v) && !isFunction(v);
}

// --- util.types.* predicates (Node.js support/types.js parity) ---

pub fn isArgumentsObject(v: JsValue): bool { return v.kind == JsValueKind.Arguments; }
pub fn isGeneratorFunction(v: JsValue): bool { return v.kind == JsValueKind.GeneratorFunction; }
pub fn isAsyncFunction(v: JsValue): bool { return v.kind == JsValueKind.AsyncFunction; }
pub fn isGeneratorObject(v: JsValue): bool { return v.kind == JsValueKind.GeneratorObject; }
pub fn isPromise(v: JsValue): bool { return v.kind == JsValueKind.Promise; }
pub fn isMap(v: JsValue): bool { return v.kind == JsValueKind.Map; }
pub fn isSet(v: JsValue): bool { return v.kind == JsValueKind.Set; }
pub fn isWeakMap(v: JsValue): bool { return v.kind == JsValueKind.WeakMap; }
pub fn isWeakSet(v: JsValue): bool { return v.kind == JsValueKind.WeakSet; }
pub fn isMapIterator(v: JsValue): bool { return v.kind == JsValueKind.MapIterator; }
pub fn isSetIterator(v: JsValue): bool { return v.kind == JsValueKind.SetIterator; }
pub fn isArrayBuffer(v: JsValue): bool { return v.kind == JsValueKind.ArrayBuffer; }
pub fn isSharedArrayBuffer(v: JsValue): bool { return v.kind == JsValueKind.SharedArrayBuffer; }
pub fn isDataView(v: JsValue): bool { return v.kind == JsValueKind.DataView; }
pub fn isWebAssemblyCompiledModule(v: JsValue): bool { return v.kind == JsValueKind.WebAssemblyModule; }

pub fn isInt8Array(v: JsValue): bool { return v.kind == JsValueKind.Int8Array; }
pub fn isUint8Array(v: JsValue): bool { return v.kind == JsValueKind.Uint8Array || v.kind == JsValueKind.Buffer; }
pub fn isUint8ClampedArray(v: JsValue): bool { return v.kind == JsValueKind.Uint8ClampedArray; }
pub fn isInt16Array(v: JsValue): bool { return v.kind == JsValueKind.Int16Array; }
pub fn isUint16Array(v: JsValue): bool { return v.kind == JsValueKind.Uint16Array; }
pub fn isInt32Array(v: JsValue): bool { return v.kind == JsValueKind.Int32Array; }
pub fn isUint32Array(v: JsValue): bool { return v.kind == JsValueKind.Uint32Array; }
pub fn isFloat32Array(v: JsValue): bool { return v.kind == JsValueKind.Float32Array; }
pub fn isFloat64Array(v: JsValue): bool { return v.kind == JsValueKind.Float64Array; }
pub fn isBigInt64Array(v: JsValue): bool { return v.kind == JsValueKind.BigInt64Array; }
pub fn isBigUint64Array(v: JsValue): bool { return v.kind == JsValueKind.BigUint64Array; }

pub fn whichTypedArray(v: JsValue): ([]const u8)? {
    if (v.kind == JsValueKind.Int8Array) return "Int8Array";
    if (v.kind == JsValueKind.Uint8Array || v.kind == JsValueKind.Buffer) return "Uint8Array";
    if (v.kind == JsValueKind.Uint8ClampedArray) return "Uint8ClampedArray";
    if (v.kind == JsValueKind.Int16Array) return "Int16Array";
    if (v.kind == JsValueKind.Uint16Array) return "Uint16Array";
    if (v.kind == JsValueKind.Int32Array) return "Int32Array";
    if (v.kind == JsValueKind.Uint32Array) return "Uint32Array";
    if (v.kind == JsValueKind.Float32Array) return "Float32Array";
    if (v.kind == JsValueKind.Float64Array) return "Float64Array";
    if (v.kind == JsValueKind.BigInt64Array) return "BigInt64Array";
    if (v.kind == JsValueKind.BigUint64Array) return "BigUint64Array";
    return null;
}

pub fn isTypedArray(v: JsValue): bool {
    return whichTypedArray(v) != null;
}

pub fn isArrayBufferView(v: JsValue): bool {
    return isTypedArray(v) || isDataView(v);
}

pub fn isAnyArrayBuffer(v: JsValue): bool {
    return isArrayBuffer(v) || isSharedArrayBuffer(v);
}

pub fn isNumberObject(v: JsValue): bool { return v.kind == JsValueKind.BoxedNumber; }
pub fn isStringObject(v: JsValue): bool { return v.kind == JsValueKind.BoxedString; }
pub fn isBooleanObject(v: JsValue): bool { return v.kind == JsValueKind.BoxedBoolean; }
pub fn isBigIntObject(v: JsValue): bool { return v.kind == JsValueKind.BoxedBigInt; }
pub fn isSymbolObject(v: JsValue): bool { return v.kind == JsValueKind.BoxedSymbol; }

pub fn isBoxedPrimitive(v: JsValue): bool {
    return isNumberObject(v) || isStringObject(v) || isBooleanObject(v) ||
        isBigIntObject(v) || isSymbolObject(v);
}

pub fn objectToStringTag(v: JsValue): []const u8 {
    if (v.kind == JsValueKind.Undefined) return "[object Undefined]";
    if (v.kind == JsValueKind.Null) return "[object Null]";
    if (v.kind == JsValueKind.Boolean || v.kind == JsValueKind.BoxedBoolean) return "[object Boolean]";
    if (v.kind == JsValueKind.Number || v.kind == JsValueKind.BoxedNumber) return "[object Number]";
    if (v.kind == JsValueKind.String || v.kind == JsValueKind.BoxedString) return "[object String]";
    if (v.kind == JsValueKind.Symbol || v.kind == JsValueKind.BoxedSymbol) return "[object Symbol]";
    if (v.kind == JsValueKind.BigInt || v.kind == JsValueKind.BoxedBigInt) return "[object BigInt]";
    if (v.kind == JsValueKind.Array) return "[object Array]";
    if (v.kind == JsValueKind.Function) return "[object Function]";
    if (v.kind == JsValueKind.AsyncFunction) return "[object AsyncFunction]";
    if (v.kind == JsValueKind.GeneratorFunction) return "[object GeneratorFunction]";
    if (v.kind == JsValueKind.GeneratorObject) return "[object Generator]";
    if (v.kind == JsValueKind.RegExp) return "[object RegExp]";
    if (v.kind == JsValueKind.Date) return "[object Date]";
    if (v.kind == JsValueKind.Error) return "[object Error]";
    if (v.kind == JsValueKind.Promise) return "[object Promise]";
    if (v.kind == JsValueKind.Arguments) return "[object Arguments]";
    if (v.kind == JsValueKind.Map) return "[object Map]";
    if (v.kind == JsValueKind.Set) return "[object Set]";
    if (v.kind == JsValueKind.WeakMap) return "[object WeakMap]";
    if (v.kind == JsValueKind.WeakSet) return "[object WeakSet]";
    if (v.kind == JsValueKind.MapIterator) return "[object Map Iterator]";
    if (v.kind == JsValueKind.SetIterator) return "[object Set Iterator]";
    if (v.kind == JsValueKind.ArrayBuffer) return "[object ArrayBuffer]";
    if (v.kind == JsValueKind.SharedArrayBuffer) return "[object SharedArrayBuffer]";
    if (v.kind == JsValueKind.DataView) return "[object DataView]";
    if (v.kind == JsValueKind.WebAssemblyModule) return "[object WebAssembly.Module]";
    if (ta := whichTypedArray(v)) {
        if (std.mem.eql(u8, ta, "Int8Array")) return "[object Int8Array]";
        if (std.mem.eql(u8, ta, "Uint8Array")) return "[object Uint8Array]";
        if (std.mem.eql(u8, ta, "Uint8ClampedArray")) return "[object Uint8ClampedArray]";
        if (std.mem.eql(u8, ta, "Int16Array")) return "[object Int16Array]";
        if (std.mem.eql(u8, ta, "Uint16Array")) return "[object Uint16Array]";
        if (std.mem.eql(u8, ta, "Int32Array")) return "[object Int32Array]";
        if (std.mem.eql(u8, ta, "Uint32Array")) return "[object Uint32Array]";
        if (std.mem.eql(u8, ta, "Float32Array")) return "[object Float32Array]";
        if (std.mem.eql(u8, ta, "Float64Array")) return "[object Float64Array]";
        if (std.mem.eql(u8, ta, "BigInt64Array")) return "[object BigInt64Array]";
        if (std.mem.eql(u8, ta, "BigUint64Array")) return "[object BigUint64Array]";
    }
    return "[object Object]";
}
