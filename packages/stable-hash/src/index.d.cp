// Type definitions for CP

export class ObjectEntry {
    key: &[]u8,
    value: Value,
}

export class ArrayValue {
    id: usize,
    items: &[]Value,
}

export class ObjectValue {
    id: usize,
    entries: &[]ObjectEntry,
}

export union Value {
    Undefined: void,
    Null: void,
    Bool: bool,
    Int: i64,
    Float: f64,
    String: &[]u8,
    DateIso: (&[]u8)?,
    RegExp: &[]u8,
    Symbol: &[]u8,
    Array: ArrayValue,
    Object: ObjectValue,
    Opaque: usize,
    fn undef(): Value;
    fn nil(): Value;
    fn fromBool(b: bool): Value;
    fn fromInt(n: i64): Value;
    fn fromFloat(n: f64): Value;
    fn fromString(s: &[]u8): Value;
    fn fromDateIso(iso: (&[]u8)?): Value;
    fn fromRegExp(re: &[]u8): Value;
    fn fromSymbol(desc: &[]u8): Value;
    fn fromArray(items: &[]Value): Value;
    fn fromArrayWithId(id: usize, items: &[]Value): Value;
    fn fromObject(entries: &[]ObjectEntry): Value;
    fn fromObjectWithId(id: usize, entries: &[]ObjectEntry): Value;
    fn fromOpaque(id: usize): Value;
}

export class CacheEntry {
    id: usize,
    hash: []u8,
}

export class StableHasher {
    allocator: std.mem.Allocator,
    counter: usize,
    table: std.ArrayList(CacheEntry),
    fn init(allocator: std.mem.Allocator): StableHasher;
    fn deinit(_: auto);
    fn lookup(id: usize): (&[]u8)?;
    fn store(_: auto, id: usize, hash_slice: &[]u8): !void;
    fn hash(_: auto, val: Value): ![]u8;
}

export fn isUndefined(val: Value): bool;
export fn sortIndicesByKey(entries: &[]ObjectEntry, indices: []usize);
export fn jsonStringify(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn stableHash(allocator: std.mem.Allocator, val: Value): ![]u8;
