// Type definitions for CP

export enum JsValue {
    undefined_val,
    null_val,
    boolean,
    number,
    string
}

export fn isUndefined(value: JsValue): bool;
export fn isUndefinedOpt(comptime T: type, value: T?): bool;
export fn isDefined(value: JsValue): bool;
