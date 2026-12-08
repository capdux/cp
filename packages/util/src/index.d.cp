// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
import { JsValueKind, JsProp, JsValue, isArray, isBoolean, isNull, isNullOrUndefined, isNumber, isString, isSymbol, isUndefined, isRegExp, isDate, isError, isNativeError, isBuffer, isFunction, isPrimitive, isObject, isArgumentsObject, isGeneratorFunction, isAsyncFunction, isGeneratorObject, isPromise, isMap, isSet, isWeakMap, isWeakSet, isMapIterator, isSetIterator, isArrayBuffer, isSharedArrayBuffer, isDataView, isWebAssemblyCompiledModule, isInt8Array, isUint8Array, isUint8ClampedArray, isInt16Array, isUint16Array, isInt32Array, isUint32Array, isFloat32Array, isFloat64Array, isBigInt64Array, isBigUint64Array, whichTypedArray, isTypedArray, isArrayBufferView, isAnyArrayBuffer, isNumberObject, isStringObject, isBooleanObject, isBigIntObject, isSymbolObject, isBoxedPrimitive, objectToStringTag } from "./types.cp";
import { ColorPair, InspectOptions, getColorCode, getStyleColor, stylize, escapeSingleQuoted, formatNumberAlloc, formatError, inspect } from "./inspect.cp";
export fn valueToString(allocator: std.mem.Allocator, v: JsValue): ![]u8;
export fn valueToJson(allocator: std.mem.Allocator, v: JsValue, seen: &mut std.ArrayList(usize)): ![]u8;
export fn format(allocator: std.mem.Allocator, args: &[]JsValue): ![]u8;
export fn matchWildcardCI(pattern: &[]u8, text: &[]u8): bool;
export fn debuglogEnabled(node_debug_env: &[]u8, section: &[]u8): bool;
export fn formatDebuglog(allocator: std.mem.Allocator, node_debug_env: &[]u8, section: &[]u8, pid: u32, args: &[]JsValue): !([]u8)?;
export class DeprecateGuard {
    msg: &[]u8,
    warned: bool,
    no_deprecation: bool,
    throw_deprecation: bool,
    fn invoke(_: auto): !(&[]u8)?;
}

export fn timestamp(allocator: std.mem.Allocator, day: u8, month_zero_indexed: u8, hour: u8, minute: u8, second: u8): ![]u8;
export fn extendProps(allocator: std.mem.Allocator, origin: &[]JsProp, add: &[]JsProp): ![]JsProp;
export fn callbackifyWrapReason(reason: (&[]u8)?): &[]u8;
