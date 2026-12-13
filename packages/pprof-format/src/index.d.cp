// Type definitions for CP

export error PbError { BufferTooSmall, UnexpectedEof, InvalidVarint, InvalidWireType, LengthMismatch }

export class EncodeContext {
    alloc: std.mem.Allocator,
    lengths: std.ArrayListUnmanaged(usize),
    cursor: usize,
    fn init(alloc: std.mem.Allocator): EncodeContext;
    fn deinit(_: auto);
    fn pushLen(_: auto, len: usize): !void;
    fn nextLen(_: auto): !usize;
    fn resetCursor(_: auto);
}

export fn varintLengthU64(value_in: u64): usize;
export fn varintLengthI64(value: i64): usize;
export fn measureTag(field: u32): usize;
export fn encodeTag(buf: []u8, offset: usize, field: u32, wire_type: u3): usize;
export fn encodeVarintU64(buf: []u8, offset: usize, value_in: u64): usize;
export fn encodeVarintI64(buf: []u8, offset: usize, value: i64): usize;
export class DecodedVarint {
    value: u64,
    next_pos: usize,
}

export fn decodeVarintU64(buf: &[]u8, start: usize, end: usize): !DecodedVarint;
export fn decodeVarintI64(buf: &[]u8, start: usize, end: usize): !i64;
export fn decodePackedU64(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize, out: &mut std.ArrayListUnmanaged(u64)): !void;
export fn decodePackedI64(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize, out: &mut std.ArrayListUnmanaged(i64)): !void;
export fn encodeFixed64(buf: []u8, offset: usize, value: u64): usize;
export fn decodeFixed64(buf: &[]u8, start: usize, end: usize): !u64;
export fn decodePackedFixed64(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize, out: &mut std.ArrayListUnmanaged(u64)): !void;
export fn encodeDouble(buf: []u8, offset: usize, value: f64): usize;
export fn decodeDouble(buf: &[]u8, start: usize, end: usize): !f64;
export fn measureU64Field(field: u32, value: u64, always: bool): usize;
export fn encodeU64Field(buf: []u8, offset: usize, field: u32, value: u64, always: bool): usize;
export fn measureI64Field(field: u32, value: i64, always: bool): usize;
export fn encodeI64Field(buf: []u8, offset: usize, field: u32, value: i64, always: bool): usize;
export fn measureBoolField(field: u32, value: bool, always: bool): usize;
export fn encodeBoolField(buf: []u8, offset: usize, field: u32, value: bool, always: bool): usize;
export fn measureFixed64Field(field: u32, value: u64, always: bool): usize;
export fn encodeFixed64Field(buf: []u8, offset: usize, field: u32, value: u64, always: bool): usize;
export fn measureDoubleField(field: u32, value: f64, always: bool): usize;
export fn encodeDoubleField(buf: []u8, offset: usize, field: u32, value: f64, always: bool): usize;
export fn measureBytesField(field: u32, bytes: &[]u8, always: bool): usize;
export fn encodeBytesField(buf: []u8, offset: usize, field: u32, bytes: &[]u8, always: bool): usize;
export fn measureStringField(field: u32, s: &[]u8, always: bool): usize;
export fn encodeStringField(buf: []u8, offset: usize, field: u32, s: &[]u8, always: bool): usize;
export fn measurePackedU64Field(field: u32, values: &[]u64, ctx: &mut EncodeContext): !usize;
export fn encodePackedU64Field(buf: []u8, offset: usize, field: u32, values: &[]u64, ctx: &mut EncodeContext): !usize;
export fn measurePackedI64Field(field: u32, values: &[]i64, ctx: &mut EncodeContext): !usize;
export fn encodePackedI64Field(buf: []u8, offset: usize, field: u32, values: &[]i64, ctx: &mut EncodeContext): !usize;
export fn measurePackedFixed64Field(field: u32, values: &[]u64): usize;
export fn encodePackedFixed64Field(buf: []u8, offset: usize, field: u32, values: &[]u64): usize;
export fn measureSubmessage(field: u32, sub_len: usize, ctx: &mut EncodeContext): !usize;
export fn encodeSubmessageHeader(buf: []u8, offset: usize, field: u32, ctx: &mut EncodeContext): !usize;
export fn verifyEncodedLength(end: usize, expected: usize): !void;
export class FieldSpan {
    field: u32,
    wire_type: u3,
    start: usize,
    end: usize,
}

export class FieldReader {
    buf: &[]u8,
    pos: usize,
    end: usize,
    fn init(buf: &[]u8, start: usize, end: usize): FieldReader;
    fn next(_: auto): !FieldSpan?;
}

export class StringTable {
    alloc: std.mem.Allocator,
    strings: std.ArrayListUnmanaged([]u8),
    index_map: std.StringHashMapUnmanaged(i64),
    fn init(alloc: std.mem.Allocator): !StringTable;
    fn initEmpty(alloc: std.mem.Allocator): StringTable;
    fn deinit(_: auto);
    fn dedup(_: auto, value: &[]u8): !i64;
    fn appendRaw(_: auto, value: &[]u8): !void;
    fn get(idx: i64): (&[]u8)?;
    fn len(): usize;
    fn measure(field: u32): usize;
    fn encodedLength(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize, field: u32): usize;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn encodeSingleEntry(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
}

export class ValueType {
    type_idx: i64,
    unit_idx: i64,
    fn init(type_idx: i64, unit_idx: i64): ValueType;
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(buf: &[]u8, start: usize, end: usize): !ValueType;
}

export class Label {
    key: i64,
    str: i64,
    num: i64,
    num_unit: i64,
    fn strLabel(key: i64, str_idx: i64): Label;
    fn numLabel(key: i64, num: i64, num_unit: i64): Label;
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(buf: &[]u8, start: usize, end: usize): !Label;
}

export class Sample {
    location_id: std.ArrayListUnmanaged(u64),
    value: std.ArrayListUnmanaged(i64),
    label: std.ArrayListUnmanaged(Label),
    fn init(): Sample;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !Sample;
}

export class Mapping {
    id: u64,
    memory_start: u64,
    memory_limit: u64,
    file_offset: u64,
    filename: i64,
    build_id: i64,
    has_functions: bool,
    has_filenames: bool,
    has_line_numbers: bool,
    has_inline_frames: bool,
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(buf: &[]u8, start: usize, end: usize): !Mapping;
}

export class Line {
    function_id: u64,
    line: i64,
    column: i64,
    fn init(function_id: u64, line: i64, column: i64): Line;
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(buf: &[]u8, start: usize, end: usize): !Line;
}

export class Location {
    id: u64,
    mapping_id: u64,
    address: u64,
    line: std.ArrayListUnmanaged(Line),
    is_folded: bool,
    fn init(id: u64, mapping_id: u64, address: u64): Location;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !Location;
}

export class PprofFunction {
    id: u64,
    name: i64,
    system_name: i64,
    filename: i64,
    start_line: i64,
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(buf: &[]u8, start: usize, end: usize): !PprofFunction;
}

export class Profile {
    alloc: std.mem.Allocator,
    sample_type: std.ArrayListUnmanaged(ValueType),
    sample: std.ArrayListUnmanaged(Sample),
    mapping: std.ArrayListUnmanaged(Mapping),
    location: std.ArrayListUnmanaged(Location),
    function: std.ArrayListUnmanaged(PprofFunction),
    string_table: StringTable,
    drop_frames: i64,
    keep_frames: i64,
    time_nanos: i64,
    duration_nanos: i64,
    period_type: ValueType?,
    period: i64,
    comment: std.ArrayListUnmanaged(i64),
    default_sample_type: i64,
    doc_url: i64,
    fn init(alloc: std.mem.Allocator): !Profile;
    fn deinit(_: auto);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8): !Profile;
}

export union AnyValue {
    empty_val: void,
    string_value: []u8,
    bool_value: bool,
    int_value: i64,
    double_value: f64,
    bytes_value: []u8,
    fn fromString(s: []u8): AnyValue;
    fn fromBool(b: bool): AnyValue;
    fn fromInt(v: i64): AnyValue;
    fn fromDouble(v: f64): AnyValue;
    fn fromBytes(b: []u8): AnyValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !AnyValue;
}

export class KeyValue {
    key: []u8,
    value: AnyValue,
    fn init(alloc: std.mem.Allocator, key: &[]u8, value: AnyValue): !KeyValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !KeyValue;
}

export class KeyValueAndUnit {
    key_strindex: i64,
    value: AnyValue,
    unit_strindex: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !KeyValueAndUnit;
}

export class EntityRef {
    schema_url: []u8,
    entity_type: []u8,
    id_keys: std.ArrayListUnmanaged([]u8),
    description_keys: std.ArrayListUnmanaged([]u8),
    fn init(alloc: std.mem.Allocator): !EntityRef;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !EntityRef;
}

export class InstrumentationScope {
    name: []u8,
    version: []u8,
    attributes: std.ArrayListUnmanaged(KeyValue),
    dropped_attributes_count: u64,
    fn init(alloc: std.mem.Allocator, name: &[]u8, version: &[]u8): !InstrumentationScope;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !InstrumentationScope;
}

export class Resource {
    attributes: std.ArrayListUnmanaged(KeyValue),
    dropped_attributes_count: u64,
    entity_refs: std.ArrayListUnmanaged(EntityRef),
    fn init(): Resource;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !Resource;
}

export enum AggregationTemporality {
    unspecified = 0,
    delta = 1,
    cumulative = 2
}

export class OtelValueType {
    type_strindex: i64,
    unit_strindex: i64,
    aggregation_temporality: u32,
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(buf: &[]u8, start: usize, end: usize): !OtelValueType;
}

export class OtelLink {
    trace_id: []u8,
    span_id: []u8,
    fn init(alloc: std.mem.Allocator, trace_id: &[]u8, span_id: &[]u8): !OtelLink;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !OtelLink;
}

export class OtelLine {
    function_index: i64,
    line: i64,
    column: i64,
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(buf: &[]u8, start: usize, end: usize): !OtelLine;
}

export class OtelFunction {
    name_strindex: i64,
    system_name_strindex: i64,
    filename_strindex: i64,
    start_line: i64,
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(buf: &[]u8, start: usize, end: usize): !OtelFunction;
}

export class OtelMapping {
    memory_start: u64,
    memory_limit: u64,
    file_offset: u64,
    filename_strindex: i64,
    attribute_indices: std.ArrayListUnmanaged(i64),
    fn init(): OtelMapping;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !OtelMapping;
}

export class OtelLocation {
    mapping_index: i64,
    address: u64,
    lines: std.ArrayListUnmanaged(OtelLine),
    attribute_indices: std.ArrayListUnmanaged(i64),
    fn init(): OtelLocation;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !OtelLocation;
}

export class OtelStack {
    location_indices: std.ArrayListUnmanaged(i64),
    fn init(): OtelStack;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !OtelStack;
}

export class OtelSample {
    stack_index: i64,
    values: std.ArrayListUnmanaged(i64),
    attribute_indices: std.ArrayListUnmanaged(i64),
    link_index: i64,
    timestamps_unix_nano: std.ArrayListUnmanaged(u64),
    fn init(): OtelSample;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !OtelSample;
}

export class ProfilesDictionary {
    alloc: std.mem.Allocator,
    mapping_table: std.ArrayListUnmanaged(OtelMapping),
    location_table: std.ArrayListUnmanaged(OtelLocation),
    function_table: std.ArrayListUnmanaged(OtelFunction),
    link_table: std.ArrayListUnmanaged(OtelLink),
    string_table: StringTable,
    attribute_table: std.ArrayListUnmanaged(KeyValueAndUnit),
    stack_table: std.ArrayListUnmanaged(OtelStack),
    fn init(alloc: std.mem.Allocator): !ProfilesDictionary;
    fn initEmpty(alloc: std.mem.Allocator): ProfilesDictionary;
    fn deinit(_: auto);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !ProfilesDictionary;
}

export class OtelProfile {
    sample_type: OtelValueType?,
    samples: std.ArrayListUnmanaged(OtelSample),
    time_unix_nano: u64,
    duration_nano: u64,
    period_type: OtelValueType?,
    period: i64,
    profile_id: &[]u8,
    dropped_attributes_count: u64,
    original_payload_format: &[]u8,
    original_payload: &[]u8,
    attribute_indices: std.ArrayListUnmanaged(i64),
    fn init(alloc: std.mem.Allocator): !OtelProfile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !OtelProfile;
}

export class ScopeProfiles {
    scope: InstrumentationScope?,
    profiles: std.ArrayListUnmanaged(OtelProfile),
    schema_url: &[]u8,
    fn init(alloc: std.mem.Allocator): !ScopeProfiles;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !ScopeProfiles;
}

export class ResourceProfiles {
    resource: Resource?,
    scope_profiles: std.ArrayListUnmanaged(ScopeProfiles),
    schema_url: &[]u8,
    fn init(alloc: std.mem.Allocator): !ResourceProfiles;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(ctx: &mut EncodeContext): !usize;
    fn encodeToBuffer(buf: []u8, offset: usize, ctx: &mut EncodeContext): !usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !ResourceProfiles;
}

export class ProfilesData {
    alloc: std.mem.Allocator,
    resource_profiles: std.ArrayListUnmanaged(ResourceProfiles),
    dictionary: ProfilesDictionary?,
    fn init(alloc: std.mem.Allocator): ProfilesData;
    fn deinit(_: auto);
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8): !ProfilesData;
}

export class ExportProfilesPartialSuccess {
    rejected_profiles: i64,
    error_message: &[]u8,
    fn init(alloc: std.mem.Allocator, rejected: i64, msg: &[]u8): !ExportProfilesPartialSuccess;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn measure(): usize;
    fn encodeToBuffer(buf: []u8, offset: usize): usize;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8, start: usize, end: usize): !ExportProfilesPartialSuccess;
}

export class ExportProfilesServiceResponse {
    partial_success: ExportProfilesPartialSuccess?,
    fn init(): ExportProfilesServiceResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, buf: &[]u8): !ExportProfilesServiceResponse;
}

