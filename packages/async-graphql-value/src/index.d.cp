// Type definitions for CP

export class Name {
    raw: &[]u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, s: &[]u8): !Name;
    fn borrowed(s: &[]u8): Name;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Name;
    fn asStr(): &[]u8;
    fn eql(other: Name): bool;
    fn eqlStr(s: &[]u8): bool;
    fn order(other: Name): std.math.Order;
    fn isValid(s: &[]u8): bool;
}

export enum NumberKind {
    PosInt,
    NegInt,
    Float
}

export class Number {
    kind: NumberKind,
    pos_val: u64,
    neg_val: i64,
    float_val: f64,
    fn fromI64(v: i64): Number;
    fn fromU64(v: u64): Number;
    fn fromF64(v: f64): Number?;
    fn isI64(): bool;
    fn isU64(): bool;
    fn isF64(): bool;
    fn asI64(): i64?;
    fn asU64(): u64?;
    fn asF64(): f64;
    fn eql(other: Number): bool;
    fn formatTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn parse(s: &[]u8): !Number;
}

export enum ConstValueKind {
    Null,
    Number,
    String,
    Boolean,
    Binary,
    Enum,
    List,
    Object
}

export class ConstObjectEntry {
    key: Name,
    value: ConstValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ConstValue {
    kind: ConstValueKind,
    num_val: Number,
    str_val: []u8,
    bool_val: bool,
    bin_val: []u8,
    enum_val: Name,
    list_val: std.ArrayListUnmanaged(ConstValue),
    obj_val: std.ArrayListUnmanaged(ConstObjectEntry),
    fn nullValue(): ConstValue;
    fn fromNumber(n: Number): ConstValue;
    fn fromI64(n: i64): ConstValue;
    fn fromU64(n: u64): ConstValue;
    fn fromF64(f: f64): ConstValue;
    fn fromBool(b: bool): ConstValue;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): !ConstValue;
    fn fromBinary(alloc: std.mem.Allocator, bytes: &[]u8): !ConstValue;
    fn fromEnum(alloc: std.mem.Allocator, name: &[]u8): !ConstValue;
    fn emptyList(): ConstValue;
    fn emptyObject(): ConstValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ConstValue;
    fn listPush(_: auto, alloc: std.mem.Allocator, item: ConstValue): !void;
    fn objectInsert(_: auto, alloc: std.mem.Allocator, key_str: &[]u8, val: ConstValue): !void;
    fn objectGet(key_str: &[]u8): (&ConstValue)?;
    fn isNull(): bool;
    fn eql(other: &ConstValue): bool;
    fn formatTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export fn writeQuoted(alloc: std.mem.Allocator, s: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn writeBinary(alloc: std.mem.Allocator, bytes: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export enum ValueKind {
    Variable,
    Null,
    Number,
    String,
    Boolean,
    Binary,
    Enum,
    List,
    Object
}

export class ValueObjectEntry {
    key: Name,
    value: Value,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Value {
    kind: ValueKind,
    var_name: Name,
    num_val: Number,
    str_val: []u8,
    bool_val: bool,
    bin_val: []u8,
    enum_val: Name,
    list_val: std.ArrayListUnmanaged(Value),
    obj_val: std.ArrayListUnmanaged(ValueObjectEntry),
    fn nullValue(): Value;
    fn fromVariable(alloc: std.mem.Allocator, name: &[]u8): !Value;
    fn fromNumber(n: Number): Value;
    fn fromI64(n: i64): Value;
    fn fromU64(n: u64): Value;
    fn fromF64(f: f64): Value;
    fn fromBool(b: bool): Value;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): !Value;
    fn fromBinary(alloc: std.mem.Allocator, bytes: &[]u8): !Value;
    fn fromEnum(alloc: std.mem.Allocator, name: &[]u8): !Value;
    fn emptyList(): Value;
    fn emptyObject(): Value;
    fn fromConst(alloc: std.mem.Allocator, cv: &ConstValue): !Value;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Value;
    fn listPush(_: auto, alloc: std.mem.Allocator, item: Value): !void;
    fn objectInsert(_: auto, alloc: std.mem.Allocator, key_str: &[]u8, val: Value): !void;
    fn objectGet(key_str: &[]u8): (&Value)?;
    fn intoConst(alloc: std.mem.Allocator): !ConstValue?;
    fn resolveWithObject(alloc: std.mem.Allocator, vars_obj: &ConstValue): !ConstValue;
    fn eql(other: &Value): bool;
    fn formatTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export fn constValueToJson(alloc: std.mem.Allocator, val: &ConstValue): ![]u8;
export fn valueToJson(alloc: std.mem.Allocator, val: &Value, allow_variables: bool): ![]u8;
export fn constValueFromJson(alloc: std.mem.Allocator, json_str: &[]u8): !ConstValue;
export fn valueFromJson(alloc: std.mem.Allocator, json_str: &[]u8): !Value;
export class SerializerError {
    message: []u8,
    fn init(alloc: std.mem.Allocator, msg: &[]u8): !SerializerError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeserializerError {
    message: []u8,
    fn init(alloc: std.mem.Allocator, msg: &[]u8): !DeserializerError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValueSerializer {
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): ValueSerializer;
    fn serializeBool(v: bool): ConstValue;
    fn serializeI8(v: i8): ConstValue;
    fn serializeI16(v: i16): ConstValue;
    fn serializeI32(v: i32): ConstValue;
    fn serializeI64(v: i64): ConstValue;
    fn serializeU8(v: u8): ConstValue;
    fn serializeU16(v: u16): ConstValue;
    fn serializeU32(v: u32): ConstValue;
    fn serializeU64(v: u64): ConstValue;
    fn serializeF32(v: f32): ConstValue;
    fn serializeF64(v: f64): ConstValue;
    fn serializeNone(): ConstValue;
    fn serializeUnit(): ConstValue;
    fn serializeStr(s: &[]u8): !ConstValue;
    fn serializeBytes(bytes: &[]u8): !ConstValue;
    fn serializeUnitVariant(variant: &[]u8): !ConstValue;
    fn serializeNewtypeVariant(variant: &[]u8, inner: ConstValue): !ConstValue;
    fn serializeSeq(items: &[]ConstValue): !ConstValue;
    fn serializeStructVariant(variant: &[]u8, fields: ConstValue): !ConstValue;
}

export class ValueDeserializer {
    val: &ConstValue,
    fn init(val: &ConstValue): ValueDeserializer;
    fn isNull(): bool;
    fn asBool(): !bool;
    fn asI64(): !i64;
    fn asU64(): !u64;
    fn asI32(): !i32;
    fn asU32(): !u32;
    fn asF64(): !f64;
    fn asStr(): !&[]u8;
    fn asBytes(): !&[]u8;
    fn asList(): !&[]ConstValue;
    fn getField(name: &[]u8): !ValueDeserializer;
    fn getOptionalField(name: &[]u8): ValueDeserializer?;
    fn getPath(path: &[]u8): !ValueDeserializer;
}

export class VariableEntry {
    name: Name,
    value: ConstValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Variables {
    entries: std.ArrayListUnmanaged(VariableEntry),
    fn init(): Variables;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, name_str: &[]u8, val: ConstValue): !void;
    fn get(name_str: &[]u8): (&ConstValue)?;
    fn containsKey(name_str: &[]u8): bool;
    fn remove(_: auto, alloc: std.mem.Allocator, name_str: &[]u8): bool;
    fn fromValue(alloc: std.mem.Allocator, val: &ConstValue): !Variables;
    fn fromJson(alloc: std.mem.Allocator, json_str: &[]u8): Variables;
    fn toConstValue(alloc: std.mem.Allocator): !ConstValue;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: &Variables): bool;
}

export class Extensions {
    inner: ConstValue,
    fn init(): Extensions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: ConstValue): !void;
    fn get(key: &[]u8): (&ConstValue)?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SerializeSeq {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(ConstValue),
    fn init(alloc: std.mem.Allocator): SerializeSeq;
    fn initCapacity(alloc: std.mem.Allocator, cap: usize): !SerializeSeq;
    fn deinit(_: auto);
    fn serializeElement(_: auto, val: ConstValue): !void;
    fn pushNull(_: auto): !void;
    fn pushBool(_: auto, v: bool): !void;
    fn pushI64(_: auto, v: i64): !void;
    fn pushU64(_: auto, v: u64): !void;
    fn pushF64(_: auto, v: f64): !void;
    fn pushStr(_: auto, s: &[]u8): !void;
    fn pushEnum(_: auto, name: &[]u8): !void;
    fn end(_: auto): ConstValue;
}

export class SerializeTupleVariant {
    alloc: std.mem.Allocator,
    variant: Name,
    items: std.ArrayListUnmanaged(ConstValue),
    fn init(alloc: std.mem.Allocator, variant_name: &[]u8): !SerializeTupleVariant;
    fn deinit(_: auto);
    fn serializeField(_: auto, val: ConstValue): !void;
    fn end(_: auto): !ConstValue;
}

export class SerializeMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ConstObjectEntry),
    pending_key: Name?,
    fn init(alloc: std.mem.Allocator): SerializeMap;
    fn deinit(_: auto);
    fn serializeKey(_: auto, key_str: &[]u8): !void;
    fn serializeValue(_: auto, val: ConstValue): !void;
    fn serializeEntry(_: auto, key_str: &[]u8, val: ConstValue): !void;
    fn end(_: auto): ConstValue;
}

export class SerializeStruct {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ConstObjectEntry),
    fn init(alloc: std.mem.Allocator): SerializeStruct;
    fn deinit(_: auto);
    fn serializeField(_: auto, key_str: &[]u8, val: ConstValue): !void;
    fn fieldNull(_: auto, k: &[]u8): !void;
    fn fieldBool(_: auto, k: &[]u8, v: bool): !void;
    fn fieldI64(_: auto, k: &[]u8, v: i64): !void;
    fn fieldU64(_: auto, k: &[]u8, v: u64): !void;
    fn fieldF64(_: auto, k: &[]u8, v: f64): !void;
    fn fieldStr(_: auto, k: &[]u8, s: &[]u8): !void;
    fn fieldEnum(_: auto, k: &[]u8, e: &[]u8): !void;
    fn end(_: auto): ConstValue;
}

export class SerializeStructVariant {
    alloc: std.mem.Allocator,
    variant: Name,
    fields: SerializeStruct,
    fn init(alloc: std.mem.Allocator, variant_name: &[]u8): !SerializeStructVariant;
    fn deinit(_: auto);
    fn serializeField(_: auto, key_str: &[]u8, val: ConstValue): !void;
    fn end(_: auto): !ConstValue;
}

export class ValueObjectBuilder {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ValueObjectEntry),
    fn init(alloc: std.mem.Allocator): ValueObjectBuilder;
    fn deinit(_: auto);
    fn field(_: auto, key_str: &[]u8, val: Value): !void;
    fn fieldVar(_: auto, key_str: &[]u8, var_name: &[]u8): !void;
    fn fieldNull(_: auto, key_str: &[]u8): !void;
    fn fieldBool(_: auto, key_str: &[]u8, v: bool): !void;
    fn fieldI64(_: auto, key_str: &[]u8, v: i64): !void;
    fn fieldF64(_: auto, key_str: &[]u8, v: f64): !void;
    fn fieldStr(_: auto, key_str: &[]u8, s: &[]u8): !void;
    fn fieldEnum(_: auto, key_str: &[]u8, e: &[]u8): !void;
    fn build(_: auto): Value;
}

export class SeqAccess {
    items: &[]ConstValue,
    idx: usize,
    fn init(val: &ConstValue): !SeqAccess;
    fn remaining(): usize;
    fn nextElement(_: auto): (&ConstValue)?;
}

export class MapAccess {
    entries: &[]ConstObjectEntry,
    idx: usize,
    fn init(val: &ConstValue): !MapAccess;
    fn remaining(): usize;
    fn nextEntry(_: auto): (&ConstObjectEntry)?;
}

export class EnumVariantView {
    variant: &[]u8,
    payload: (&ConstValue)?,
    fn fromConstValue(val: &ConstValue): !EnumVariantView;
}

export fn mergeObjects(alloc: std.mem.Allocator, base: &ConstValue, overlay: &ConstValue): !ConstValue;
export fn collectVariableNames(alloc: std.mem.Allocator, val: &Value, out: &mut std.ArrayListUnmanaged([]const u8)): !void;
