// Type definitions for CP

export class ObjectEntry {
    key: &[]u8,
    value: Value,
}

export class NamedObject {
    name: &[]u8,
    entries: &[]ObjectEntry,
}

export class MapEntry {
    key: Value,
    value: Value,
}

export class FunctionVal {
    name: &[]u8,
    arity: usize,
    body: &[]u8,
    is_native: bool,
}

export fn asciiWeight(code: u8): u16;
export fn compareStrings(a: &[]u8, b: &[]u8): i32;
export fn serializeInto(allocator: std.mem.Allocator, value: Value, no_quotes: bool, out: &mut std.ArrayList(u8)): !void;
export fn serializeObjectEntries(allocator: std.mem.Allocator, obj_name: &[]u8, entries: &[]ObjectEntry, out: &mut std.ArrayList(u8)): !void;
export fn serialize(allocator: std.mem.Allocator, input: Value): ![]u8;
export fn serializeString(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn digest(allocator: std.mem.Allocator, message: &[]u8): ![]u8;
export fn hash(allocator: std.mem.Allocator, input: Value): ![]u8;
export fn objectHash(allocator: std.mem.Allocator, input: Value): ![]u8;
export fn murmurHash(key: &[]u8, seed: u32): u32;
export fn murmurHashValue(allocator: std.mem.Allocator, input: Value, seed: u32): !u32;
export fn isEqual(allocator: std.mem.Allocator, a: Value, b: Value): !bool;
export enum DiffType {
    added,
    removed,
    changed
}

export class DiffEntry {
    key: []u8,
    kind: DiffType,
    old_value: ([]u8)?,
    new_value: ([]u8)?,
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn freeDiffEntries(allocator: std.mem.Allocator, entries: []DiffEntry);
export fn findObjectEntry(entries: &[]ObjectEntry, key: &[]u8): Value?;
export fn diffRecursive(allocator: std.mem.Allocator, v1: Value, v2: Value, key: &[]u8, out: &mut std.ArrayList(DiffEntry)): !void;
export fn diff(allocator: std.mem.Allocator, obj1: Value, obj2: Value): ![]DiffEntry;
