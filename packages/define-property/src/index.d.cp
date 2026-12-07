// Type definitions for CP

import { JsType, PropEntry, isObject, isDescriptor } from "is-descriptor";
export class PropertyDescriptor {
    value_type: JsType,
    value_str: &[]u8,
    configurable: bool,
    enumerable: bool,
    writable: bool,
}

export class DefinedProp {
    key: &[]u8,
    desc: PropertyDescriptor,
}

export class TargetObject {
    kind: JsType,
    props: [32]DefinedProp,
    len: usize,
    fn init(kind: JsType): TargetObject;
    fn get(key: &[]u8): PropertyDescriptor?;
}

export fn defineProperty(obj: &mut TargetObject, key: (&[]u8)?, val_type: JsType, val_str: &[]u8, desc_entries: (&[]PropEntry)?, desc_val: PropertyDescriptor?): void ! DefineError;
