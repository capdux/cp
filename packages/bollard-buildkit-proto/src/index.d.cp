// Type definitions for CP

export enum WireType {
    Varint,
    Fixed64,
    LengthDelimited,
    StartGroup,
    EndGroup,
    Fixed32
}

export class ProtoKeyValue {
    key: &[]u8,
    value: &[]u8,
    fn init(k: &[]u8, v: &[]u8): ProtoKeyValue;
}

export class ProtoTag {
    field_number: u32,
    wire_type: WireType,
}

export class GrpcMethodDescriptor {
    service: &[]u8,
    method: &[]u8,
    path: &[]u8,
    request_type: &[]u8,
    response_type: &[]u8,
    client_streaming: bool,
    server_streaming: bool,
}

export class ProtoWriter {
    buf: std.ArrayList(u8),
    fn init(): ProtoWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn writeVarint(_: auto, alloc: std.mem.Allocator, value: u64): !void;
    fn writeTag(_: auto, alloc: std.mem.Allocator, field_number: u32, wt: WireType): !void;
    fn writeInt64Field(_: auto, alloc: std.mem.Allocator, field_number: u32, val: i64): !void;
    fn writeInt32Field(_: auto, alloc: std.mem.Allocator, field_number: u32, val: i32): !void;
    fn writeUint64Field(_: auto, alloc: std.mem.Allocator, field_number: u32, val: u64): !void;
    fn writeBoolField(_: auto, alloc: std.mem.Allocator, field_number: u32, val: bool): !void;
    fn writeBytesField(_: auto, alloc: std.mem.Allocator, field_number: u32, data: &[]u8): !void;
    fn writeStringField(_: auto, alloc: std.mem.Allocator, field_number: u32, text: &[]u8): !void;
    fn writeFixed32Field(_: auto, alloc: std.mem.Allocator, field_number: u32, val: u32): !void;
    fn writeFixed64Field(_: auto, alloc: std.mem.Allocator, field_number: u32, val: u64): !void;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class ProtoReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): ProtoReader;
    fn remaining(): usize;
    fn isEof(): bool;
    fn readVarint(_: auto): !u64;
    fn readTag(_: auto): !ProtoTag;
    fn readBytes(_: auto): !&[]u8;
    fn readFixed32(_: auto): !u32;
    fn readFixed64(_: auto): !u64;
    fn skipField(_: auto, wt: WireType): !void;
}

export class GrpcFrame {
    compressed: bool,
    payload: &[]u8,
    fn encodeAlloc(alloc: std.mem.Allocator, compressed: bool, payload: &[]u8): ![]u8;
    fn decode(raw: &[]u8): !GrpcFrame;
}

export fn zigzagEncode64(v: i64): u64;
export fn zigzagDecode64(v: u64): i64;
export enum FsutilPacketPacketType {
    PacketStat,
    PacketReq,
    PacketData,
    PacketFin,
    PacketErr
}

export class FsutilStat {
    path: &[]u8,
    mode: u32,
    uid: u32,
    gid: u32,
    size: i64,
    mod_time: i64,
    linkname: &[]u8,
    devmajor: i64,
    devminor: i64,
    xattrs: &[]ProtoKeyValue,
    fn default(): FsutilStat;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FsutilPacket {
    type_: i32,
    stat: (&[]u8)?,
    id: u32,
    data: &[]u8,
    fn default(): FsutilPacket;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum PbWellKnownExtensionRangeOptionsVerificationState {
    Declaration,
    Unverified
}

export enum PbWellKnownFieldDescriptorProtoType {
    Double,
    Float,
    Int64,
    Uint64,
    Int32,
    Fixed64,
    Fixed32,
    Bool,
    String,
    Group,
    Message,
    Bytes,
    Uint32,
    Enum,
    Sfixed32,
    Sfixed64,
    Sint32,
    Sint64
}

export enum PbWellKnownFieldDescriptorProtoLabel {
    Optional,
    Repeated,
    Required
}

export enum PbWellKnownFileOptionsOptimizeMode {
    Speed,
    CodeSize,
    LiteRuntime
}

export enum PbWellKnownFieldOptionsCType {
    String,
    Cord,
    StringPiece
}

export enum PbWellKnownFieldOptionsJsType {
    JsNormal,
    JsString,
    JsNumber
}

export enum PbWellKnownFieldOptionsOptionRetention {
    RetentionUnknown,
    RetentionRuntime,
    RetentionSource
}

export enum PbWellKnownFieldOptionsOptionTargetType {
    TargetTypeUnknown,
    TargetTypeFile,
    TargetTypeExtensionRange,
    TargetTypeMessage,
    TargetTypeField,
    TargetTypeOneof,
    TargetTypeEnum,
    TargetTypeEnumEntry,
    TargetTypeService,
    TargetTypeMethod
}

export enum PbWellKnownMethodOptionsIdempotencyLevel {
    IdempotencyUnknown,
    NoSideEffects,
    Idempotent
}

export enum PbWellKnownFieldPresence {
    Unknown,
    Explicit,
    Implicit,
    LegacyRequired
}

export enum PbWellKnownEnumType {
    Unknown,
    Open,
    Closed
}

export enum PbWellKnownRepeatedFieldEncoding {
    Unknown,
    Packed,
    Expanded
}

export enum PbWellKnownUtf8Validation {
    Unknown,
    Verify,
    None
}

export enum PbWellKnownMessageEncoding {
    Unknown,
    LengthPrefixed,
    Delimited
}

export enum PbWellKnownJsonFormat {
    Unknown,
    Allow,
    LegacyBestEffort
}

export enum PbWellKnownEnforceNamingStyle {
    Unknown,
    Style2024,
    StyleLegacy
}

export enum PbWellKnownGeneratedCodeInfoAnnotationSemantic {
    None,
    Set,
    Alias
}

export enum PbWellKnownEdition {
    Unknown,
    Legacy,
    Proto2,
    Proto3,
    Edition2023,
    Edition2024,
    Edition2026,
    Unstable,
    Edition1TestOnly,
    Edition2TestOnly,
    Edition99997TestOnly,
    Edition99998TestOnly,
    Edition99999TestOnly,
    Max
}

export enum PbWellKnownSymbolVisibility {
    VisibilityUnset,
    VisibilityLocal,
    VisibilityExport
}

export class PbWellKnownFileDescriptorSet {
    file: &[]&[]u8,
    fn default(): PbWellKnownFileDescriptorSet;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFileDescriptorProto {
    name: (&[]u8)?,
    package_: (&[]u8)?,
    dependency: &[]&[]u8,
    public_dependency: &[]&[]u8,
    weak_dependency: &[]&[]u8,
    option_dependency: &[]&[]u8,
    message_type: &[]&[]u8,
    enum_type: &[]&[]u8,
    service: &[]&[]u8,
    extension: &[]&[]u8,
    options: (&[]u8)?,
    source_code_info: (&[]u8)?,
    syntax: (&[]u8)?,
    edition: i32?,
    fn default(): PbWellKnownFileDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownDescriptorProto {
    name: (&[]u8)?,
    field: &[]&[]u8,
    extension: &[]&[]u8,
    nested_type: &[]&[]u8,
    enum_type: &[]&[]u8,
    extension_range: &[]&[]u8,
    oneof_decl: &[]&[]u8,
    options: (&[]u8)?,
    reserved_range: &[]&[]u8,
    reserved_name: &[]&[]u8,
    visibility: i32?,
    fn default(): PbWellKnownDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownDescriptorProtoExtensionRange {
    start: i32?,
    end: i32?,
    options: (&[]u8)?,
    fn default(): PbWellKnownDescriptorProtoExtensionRange;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownDescriptorProtoReservedRange {
    start: i32?,
    end: i32?,
    fn default(): PbWellKnownDescriptorProtoReservedRange;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownExtensionRangeOptions {
    uninterpreted_option: &[]&[]u8,
    declaration: &[]&[]u8,
    features: (&[]u8)?,
    verification: i32?,
    fn default(): PbWellKnownExtensionRangeOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownExtensionRangeOptionsDeclaration {
    number: i32?,
    full_name: (&[]u8)?,
    type_: (&[]u8)?,
    reserved: bool?,
    repeated: bool?,
    fn default(): PbWellKnownExtensionRangeOptionsDeclaration;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFieldDescriptorProto {
    name: (&[]u8)?,
    number: i32?,
    label: i32?,
    type_: i32?,
    type_name: (&[]u8)?,
    extendee: (&[]u8)?,
    default_value: (&[]u8)?,
    oneof_index: i32?,
    json_name: (&[]u8)?,
    options: (&[]u8)?,
    proto3_optional: bool?,
    fn default(): PbWellKnownFieldDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownOneofDescriptorProto {
    name: (&[]u8)?,
    options: (&[]u8)?,
    fn default(): PbWellKnownOneofDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownEnumDescriptorProto {
    name: (&[]u8)?,
    value: &[]&[]u8,
    options: (&[]u8)?,
    reserved_range: &[]&[]u8,
    reserved_name: &[]&[]u8,
    visibility: i32?,
    fn default(): PbWellKnownEnumDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownEnumDescriptorProtoEnumReservedRange {
    start: i32?,
    end: i32?,
    fn default(): PbWellKnownEnumDescriptorProtoEnumReservedRange;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownEnumValueDescriptorProto {
    name: (&[]u8)?,
    number: i32?,
    options: (&[]u8)?,
    fn default(): PbWellKnownEnumValueDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownServiceDescriptorProto {
    name: (&[]u8)?,
    method: &[]&[]u8,
    options: (&[]u8)?,
    fn default(): PbWellKnownServiceDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownMethodDescriptorProto {
    name: (&[]u8)?,
    input_type: (&[]u8)?,
    output_type: (&[]u8)?,
    options: (&[]u8)?,
    client_streaming: bool?,
    server_streaming: bool?,
    fn default(): PbWellKnownMethodDescriptorProto;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFileOptions {
    java_package: (&[]u8)?,
    java_outer_classname: (&[]u8)?,
    java_multiple_files: bool?,
    java_generate_equals_and_hash: bool?,
    java_string_check_utf8: bool?,
    optimize_for: i32?,
    go_package: (&[]u8)?,
    cc_generic_services: bool?,
    java_generic_services: bool?,
    py_generic_services: bool?,
    deprecated: bool?,
    cc_enable_arenas: bool?,
    objc_class_prefix: (&[]u8)?,
    csharp_namespace: (&[]u8)?,
    swift_prefix: (&[]u8)?,
    php_class_prefix: (&[]u8)?,
    php_namespace: (&[]u8)?,
    php_metadata_namespace: (&[]u8)?,
    ruby_package: (&[]u8)?,
    features: (&[]u8)?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownFileOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownMessageOptions {
    message_set_wire_format: bool?,
    no_standard_descriptor_accessor: bool?,
    deprecated: bool?,
    map_entry: bool?,
    deprecated_legacy_json_field_conflicts: bool?,
    features: (&[]u8)?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownMessageOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFieldOptions {
    ctype: i32?,
    packed_: bool?,
    jstype: i32?,
    lazy: bool?,
    unverified_lazy: bool?,
    deprecated: bool?,
    weak: bool?,
    debug_redact: bool?,
    retention: i32?,
    targets: &[]&[]u8,
    edition_defaults: &[]&[]u8,
    features: (&[]u8)?,
    feature_support: (&[]u8)?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownFieldOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFieldOptionsEditionDefault {
    edition: i32?,
    value: (&[]u8)?,
    fn default(): PbWellKnownFieldOptionsEditionDefault;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFieldOptionsFeatureSupport {
    edition_introduced: i32?,
    edition_deprecated: i32?,
    deprecation_warning: (&[]u8)?,
    edition_removed: i32?,
    removal_error: (&[]u8)?,
    fn default(): PbWellKnownFieldOptionsFeatureSupport;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownOneofOptions {
    features: (&[]u8)?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownOneofOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownEnumOptions {
    allow_alias: bool?,
    deprecated: bool?,
    deprecated_legacy_json_field_conflicts: bool?,
    features: (&[]u8)?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownEnumOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownEnumValueOptions {
    deprecated: bool?,
    features: (&[]u8)?,
    debug_redact: bool?,
    feature_support: (&[]u8)?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownEnumValueOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownServiceOptions {
    features: (&[]u8)?,
    deprecated: bool?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownServiceOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownMethodOptions {
    deprecated: bool?,
    idempotency_level: i32?,
    features: (&[]u8)?,
    uninterpreted_option: &[]&[]u8,
    fn default(): PbWellKnownMethodOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownUninterpretedOption {
    name: &[]&[]u8,
    identifier_value: (&[]u8)?,
    positive_int_value: u64?,
    negative_int_value: i64?,
    double_value: f64?,
    string_value: (&[]u8)?,
    aggregate_value: (&[]u8)?,
    fn default(): PbWellKnownUninterpretedOption;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownUninterpretedOptionNamePart {
    name_part: &[]u8,
    is_extension: bool,
    fn default(): PbWellKnownUninterpretedOptionNamePart;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFeatureSet {
    field_presence: i32?,
    enum_type: i32?,
    repeated_field_encoding: i32?,
    utf8_validation: i32?,
    message_encoding: i32?,
    json_format: i32?,
    enforce_naming_style: i32?,
    default_symbol_visibility: i32?,
    fn default(): PbWellKnownFeatureSet;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFeatureSetVisibilityFeature {
    fn default(): PbWellKnownFeatureSetVisibilityFeature;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFeatureSetDefaults {
    defaults: &[]&[]u8,
    minimum_edition: i32?,
    maximum_edition: i32?,
    fn default(): PbWellKnownFeatureSetDefaults;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownFeatureSetDefaultsFeatureSetEditionDefault {
    edition: i32?,
    overridable_features: (&[]u8)?,
    fixed_features: (&[]u8)?,
    fn default(): PbWellKnownFeatureSetDefaultsFeatureSetEditionDefault;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownSourceCodeInfo {
    location: &[]&[]u8,
    fn default(): PbWellKnownSourceCodeInfo;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownSourceCodeInfoLocation {
    path: &[]&[]u8,
    span: &[]&[]u8,
    leading_comments: (&[]u8)?,
    trailing_comments: (&[]u8)?,
    leading_detached_comments: &[]&[]u8,
    fn default(): PbWellKnownSourceCodeInfoLocation;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownGeneratedCodeInfo {
    annotation: &[]&[]u8,
    fn default(): PbWellKnownGeneratedCodeInfo;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownGeneratedCodeInfoAnnotation {
    path: &[]&[]u8,
    source_file: (&[]u8)?,
    begin: i32?,
    end: i32?,
    semantic: i32?,
    fn default(): PbWellKnownGeneratedCodeInfoAnnotation;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownAny {
    type_url: &[]u8,
    value: &[]u8,
    fn default(): PbWellKnownAny;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PbWellKnownTimestamp {
    seconds: i64,
    nanos: i32,
    fn default(): PbWellKnownTimestamp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class RpcStatus {
    code: i32,
    message: &[]u8,
    details: &[]&[]u8,
    fn default(): RpcStatus;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum HealthHealthCheckResponseServingStatus {
    Unknown,
    Serving,
    NotServing,
    ServiceUnknown
}

export class HealthHealthCheckRequest {
    service: &[]u8,
    fn default(): HealthHealthCheckRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class HealthHealthCheckResponse {
    status: i32,
    fn default(): HealthHealthCheckResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class HealthHealthListRequest {
    statuses: &[]ProtoKeyValue,
    fn default(): HealthHealthListRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SecretsGetSecretRequest {
    id: &[]u8,
    annotations: &[]ProtoKeyValue,
    fn default(): SecretsGetSecretRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SecretsGetSecretResponse {
    data: &[]u8,
    fn default(): SecretsGetSecretResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ApicapsApiCap {
    id: &[]u8,
    enabled: bool,
    deprecated: bool,
    disabled_reason: &[]u8,
    disabled_reason_msg: &[]u8,
    disabled_alternative: &[]u8,
    fn default(): ApicapsApiCap;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum FrontendResultResult {
    RefDeprecated,
    RefsDeprecated,
    Ref,
    Refs
}

export enum FrontendChecksumRequestChecksumAlgo {
    Sha256,
    Sha384,
    Sha512
}

export enum FrontendExecMessageInput {
    Init,
    File,
    Resize,
    Started,
    Exit,
    Done,
    Signal
}

export enum FrontendAttestationKind {
    InToto,
    Bundle
}

export enum FrontendInTotoSubjectKind {
    Self_,
    Raw
}

export class FrontendResult {
    metadata: &[]ProtoKeyValue,
    attestations: &[]ProtoKeyValue,
    result: (&[]u8)?,
    fn default(): FrontendResult;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendRefMapDeprecated {
    refs: &[]ProtoKeyValue,
    fn default(): FrontendRefMapDeprecated;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendRef {
    id: &[]u8,
    def: (&[]u8)?,
    fn default(): FrontendRef;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendRefMap {
    refs: &[]ProtoKeyValue,
    fn default(): FrontendRefMap;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendAttestations {
    attestation: &[]&[]u8,
    fn default(): FrontendAttestations;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendAttestation {
    kind: i32,
    metadata: &[]ProtoKeyValue,
    ref_: (&[]u8)?,
    path: &[]u8,
    in_toto_predicate_type: &[]u8,
    in_toto_subjects: &[]&[]u8,
    fn default(): FrontendAttestation;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendInTotoSubject {
    kind: i32,
    digest: &[]&[]u8,
    name: &[]u8,
    fn default(): FrontendInTotoSubject;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendReturnRequest {
    result: (&[]u8)?,
    error_: (&[]u8)?,
    fn default(): FrontendReturnRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendReturnResponse {
    definitions: &[]ProtoKeyValue,
    fn default(): FrontendReturnResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveImageConfigRequest {
    ref_: &[]u8,
    platform: (&[]u8)?,
    resolve_mode: &[]u8,
    log_name: &[]u8,
    resolver_type: i32,
    session_id: &[]u8,
    store_id: &[]u8,
    source_policies: &[]&[]u8,
    fn default(): FrontendResolveImageConfigRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveImageConfigResponse {
    digest: &[]u8,
    config: &[]u8,
    ref_: &[]u8,
    fn default(): FrontendResolveImageConfigResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceMetaRequest {
    source: (&[]u8)?,
    platform: (&[]u8)?,
    log_name: &[]u8,
    resolve_mode: &[]u8,
    git: (&[]u8)?,
    image: (&[]u8)?,
    http: (&[]u8)?,
    source_policies: &[]&[]u8,
    fn default(): FrontendResolveSourceMetaRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceMetaResponse {
    source: (&[]u8)?,
    image: (&[]u8)?,
    git: (&[]u8)?,
    http: (&[]u8)?,
    fn default(): FrontendResolveSourceMetaResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceImageRequest {
    no_config: bool,
    attestation_chain: bool,
    resolve_attestations: &[]&[]u8,
    fn default(): FrontendResolveSourceImageRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendAttestationChain {
    root: &[]u8,
    image_manifest: &[]u8,
    attestation_manifest: &[]u8,
    signature_manifests: &[]&[]u8,
    blobs: &[]ProtoKeyValue,
    fn default(): FrontendAttestationChain;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceImageResponse {
    digest: &[]u8,
    config: &[]u8,
    attestation_chain: (&[]u8)?,
    fn default(): FrontendResolveSourceImageResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceGitRequest {
    return_object: bool,
    fn default(): FrontendResolveSourceGitRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceGitResponse {
    checksum: &[]u8,
    ref_: &[]u8,
    commit_checksum: &[]u8,
    commit_object: &[]u8,
    tag_object: &[]u8,
    fn default(): FrontendResolveSourceGitResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceHttpResponse {
    checksum: &[]u8,
    filename: &[]u8,
    last_modified: (&[]u8)?,
    checksum_response: (&[]u8)?,
    fn default(): FrontendResolveSourceHttpResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResolveSourceHttpRequest {
    checksum_request: (&[]u8)?,
    fn default(): FrontendResolveSourceHttpRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendChecksumRequest {
    algo: i32,
    suffix: &[]u8,
    fn default(): FrontendChecksumRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendChecksumResponse {
    digest: &[]u8,
    suffix: &[]u8,
    fn default(): FrontendChecksumResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendSolveRequest {
    definition: (&[]u8)?,
    frontend: &[]u8,
    frontend_opt: &[]ProtoKeyValue,
    allow_result_return: bool,
    allow_result_array_ref: bool,
    final: bool,
    exporter_attr: &[]u8,
    cache_imports: &[]&[]u8,
    frontend_inputs: &[]ProtoKeyValue,
    evaluate: bool,
    source_policies: &[]&[]u8,
    fn default(): FrontendSolveRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendCacheOptionsEntry {
    type_: &[]u8,
    attrs: &[]ProtoKeyValue,
    fn default(): FrontendCacheOptionsEntry;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendSolveResponse {
    ref_: &[]u8,
    result: (&[]u8)?,
    fn default(): FrontendSolveResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendReadFileRequest {
    ref_: &[]u8,
    file_path: &[]u8,
    range: (&[]u8)?,
    mount_index: i32,
    fn default(): FrontendReadFileRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendFileRange {
    offset: i64,
    length: i64,
    fn default(): FrontendFileRange;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendReadFileResponse {
    data: &[]u8,
    fn default(): FrontendReadFileResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendReadDirRequest {
    ref_: &[]u8,
    dir_path: &[]u8,
    include_pattern: &[]u8,
    mount_index: i32,
    fn default(): FrontendReadDirRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendReadDirResponse {
    entries: &[]&[]u8,
    fn default(): FrontendReadDirResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendStatFileRequest {
    ref_: &[]u8,
    path: &[]u8,
    mount_index: i32,
    fn default(): FrontendStatFileRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendStatFileResponse {
    stat: (&[]u8)?,
    fn default(): FrontendStatFileResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendEvaluateRequest {
    ref_: &[]u8,
    fn default(): FrontendEvaluateRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendEvaluateResponse {
    frontend_api_caps: &[]&[]u8,
    llb_caps: &[]&[]u8,
    workers: &[]&[]u8,
    fn default(): FrontendEvaluateResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendWarnRequest {
    digest: &[]u8,
    level: i64,
    short: &[]u8,
    detail: &[]&[]u8,
    url: &[]u8,
    info: (&[]u8)?,
    ranges: &[]&[]u8,
    fn default(): FrontendWarnRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendWarnResponse {
    container_id: &[]u8,
    mounts: &[]&[]u8,
    network: i32,
    platform: (&[]u8)?,
    constraints: (&[]u8)?,
    extra_hosts: &[]&[]u8,
    hostname: &[]u8,
    fn default(): FrontendWarnResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendNewContainerResponse {
    container_id: &[]u8,
    fn default(): FrontendNewContainerResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendReleaseContainerResponse {
    process_id: &[]u8,
    input: (&[]u8)?,
    fn default(): FrontendReleaseContainerResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendInitMessage {
    container_id: &[]u8,
    meta: (&[]u8)?,
    fds: &[]&[]u8,
    tty: bool,
    security: i32,
    secretenv: &[]&[]u8,
    fn default(): FrontendInitMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendExitMessage {
    code: u32,
    error_: (&[]u8)?,
    fn default(): FrontendExitMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendStartedMessage {
    fd: u32,
    eof: bool,
    data: &[]u8,
    fn default(): FrontendStartedMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendResizeMessage {
    rows: u32,
    cols: u32,
    fn default(): FrontendResizeMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendSignalMessage {
    name: &[]u8,
    fn default(): FrontendSignalMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendBlob {
    descriptor: (&[]u8)?,
    data: &[]u8,
    fn default(): FrontendBlob;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FrontendDescriptor {
    media_type: &[]u8,
    digest: &[]u8,
    size: i64,
    annotations: &[]ProtoKeyValue,
    fn default(): FrontendDescriptor;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum ControlBuildHistoryEventType {
    Started,
    Complete,
    Deleted
}

export class ControlPruneRequest {
    filter: &[]&[]u8,
    all: bool,
    keep_duration: i64,
    reserved_space: i64,
    max_used_space: i64,
    min_free_space: i64,
    fn default(): ControlPruneRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlDiskUsageRequest {
    filter: &[]&[]u8,
    age_limit: i64,
    fn default(): ControlDiskUsageRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlDiskUsageResponse {
    record: &[]&[]u8,
    fn default(): ControlDiskUsageResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlUsageRecord {
    id: &[]u8,
    mutable: bool,
    in_use: bool,
    size: i64,
    parent: &[]u8,
    created_at: (&[]u8)?,
    last_used_at: (&[]u8)?,
    usage_count: i64,
    description: &[]u8,
    record_type: &[]u8,
    shared: bool,
    parents: &[]&[]u8,
    fn default(): ControlUsageRecord;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlSolveRequest {
    ref_: &[]u8,
    definition: (&[]u8)?,
    exporter_deprecated: &[]u8,
    exporter_attrs_deprecated: &[]ProtoKeyValue,
    session: &[]u8,
    frontend: &[]u8,
    frontend_attrs: &[]ProtoKeyValue,
    cache: (&[]u8)?,
    entitlements: &[]&[]u8,
    frontend_inputs: &[]ProtoKeyValue,
    internal: bool,
    source_policy: (&[]u8)?,
    exporters: &[]&[]u8,
    enable_session_exporter: bool,
    source_policy_session: &[]u8,
    compatibility_version: i64,
    proxy_network: bool,
    fn default(): ControlSolveRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlCacheOptions {
    export_ref_deprecated: &[]u8,
    import_refs_deprecated: &[]&[]u8,
    export_attrs_deprecated: &[]ProtoKeyValue,
    exports: &[]&[]u8,
    imports: &[]&[]u8,
    fn default(): ControlCacheOptions;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlCacheOptionsEntry {
    type_: &[]u8,
    attrs: &[]ProtoKeyValue,
    fn default(): ControlCacheOptionsEntry;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlSolveResponse {
    exporter_response: &[]ProtoKeyValue,
    fn default(): ControlSolveResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlStatusRequest {
    ref_: &[]u8,
    fn default(): ControlStatusRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlStatusResponse {
    vertexes: &[]&[]u8,
    statuses: &[]&[]u8,
    logs: &[]&[]u8,
    warnings: &[]&[]u8,
    fn default(): ControlStatusResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlVertex {
    digest: &[]u8,
    inputs: &[]&[]u8,
    name: &[]u8,
    cached: bool,
    started: (&[]u8)?,
    completed: (&[]u8)?,
    error_: &[]u8,
    progress_group: (&[]u8)?,
    fn default(): ControlVertex;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlVertexStatus {
    id: &[]u8,
    vertex: &[]u8,
    name: &[]u8,
    current: i64,
    total: i64,
    timestamp: (&[]u8)?,
    started: (&[]u8)?,
    completed: (&[]u8)?,
    fn default(): ControlVertexStatus;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlVertexLog {
    vertex: &[]u8,
    timestamp: (&[]u8)?,
    stream: i64,
    msg: &[]u8,
    fn default(): ControlVertexLog;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlVertexWarning {
    vertex: &[]u8,
    level: i64,
    short: &[]u8,
    detail: &[]&[]u8,
    url: &[]u8,
    info: (&[]u8)?,
    ranges: &[]&[]u8,
    fn default(): ControlVertexWarning;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlBytesMessage {
    data: &[]u8,
    fn default(): ControlBytesMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlListWorkersRequest {
    filter: &[]&[]u8,
    fn default(): ControlListWorkersRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlListWorkersResponse {
    record: &[]&[]u8,
    fn default(): ControlListWorkersResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlInfoRequest {
    buildkit_version: (&[]u8)?,
    fn default(): ControlInfoRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlBuildHistoryRequest {
    active_only: bool,
    ref_: &[]u8,
    early_exit: bool,
    filter: &[]&[]u8,
    limit: i32,
    fn default(): ControlBuildHistoryRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlBuildHistoryEvent {
    type_: i32,
    record: (&[]u8)?,
    fn default(): ControlBuildHistoryEvent;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlBuildHistoryRecord {
    ref_: &[]u8,
    frontend: &[]u8,
    frontend_attrs: &[]ProtoKeyValue,
    exporters: &[]&[]u8,
    error_: (&[]u8)?,
    created_at: (&[]u8)?,
    completed_at: (&[]u8)?,
    logs: (&[]u8)?,
    exporter_response: &[]ProtoKeyValue,
    result: (&[]u8)?,
    results: &[]ProtoKeyValue,
    generation: i32,
    trace: (&[]u8)?,
    pinned: bool,
    num_cached_steps: i32,
    num_total_steps: i32,
    num_completed_steps: i32,
    external_error: (&[]u8)?,
    num_warnings: i32,
    fn default(): ControlBuildHistoryRecord;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlUpdateBuildHistoryRequest {
    ref_: &[]u8,
    pinned: bool,
    delete: bool,
    finalize: bool,
    fn default(): ControlUpdateBuildHistoryRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlUpdateBuildHistoryResponse {
    media_type: &[]u8,
    digest: &[]u8,
    size: i64,
    annotations: &[]ProtoKeyValue,
    fn default(): ControlUpdateBuildHistoryResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlBuildResultInfo {
    result_deprecated: (&[]u8)?,
    attestations: &[]&[]u8,
    results: &[]ProtoKeyValue,
    fn default(): ControlBuildResultInfo;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ControlExporter {
    type_: &[]u8,
    attrs: &[]ProtoKeyValue,
    fn default(): ControlExporter;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum SourcePolicyPolicyAction {
    Allow,
    Deny,
    Convert
}

export enum SourcePolicyAttrMatch {
    Equal,
    Notequal,
    Matches
}

export enum SourcePolicyMatchType {
    Wildcard,
    Exact,
    Regex
}

export class SourcePolicyRule {
    action: i32,
    selector: (&[]u8)?,
    updates: (&[]u8)?,
    fn default(): SourcePolicyRule;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SourcePolicyUpdate {
    identifier: &[]u8,
    attrs: &[]ProtoKeyValue,
    fn default(): SourcePolicyUpdate;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SourcePolicySelector {
    identifier: &[]u8,
    match_type: i32,
    constraints: &[]&[]u8,
    fn default(): SourcePolicySelector;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SourcePolicyAttrConstraint {
    key: &[]u8,
    value: &[]u8,
    condition: i32,
    fn default(): SourcePolicyAttrConstraint;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SourcePolicyPolicy {
    version: i64,
    rules: &[]&[]u8,
    fn default(): SourcePolicyPolicy;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BkTypesWorkerRecord {
    id: &[]u8,
    labels: &[]ProtoKeyValue,
    platforms: &[]&[]u8,
    gc_policy: &[]&[]u8,
    buildkit_version: (&[]u8)?,
    cdi_devices: &[]&[]u8,
    fn default(): BkTypesWorkerRecord;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BkTypesGcPolicy {
    all: bool,
    keep_duration: i64,
    filters: &[]&[]u8,
    reserved_space: i64,
    max_used_space: i64,
    min_free_space: i64,
    fn default(): BkTypesGcPolicy;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BkTypesBuildkitVersion {
    package_: &[]u8,
    version: &[]u8,
    revision: &[]u8,
    dockerfile_version: &[]u8,
    fn default(): BkTypesBuildkitVersion;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BkTypesCdiDevice {
    name: &[]u8,
    auto_allow: bool,
    annotations: &[]ProtoKeyValue,
    on_demand: bool,
    fn default(): BkTypesCdiDevice;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncPktBytesMessage {
    data: &[]u8,
    fn default(): FileSyncPktBytesMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncCredentialsRequest {
    host: &[]u8,
    fn default(): FileSyncCredentialsRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncCredentialsResponse {
    username: &[]u8,
    secret: &[]u8,
    fn default(): FileSyncCredentialsResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncFetchTokenRequest {
    client_id: &[]u8,
    host: &[]u8,
    realm: &[]u8,
    service: &[]u8,
    scopes: &[]&[]u8,
    fn default(): FileSyncFetchTokenRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncFetchTokenResponse {
    token: &[]u8,
    expires_in: i64,
    issued_at: i64,
    fn default(): FileSyncFetchTokenResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncGetTokenAuthorityRequest {
    host: &[]u8,
    salt: &[]u8,
    fn default(): FileSyncGetTokenAuthorityRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncGetTokenAuthorityResponse {
    public_key: &[]u8,
    fn default(): FileSyncGetTokenAuthorityResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncVerifyTokenAuthorityRequest {
    host: &[]u8,
    payload: &[]u8,
    salt: &[]u8,
    fn default(): FileSyncVerifyTokenAuthorityRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncVerifyTokenAuthorityResponse {
    signed: &[]u8,
    fn default(): FileSyncVerifyTokenAuthorityResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class FileSyncBytesMessage {
    data: &[]u8,
    fn default(): FileSyncBytesMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SshForwardBytesMessage {
    data: &[]u8,
    fn default(): SshForwardBytesMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SshForwardCheckAgentRequest {
    id: &[]u8,
    fn default(): SshForwardCheckAgentRequest;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SshForwardCheckAgentResponse {
    fn default(): SshForwardCheckAgentResponse;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UploadBytesMessage {
    data: &[]u8,
    fn default(): UploadBytesMessage;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum LlbOpOp {
    Exec,
    Source,
    File,
    Build,
    Merge,
    Diff,
    Passthrough
}

export enum LlbFileActionAction {
    Copy,
    Mkfile,
    Mkdir,
    Rm,
    Symlink
}

export enum LlbUserOptUser {
    ByName,
    ById
}

export enum LlbNetMode {
    Unset,
    Host,
    None
}

export enum LlbSecurityMode {
    Sandbox,
    Insecure
}

export enum LlbMountType {
    Bind,
    Secret,
    Ssh,
    Cache,
    Tmpfs
}

export enum LlbMountContentCache {
    Default,
    On,
    Off
}

export enum LlbCacheSharingOpt {
    Shared,
    Private,
    Locked
}

export class LlbOp {
    inputs: &[]&[]u8,
    platform: (&[]u8)?,
    constraints: (&[]u8)?,
    op: (&[]u8)?,
    fn default(): LlbOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbPlatform {
    architecture: &[]u8,
    os: &[]u8,
    variant: &[]u8,
    os_version: &[]u8,
    os_features: &[]&[]u8,
    fn default(): LlbPlatform;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbInput {
    digest: &[]u8,
    index: i64,
    fn default(): LlbInput;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbExecOp {
    meta: (&[]u8)?,
    mounts: &[]&[]u8,
    network: i32,
    security: i32,
    secretenv: &[]&[]u8,
    cdi_devices: &[]&[]u8,
    fn default(): LlbExecOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbMeta {
    args: &[]&[]u8,
    env: &[]&[]u8,
    cwd: &[]u8,
    user: &[]u8,
    proxy_env: (&[]u8)?,
    extra_hosts: &[]&[]u8,
    hostname: &[]u8,
    ulimit: &[]&[]u8,
    cgroup_parent: &[]u8,
    remove_mount_stubs_recursive: bool,
    valid_exit_codes: &[]&[]u8,
    fn default(): LlbMeta;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbHostIp {
    host: &[]u8,
    ip: &[]u8,
    fn default(): LlbHostIp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbUlimit {
    name: &[]u8,
    soft: i64,
    hard: i64,
    fn default(): LlbUlimit;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbSecretEnv {
    id: &[]u8,
    name: &[]u8,
    optional: bool,
    fn default(): LlbSecretEnv;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbCdiDevice {
    name: &[]u8,
    optional: bool,
    fn default(): LlbCdiDevice;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbMount {
    input: i64,
    selector: &[]u8,
    dest: &[]u8,
    output: i64,
    readonly: bool,
    mount_type: i32,
    tmpfs_opt: (&[]u8)?,
    cache_opt: (&[]u8)?,
    secret_opt: (&[]u8)?,
    ssh_opt: (&[]u8)?,
    result_id: &[]u8,
    content_cache: i32,
    fn default(): LlbMount;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbTmpfsOpt {
    size: i64,
    fn default(): LlbTmpfsOpt;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbCacheOpt {
    id: &[]u8,
    sharing: i32,
    fn default(): LlbCacheOpt;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbSecretOpt {
    id: &[]u8,
    uid: u32,
    gid: u32,
    mode: u32,
    optional: bool,
    fn default(): LlbSecretOpt;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbSshOpt {
    id: &[]u8,
    uid: u32,
    gid: u32,
    mode: u32,
    optional: bool,
    fn default(): LlbSshOpt;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbSourceOp {
    identifier: &[]u8,
    attrs: &[]ProtoKeyValue,
    fn default(): LlbSourceOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbBuildOp {
    builder: i64,
    inputs: &[]ProtoKeyValue,
    def: (&[]u8)?,
    attrs: &[]ProtoKeyValue,
    fn default(): LlbBuildOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbBuildInput {
    input: i64,
    fn default(): LlbBuildInput;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbOpMetadata {
    ignore_cache: bool,
    description: &[]ProtoKeyValue,
    export_cache: (&[]u8)?,
    caps: &[]ProtoKeyValue,
    progress_group: (&[]u8)?,
    linux_resources: (&[]u8)?,
    fn default(): LlbOpMetadata;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbSource {
    locations: &[]ProtoKeyValue,
    infos: &[]&[]u8,
    fn default(): LlbSource;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbLocations {
    locations: &[]&[]u8,
    fn default(): LlbLocations;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbSourceInfo {
    filename: &[]u8,
    data: &[]u8,
    definition: (&[]u8)?,
    language: &[]u8,
    fn default(): LlbSourceInfo;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbLocation {
    source_index: i32,
    ranges: &[]&[]u8,
    fn default(): LlbLocation;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbRange {
    start: (&[]u8)?,
    end: (&[]u8)?,
    fn default(): LlbRange;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbPosition {
    line: i32,
    character: i32,
    fn default(): LlbPosition;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbExportCache {
    value: bool,
    fn default(): LlbExportCache;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbProgressGroup {
    id: &[]u8,
    name: &[]u8,
    weak: bool,
    fn default(): LlbProgressGroup;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbLinuxResources {
    memory: i64,
    memory_swap: i64,
    cpu_shares: u64,
    cpu_period: u64,
    cpu_quota: i64,
    cpuset_cpus: &[]u8,
    cpuset_mems: &[]u8,
    fn default(): LlbLinuxResources;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbProxyEnv {
    http_proxy: &[]u8,
    https_proxy: &[]u8,
    ftp_proxy: &[]u8,
    no_proxy: &[]u8,
    all_proxy: &[]u8,
    fn default(): LlbProxyEnv;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbWorkerConstraints {
    filter: &[]&[]u8,
    fn default(): LlbWorkerConstraints;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbDefinition {
    def: &[]&[]u8,
    metadata: &[]ProtoKeyValue,
    source: (&[]u8)?,
    fn default(): LlbDefinition;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbFileOp {
    actions: &[]&[]u8,
    fn default(): LlbFileOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbFileAction {
    input: i64,
    secondary_input: i64,
    output: i64,
    action: (&[]u8)?,
    fn default(): LlbFileAction;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbFileActionCopy {
    src: &[]u8,
    dest: &[]u8,
    owner: (&[]u8)?,
    mode: i32,
    follow_symlink: bool,
    dir_copy_contents: bool,
    attempt_unpack_docker_compatibility: bool,
    create_dest_path: bool,
    allow_wildcard: bool,
    allow_empty_wildcard: bool,
    timestamp: i64,
    include_patterns: &[]&[]u8,
    exclude_patterns: &[]&[]u8,
    always_replace_existing_dest_paths: bool,
    mode_str: &[]u8,
    required_paths: &[]&[]u8,
    fn default(): LlbFileActionCopy;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbFileActionMkFile {
    path: &[]u8,
    mode: i32,
    data: &[]u8,
    owner: (&[]u8)?,
    timestamp: i64,
    fn default(): LlbFileActionMkFile;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbFileActionSymlink {
    oldpath: &[]u8,
    newpath: &[]u8,
    owner: (&[]u8)?,
    timestamp: i64,
    fn default(): LlbFileActionSymlink;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbFileActionMkDir {
    path: &[]u8,
    mode: i32,
    make_parents: bool,
    owner: (&[]u8)?,
    timestamp: i64,
    fn default(): LlbFileActionMkDir;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbFileActionRm {
    path: &[]u8,
    allow_not_found: bool,
    allow_wildcard: bool,
    fn default(): LlbFileActionRm;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbChownOpt {
    user: (&[]u8)?,
    group: (&[]u8)?,
    fn default(): LlbChownOpt;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbUserOpt {
    user: (&[]u8)?,
    fn default(): LlbUserOpt;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbNamedUserOpt {
    name: &[]u8,
    input: i64,
    fn default(): LlbNamedUserOpt;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbMergeInput {
    input: i64,
    fn default(): LlbMergeInput;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbMergeOp {
    inputs: &[]&[]u8,
    fn default(): LlbMergeOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbLowerDiffInput {
    input: i64,
    fn default(): LlbLowerDiffInput;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbUpperDiffInput {
    input: i64,
    fn default(): LlbUpperDiffInput;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbDiffOp {
    lower: (&[]u8)?,
    upper: (&[]u8)?,
    fn default(): LlbDiffOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbPassthroughOp {
    id: &[]u8,
    outputs: &[]&[]u8,
    fn default(): LlbPassthroughOp;
    fn protoFullName(): &[]u8;
    fn fieldCount(): usize;
    fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8;
}

