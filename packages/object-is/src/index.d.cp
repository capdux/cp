// Type definitions for CP

export fn numberIsNaN(value: f64): bool;
export fn numberIsNaN32(value: f32): bool;
export fn isF64(a: f64, b: f64): bool;
export fn isF32(a: f32, b: f32): bool;
export fn isI64(a: i64, b: i64): bool;
export fn isBool(a: bool, b: bool): bool;
export fn isString(a: &[]u8, b: &[]u8): bool;
export fn implementation(a: JsValue, b: JsValue): bool;
export fn is(a: JsValue, b: JsValue): bool;
export fn getPolyfill(): ObjectIsFn;
export fn shim(): ObjectIsFn;
export fn autoShim(): ObjectIsFn;
export class ObjectIs {
    fn call(a: JsValue, b: JsValue): bool;
    fn impl(a: JsValue, b: JsValue): bool;
    fn polyfill(): ObjectIsFn;
    fn installShim(): ObjectIsFn;
}

