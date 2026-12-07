// Type definitions for CP

import { strEq } from "cap:ascii";
export enum JsValueKind {
    undefined_val,
    null_val,
    boolean_val,
    number_val,
    string_val,
    symbol_val,
    object_val,
    array_val,
    regexp_val,
    function_val,
    async_function_val,
    generator_function_val,
    proxy_val
}

export class JsValue {
    kind: JsValueKind,
    custom_to_string_tag: (&[]u8)?,
    has_own_tag: bool,
    frozen_tag: bool,
    fn undef(): JsValue;
    fn nullVal(): JsValue;
    fn boolean(): JsValue;
    fn number(): JsValue;
    fn str(): JsValue;
    fn symbol(): JsValue;
    fn object(): JsValue;
    fn array(): JsValue;
    fn regexp(): JsValue;
    fn func(): JsValue;
    fn asyncFunc(): JsValue;
    fn generatorFunc(): JsValue;
    fn proxy(): JsValue;
    fn withToStringTag(kind: JsValueKind, tag: &[]u8, has_own: bool, frozen: bool): JsValue;
}

export fn intrinsicToStringTag(kind: JsValueKind): &[]u8;
export fn objectToString(value: JsValue): &[]u8;
export fn getRawTag(value: &mut JsValue): &[]u8;
export fn baseGetTag(value: JsValue): &[]u8;
export fn isObject(value: JsValue): bool;
export fn isFunctionTag(tag: &[]u8): bool;
export fn isFunction(value: JsValue): bool;
export fn isFnType(comptime T: type): bool;
