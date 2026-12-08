// Type definitions for CP

import { isAlnum, isDigit, strEq } from "cap:ascii";
export enum ValueKind {
    undefined_val,
    null_val,
    boolean_val,
    number_val,
    string_val,
    symbol_val,
    function_val,
    generator_function_val,
    array_val,
    object_val
}

export class ObjectEntry {
    key: &[]u8,
    value: &mut Value,
}

export class Value {
    kind: ValueKind,
    bool_val: bool,
    num_val: f64,
    str_val: &[]u8,
    items: std.ArrayListUnmanaged(*Value),
    entries: std.ArrayListUnmanaged(ObjectEntry),
    fn undef(): Value;
    fn nullVal(): Value;
    fn boolean(b: bool): Value;
    fn number(n: f64): Value;
    fn fromInt(n: i64): Value;
    fn str(s: &[]u8): Value;
    fn symbol(desc: &[]u8): Value;
    fn func(name: &[]u8): Value;
    fn generatorFunc(name: &[]u8): Value;
    fn array(): Value;
    fn object(): Value;
    fn create(allocator: std.mem.Allocator, val: Value): !&mut Value;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, child: &mut Value): !void;
    fn setProp(_: auto, allocator: std.mem.Allocator, key: &[]u8, child: &mut Value): !void;
    fn hasDirectKey(key: &[]u8): bool;
    fn getDirectProp(key: &[]u8): (&Value)?;
    fn isUndefined(): bool;
    fn isNull(): bool;
}

export fn parseArrayIndex(key: &[]u8): usize?;
export fn objectToString(val: Value): &[]u8;
export fn eq(a: Value, b: Value): bool;
export fn isArray(val: Value): bool;
export fn isObject(val: Value): bool;
export fn isObjectLike(val: Value): bool;
export fn isFunction(val: Value): bool;
export fn isSymbol(val: Value): bool;
export fn isKeyable(key: &[]u8): bool;
export fn isNegativeZero(n: f64): bool;
export fn baseToString(allocator: std.mem.Allocator, val: Value): ![]u8;
export fn toString(allocator: std.mem.Allocator, val: Value): ![]u8;
export fn toKey(allocator: std.mem.Allocator, val: Value): ![]u8;
export class ListCacheEntry {
    key: []u8,
    segments: [][]u8,
}

export fn assocIndexOf(entries: &[]ListCacheEntry, key: &[]u8): usize?;
export fn freeSegments(allocator: std.mem.Allocator, segs: [][]u8);
export fn cloneSegments(allocator: std.mem.Allocator, segs: &[]&[]u8): ![][]u8;
export class HashCache {
    map: std.StringHashMapUnmanaged([][]u8),
    fn init(): HashCache;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn has(key: &[]u8): bool;
    fn get(key: &[]u8): ([][]u8)?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, segs: [][]u8): !void;
    fn del(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
}

export class ListCache {
    data: std.ArrayListUnmanaged(ListCacheEntry),
    fn init(): ListCache;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn has(key: &[]u8): bool;
    fn get(key: &[]u8): ([][]u8)?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, segs: [][]u8): !void;
    fn del(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
}

export class MapCache {
    string_cache: HashCache,
    map_cache: ListCache,
    size: usize,
    fn init(): MapCache;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn has(key: &[]u8): bool;
    fn get(key: &[]u8): ([][]u8)?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, segs: [][]u8): !void;
    fn del(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
}

export fn isPlainProp(s: &[]u8): bool;
export fn isDeepProp(s: &[]u8): bool;
export fn isKey(path: &[]u8, object: (&Value)?): bool;
export fn unescapeQuoted(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn isNumericBracketToken(raw: &[]u8): bool;
export fn stringToPath(allocator: std.mem.Allocator, input: &[]u8): ![][]u8;
export fn freePath(allocator: std.mem.Allocator, path: [][]u8);
export class PathCache {
    cache: MapCache,
    max_size: usize,
    fn init(): PathCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resolve(_: auto, allocator: std.mem.Allocator, path: &[]u8): !&[][]u8;
}

export fn getValue(object: (&Value)?, key: &[]u8): (&Value)?;
export fn baseGetBySegments(object: (&Value)?, segments: &[]&[]u8): (&Value)?;
export fn baseGet(allocator: std.mem.Allocator, object: (&Value)?, path: &[]u8): !(&Value)?;
export fn get(allocator: std.mem.Allocator, object: (&Value)?, path: &[]u8, default_value: (&Value)?): !(&Value)?;
export fn getByPath(object: (&Value)?, segments: &[]&[]u8, default_value: (&Value)?): (&Value)?;
export fn getWithCache(allocator: std.mem.Allocator, cache: &mut PathCache, object: (&Value)?, path: &[]u8, default_value: (&Value)?): !(&Value)?;
