// Type definitions for CP

export error Proto3Error { InvalidDuration, InvalidTimestamp, InvalidFieldMask, InvalidBase64, InvalidEnumValue, InvalidWrapper, InvalidValue, InvalidAny, UnknownType, TypeMismatch, MissingType, OutOfMemory }

export enum JsonKind {
    null_val,
    bool_val,
    number_val,
    string_val,
    array_val,
    object_val
}

export class JsonField {
    key: &[]u8,
    value: JsonValue,
}

export class JsonValue {
    kind: JsonKind,
    bool_v: bool,
    num_v: f64,
    str_v: &[]u8,
    arr_v: &[]JsonValue,
    obj_v: &[]JsonField,
    fn nullVal(): JsonValue;
    fn boolVal(v: bool): JsonValue;
    fn numVal(v: f64): JsonValue;
    fn strVal(v: &[]u8): JsonValue;
    fn arrayVal(items: &[]JsonValue): JsonValue;
    fn objectVal(fields: &[]JsonField): JsonValue;
    fn get(key: &[]u8): JsonValue?;
}

export enum ProtoFieldKind {
    double_t,
    float_t,
    int32_t,
    int64_t,
    uint32_t,
    uint64_t,
    sint32_t,
    sint64_t,
    fixed32_t,
    fixed64_t,
    sfixed32_t,
    sfixed64_t,
    bool_t,
    string_t,
    bytes_t,
    enum_t,
    message_t
}

export class EnumEntry {
    name: &[]u8,
    id: i32,
}

export class ProtoEnumType {
    full_name: &[]u8,
    entries: &[]EnumEntry,
    fn nameById(id: i32): (&[]u8)?;
    fn idByName(name: &[]u8): i32?;
}

export class ProtoFieldDesc {
    name: &[]u8,
    kind: ProtoFieldKind,
    repeated: bool,
    is_map: bool,
    enum_type: (&ProtoEnumType)?,
    message_type_name: (&[]u8)?,
}

export class ProtoMessageType {
    full_name: &[]u8,
    fields: &[]ProtoFieldDesc,
    fn findField(name: &[]u8): ProtoFieldDesc?;
}

export enum ProtoValKind {
    null_v,
    bool_v,
    int64_v,
    uint64_v,
    float_v,
    string_v,
    bytes_v,
    enum_num_v,
    enum_str_v,
    list_v,
    map_v,
    message_v
}

export class ProtoFieldVal {
    key: &[]u8,
    value: ProtoValue,
}

export class ProtoValue {
    kind: ProtoValKind,
    bool_v: bool,
    int64_v: i64,
    uint64_v: u64,
    float_v: f64,
    str_v: &[]u8,
    bytes_v: &[]u8,
    enum_num_v: i32,
    list_v: &[]ProtoValue,
    map_v: &[]ProtoFieldVal,
    msg_type_name: &[]u8,
    fn nullVal(): ProtoValue;
    fn boolVal(v: bool): ProtoValue;
    fn int64Val(v: i64): ProtoValue;
    fn uint64Val(v: u64): ProtoValue;
    fn floatVal(v: f64): ProtoValue;
    fn strVal(v: &[]u8): ProtoValue;
    fn bytesVal(v: &[]u8): ProtoValue;
    fn enumNumVal(v: i32): ProtoValue;
    fn enumStrVal(v: &[]u8): ProtoValue;
    fn listVal(items: &[]ProtoValue): ProtoValue;
    fn mapVal(entries: &[]ProtoFieldVal): ProtoValue;
    fn messageVal(type_name: &[]u8, fields: &[]ProtoFieldVal): ProtoValue;
    fn getField(key: &[]u8): ProtoValue?;
}

export class ToProto3JsonOptions {
    numeric_enums: bool,
}

export fn isWrapperType(type_name: &[]u8): bool;
export fn isSpecialAnyJsonType(type_name: &[]u8): bool;
export fn isNumericProtoKind(kind: ProtoFieldKind): bool;
export fn is64BitIntKind(kind: ProtoFieldKind): bool;
export fn resolveEnumValueToString(enum_type: &ProtoEnumType, val: ProtoValue): JsonValue ! Proto3Error;
export fn resolveEnumValueToNumber(enum_type: &ProtoEnumType, val: ProtoValue): JsonValue ! Proto3Error;
export class ProtoDuration {
    seconds: i64,
    nanos: i32,
}

export class ProtoTimestamp {
    seconds: i64,
    nanos: i32,
}

export fn bytesToProto3JSON(alloc: std.mem.Allocator, data: &[]u8): []u8 ! Proto3Error;
export fn bytesFromProto3JSON(alloc: std.mem.Allocator, b64: &[]u8): []u8 ! Proto3Error;
export fn googleProtobufDurationToProto3JSON(alloc: std.mem.Allocator, dur: ProtoDuration): []u8 ! Proto3Error;
export fn googleProtobufDurationFromProto3JSON(s: &[]u8): ProtoDuration ! Proto3Error;
export fn googleProtobufTimestampToProto3JSON(alloc: std.mem.Allocator, ts: ProtoTimestamp): []u8 ! Proto3Error;
export fn googleProtobufTimestampFromProto3JSON(s: &[]u8): ProtoTimestamp ! Proto3Error;
export fn googleProtobufFieldMaskToProto3JSON(alloc: std.mem.Allocator, paths: &[]&[]u8): []u8 ! Proto3Error;
export fn googleProtobufFieldMaskFromProto3JSON(alloc: std.mem.Allocator, s: &[]u8): []&[]u8 ! Proto3Error;
export fn googleProtobufValueToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): JsonValue ! Proto3Error;
export fn googleProtobufStructToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): JsonValue ! Proto3Error;
export fn googleProtobufListValueToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): JsonValue ! Proto3Error;
export fn googleProtobufValueFromProto3JSON(alloc: std.mem.Allocator, j: JsonValue): ProtoValue ! Proto3Error;
export fn googleProtobufStructFromProto3JSON(alloc: std.mem.Allocator, j: JsonValue): ProtoValue ! Proto3Error;
export fn googleProtobufListValueFromProto3JSON(alloc: std.mem.Allocator, j: JsonValue): ProtoValue ! Proto3Error;
export fn wrapperToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): JsonValue ! Proto3Error;
export fn wrapperFromProto3JSON(alloc: std.mem.Allocator, type_name: &[]u8, j: JsonValue): ProtoValue ! Proto3Error;
export class ProtoTypeRegistry {
    alloc: std.mem.Allocator,
    types: std.StringHashMap(*const ProtoMessageType),
    fn init(alloc: std.mem.Allocator): ProtoTypeRegistry;
    fn deinit(_: auto);
    fn register(_: auto, msg_type: &ProtoMessageType): void ! Proto3Error;
    fn lookup(name: &[]u8): (&ProtoMessageType)?;
}

export fn googleProtobufAnyToProto3JSON(alloc: std.mem.Allocator, registry: &ProtoTypeRegistry, obj: ProtoValue, opts: ToProto3JsonOptions): JsonValue ! Proto3Error;
export fn googleProtobufAnyFromProto3JSON(alloc: std.mem.Allocator, registry: &ProtoTypeRegistry, j: JsonValue): ProtoValue ! Proto3Error;
export fn toProto3JSON(alloc: std.mem.Allocator, registry: &ProtoTypeRegistry, obj: ProtoValue, opts: ToProto3JsonOptions): JsonValue ! Proto3Error;
export fn fromProto3JSON(alloc: std.mem.Allocator, registry: &ProtoTypeRegistry, msg_type: &ProtoMessageType, j: JsonValue): ProtoValue ! Proto3Error;
