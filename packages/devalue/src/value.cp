// devalue/src/value.cp — Dynamic JS value graph model for devalue serialization & hydration

const std = @import("std");

/// Kind of boxed primitive (`Object(x)`).
pub enum BoxedKind {
    Number,
    String,
    Boolean,
    BigInt,
}

/// Date value holding ISO string representation and millisecond timestamp.
pub struct DateVal {
    iso: []const u8,
    timeMs: i64,
    valid: bool,
}

/// RegExp value holding pattern source and flags.
pub struct RegExpVal {
    source: []const u8,
    flags: []const u8,
}

/// Temporal.* value holding the tag (e.g. `"Temporal.Instant"`) and string value.
pub struct TemporalVal {
    tag: []const u8,
    text: []const u8,
}

/// Boxed primitive wrapper (`new Number(x)`, `new String(x)`, `new Boolean(x)`, `Object(1n)`).
pub struct BoxedVal {
    kind: BoxedKind,
    inner: *Value,
}

/// A populated slot in a JS Array (supporting sparse arrays up to `MAX_ARRAY_LEN`).
pub struct ArrayEntry {
    index: u64,
    value: *Value,
}

/// JS Array with explicit logical `length` and populated `entries`.
pub struct ArrayVal {
    length: u64,
    entries: std.ArrayList(ArrayEntry),

    pub fn hasIndex(index: u64): bool {
        for (e of _.entries.items) {
            if (e.index == index) return true;
        }
        return false;
    }

    pub fn getIndex(index: u64): (*Value)? {
        for (e of _.entries.items) {
            if (e.index == index) return e.value;
        }
        return null;
    }

    pub fn setIndex(*_, allocator: std.mem.Allocator, index: u64, val: *Value) -> !void {
        if (index >= _.length) {
            _.length = index + 1;
        }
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

/// JS Set value preserving insertion order.
pub struct SetVal {
    items: std.ArrayList(*Value),

    pub fn add(*_, allocator: std.mem.Allocator, val: *Value) -> !void {
        try _.items.append(allocator, val);
    }
}

/// A single key/value entry inside a JS Map.
pub struct MapEntry {
    key: *Value,
    value: *Value,
}

/// JS Map value preserving insertion order.
pub struct MapVal {
    entries: std.ArrayList(MapEntry),

    pub fn setEntry(*_, allocator: std.mem.Allocator, key: *Value, val: *Value) -> !void {
        try _.entries.append(allocator, MapEntry{ .key = key, .value = val });
    }
}

/// A single own property on a JS Object.
pub struct ObjectProp {
    key: []const u8,
    value: *Value,
}

/// Plain JS Object or null-prototype object (`Object.create(null)`).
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
        for (p of _.props.items) {
            if (std.mem.eql(u8, p.key, key)) return p.value;
        }
        return null;
    }
}

/// Raw `ArrayBuffer` byte storage.
pub struct ArrayBufferVal {
    bytes: []const u8,
}

/// TypedArray view (`Int8Array`, `Uint8Array`, `Float64Array`, `BigInt64Array`, etc.) over an `ArrayBuffer`.
pub struct TypedArrayVal {
    tag: []const u8,
    buffer: *Value,
    byteOffset: usize,
    byteLength: usize,
    length: usize,
    bytesPerElement: usize,
}

/// `DataView` over an `ArrayBuffer`.
pub struct DataViewVal {
    buffer: *Value,
    byteOffset: usize,
    byteLength: usize,
}

/// Custom reduced/revived value tag + payload.
pub struct CustomVal {
    tag: []const u8,
    payload: *Value,
}

/// Dynamic JavaScript value supporting every type handled by `devalue@6.0.4`.
pub union Value {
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

/// Returns true if `val` is a JavaScript primitive (`undefined`, `null`, `boolean`, `number`, `bigint`, `string`, `symbol`).
pub fn isPrimitive(val: *const Value): bool {
    switch (val.*) {
        .Undefined, .Null, .Bool, .Number, .BigInt, .String, .Symbol => return true,
        else => return false,
    }
}

/// Returns the JavaScript `typeof` string for a `Value`.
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

/// Returns the `Object.prototype.toString.call(thing).slice(8, -1)` tag name for a `Value`.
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
        .Object => return "Object",
        .ArrayBuffer => return "ArrayBuffer",
        .TypedArray => |ta| return ta.tag,
        .DataView => return "DataView",
        .Custom => |c| return c.tag,
        .Function => return "Function",
        .Symbol => return "Symbol",
        .NonPojo => return "NonPojo",
        .SymbolKeyedObject => return "Object",
        .Promise => return "Promise",
    }
}

/// Returns `BYTES_PER_ELEMENT` for any supported TypedArray tag name (or 1 for unknown/DataView).
pub fn bytesPerElementForTag(tag: []const u8): usize {
    if (std.mem.eql(u8, tag, "Int8Array") || std.mem.eql(u8, tag, "Uint8Array") || std.mem.eql(u8, tag, "Uint8ClampedArray")) {
        return 1;
    }
    if (std.mem.eql(u8, tag, "Int16Array") || std.mem.eql(u8, tag, "Uint16Array") || std.mem.eql(u8, tag, "Float16Array")) {
        return 2;
    }
    if (std.mem.eql(u8, tag, "Int32Array") || std.mem.eql(u8, tag, "Uint32Array") || std.mem.eql(u8, tag, "Float32Array")) {
        return 4;
    }
    if (std.mem.eql(u8, tag, "Float64Array") || std.mem.eql(u8, tag, "BigInt64Array") || std.mem.eql(u8, tag, "BigUint64Array")) {
        return 8;
    }
    return 1;
}

/// Checks whether a tag name is a supported TypedArray constructor name.
pub fn isTypedArrayTag(tag: []const u8): bool {
    return std.mem.eql(u8, tag, "Int8Array") ||
        std.mem.eql(u8, tag, "Uint8Array") ||
        std.mem.eql(u8, tag, "Uint8ClampedArray") ||
        std.mem.eql(u8, tag, "Int16Array") ||
        std.mem.eql(u8, tag, "Uint16Array") ||
        std.mem.eql(u8, tag, "Float16Array") ||
        std.mem.eql(u8, tag, "Int32Array") ||
        std.mem.eql(u8, tag, "Uint32Array") ||
        std.mem.eql(u8, tag, "Float32Array") ||
        std.mem.eql(u8, tag, "Float64Array") ||
        std.mem.eql(u8, tag, "BigInt64Array") ||
        std.mem.eql(u8, tag, "BigUint64Array");
}

/// Checks whether a tag name is a supported Temporal type name.
pub fn isTemporalTag(tag: []const u8): bool {
    return std.mem.eql(u8, tag, "Temporal.Duration") ||
        std.mem.eql(u8, tag, "Temporal.Instant") ||
        std.mem.eql(u8, tag, "Temporal.PlainDate") ||
        std.mem.eql(u8, tag, "Temporal.PlainTime") ||
        std.mem.eql(u8, tag, "Temporal.PlainDateTime") ||
        std.mem.eql(u8, tag, "Temporal.PlainMonthDay") ||
        std.mem.eql(u8, tag, "Temporal.PlainYearMonth") ||
        std.mem.eql(u8, tag, "Temporal.ZonedDateTime");
}

/// Checks if an f64 value is IEEE 754 negative zero (`-0.0`).
pub fn isNegativeZero(n: f64): bool {
    return n == 0.0 && std.math.signbit(n);
}

/// Arena allocator wrapper for building and freeing `Value` graphs (including cycles).
pub struct ValueArena {
    arena: std.heap.ArenaAllocator,

    pub static fn init(childAllocator: std.mem.Allocator): ValueArena {
        return ValueArena{
            .arena = std.heap.ArenaAllocator.init(childAllocator),
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn allocValue(*_, v: Value) -> !*Value {
        let ptr = try _.arena.allocator().create(Value);
        ptr.* = v;
        return ptr;
    }

    pub fn makeUndefined(*_) -> !*Value {
        return try _.allocValue(Value.Undefined);
    }

    pub fn makeNull(*_) -> !*Value {
        return try _.allocValue(Value.Null);
    }

    pub fn makeBool(*_, b: bool) -> !*Value {
        return try _.allocValue(Value{ .Bool = b });
    }

    pub fn makeNumber(*_, n: f64) -> !*Value {
        return try _.allocValue(Value{ .Number = n });
    }

    pub fn makeBigInt(*_, digits: []const u8) -> !*Value {
        const dup = try _.arena.allocator().dupe(u8, digits);
        return try _.allocValue(Value{ .BigInt = dup });
    }

    pub fn makeString(*_, s: []const u8) -> !*Value {
        const dup = try _.arena.allocator().dupe(u8, s);
        return try _.allocValue(Value{ .String = dup });
    }

    pub fn makeDate(*_, iso: []const u8, timeMs: i64, valid: bool) -> !*Value {
        const dup = try _.arena.allocator().dupe(u8, iso);
        return try _.allocValue(Value{ .Date = DateVal{ .iso = dup, .timeMs = timeMs, .valid = valid } });
    }

    pub fn makeRegExp(*_, source: []const u8, flags: []const u8) -> !*Value {
        const sDup = try _.arena.allocator().dupe(u8, source);
        const fDup = try _.arena.allocator().dupe(u8, flags);
        return try _.allocValue(Value{ .RegExp = RegExpVal{ .source = sDup, .flags = fDup } });
    }

    pub fn makeUrl(*_, text: []const u8) -> !*Value {
        const dup = try _.arena.allocator().dupe(u8, text);
        return try _.allocValue(Value{ .Url = dup });
    }

    pub fn makeUrlSearchParams(*_, text: []const u8) -> !*Value {
        const dup = try _.arena.allocator().dupe(u8, text);
        return try _.allocValue(Value{ .UrlSearchParams = dup });
    }

    pub fn makeTemporal(*_, tag: []const u8, text: []const u8) -> !*Value {
        const tagDup = try _.arena.allocator().dupe(u8, tag);
        const textDup = try _.arena.allocator().dupe(u8, text);
        return try _.allocValue(Value{ .Temporal = TemporalVal{ .tag = tagDup, .text = textDup } });
    }

    pub fn makeBoxed(*_, kind: BoxedKind, inner: *Value) -> !*Value {
        return try _.allocValue(Value{ .Boxed = BoxedVal{ .kind = kind, .inner = inner } });
    }

    pub fn makeArray(*_, length: u64) -> !*Value {
        return try _.allocValue(Value{ .Array = ArrayVal{ .length = length, .entries = std.ArrayList(ArrayEntry).empty } });
    }

    pub fn makeSet(*_) -> !*Value {
        return try _.allocValue(Value{ .Set = SetVal{ .items = std.ArrayList(*Value).empty } });
    }

    pub fn makeMap(*_) -> !*Value {
        return try _.allocValue(Value{ .Map = MapVal{ .entries = std.ArrayList(MapEntry).empty } });
    }

    pub fn makeObject(*_, nullProto: bool) -> !*Value {
        return try _.allocValue(Value{ .Object = ObjectVal{ .nullProto = nullProto, .props = std.ArrayList(ObjectProp).empty } });
    }

    pub fn makeArrayBuffer(*_, bytes: []const u8) -> !*Value {
        const dup = try _.arena.allocator().dupe(u8, bytes);
        return try _.allocValue(Value{ .ArrayBuffer = ArrayBufferVal{ .bytes = dup } });
    }

    pub fn makeTypedArray(*_, tag: []const u8, buffer: *Value, byteOffset: usize, byteLength: usize, length: usize) -> !*Value {
        const tagDup = try _.arena.allocator().dupe(u8, tag);
        return try _.allocValue(Value{
            .TypedArray = TypedArrayVal{
                .tag = tagDup,
                .buffer = buffer,
                .byteOffset = byteOffset,
                .byteLength = byteLength,
                .length = length,
                .bytesPerElement = bytesPerElementForTag(tag),
            },
        });
    }

    pub fn makeDataView(*_, buffer: *Value, byteOffset: usize, byteLength: usize) -> !*Value {
        return try _.allocValue(Value{
            .DataView = DataViewVal{
                .buffer = buffer,
                .byteOffset = byteOffset,
                .byteLength = byteLength,
            },
        });
    }

    pub fn makeCustom(*_, tag: []const u8, payload: *Value) -> !*Value {
        const tagDup = try _.arena.allocator().dupe(u8, tag);
        return try _.allocValue(Value{ .Custom = CustomVal{ .tag = tagDup, .payload = payload } });
    }
}
