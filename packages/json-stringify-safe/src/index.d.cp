// Type definitions for CP

export enum JsonKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object,
    Undefined
}

export class JsonField {
    key: &[]u8,
    value: &mut JsonNode,
}

export class JsonNode {
    kind: JsonKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: &[]u8,
    arr_items: std.ArrayList(*JsonNode),
    obj_fields: std.ArrayList(JsonField),
    fn createNull(alloc: std.mem.Allocator): !&mut JsonNode;
    fn createBool(alloc: std.mem.Allocator, v: bool): !&mut JsonNode;
    fn createInt(alloc: std.mem.Allocator, v: i64): !&mut JsonNode;
    fn createFloat(alloc: std.mem.Allocator, v: f64): !&mut JsonNode;
    fn createString(alloc: std.mem.Allocator, s: &[]u8): !&mut JsonNode;
    fn createArray(alloc: std.mem.Allocator): !&mut JsonNode;
    fn createObject(alloc: std.mem.Allocator): !&mut JsonNode;
    fn createUndefined(alloc: std.mem.Allocator): !&mut JsonNode;
    fn push(_: auto, alloc: std.mem.Allocator, child: &mut JsonNode): !void;
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, child: &mut JsonNode): !void;
    fn destroyShallow(_: auto, alloc: std.mem.Allocator);
}

export enum ReplacementKind {
    Keep,
    Omit,
    OwnedString,
    OwnedRawJson
}

export class Replacement {
    kind: ReplacementKind,
    text: []u8,
    fn keep(): Replacement;
    fn omit(): Replacement;
    fn ownedString(s: []u8): Replacement;
    fn ownedRawJson(raw: []u8): Replacement;
}

export class StringifyOptions {
    spaces: usize,
    indent_str: (&[]u8)?,
    replacer: ReplacerFn?,
    cycle_replacer: CycleReplacerFn?,
}

export class Serializer {
    stack: std.ArrayList(*const JsonNode),
    keys: std.ArrayList([]const u8),
    owned_keys: std.ArrayList([]u8),
    replacer: ReplacerFn?,
    cycle_replacer: CycleReplacerFn?,
    fn init(replacer: ReplacerFn?, cycle_replacer: CycleReplacerFn?): Serializer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn indexOfNode(target: &JsonNode): usize?;
    fn formatDefaultCycle(alloc: std.mem.Allocator, value: &JsonNode): ![]u8;
    fn step(_: auto, alloc: std.mem.Allocator, parent: (&JsonNode)?, key: &[]u8, value: &JsonNode): !Replacement;
}

export fn getSerialize(replacer: ReplacerFn?, cycle_replacer: CycleReplacerFn?): Serializer;
export fn writeJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn writeIndent(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), indent: &[]u8, depth: usize): !void;
export fn serializeNode(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), ser: &mut Serializer, parent: (&JsonNode)?, key: &[]u8, node: &JsonNode, indent: &[]u8, depth: usize): !bool;
export fn stringify(alloc: std.mem.Allocator, root: &JsonNode, opts: StringifyOptions): ![]u8;
export fn stringifyCompact(alloc: std.mem.Allocator, root: &JsonNode): ![]u8;
export fn stringifyPretty(alloc: std.mem.Allocator, root: &JsonNode, spaces: usize): ![]u8;
