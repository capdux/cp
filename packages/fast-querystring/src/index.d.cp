// Type definitions for CP

export fn appendHexByte(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), byte: u8): !void;
export fn encodeString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn hexVal(ch: u8): u8?;
export fn fastDecode(allocator: std.mem.Allocator, input: &[]u8): !([]u8)?;
export fn replacePlusWithSpace(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export class ParsedEntry {
    key: []u8,
    values: std.ArrayListUnmanaged([]u8),
    fn isArray(): bool;
    fn first(): (&[]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParsedQuery {
    entries: std.ArrayListUnmanaged(ParsedEntry),
    fn init(): ParsedQuery;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn get(key: &[]u8): (&[]u8)?;
    fn getAll(key: &[]u8): &[][]u8;
    fn has(key: &[]u8): bool;
    fn insertOwned(_: auto, allocator: std.mem.Allocator, key: []u8, value: []u8): !void;
}

export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedQuery;
export enum PrimitiveKind {
    str,
    int,
    float,
    boolean,
    nullVal
}

export class PrimitiveValue {
    kind: PrimitiveKind,
    strVal: &[]u8,
    intVal: i64,
    floatVal: f64,
    boolVal: bool,
    fn fromString(s: &[]u8): PrimitiveValue;
    fn fromInt(n: i64): PrimitiveValue;
    fn fromFloat(f: f64): PrimitiveValue;
    fn fromBool(b: bool): PrimitiveValue;
    fn fromNull(): PrimitiveValue;
}

export class QueryInputEntry {
    key: &[]u8,
    isArray: bool,
    primitive: PrimitiveValue,
    array: &[]PrimitiveValue,
    fn single(key: &[]u8, val: PrimitiveValue): QueryInputEntry;
    fn many(key: &[]u8, vals: &[]PrimitiveValue): QueryInputEntry;
}

export fn getAsPrimitive(allocator: std.mem.Allocator, value: PrimitiveValue): ![]u8;
export fn stringify(allocator: std.mem.Allocator, entries: &[]QueryInputEntry): ![]u8;
