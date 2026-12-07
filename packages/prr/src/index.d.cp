// Type definitions for CP

import { JsonValue } from "cap:json";
export class DescriptorOptions {
    enumerable: bool,
    configurable: bool,
    writable: bool,
}

export class PropertyDescriptor {
    key: &[]u8,
    value: JsonValue,
    enumerable: bool,
    configurable: bool,
    writable: bool,
}

export fn parseFlags(spec: &[]u8): DescriptorOptions;
export fn makeOptions(value: JsonValue, opts: DescriptorOptions): PropertyDescriptor;
export fn makeOptionsStr(value: JsonValue, spec: &[]u8): PropertyDescriptor;
export class PropertyStore {
    alloc: std.mem.Allocator,
    props: std.ArrayList(PropertyDescriptor),
    fn init(alloc: std.mem.Allocator): PropertyStore;
    fn deinit(_: auto);
    fn define(_: auto, key: &[]u8, value: JsonValue, opts: DescriptorOptions): !void;
    fn get(key: &[]u8): PropertyDescriptor?;
}

export fn prr(store: &mut PropertyStore, key: &[]u8, value: JsonValue, spec: &[]u8): !&mut PropertyStore;
export fn prrOpts(store: &mut PropertyStore, key: &[]u8, value: JsonValue, opts: DescriptorOptions): !&mut PropertyStore;
export fn prrMany(store: &mut PropertyStore, obj: JsonValue, spec: &[]u8): !&mut PropertyStore;
