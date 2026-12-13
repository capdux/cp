// Type definitions for CP

export fn isFeatureEnabled(disabled_features: u32, flag: u32): bool;
export enum SerovalConstant {
    Null = 0,
    Undefined = 1,
    True = 2,
    False = 3,
    NegativeZero = 4,
    Infinity = 5,
    NegativeInfinity = 6,
    NaN = 7
}

export fn constantToString(c: SerovalConstant): &[]u8;
export fn constantFromTag(tag: u8): SerovalConstant?;
export enum SerovalNodeType {
    Number = 0,
    String = 1,
    Constant = 2,
    BigInt = 3,
    IndexedValue = 4,
    Date = 5,
    RegExp = 6,
    Set = 7,
    Map = 8,
    Array = 9,
    Object = 10,
    NullConstructor = 11,
    Promise = 12,
    Error = 13,
    AggregateError = 14,
    TypedArray = 15,
    BigIntTypedArray = 16,
    WKSymbol = 17,
    Reference = 18,
    ArrayBuffer = 19,
    DataView = 20,
    Boxed = 21,
    Custom = 22,
    SpecialReference = 23,
    IteratorFactory = 24,
    IteratorFactoryInstance = 25,
    AsyncIteratorFactory = 26,
    AsyncIteratorFactoryInstance = 27,
    StreamConstructor = 28,
    StreamNext = 29,
    StreamThrow = 30,
    StreamReturn = 31,
    PromiseConstructor = 32,
    PromiseSuccess = 33,
    PromiseFailure = 34,
    Sequence = 35,
    TemporalInstant = 36,
    TemporalDuration = 37,
    TemporalPlainDate = 38,
    TemporalPlainDateTime = 39,
    TemporalPlainMonthDay = 40,
    TemporalPlainTime = 41,
    TemporalPlainYearMonth = 42,
    TemporalZonedDateTime = 43,
    OpaqueReference = 44
}

export enum ObjectFlag {
    None = 0,
    NonExtensible = 1,
    Sealed = 2,
    Frozen = 3
}

export enum WellKnownSymbol {
    AsyncIterator = 0,
    HasInstance = 1,
    IsConcatSpreadable = 2,
    Iterator = 3,
    Match = 4,
    MatchAll = 5,
    Replace = 6,
    Search = 7,
    Species = 8,
    Split = 9,
    ToPrimitive = 10,
    ToStringTag = 11,
    Unscopables = 12
}

export fn symbolDescription(sym: WellKnownSymbol): &[]u8;
export fn symbolFromTag(tag: u8): WellKnownSymbol?;
export enum ErrorKind {
    Error = 0,
    EvalError = 1,
    RangeError = 2,
    ReferenceError = 3,
    SyntaxError = 4,
    TypeError = 5,
    URIError = 6
}

export fn errorKindName(kind: ErrorKind): &[]u8;
export fn errorKindFromTag(tag: u8): ErrorKind?;
export enum TypedArrayTag {
    Int8Array = 1,
    Int16Array = 2,
    Int32Array = 3,
    Uint8Array = 4,
    Uint16Array = 5,
    Uint32Array = 6,
    Uint8ClampedArray = 7,
    Float32Array = 8,
    Float64Array = 9
}

export fn typedArrayName(tag: TypedArrayTag): &[]u8;
export fn typedArrayBytesPerElement(tag: TypedArrayTag): usize;
export fn typedArrayFromTag(tag: u8): TypedArrayTag?;
export enum BigIntTypedArrayTag {
    BigInt64Array = 1,
    BigUint64Array = 2
}

export fn bigIntTypedArrayName(tag: BigIntTypedArrayTag): &[]u8;
export fn bigIntTypedArrayFromTag(tag: u8): BigIntTypedArrayTag?;
export enum TemporalKind {
    Instant = 0,
    Duration = 1,
    PlainDate = 2,
    PlainDateTime = 3,
    PlainMonthDay = 4,
    PlainTime = 5,
    PlainYearMonth = 6,
    ZonedDateTime = 7
}

export fn temporalKindName(kind: TemporalKind): &[]u8;
export fn temporalKindFromTag(tag: u8): TemporalKind?;
export enum SpecialReference {
    MapSentinel = 0,
    PromiseConstructor = 1,
    PromiseSuccess = 2,
    PromiseFailure = 3,
    StreamConstructor = 4,
    StreamNext = 5,
    StreamThrow = 6,
    StreamReturn = 7,
    IteratorFactory = 8,
    AsyncIteratorFactory = 9,
    Sequence = 10
}

export fn getCrossReferenceHeader(allocator: std.mem.Allocator, scope_id: (&[]u8)?): ![]u8;
export fn isValidPropertyKey(key: &[]u8): bool;
export fn isValidIdentifier(name: &[]u8): bool;
export fn getIdentifier(allocator: std.mem.Allocator, index: usize): ![]u8;
export fn escapeJsString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn formatJsNumber(allocator: std.mem.Allocator, n: f64): ![]u8;
export error SerovalError { UnsupportedType, UnsupportedNode, MissingPlugin, MissingInstance, MissingReference, MissingReferenceForId, UnknownTypedArray, MalformedNode, ConflictedNodeId, DepthLimit, Aborted, LiveStream, PluginValidation, ParseFailure, SerializeFailure, DeserializeFailure, StreamConsumed, StreamOutputUnavailable, InvalidMaxBase64Length, Base64LengthLimit, MalformedBinarySource, MalformedBinaryType, UnknownBinaryType, UnexpectedBinaryType, MissingBinaryRef, InvalidBinaryLimit, ArrayBufferLengthLimit, ArrayLengthLimit }

export enum ErrorStep {
    None,
    Parse,
    Serialize,
    Deserialize
}

export fn errorStepName(step: ErrorStep): &[]u8;
export class CatalogEntry {
    code: &[]u8,
    name: &[]u8,
    summary: &[]u8,
}

export fn getCatalogEntry(code: &[]u8): CatalogEntry?;
export fn getProdMessage(allocator: std.mem.Allocator, code: &[]u8, step: ErrorStep): ![]u8;
export fn errorToCode(e: SerovalError): &[]u8;
export enum ValueKind {
    Constant,
    Number,
    String,
    BigInt,
    Date,
    RegExp,
    Array,
    Object,
    Set,
    Map,
    Error,
    AggregateError,
    ArrayBuffer,
    TypedArray,
    BigIntTypedArray,
    DataView,
    WKSymbol,
    Boxed,
    Reference,
    Promise,
    Sequence,
    Stream,
    Temporal,
    OpaqueReference,
    Custom
}

export class PropEntry {
    key: []u8,
    value_id: usize,
}

export class MapPair {
    key_id: usize,
    value_id: usize,
}

export class SerovalValue {
    kind: ValueKind,
    constant: SerovalConstant,
    num_val: f64,
    str_val: &[]u8,
    str_val2: &[]u8,
    owned_str: bool,
    owned_str2: bool,
    bytes: &[]u8,
    owned_bytes: bool,
    items: std.ArrayList(usize),
    props: std.ArrayList(PropEntry),
    map_entries: std.ArrayList(MapPair),
    object_flag: ObjectFlag,
    null_proto: bool,
    error_kind: ErrorKind,
    typed_array_tag: TypedArrayTag,
    bigint_typed_array_tag: BigIntTypedArrayTag,
    temporal_kind: TemporalKind,
    symbol_tag: WellKnownSymbol,
    byte_offset: usize,
    byte_length: usize,
    inner_id: usize,
    resolved: bool,
    is_live_stream: bool,
    stream_closed: bool,
    stream_errored: bool,
    stream_error_id: usize,
    custom_tag: &[]u8,
    owned_tag: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ValuePool {
    values: std.ArrayList(SerovalValue),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(id: usize): &SerovalValue;
    fn getMut(_: auto, id: usize): &mut SerovalValue;
    fn len(): usize;
    fn addConstant(_: auto, allocator: std.mem.Allocator, c: SerovalConstant): !usize;
    fn addNull(_: auto, allocator: std.mem.Allocator): !usize;
    fn addUndefined(_: auto, allocator: std.mem.Allocator): !usize;
    fn addBool(_: auto, allocator: std.mem.Allocator, b: bool): !usize;
    fn addNumber(_: auto, allocator: std.mem.Allocator, n: f64): !usize;
    fn addString(_: auto, allocator: std.mem.Allocator, s: &[]u8): !usize;
    fn addBigInt(_: auto, allocator: std.mem.Allocator, decimal_str: &[]u8): !usize;
    fn addDate(_: auto, allocator: std.mem.Allocator, iso_or_empty: &[]u8): !usize;
    fn addRegExp(_: auto, allocator: std.mem.Allocator, source: &[]u8, flags: &[]u8): !usize;
    fn addArray(_: auto, allocator: std.mem.Allocator, flag: ObjectFlag): !usize;
    fn arrayPush(_: auto, allocator: std.mem.Allocator, arr_id: usize, elem_id: usize): !void;
    fn arrayPushHole(_: auto, allocator: std.mem.Allocator, arr_id: usize): !void;
    fn addObject(_: auto, allocator: std.mem.Allocator, null_proto: bool, flag: ObjectFlag): !usize;
    fn objectSet(_: auto, allocator: std.mem.Allocator, obj_id: usize, key: &[]u8, val_id: usize): !void;
    fn addSet(_: auto, allocator: std.mem.Allocator): !usize;
    fn setAdd(_: auto, allocator: std.mem.Allocator, set_id: usize, elem_id: usize): !void;
    fn addMap(_: auto, allocator: std.mem.Allocator): !usize;
    fn mapSet(_: auto, allocator: std.mem.Allocator, map_id: usize, key_id: usize, val_id: usize): !void;
    fn addError(_: auto, allocator: std.mem.Allocator, kind: ErrorKind, name: &[]u8, message: &[]u8): !usize;
    fn addAggregateError(_: auto, allocator: std.mem.Allocator, name: &[]u8, message: &[]u8): !usize;
    fn addArrayBuffer(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn addTypedArray(_: auto, allocator: std.mem.Allocator, tag: TypedArrayTag, buf_id: usize, byte_offset: usize, elem_len: usize): !usize;
    fn addBigIntTypedArray(_: auto, allocator: std.mem.Allocator, tag: BigIntTypedArrayTag, buf_id: usize, byte_offset: usize, elem_len: usize): !usize;
    fn addDataView(_: auto, allocator: std.mem.Allocator, buf_id: usize, byte_offset: usize, byte_length: usize): !usize;
    fn addWKSymbol(_: auto, allocator: std.mem.Allocator, sym: WellKnownSymbol): !usize;
    fn addBoxed(_: auto, allocator: std.mem.Allocator, inner_id: usize): !usize;
    fn addReference(_: auto, allocator: std.mem.Allocator, ref_key: &[]u8): !usize;
    fn addPromise(_: auto, allocator: std.mem.Allocator, resolved: bool, inner_id: usize): !usize;
    fn addSequence(_: auto, allocator: std.mem.Allocator): !usize;
    fn addStream(_: auto, allocator: std.mem.Allocator, is_live: bool): !usize;
    fn addTemporal(_: auto, allocator: std.mem.Allocator, kind: TemporalKind, iso_str: &[]u8): !usize;
    fn addOpaqueReference(_: auto, allocator: std.mem.Allocator, key: &[]u8): !usize;
    fn addCustom(_: auto, allocator: std.mem.Allocator, tag: &[]u8, payload_id: usize): !usize;
}

export class ReferenceEntry {
    key: []u8,
    value_id: usize,
}

export class ReferenceMap {
    entries: std.ArrayList(ReferenceEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value_id: usize): !void;
    fn getByKey(key: &[]u8): usize?;
    fn getKeyForValue(value_id: usize): (&[]u8)?;
}

export class PluginInfo {
    tag: &[]u8,
    extends_tag: (&[]u8)?,
}

export class PluginRegistry {
    plugins: std.ArrayList(PluginInfo),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, info: PluginInfo): !void;
    fn has(tag: &[]u8): bool;
}

export fn valuesEqual(pool_a: &ValuePool, id_a: usize, pool_b: &ValuePool, id_b: usize): bool;
export enum ValidatorKind {
    Any,
    String,
    Number,
    Boolean,
    BigInt,
    Null,
    Undefined,
    Date,
    RegExp,
    ArrayBuffer,
    TypedArray,
    Error,
    Array,
    Object,
    Optional,
    Union
}

export class FieldSchema {
    key: &[]u8,
    schema_id: usize,
}

export class ValidatorNode {
    kind: ValidatorKind,
    inner_id: usize,
    fields: std.ArrayList(FieldSchema),
    variants: std.ArrayList(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ValidatorArena {
    nodes: std.ArrayList(ValidatorNode),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn string(_: auto, allocator: std.mem.Allocator): !usize;
    fn number(_: auto, allocator: std.mem.Allocator): !usize;
    fn boolean(_: auto, allocator: std.mem.Allocator): !usize;
    fn bigint(_: auto, allocator: std.mem.Allocator): !usize;
    fn array(_: auto, allocator: std.mem.Allocator, elem_schema: usize): !usize;
    fn optional(_: auto, allocator: std.mem.Allocator, inner_schema: usize): !usize;
    fn object(_: auto, allocator: std.mem.Allocator, fields: &[]FieldSchema): !usize;
    fn unionOf(_: auto, allocator: std.mem.Allocator, variants: &[]usize): !usize;
    fn validate(schema_id: usize, pool: &ValuePool, val_id: usize): bool;
}

export class NodeProp {
    key: []u8,
    value_node: usize,
}

export class NodeMapPair {
    key_node: usize,
    value_node: usize,
}

export class SerovalNode {
    t: SerovalNodeType,
    i: usize?,
    s_num: f64,
    s_const: SerovalConstant,
    s_str: &[]u8,
    owned_s: bool,
    c_str: &[]u8,
    owned_c: bool,
    m_str: &[]u8,
    owned_m: bool,
    error_kind: ErrorKind,
    typed_array_tag: TypedArrayTag,
    bigint_typed_array_tag: BigIntTypedArrayTag,
    symbol_tag: WellKnownSymbol,
    special_ref: SpecialReference,
    object_flag: ObjectFlag,
    a_items: std.ArrayList(usize),
    p_props: std.ArrayList(NodeProp),
    e_pairs: std.ArrayList(NodeMapPair),
    f_node: usize,
    b_offset: usize,
    l_length: usize,
    o_flag: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn encodeArrayBufferBase64(allocator: std.mem.Allocator, bytes: &[]u8, max_len: usize): ![]u8;
export fn decodeArrayBufferBase64(allocator: std.mem.Allocator, b64: &[]u8, max_len: usize): ![]u8;
export class NodeArena {
    nodes: std.ArrayList(SerovalNode),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(idx: usize): &SerovalNode;
    fn getMut(_: auto, idx: usize): &mut SerovalNode;
    fn push(_: auto, allocator: std.mem.Allocator, node: SerovalNode): !usize;
    fn createConstantNode(_: auto, allocator: std.mem.Allocator, c: SerovalConstant): !usize;
    fn createNumberNode(_: auto, allocator: std.mem.Allocator, n: f64): !usize;
    fn createStringNode(_: auto, allocator: std.mem.Allocator, s: &[]u8): !usize;
    fn createBigIntNode(_: auto, allocator: std.mem.Allocator, decimal_str: &[]u8): !usize;
    fn createIndexedValueNode(_: auto, allocator: std.mem.Allocator, ref_id: usize): !usize;
    fn createDateNode(_: auto, allocator: std.mem.Allocator, id: usize, iso: &[]u8): !usize;
    fn createRegExpNode(_: auto, allocator: std.mem.Allocator, id: usize, source: &[]u8, flags: &[]u8): !usize;
    fn createArrayNode(_: auto, allocator: std.mem.Allocator, id: usize, flag: ObjectFlag): !usize;
    fn createObjectNode(_: auto, allocator: std.mem.Allocator, id: usize, null_proto: bool, flag: ObjectFlag): !usize;
    fn createSetNode(_: auto, allocator: std.mem.Allocator, id: usize): !usize;
    fn createMapNode(_: auto, allocator: std.mem.Allocator, id: usize): !usize;
    fn createErrorNode(_: auto, allocator: std.mem.Allocator, id: usize, kind: ErrorKind, name: &[]u8, msg: &[]u8): !usize;
    fn createAggregateErrorNode(_: auto, allocator: std.mem.Allocator, id: usize, name: &[]u8, msg: &[]u8): !usize;
    fn createArrayBufferNode(_: auto, allocator: std.mem.Allocator, id: usize, bytes: &[]u8, max_b64: usize): !usize;
    fn createTypedArrayNode(_: auto, allocator: std.mem.Allocator, id: usize, tag: TypedArrayTag, buf_node: usize, byte_offset: usize, elem_len: usize): !usize;
    fn createBigIntTypedArrayNode(_: auto, allocator: std.mem.Allocator, id: usize, tag: BigIntTypedArrayTag, buf_node: usize, byte_offset: usize, elem_len: usize): !usize;
    fn createDataViewNode(_: auto, allocator: std.mem.Allocator, id: usize, buf_node: usize, byte_offset: usize, byte_len: usize): !usize;
    fn createWKSymbolNode(_: auto, allocator: std.mem.Allocator, id: usize, sym: WellKnownSymbol): !usize;
    fn createBoxedNode(_: auto, allocator: std.mem.Allocator, id: usize, inner_node: usize): !usize;
    fn createReferenceNode(_: auto, allocator: std.mem.Allocator, id: usize, ref_key: &[]u8): !usize;
    fn createPromiseNode(_: auto, allocator: std.mem.Allocator, id: usize, resolved: bool, inner_node: usize): !usize;
    fn createSequenceNode(_: auto, allocator: std.mem.Allocator, id: usize): !usize;
    fn createStreamConstructorNode(_: auto, allocator: std.mem.Allocator, id: usize, is_live: bool): !usize;
    fn createTemporalNode(_: auto, allocator: std.mem.Allocator, id: usize, kind: TemporalKind, iso: &[]u8): !usize;
    fn createOpaqueReferenceNode(_: auto, allocator: std.mem.Allocator, id: usize, key: &[]u8): !usize;
    fn createCustomNode(_: auto, allocator: std.mem.Allocator, id: usize, tag: &[]u8, payload_node: usize): !usize;
    fn createSpecialReferenceNode(_: auto, allocator: std.mem.Allocator, id: usize, sr: SpecialReference): !usize;
}

export fn nodeToJsonString(allocator: std.mem.Allocator, arena: &NodeArena, root_idx: usize, features: u32): ![]u8;
export class ParserOptions {
    disabled_features: u32,
    depth_limit: usize,
    max_base64_length: usize,
    max_array_length: usize,
    refs: (&ReferenceMap)?,
    plugins: (&PluginRegistry)?,
    scope_id: (&[]u8)?,
    aborted: bool,
}

export class IdMapping {
    value_id: usize,
    ref_id: usize,
}

export class ParsedTree {
    arena: NodeArena,
    root: usize,
    features: u32,
    marked_ids: std.ArrayList(usize),
    ref_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isMarked(ref_id: usize): bool;
}

export class ParserContext {
    allocator: std.mem.Allocator,
    pool: &ValuePool,
    options: ParserOptions,
    arena: NodeArena,
    value_to_ref: std.ArrayList(IdMapping),
    marked_ids: std.ArrayList(usize),
    features: u32,
    next_ref_id: usize,
    fn init(allocator: std.mem.Allocator, pool: &ValuePool, options: ParserOptions): ParserContext;
    fn deinit(_: auto);
    fn lookupRef(value_id: usize): usize?;
    fn markRef(_: auto, ref_id: usize): !void;
    fn assignRef(_: auto, value_id: usize): !usize;
    fn checkFeature(_: auto, flag: u32): !void;
    fn parseValue(_: auto, value_id: usize, depth: usize): !usize;
    fn finish(_: auto, root: usize): ParsedTree;
}

export fn parseSync(allocator: std.mem.Allocator, pool: &ValuePool, root_value_id: usize, options: ParserOptions): !ParsedTree;
export class SerializerOptions {
    parser: ParserOptions,
    cross: bool,
    scope_id: (&[]u8)?,
}

export class SerializerContext {
    allocator: std.mem.Allocator,
    tree: &ParsedTree,
    cross: bool,
    scope_id: (&[]u8)?,
    bindings: std.ArrayList(VarBinding),
    deferred: std.ArrayList(DeferredAssign),
    stack_ids: std.ArrayList(usize),
    next_var_idx: usize,
    fn init(allocator: std.mem.Allocator, tree: &ParsedTree, cross: bool, scope_id: (&[]u8)?): SerializerContext;
    fn deinit(_: auto);
    fn getVarName(_: auto, ref_id: usize): !&[]u8;
    fn isOnStack(ref_id: usize): bool;
    fn wrapWithAssign(_: auto, ref_id: usize?, expr: []u8): ![]u8;
    fn emitPropertyKey(key: &[]u8): ![]u8;
    fn emitPropertyAccess(target: &[]u8, key: &[]u8): ![]u8;
    fn scheduleObjectFlag(_: auto, ref_id: usize, flag: ObjectFlag): !void;
    fn serializeNode(_: auto, node_idx: usize): ![]u8;
    fn serializeArray(_: auto, node_idx: usize): ![]u8;
    fn serializeObject(_: auto, node_idx: usize): ![]u8;
    fn serializeSet(_: auto, node_idx: usize): ![]u8;
    fn serializeMap(_: auto, node_idx: usize): ![]u8;
    fn serializeError(_: auto, node_idx: usize): ![]u8;
    fn emitProgram(_: auto): ![]u8;
}

export fn serialize(allocator: std.mem.Allocator, pool: &ValuePool, root_id: usize, options: ParserOptions): ![]u8;
export fn crossSerialize(allocator: std.mem.Allocator, pool: &ValuePool, root_id: usize, options: ParserOptions): ![]u8;
export fn toJSON(allocator: std.mem.Allocator, pool: &ValuePool, root_id: usize, options: ParserOptions): ![]u8;
export class DeserializerOptions {
    max_base64_length: usize,
    max_array_length: usize,
    depth_limit: usize,
    refs: (&ReferenceMap)?,
    plugins: (&PluginRegistry)?,
}

export class DeserializerContext {
    allocator: std.mem.Allocator,
    pool: &mut ValuePool,
    options: DeserializerOptions,
    ref_slots: std.ArrayList(RefSlot),
    fn init(allocator: std.mem.Allocator, pool: &mut ValuePool, options: DeserializerOptions): DeserializerContext;
    fn deinit(_: auto);
    fn assignSlot(_: auto, ref_id: usize?, value_id: usize): !void;
    fn lookupSlot(ref_id: usize): usize?;
    fn deserializeNode(_: auto, arena: &NodeArena, node_idx: usize, depth: usize): !usize;
}

export fn fromParsedTree(allocator: std.mem.Allocator, tree: &ParsedTree, out_pool: &mut ValuePool, options: DeserializerOptions): !usize;
export enum BinTag {
    Constant = 0,
    Number = 1,
    String = 2,
    BigInt = 3,
    Ref = 4,
    Date = 5,
    RegExp = 6,
    Array = 7,
    Hole = 8,
    Object = 9,
    NullObject = 10,
    Set = 11,
    Map = 12,
    Error = 13,
    AggregateError = 14,
    ArrayBuffer = 15,
    TypedArray = 16,
    BigIntTypedArray = 17,
    DataView = 18,
    WKSymbol = 19,
    Boxed = 20,
    ExternalRef = 21,
    Promise = 22,
    Sequence = 23,
    Stream = 24,
    Temporal = 25,
    OpaqueRef = 26,
    Custom = 27,
    EndOfStream = 255
}

export class ByteWriter {
    allocator: std.mem.Allocator,
    bytes: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator): ByteWriter;
    fn deinit(_: auto);
    fn len(): usize;
    fn writeByte(_: auto, v: u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeI32(_: auto, v: i32): !void;
    fn writeF64(_: auto, v: f64): !void;
    fn writeBytes(_: auto, data: &[]u8): !void;
    fn writeString(_: auto, s: &[]u8): !void;
    fn writeStringUtf16Units(_: auto, units: &[]u16): !void;
    fn writeBigIntDecimal(_: auto, decimal_str: &[]u8): !void;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class ByteReader {
    data: &[]u8,
    offset: usize,
    fn init(data: &[]u8): ByteReader;
    fn remaining(): usize;
    fn readByte(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readU32(_: auto): !u32;
    fn readI32(_: auto): !i32;
    fn readF64(_: auto): !f64;
    fn readSlice(_: auto, n: usize): !&[]u8;
    fn readStringAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn readBigIntDecimalAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class BinaryEncoderOptions {
    depth_limit: usize,
    max_array_length: usize,
    max_array_buffer_length: usize,
    refs: (&ReferenceMap)?,
    plugins: (&PluginRegistry)?,
    aborted: bool,
}

export class BinarySerializer {
    allocator: std.mem.Allocator,
    pool: &ValuePool,
    options: BinaryEncoderOptions,
    writer: ByteWriter,
    seen: std.ArrayList(BinRefMap),
    next_ref_id: u32,
    fn init(allocator: std.mem.Allocator, pool: &ValuePool, options: BinaryEncoderOptions): BinarySerializer;
    fn deinit(_: auto);
    fn lookupRef(value_id: usize): u32?;
    fn assignRef(_: auto, value_id: usize): !u32;
    fn encodeValue(_: auto, value_id: usize, depth: usize): !void;
    fn serializeRoot(_: auto, root_id: usize): ![]u8;
}

export fn binarySerialize(allocator: std.mem.Allocator, pool: &ValuePool, root_id: usize, options: BinaryEncoderOptions): ![]u8;
export class BinaryDecoderOptions {
    depth_limit: usize,
    max_array_length: usize,
    max_array_buffer_length: usize,
    max_regexp_source_length: usize,
    refs: (&ReferenceMap)?,
    plugins: (&PluginRegistry)?,
}

export class BinaryDeserializer {
    allocator: std.mem.Allocator,
    pool: &mut ValuePool,
    options: BinaryDecoderOptions,
    ref_slots: std.ArrayList(DecodedRefSlot),
    fn init(allocator: std.mem.Allocator, pool: &mut ValuePool, options: BinaryDecoderOptions): BinaryDeserializer;
    fn deinit(_: auto);
    fn registerRef(_: auto, ref_id: u32, value_id: usize): !void;
    fn lookupRef(ref_id: u32): usize?;
    fn decodeValue(_: auto, reader: &mut ByteReader, depth: usize): !usize;
    fn deserialize(_: auto, data: &[]u8): !usize;
}

export fn binaryDeserialize(allocator: std.mem.Allocator, data: &[]u8, out_pool: &mut ValuePool, options: BinaryDecoderOptions): !usize;
export fn parseJsonTree(allocator: std.mem.Allocator, json_str: &[]u8): !ParsedTree;
export fn fromJSON(allocator: std.mem.Allocator, json_str: &[]u8, out_pool: &mut ValuePool, options: DeserializerOptions): !usize;
export enum StreamEventKind {
    Next,
    Throw,
    Return
}

export class StreamEvent {
    kind: StreamEventKind,
    value_id: usize,
}

export class LiveStreamController {
    events: std.ArrayList(StreamEvent),
    closed: bool,
    consumed: bool,
    output_ready: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn next(_: auto, allocator: std.mem.Allocator, value_id: usize): !void;
    fn throwErr(_: auto, allocator: std.mem.Allocator, error_value_id: usize): !void;
    fn finish(_: auto, allocator: std.mem.Allocator, return_value_id: usize): !void;
    fn consumeEvents(_: auto): !&[]StreamEvent;
    fn isClosed(): bool;
    fn eventCount(): usize;
}

export class CrossDeserializer {
    allocator: std.mem.Allocator,
    pool: &mut ValuePool,
    ctx: DeserializerContext,
    chunk_count: usize,
    fn init(allocator: std.mem.Allocator, pool: &mut ValuePool, options: DeserializerOptions): CrossDeserializer;
    fn deinit(_: auto);
    fn deserializeTree(_: auto, tree: &ParsedTree): !usize;
    fn deserializeJson(_: auto, json_str: &[]u8): !usize;
    fn getReferenceValue(ref_id: usize): usize?;
}

export fn createCrossDeserializer(allocator: std.mem.Allocator, pool: &mut ValuePool, options: DeserializerOptions): CrossDeserializer;
export fn fromCrossJSON(allocator: std.mem.Allocator, json_str: &[]u8, out_pool: &mut ValuePool, options: DeserializerOptions): !usize;
export class Serializer {
    allocator: std.mem.Allocator,
    options: ParserOptions,
    scope_id: (&[]u8)?,
    fn init(allocator: std.mem.Allocator, options: ParserOptions, scope_id: (&[]u8)?): Serializer;
    fn header(): ![]u8;
    fn serializeValue(pool: &ValuePool, root_id: usize): ![]u8;
    fn crossSerializeValue(pool: &ValuePool, root_id: usize): ![]u8;
    fn toJsonString(pool: &ValuePool, root_id: usize): ![]u8;
    fn toBinary(pool: &ValuePool, root_id: usize): ![]u8;
    fn fromBinary(data: &[]u8, out_pool: &mut ValuePool): !usize;
}

export fn emitFunctionString(allocator: std.mem.Allocator, params: &[]&[]u8, body: &[]u8, disabled_features: u32): ![]u8;
export fn emitSpecialReferenceHelper(sr: SpecialReference, disabled_features: u32): &[]u8;
export class FeatureReport {
    uses_arrow: bool,
    uses_promise: bool,
    uses_symbol: bool,
    uses_array_values: bool,
    raw_mask: u32,
}

export fn analyzeFeatures(feature_mask: u32): FeatureReport;
export enum ChunkKind {
    Header,
    Initial,
    PromiseResolve,
    PromiseReject,
    StreamNext,
    StreamThrow,
    StreamReturn,
    Done
}

export class StreamChunk {
    kind: ChunkKind,
    target_ref_id: usize,
    payload: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StreamSerializer {
    allocator: std.mem.Allocator,
    options: ParserOptions,
    scope_id: (&[]u8)?,
    chunks: std.ArrayList(StreamChunk),
    started: bool,
    finished: bool,
    aborted: bool,
    pending_count: usize,
    fn init(allocator: std.mem.Allocator, options: ParserOptions, scope_id: (&[]u8)?): StreamSerializer;
    fn deinit(_: auto);
    fn abort(_: auto);
    fn formatRefSlot(ref_id: usize): ![]u8;
    fn emitHeader(_: auto): !void;
    fn emitInitial(_: auto, pool: &ValuePool, root_id: usize): !void;
    fn emitPromiseResolve(_: auto, target_ref_id: usize, pool: &ValuePool, val_id: usize): !void;
    fn emitPromiseReject(_: auto, target_ref_id: usize, pool: &ValuePool, err_id: usize): !void;
    fn emitStreamNext(_: auto, target_ref_id: usize, pool: &ValuePool, val_id: usize): !void;
    fn emitStreamThrow(_: auto, target_ref_id: usize, pool: &ValuePool, err_id: usize): !void;
    fn emitStreamReturn(_: auto, target_ref_id: usize, pool: &ValuePool, val_id: usize): !void;
    fn emitDone(_: auto): !void;
    fn joinScript(separator: &[]u8): ![]u8;
}

export fn toCrossJSONStream(allocator: std.mem.Allocator, pool: &ValuePool, root_ids: &[]usize, options: ParserOptions): ![][]u8;
export enum BinaryFrameKind {
    Value = 1,
    PromiseResolve = 2,
    PromiseReject = 3,
    StreamNext = 4,
    StreamThrow = 5,
    StreamReturn = 6,
    End = 255
}

export class DecodedBinaryFrame {
    kind: BinaryFrameKind,
    target_ref_id: u32,
    value_id: usize,
}

export class BinaryStreamEncoder {
    allocator: std.mem.Allocator,
    ser: BinarySerializer,
    started: bool,
    finished: bool,
    fn init(allocator: std.mem.Allocator, pool: &ValuePool, options: BinaryEncoderOptions): BinaryStreamEncoder;
    fn deinit(_: auto);
    fn ensureHeader(_: auto): !void;
    fn writeValueFrame(_: auto, value_id: usize): !void;
    fn writePromiseResolveFrame(_: auto, target_ref_id: u32, value_id: usize): !void;
    fn writePromiseRejectFrame(_: auto, target_ref_id: u32, error_id: usize): !void;
    fn writeStreamNextFrame(_: auto, target_ref_id: u32, value_id: usize): !void;
    fn writeStreamThrowFrame(_: auto, target_ref_id: u32, error_id: usize): !void;
    fn writeStreamReturnFrame(_: auto, target_ref_id: u32, value_id: usize): !void;
    fn finish(_: auto): ![]u8;
}

export class BinaryStreamDecoder {
    allocator: std.mem.Allocator,
    decoder: BinaryDeserializer,
    fn init(allocator: std.mem.Allocator, pool: &mut ValuePool, options: BinaryDecoderOptions): BinaryStreamDecoder;
    fn deinit(_: auto);
    fn decodeAllFrames(_: auto, data: &[]u8): ![]DecodedBinaryFrame;
}

export enum PathSegmentKind {
    Property,
    Index,
    MapKey,
    MapValue,
    SetItem,
    BoxedInner,
    PromiseValue,
    CustomPayload
}

export class PathSegment {
    kind: PathSegmentKind,
    key: &[]u8,
    owned_key: bool,
    index: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ErrorPathTracker {
    segments: std.ArrayList(PathSegment),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushProperty(_: auto, allocator: std.mem.Allocator, key: &[]u8): !void;
    fn pushIndex(_: auto, allocator: std.mem.Allocator, idx: usize): !void;
    fn pushTag(_: auto, allocator: std.mem.Allocator, kind: PathSegmentKind, idx: usize): !void;
    fn pop(_: auto, allocator: std.mem.Allocator);
    fn formatPath(allocator: std.mem.Allocator): ![]u8;
}

export class AstStats {
    total_nodes: usize,
    primitive_nodes: usize,
    container_nodes: usize,
    reference_nodes: usize,
    binary_nodes: usize,
    max_depth: usize,
    marked_ref_count: usize,
}

export fn inspectTree(tree: &ParsedTree): AstStats;
export fn prettyPrintAst(allocator: std.mem.Allocator, tree: &ParsedTree): ![]u8;
