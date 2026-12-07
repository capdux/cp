// Type definitions for CP

export enum JsType {
    undefined_val,
    null_val,
    boolean_val,
    number_val,
    string_val,
    function_val,
    object_val,
    array_val
}

export class PropEntry {
    key: &[]u8,
    value_type: JsType,
}

export class NamedDescriptor {
    name: &[]u8,
    entries: &[]PropEntry,
}

export fn isObject(kind: JsType): bool;
export fn isAccessorDescriptor(entries: &[]PropEntry): bool;
export fn isAccessorDescriptorVal(kind: JsType, entries: &[]PropEntry): bool;
export fn isAccessorDescriptorProp(own_props: &[]NamedDescriptor, proto_props: &[]NamedDescriptor, key: &[]u8, check_proto: bool): bool;
