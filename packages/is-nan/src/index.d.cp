// Type definitions for CP

import { JsonValue } from "cap:json";
export union JsValue {
    number: f64,
    string: &[]u8,
    boolean: bool,
    null_val: void,
    undefined_val: void,
    object_val: void,
}

export fn isNaN(value: f64): bool;
export fn isNaNF32(value: f32): bool;
export fn isNaNValue(value: JsValue): bool;
export fn isNaNJson(value: JsonValue): bool;
export fn implementation(value: f64): bool;
export fn getPolyfill(): IsNaNFn;
export fn shim(): IsNaNFn;
