// Type definitions for CP

import { JsonValue } from "cap:json";
export class DescriptorFlags {
    configurable: bool,
    enumerable: bool,
    writable: bool,
}

export class DataDescriptor {
    value: JsonValue,
    configurable: bool,
    enumerable: bool,
    writable: bool,
}

export class AccessorDescriptor {
    get: GetterFn?,
    set: SetterFn?,
    configurable: bool,
    enumerable: bool,
}

export fn containsChar(s: &[]u8, ch: u8): bool;
export fn parseDataFlags(flags: (&[]u8)?): DescriptorFlags;
export fn parseAccessorFlags(flags: (&[]u8)?): DescriptorFlags;
export fn d(flags: (&[]u8)?, value: JsonValue): DataDescriptor;
export fn dDefault(value: JsonValue): DataDescriptor;
export fn gs(flags: (&[]u8)?, getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;
export fn gsDefault(getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;
