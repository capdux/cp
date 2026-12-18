// devalue/src/value.cp — Dynamic JS value graph model for devalue serialization & hydration
const std = @import("std");

pub enum BoxedKind { Number, String, Boolean, BigInt }
pub struct DateVal { iso: []const u8, timeMs: i64, valid: bool }
pub struct RegExpVal { source: []const u8, flags: []const u8 }
pub struct TemporalVal { tag: []const u8, text: []const u8 }
pub struct BoxedVal { kind: BoxedKind, inner: *Value }
pub struct ArrayEntry { index: u64, value: *Value }
pub struct MapEntry { key: *Value, value: *Value }
pub struct ObjectProp { key: []const u8, value: *Value }
pub struct ArrayBufferVal { bytes: []const u8 }
pub struct DataViewVal { buffer: *Value, byteOffset: usize, byteLength: usize }
pub struct CustomVal { tag: []const u8, payload: *Value }

pub struct ArrayVal {
    length: u64,
    entries: std.ArrayList(ArrayEntry),

    pub fn hasIndex(index: u64): bool {
        for (e of _.entries.items) { if (e.index == index) return true; }
        return false;
    }

    pub fn getIndex(index: u64): (*Value)? {
        for (e of _.entries.items) { if (e.index == index) return e.value; }
        return null;
    }

    pub fn setIndex(*_, allocator: std.mem.Allocator, index: u64, val: *Value) -> !void {
        if (index >= _.length) _.length = index + 1;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].index == index) {
                _.entries.items[i].value = val;
                return;
            }
        }
        try _.entries.append(allocator, ArrayEntry{ .index = index, .value = val });
    }
}

pub struct SetVal {
    items: std.ArrayList(*Value),
    pub fn add(*_, allocator: std.mem.Allocator, val: *Value) -> !void { try _.items.append(allocator, val); }
}

pub struct MapVal {
    entries: std.ArrayList(MapEntry),
    pub fn setEntry(*_, allocator: std.mem.Allocator, key: *Value, val: *Value) -> !void {
        try _.entries.append(allocator, MapEntry{ .key = key, .value = val });
    }
}

pub struct ObjectVal {
    nullProto: bool,
    props: std.ArrayList(ObjectProp),

    pub fn setProp(*_, allocator: std.mem.Allocator, key: []const u8, val: *Value) -> !void {
        let i: usize = 0;
        while (i < _.props.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.props.items[i].key, key)) {
                _.props.items[i].value = val;
                return;
            }
        }
        try _.props.append(allocator, ObjectProp{ .key = key, .value = val });
    }

    pub fn getProp(key: []const u8): (*Value)? {
        for (p of _.props.items) { if (std.mem.eql(u8, p.key, key)) return p.value; }
        return null;
    }
}

pub struct TypedArrayVal {
    tag: []const u8,
    buffer: *Value,
    byteOffset: usize,
    byteLength: usize,
    length: usize,
    bytesPerElement: usize,
}

pub union(enum) Value {
    Undefined,
    Null,
    Bool: bool,
    Number: f64,
    BigInt: []const u8,
    String: []const u8,
    Date: DateVal,
    RegExp: RegExpVal,
    Url: []const u8,
    UrlSearchParams: []const u8,
    Temporal: TemporalVal,
    Boxed: BoxedVal,
    Array: ArrayVal,
    Set: SetVal,
    Map: MapVal,
    Object: ObjectVal,
    ArrayBuffer: ArrayBufferVal,
    TypedArray: TypedArrayVal,
    DataView: DataViewVal,
    Custom: CustomVal,
    Function,
    Symbol,
    NonPojo,
    SymbolKeyedObject,
    Promise: *Value,
}

pub fn isPrimitive(val: *const Value): bool {
    switch (val.*) {
        .Undefined, .Null, .Bool, .Number, .BigInt, .String, .Symbol => return true,
        else => return false,
    }
}

pub fn typeOfValue(val: *const Value): []const u8 {
    switch (val.*) {
        .Undefined => return "undefined",
        .Null => return "null",
        .Bool => return "boolean",
        .Number => return "number",
        .BigInt => return "bigint",
        .String => return "string",
        .Function => return "function",
        .Symbol => return "symbol",
        else => return "object",
    }
}

pub fn getTypeTag(val: *const Value): []const u8 {
    switch (val.*) {
        .Undefined => return "Undefined",
        .Null => return "Null",
        .Bool => return "Boolean",
        .Number => return "Number",
        .BigInt => return "BigInt",
        .String => return "String",
        .Date => return "Date",
        .RegExp => return "RegExp",
        .Url => return "URL",
        .UrlSearchParams => return "URLSearchParams",
        .Temporal => |t| return t.tag,
        .Boxed => |b| switch (b.kind) {
            .Number => return "Number",
            .String => return "String",
            .Boolean => return "Boolean",
            .BigInt => return "BigInt",
        },
        .Array => return "Array",
        .Set => return "Set",
        .Map => return "Map",
        .Object, .SymbolKeyedObject => return "Object",
        .ArrayBuffer => return "ArrayBuffer",
        .TypedArray => |ta| return ta.tag,
        .DataView => return "DataView",
        .Custom => |c| return c.tag,
        .Function => return "Function",
        .Symbol => return "Symbol",
        .NonPojo => return "NonPojo",
        .Promise => return "Promise",
    }
}

pub fn bytesPerElementForTag(tag: []const u8): usize {
    if (std.mem.eql(u8, tag, "Int16Array") || std.mem.eql(u8, tag, "Uint16Array") || std.mem.eql(u8, tag, "Float16Array")) return 2;
    if (std.mem.eql(u8, tag, "Int32Array") || std.mem.eql(u8, tag, "Uint32Array") || std.mem.eql(u8, tag, "Float32Array")) return 4;
    if (std.mem.eql(u8, tag, "Float64Array") || std.mem.eql(u8, tag, "BigInt64Array") || std.mem.eql(u8, tag, "BigUint64Array")) return 8;
    return 1;
}

pub fn isTypedArrayTag(tag: []const u8): bool {
    const tags: [12][]const u8 = [
        "Int8Array", "Uint8Array", "Uint8ClampedArray", "Int16Array", "Uint16Array", "Float16Array",
        "Int32Array", "Uint32Array", "Float32Array", "Float64Array", "BigInt64Array", "BigUint64Array",
    ];
    for (t of tags) { if (std.mem.eql(u8, tag, t)) return true; }
    return false;
}

pub fn isTemporalTag(tag: []const u8): bool {
    const tags: [8][]const u8 = [
        "Temporal.Duration", "Temporal.Instant", "Temporal.PlainDate", "Temporal.PlainTime",
        "Temporal.PlainDateTime", "Temporal.PlainMonthDay", "Temporal.PlainYearMonth", "Temporal.ZonedDateTime",
    ];
    for (t of tags) { if (std.mem.eql(u8, tag, t)) return true; }
    return false;
}

pub fn isNegativeZero(n: f64): bool {
    return n == 0.0 && std.math.signbit(n);
}

pub struct ValueArena {
    arena: std.heap.ArenaAllocator,

    pub static fn init(childAllocator: std.mem.Allocator): ValueArena {
        return ValueArena{ .arena = std.heap.ArenaAllocator.init(childAllocator) };
    }
    pub fn deinit(*_) { _.arena.deinit(); }
    pub fn allocator(*_): std.mem.Allocator { return _.arena.allocator(); }

    pub fn allocValue(*_, v: Value) -> !*Value {
        let ptr = try _.arena.allocator().create(Value);
        ptr.* = v;
        return ptr;
    }

    pub fn makeUndefined(*_) -> !*Value { return try _.allocValue(Value.Undefined); }
    pub fn makeNull(*_) -> !*Value { return try _.allocValue(Value.Null); }
    pub fn makeBool(*_, b: bool) -> !*Value { return try _.allocValue(Value{ .Bool = b }); }
    pub fn makeNumber(*_, n: f64) -> !*Value { return try _.allocValue(Value{ .Number = n }); }
    pub fn makeBigInt(*_, digits: []const u8) -> !*Value { return try _.allocValue(Value{ .BigInt = try _.arena.allocator().dupe(u8, digits) }); }
    pub fn makeString(*_, s: []const u8) -> !*Value { return try _.allocValue(Value{ .String = try _.arena.allocator().dupe(u8, s) }); }
    pub fn makeDate(*_, iso: []const u8, timeMs: i64, valid: bool) -> !*Value {
        return try _.allocValue(Value{ .Date = DateVal{ .iso = try _.arena.allocator().dupe(u8, iso), .timeMs = timeMs, .valid = valid } });
    }
    pub fn makeRegExp(*_, source: []const u8, flags: []const u8) -> !*Value {
        return try _.allocValue(Value{ .RegExp = RegExpVal{ .source = try _.arena.allocator().dupe(u8, source), .flags = try _.arena.allocator().dupe(u8, flags) } });
    }
    pub fn makeUrl(*_, text: []const u8) -> !*Value { return try _.allocValue(Value{ .Url = try _.arena.allocator().dupe(u8, text) }); }
    pub fn makeUrlSearchParams(*_, text: []const u8) -> !*Value { return try _.allocValue(Value{ .UrlSearchParams = try _.arena.allocator().dupe(u8, text) }); }
    pub fn makeTemporal(*_, tag: []const u8, text: []const u8) -> !*Value {
        return try _.allocValue(Value{ .Temporal = TemporalVal{ .tag = try _.arena.allocator().dupe(u8, tag), .text = try _.arena.allocator().dupe(u8, text) } });
    }
    pub fn makeBoxed(*_, kind: BoxedKind, inner: *Value) -> !*Value { return try _.allocValue(Value{ .Boxed = BoxedVal{ .kind = kind, .inner = inner } }); }
    pub fn makeArray(*_, length: u64) -> !*Value { return try _.allocValue(Value{ .Array = ArrayVal{ .length = length, .entries = std.ArrayList(ArrayEntry).empty } }); }
    pub fn makeSet(*_) -> !*Value { return try _.allocValue(Value{ .Set = SetVal{ .items = std.ArrayList(*Value).empty } }); }
    pub fn makeMap(*_) -> !*Value { return try _.allocValue(Value{ .Map = MapVal{ .entries = std.ArrayList(MapEntry).empty } }); }
    pub fn makeObject(*_, nullProto: bool) -> !*Value { return try _.allocValue(Value{ .Object = ObjectVal{ .nullProto = nullProto, .props = std.ArrayList(ObjectProp).empty } }); }
    pub fn makeArrayBuffer(*_, bytes: []const u8) -> !*Value { return try _.allocValue(Value{ .ArrayBuffer = ArrayBufferVal{ .bytes = try _.arena.allocator().dupe(u8, bytes) } }); }
    pub fn makeTypedArray(*_, tag: []const u8, buffer: *Value, byteOffset: usize, byteLength: usize, length: usize) -> !*Value {
        return try _.allocValue(Value{
            .TypedArray = TypedArrayVal{
                .tag = try _.arena.allocator().dupe(u8, tag), .buffer = buffer,
                .byteOffset = byteOffset, .byteLength = byteLength, .length = length,
                .bytesPerElement = bytesPerElementForTag(tag),
            },
        });
    }
    pub fn makeDataView(*_, buffer: *Value, byteOffset: usize, byteLength: usize) -> !*Value {
        return try _.allocValue(Value{ .DataView = DataViewVal{ .buffer = buffer, .byteOffset = byteOffset, .byteLength = byteLength } });
    }
    pub fn makeCustom(*_, tag: []const u8, payload: *Value) -> !*Value {
        return try _.allocValue(Value{ .Custom = CustomVal{ .tag = try _.arena.allocator().dupe(u8, tag), .payload = payload } });
    }
}
