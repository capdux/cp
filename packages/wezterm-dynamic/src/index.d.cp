// Type definitions for CP

export class OrderedFloat {
    val: f64,
    fn init(v: f64): OrderedFloat;
    fn intoInner(): f64;
    fn isNan(): bool;
    fn cmp(other: OrderedFloat): i32;
    fn eql(other: OrderedFloat): bool;
}

export class ObjectEntry {
    key: Value,
    value: Value,
}

export enum BorrowedKey {
    Str,
    Val
}

export class Array {
    items_list: std.ArrayListUnmanaged(Value),
    fn init(): Array;
    fn len(): usize;
    fn isEmpty(): bool;
    fn items(): &[]Value;
    fn itemsMut(_: auto): []Value;
    fn get(index: usize): Value?;
    fn push(_: auto, alloc: std.mem.Allocator, val: Value): !void;
    fn pop(_: auto): Value?;
    fn clone(alloc: std.mem.Allocator): !Array;
    fn cmp(other: Array): i32;
    fn eql(other: Array): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Object {
    entries_list: std.ArrayListUnmanaged(ObjectEntry),
    fn init(): Object;
    fn len(): usize;
    fn isEmpty(): bool;
    fn entries(): &[]ObjectEntry;
    fn findIndex(key: &Value): usize?;
    fn lowerBound(key: &Value): usize;
    fn insert(_: auto, alloc: std.mem.Allocator, key: Value, val: Value): !Value?;
    fn insertStr(_: auto, alloc: std.mem.Allocator, key_str: &[]u8, val: Value): !Value?;
    fn get(key: &Value): Value?;
    fn getByStr(key_str: &[]u8): Value?;
    fn containsKey(key: &Value): bool;
    fn containsStr(key_str: &[]u8): bool;
    fn remove(_: auto, alloc: std.mem.Allocator, key: &Value): Value?;
    fn removeByStr(_: auto, alloc: std.mem.Allocator, key_str: &[]u8): Value?;
    fn clone(alloc: std.mem.Allocator): !Object;
    fn cmp(other: Object): i32;
    fn eql(other: Object): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum Value {
    Null,
    Bool,
    String,
    Array,
    Object,
    U64,
    I64,
    F64
}

export class ArrayIter {
    slice: &[]Value,
    idx: usize,
    fn init(arr: &Array): ArrayIter;
    fn next(_: auto): Value?;
    fn remaining(): usize;
}

export fn arrayFromSlice(alloc: std.mem.Allocator, vals: &[]Value): !Array;
export fn arrayTake(arr: &mut Array): std.ArrayListUnmanaged(Value);
export class ObjectIter {
    slice: &[]ObjectEntry,
    idx: usize,
    fn init(obj: &Object): ObjectIter;
    fn next(_: auto): ObjectEntry?;
    fn remaining(): usize;
}

export fn objectGetByBorrowedKey(obj: &Object, key: BorrowedKey): Value?;
export fn objectKeys(alloc: std.mem.Allocator, obj: &Object): ![]Value;
export fn objectValues(alloc: std.mem.Allocator, obj: &Object): ![]Value;
export fn objectTake(obj: &mut Object): std.ArrayListUnmanaged(ObjectEntry);
export class DynamicMap {
    inner: Object,
    fn init(): DynamicMap;
    fn fromObject(obj: Object): DynamicMap;
    fn len(): usize;
    fn isEmpty(): bool;
    fn entries(): &[]ObjectEntry;
    fn insert(_: auto, alloc: std.mem.Allocator, key: Value, val: Value): !Value?;
    fn insertStr(_: auto, alloc: std.mem.Allocator, key_str: &[]u8, val: Value): !Value?;
    fn get(key: &Value): Value?;
    fn getByStr(key_str: &[]u8): Value?;
    fn remove(_: auto, alloc: std.mem.Allocator, key: &Value): Value?;
    fn cmp(other: DynamicMap): i32;
    fn eql(other: DynamicMap): bool;
    fn clone(alloc: std.mem.Allocator): !DynamicMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn dropSafely(alloc: std.mem.Allocator, root: &mut Value);
export error DynamicError { InvalidVariantForType, UnknownFieldForStruct, Message, ArraySizeMismatch, NoConversion, CharFromWrongSizedString, IncorrectNumberOfEnumKeys, ErrorInField, ErrorInNestedField, InvalidFieldType, DeprecatedField, OutOfMemory }

export enum UnknownFieldAction {
    Ignore,
    Warn,
    Deny
}

export class FromDynamicOptions {
    unknown_fields: UnknownFieldAction,
    deprecated_fields: UnknownFieldAction,
    fn defaultOptions(): FromDynamicOptions;
    fn flatten(): FromDynamicOptions;
}

export enum ErrorKind {
    InvalidVariantForType,
    UnknownFieldForStruct,
    Message,
    ArraySizeMismatch,
    NoConversion,
    CharFromWrongSizedString,
    IncorrectNumberOfEnumKeys,
    ErrorInField,
    ErrorInNestedField,
    InvalidFieldType,
    DeprecatedField
}

export class ErrorDetail {
    kind: ErrorKind,
    type_name: string,
    field_name: string,
    source_type: string,
    dest_type: string,
    message: string,
    vec_size: usize,
    array_size: usize,
    num_keys: usize,
    fn noConversion(src: string, dst: string): ErrorDetail;
    fn unknownField(type_name: string, field_name: string, suggestion: string): ErrorDetail;
    fn deprecatedField(type_name: string, field_name: string, reason: string): ErrorDetail;
    fn arraySizeMismatch(vec_size: usize, array_size: usize): ErrorDetail;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class WarningBuffer {
    alloc: std.mem.Allocator,
    messages: std.ArrayListUnmanaged([]u8),
    fn init(alloc: std.mem.Allocator): WarningBuffer;
    fn push(_: auto, msg: &[]u8): !void;
    fn items(): &[][]u8;
    fn len(): usize;
    fn deinit(_: auto);
}

export fn setWarningCollector(buf: (&mut WarningBuffer)?);
export fn emitWarning(msg: &[]u8);
export fn jaroWinkler(a: &[]u8, b: &[]u8): f64;
export fn possibleMatches(alloc: std.mem.Allocator, used: &[]u8, possible: &[]string): ![]u8;
export fn raiseUnknownFields(alloc: std.mem.Allocator, options: FromDynamicOptions, type_name: string, obj: &Object, possible: &[]string): void ! DynamicError;
export fn raiseDeprecatedField(alloc: std.mem.Allocator, options: FromDynamicOptions, type_name: string, field_name: string, reason: string): void ! DynamicError;
export fn fromDynamicUnit(val: &Value, _opts: FromDynamicOptions): void ! DynamicError;
export fn fromDynamicBool(val: &Value, _opts: FromDynamicOptions): bool ! DynamicError;
export fn fromDynamicString(alloc: std.mem.Allocator, val: &Value, _opts: FromDynamicOptions): []u8 ! DynamicError;
export fn fromDynamicStr(val: &Value, _opts: FromDynamicOptions): &[]u8 ! DynamicError;
export fn fromDynamicChar(val: &Value, _opts: FromDynamicOptions): u21 ! DynamicError;
export fn fromDynamicU8(val: &Value, _opts: FromDynamicOptions): u8 ! DynamicError;
export fn fromDynamicU16(val: &Value, _opts: FromDynamicOptions): u16 ! DynamicError;
export fn fromDynamicU32(val: &Value, _opts: FromDynamicOptions): u32 ! DynamicError;
export fn fromDynamicU64(val: &Value, _opts: FromDynamicOptions): u64 ! DynamicError;
export fn fromDynamicUsize(val: &Value, _opts: FromDynamicOptions): usize ! DynamicError;
export fn fromDynamicI8(val: &Value, _opts: FromDynamicOptions): i8 ! DynamicError;
export fn fromDynamicI16(val: &Value, _opts: FromDynamicOptions): i16 ! DynamicError;
export fn fromDynamicI32(val: &Value, _opts: FromDynamicOptions): i32 ! DynamicError;
export fn fromDynamicI64(val: &Value, _opts: FromDynamicOptions): i64 ! DynamicError;
export fn fromDynamicIsize(val: &Value, _opts: FromDynamicOptions): isize ! DynamicError;
export fn fromDynamicF32(val: &Value, _opts: FromDynamicOptions): f32 ! DynamicError;
export fn fromDynamicF64(val: &Value, _opts: FromDynamicOptions): f64 ! DynamicError;
export fn fromDynamicNotNanF64(val: &Value, opts: FromDynamicOptions): f64 ! DynamicError;
export fn fromDynamicDurationNs(val: &Value, opts: FromDynamicOptions): u64 ! DynamicError;
export fn fromDynamicArray(val: &Value, _opts: FromDynamicOptions): &[]Value ! DynamicError;
export fn toDynamicNull(): Value;
export fn toDynamicBool(b: bool): Value;
export fn toDynamicString(alloc: std.mem.Allocator, s: &[]u8): !Value;
export fn toDynamicChar(alloc: std.mem.Allocator, cp: u21): !Value;
export fn toDynamicU8(v: u8): Value;
export fn toDynamicU16(v: u16): Value;
export fn toDynamicU32(v: u32): Value;
export fn toDynamicU64(v: u64): Value;
export fn toDynamicUsize(v: usize): Value;
export fn toDynamicI8(v: i8): Value;
export fn toDynamicI16(v: i16): Value;
export fn toDynamicI32(v: i32): Value;
export fn toDynamicI64(v: i64): Value;
export fn toDynamicIsize(v: isize): Value;
export fn toDynamicF32(v: f32): Value;
export fn toDynamicF64(v: f64): Value;
export fn toDynamicDurationNs(ns: u64): Value;
export fn toDynamicStringSlice(alloc: std.mem.Allocator, items: &[]&[]u8): !Value;
export fn placeDynamicField(alloc: std.mem.Allocator, target: &mut Object, field_name: &[]u8, val: Value): !void;
