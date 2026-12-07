// Type definitions for CP

export class ClassEntry {
    key: &[]u8,
    enabled: bool,
}

export union ClassValue {
    none: void,
    str: &[]u8,
    integer: i64,
    float: f64,
    array: &[]ClassValue,
    object: &[]ClassEntry,
    fn nullVal(): ClassValue;
    fn fromStr(s: &[]u8): ClassValue;
    fn fromInt(n: i64): ClassValue;
    fn fromFloat(f: f64): ClassValue;
    fn fromArray(items: &[]ClassValue): ClassValue;
    fn fromObject(entries: &[]ClassEntry): ClassValue;
}

export fn appendClass(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), names: ClassValue): void ! std.mem.Allocator.Error;
export fn cc(allocator: std.mem.Allocator, names: ClassValue): ![]u8;
export fn classcat(allocator: std.mem.Allocator, names: ClassValue): ![]u8;
export fn ccArray(allocator: std.mem.Allocator, items: &[]ClassValue): ![]u8;
export fn ccObject(allocator: std.mem.Allocator, entries: &[]ClassEntry): ![]u8;
