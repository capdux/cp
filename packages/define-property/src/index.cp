// Source: npm/define-property@2.0.2 (https://github.com/jonschlinkert/define-property, MIT) | Upstream LOC: 38 -> CP LOC: 44 (115.8%)
const std = @import("std");
import { JsType, PropEntry, isObject, isDescriptor } from "is-descriptor";
export { JsType, PropEntry, isObject, isDescriptor };

pub const DefineError = error { ExpectedObject, ExpectedStringKey, OutOfSpace };

pub struct PropertyDescriptor {
    value_type: JsType = .undefined_val,
    value_str: []const u8 = "",
    configurable: bool = true,
    enumerable: bool = false,
    writable: bool = true,
}

pub struct DefinedProp { key: []const u8, desc: PropertyDescriptor }

pub struct TargetObject {
    kind: JsType,
    props: [32]DefinedProp = undefined,
    len: usize = 0,
    pub static fn init(kind: JsType): TargetObject { return TargetObject { kind: kind }; }
    pub fn get(key: []const u8): PropertyDescriptor? {
        for (i of 0.._.len) { if (std.mem.eql(u8, _.props[i].key, key)) return _.props[i].desc; }
        return null;
    }
}

pub fn defineProperty(obj: *TargetObject, key: ([]const u8)?, val_type: JsType, val_str: []const u8, desc_entries: ([]const PropEntry)?, desc_val: PropertyDescriptor?): void ! DefineError {
    if (!isObject(obj.kind) && obj.kind != .function_val && obj.kind != .array_val) return DefineError.ExpectedObject;
    const k = key ?? return DefineError.ExpectedStringKey;
    let desc = PropertyDescriptor { value_type: val_type, value_str: val_str, configurable: true, enumerable: false, writable: true };
    if (entries := desc_entries) {
        if (isDescriptor(entries)) {
            if (dv := desc_val) { desc = dv; }
        }
    }
    for (i of 0..obj.len) {
        if (std.mem.eql(u8, obj.props[i].key, k)) { obj.props[i].desc = desc; return; }
    }
    if (obj.len >= obj.props.len) return DefineError.OutOfSpace;
    obj.props[obj.len] = DefinedProp { key: k, desc: desc };
    obj.len += 1;
}
