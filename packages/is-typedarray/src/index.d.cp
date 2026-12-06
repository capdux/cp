// Type definitions for CP

export enum TypedArrayKind {
    Int8Array,
    Int16Array,
    Int32Array,
    Uint8Array,
    Uint8ClampedArray,
    Uint16Array,
    Uint32Array,
    Float32Array,
    Float64Array,
    Other
}

export class JsValue {
    kind: TypedArrayKind,
    to_string_tag: (&[]u8)?,
    fn ofKind(kind: TypedArrayKind): JsValue;
    fn fromTag(tag: &[]u8): JsValue;
    fn other(): JsValue;
    fn objectToString(): &[]u8;
}

export fn isTypedArrayTag(tag: &[]u8): bool;
export fn isStrictTypedArray(arr: JsValue): bool;
export fn isLooseTypedArray(arr: JsValue): bool;
export fn isTypedArray(arr: JsValue): bool;
export fn strict(arr: JsValue): bool;
export fn loose(arr: JsValue): bool;
