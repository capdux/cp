// Type definitions for CP

import { strEq } from "cap:ascii";
export enum JsValueKind {
    undefined_val,
    null_val,
    boolean_val,
    number_val,
    string_val,
    object_val,
    array_val,
    arguments_val,
    regexp_val,
    function_val,
    generator_function_val
}

export class JsValue {
    kind: JsValueKind,
    length: f64?,
    has_own_callee: bool,
    callee_enumerable: bool,
    custom_tag: (&[]u8)?,
    fn undef(): JsValue;
    fn nullVal(): JsValue;
    fn boolean(): JsValue;
    fn number(): JsValue;
    fn str(len: usize): JsValue;
    fn object(): JsValue;
    fn array(len: usize): JsValue;
    fn args(len: usize): JsValue;
    fn strictSafariArgs(len: usize): JsValue;
    fn arrayLikeObject(len: f64): JsValue;
    fn customObject(len: f64?, has_own_callee: bool, callee_enumerable: bool, custom_tag: (&[]u8)?): JsValue;
    fn regexp(): JsValue;
    fn func(arity: usize): JsValue;
    fn generatorFunc(arity: usize): JsValue;
}

export fn objectToString(value: JsValue): &[]u8;
export fn hasOwnCallee(value: JsValue): bool;
export fn propertyIsEnumerableCallee(value: JsValue): bool;
export fn isObject(value: JsValue): bool;
export fn isObjectLike(value: JsValue): bool;
export fn isFunction(value: JsValue): bool;
export fn isLength(value: f64?): bool;
export fn isLengthInt(value: i64): bool;
export fn isArrayLike(value: JsValue): bool;
export fn isArrayLikeObject(value: JsValue): bool;
export fn isArguments(value: JsValue): bool;
