// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";
export error SchemaGuardError { OutOfMemory, InvalidConfig, EmptyInput, InputTooLarge, NoJsonFound, MaxDepthExceeded, InvalidJsonSyntax, InvalidSchema, EmptyTenantId, EmptySchemaName, EmptySchemaVersion, TenantNotFound, TenantCapacityExceeded, SchemaNotFound, SchemaCapacityExceeded, VersionCapacityExceeded, DuplicateSchemaVersion, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, UnsupportedArchiveFlags, ChecksumMismatch, CorruptArchive, ZstdError }

export enum ValidationMode {
    Strict = 0,
    AutoRepair = 1
}

export enum GuardOutcome {
    PassedClean = 0,
    PassedAfterRepair = 1,
    Rejected = 2
}

export enum RepairActionKind {
    StrippedCodeFence = 0,
    StrippedLeadingProse = 1,
    StrippedTrailingProse = 2,
    ConvertedSingleQuotes = 3,
    EscapedControlChar = 4,
    RemovedTrailingComma = 5,
    QuotedUnquotedKey = 6,
    NormalizedLiteral = 7,
    RemovedComment = 8,
    ClosedTruncatedString = 9,
    ClosedTruncatedContainer = 10,
    DroppedDanglingProperty = 11
}

export enum JsonType {
    Null = 0,
    Boolean = 1,
    Integer = 2,
    Number = 3,
    String = 4,
    Array = 5,
    Object = 6,
    Any = 7
}

export enum ViolationKind {
    TypeMismatch = 0,
    MissingRequired = 1,
    AdditionalPropertyForbidden = 2,
    EnumMismatch = 3,
    MinLengthViolation = 4,
    MaxLengthViolation = 5,
    MinimumViolation = 6,
    MaximumViolation = 7,
    MinItemsViolation = 8,
    MaxItemsViolation = 9,
    JsonSyntaxError = 10,
    RepairRequiredInStrictMode = 11
}

export class RepairOptions {
    allow_single_quotes: bool,
    allow_trailing_commas: bool,
    allow_unquoted_keys: bool,
    allow_comments: bool,
    allow_python_literals: bool,
    escape_raw_newlines: bool,
    auto_close_truncated: bool,
    max_input_bytes: usize,
    max_depth: usize,
    max_actions: usize,
    fn validate(): !void;
}

export class ValidationOptions {
    max_errors: usize,
    max_depth: usize,
    strict_integer_type: bool,
    fn validate(): !void;
}

export class RepairPromptOptions {
    max_errors_in_prompt: usize,
    include_schema: bool,
    include_previous_output: bool,
    max_output_preview_bytes: usize,
}

export class HubConfig {
    max_tenants: usize,
    max_schemas_per_tenant: usize,
    max_versions_per_schema: usize,
    max_input_bytes: usize,
    max_depth: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class RepairAction {
    kind: RepairActionKind,
    offset: u32,
    detail: []u8,
    fn clone(alloc: std.mem.Allocator): !RepairAction;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RepairResult {
    alloc: std.mem.Allocator,
    repaired_json: []u8,
    was_repaired: bool,
    had_markdown_fence: bool,
    was_truncated: bool,
    actions: []RepairAction,
    freed: bool,
    fn actionCount(): usize;
    fn hasAction(kind: RepairActionKind): bool;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RepairResult);
}

export class SchemaViolation {
    kind: ViolationKind,
    path: []u8,
    expected: []u8,
    actual: []u8,
    message: []u8,
    fn clone(alloc: std.mem.Allocator): !SchemaViolation;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValidationResult {
    alloc: std.mem.Allocator,
    valid: bool,
    violations: []SchemaViolation,
    checked_nodes: u32,
    freed: bool,
    fn violationCount(): usize;
    fn hasViolationAt(path: &[]u8, kind: ViolationKind): bool;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ValidationResult);
}

export class GuardResult {
    alloc: std.mem.Allocator,
    outcome: GuardOutcome,
    mode_used: ValidationMode,
    valid: bool,
    was_repaired: bool,
    normalized_json: []u8,
    repair_actions: []RepairAction,
    violations: []SchemaViolation,
    repair_prompt: []u8,
    schema_hash: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut GuardResult);
}

export class SchemaMetaView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    schema_name: []u8,
    version: []u8,
    description: []u8,
    schema_json: []u8,
    default_mode: ValidationMode,
    schema_hash: u64,
    total_requests: u64,
    clean_pass_count: u64,
    repaired_pass_count: u64,
    rejected_count: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut SchemaMetaView);
}

export class TenantGuardStats {
    schema_count: u32,
    version_count: u32,
    total_requests: u64,
    clean_pass_count: u64,
    repaired_pass_count: u64,
    rejected_count: u64,
    total_repairs_applied: u64,
    total_violations: u64,
}

export class HubMetrics {
    tenant_count: u32,
    total_schemas: u32,
    total_versions: u32,
    total_requests: u64,
    clean_pass_count: u64,
    repaired_pass_count: u64,
    rejected_count: u64,
    total_repairs_applied: u64,
    total_violations: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
    schema_count: u32,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    tenants_imported: u32,
    schemas_imported: u32,
    versions_imported: u32,
    raw_bytes: u64,
    compressed_bytes: u64,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn countUtf8Codepoints(s: &[]u8): usize;
export fn dupBytes(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
export fn freeActionSlice(alloc: std.mem.Allocator, s: []RepairAction);
export fn freeViolationSlice(alloc: std.mem.Allocator, s: []SchemaViolation);
export fn actionsToOwnedSlice(alloc: std.mem.Allocator, v: &mut ManagedVec<RepairAction>): ![]RepairAction;
export fn violationsToOwnedSlice(alloc: std.mem.Allocator, v: &mut ManagedVec<SchemaViolation>): ![]SchemaViolation;
export fn isJsonWs(b: u8): bool;
export fn isIdentStart(b: u8): bool;
export fn isIdentContinue(b: u8): bool;
export fn isHexDigit(b: u8): bool;
export fn hexVal(b: u8): u16;
export fn appendEscapedJsonString(buf: &mut OwnedBytes, alloc: std.mem.Allocator, s: &[]u8): !void;
export fn appendUtf8Codepoint(buf: &mut OwnedBytes, alloc: std.mem.Allocator, cp: u21): !void;
export fn appendU64Dec(buf: &mut OwnedBytes, alloc: std.mem.Allocator, v: u64): !void;
export fn appendI64Dec(buf: &mut OwnedBytes, alloc: std.mem.Allocator, v: i64): !void;
export fn appendF64Dec(buf: &mut OwnedBytes, alloc: std.mem.Allocator, v: f64): !void;
export enum JsonNodeTag {
    Null = 0,
    Bool = 1,
    Int = 2,
    Float = 3,
    Str = 4,
    Array = 5,
    Object = 6
}

export class JsonEntry {
    key_off: u32,
    key_len: u32,
    val_idx: u32,
}

export class JsonNode {
    tag: JsonNodeTag,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    start: u32,
    len: u32,
}

export class JsonDoc {
    alloc: std.mem.Allocator,
    nodes: ManagedVec<JsonNode>,
    entries: ManagedVec<JsonEntry>,
    elems: ManagedVec<u32>,
    str_buf: OwnedBytes,
    root: u32,
    freed: bool,
    fn nodeCount(): usize;
    fn rootType(): JsonType;
    fn nodeStr(idx: u32): &[]u8;
    fn entryKey(e: JsonEntry): &[]u8;
    fn findObjectField(obj_idx: u32, key: &[]u8): u32?;
    fn nodeNumberAsF64(idx: u32): f64?;
    fn toCompactJson(out_alloc: std.mem.Allocator): ![]u8;
    fn writeNodeJson(out: &mut OwnedBytes, out_alloc: std.mem.Allocator, idx: u32): !void;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut JsonDoc);
}

export fn nodeTagToJsonType(tag: JsonNodeTag): JsonType;
export class StrictJsonParser {
    src: &[]u8,
    pos: usize,
    max_depth: usize,
    doc: &mut JsonDoc,
    fn skipWs(_: auto);
    fn parseValue(_: auto, depth: usize): !u32;
    fn parseObject(_: auto, depth: usize): !u32;
    fn parseArray(_: auto, depth: usize): !u32;
    fn parseHex4(_: auto): !u16;
    fn parseStringSpan(_: auto): !StrSpan;
    fn parseNumber(_: auto): !u32;
}

export class StrSpan {
    off: u32,
    len: u32,
}

export fn parseStrictJson(alloc: std.mem.Allocator, input: &[]u8, max_depth: usize): !JsonDoc;
export fn jsonNodesEqual(a_doc: &JsonDoc, a_idx: u32, b_doc: &JsonDoc, b_idx: u32, depth: usize): bool;
export enum ContainerKind {
    Object = 0,
    Array = 1
}

export enum ParseExpect {
    Root = 0,
    ObjKeyOrEnd = 1,
    ObjColon = 2,
    ObjValue = 3,
    ObjCommaOrEnd = 4,
    ArrValueOrEnd = 5,
    ArrCommaOrEnd = 6
}

export class ContainerFrame {
    kind: ContainerKind,
    expect: ParseExpect,
    last_comma_out_pos: usize,
    has_pending_comma: bool,
    prop_start_out_pos: usize,
    has_prop_start: bool,
}

export class ExtractSlice {
    slice: &[]u8,
    base_offset: usize,
    had_fence: bool,
    stripped_leading: bool,
    stripped_trailing: bool,
}

export fn pushRepairAction(actions: &mut ManagedVec<RepairAction>, alloc: std.mem.Allocator, max_actions: usize, kind: RepairActionKind, offset: usize, detail: &[]u8): !void;
export fn findCodeFenceSlice(input: &[]u8): ExtractSlice?;
export fn trimLeadingWsOffset(s: &[]u8, start: usize, end: usize): usize;
export fn trimTrailingWsOffset(s: &[]u8, start: usize, end: usize): usize;
export fn locateJsonBoundary(input: &[]u8): !ExtractSlice;
export fn findMatchingContainerEnd(src: &[]u8): usize;
export fn markValueCompleted(stack: &mut ManagedVec<ContainerFrame>);
export fn isExpectingObjectKey(stack: &ManagedVec<ContainerFrame>): bool;
export fn isWordBoundaryByte(b: u8): bool;
export fn repairStringToken(src: &[]u8, pos_ptr: &mut usize, base_offset: usize, out: &mut OwnedBytes, actions: &mut ManagedVec<RepairAction>, alloc: std.mem.Allocator, opts: RepairOptions, was_truncated: &mut bool): !void;
export fn isStrictValidJson(alloc: std.mem.Allocator, input: &[]u8, max_depth: usize): bool;
export fn extractAndRepairJson(alloc: std.mem.Allocator, raw_input: &[]u8, opts: RepairOptions): !RepairResult;
export fn validateSchemaJson(alloc: std.mem.Allocator, schema_json: &[]u8, max_depth: usize): !void;
export fn tryValidateSchemaNode(sdoc: &JsonDoc, idx: u32, depth: usize, max_depth: usize): !void;
export class SchemaValidatorCtx {
    alloc: std.mem.Allocator,
    data_doc: &JsonDoc,
    schema_doc: &JsonDoc,
    opts: ValidationOptions,
    violations: ManagedVec<SchemaViolation>,
    checked_nodes: u32,
    fn addViolation(_: auto, kind: ViolationKind, path: &[]u8, expected: &[]u8, actual: &[]u8, message: &[]u8): !void;
    fn matchesExpectedType(val_idx: u32, expected: JsonType): bool;
    fn validateNode(_: auto, val_idx: u32, schema_idx: u32, path: &[]u8, depth: usize): !void;
}

export fn appendChildFieldPath(buf: &mut OwnedBytes, alloc: std.mem.Allocator, parent: &[]u8, key: &[]u8): !void;
export fn validateJsonAgainstSchema(alloc: std.mem.Allocator, json_bytes: &[]u8, schema_json: &[]u8, opts: ValidationOptions): !ValidationResult;
export fn renderRepairPrompt(out_alloc: std.mem.Allocator, previous_output: &[]u8, schema_json: &[]u8, violations: &[]SchemaViolation, opts: RepairPromptOptions): ![]u8;
export class SchemaVersionEntry {
    version: []u8,
    description: []u8,
    schema_json: []u8,
    default_mode: ValidationMode,
    schema_hash: u64,
    total_requests: u64,
    clean_pass_count: u64,
    repaired_pass_count: u64,
    rejected_count: u64,
    total_repairs_applied: u64,
    total_violations: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SchemaGroup {
    schema_name: []u8,
    versions: ManagedVec<SchemaVersionEntry>,
    fn findVersionIndex(version: &[]u8): usize?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantBucket {
    tenant_id: []u8,
    schemas: ManagedVec<SchemaGroup>,
    fn findSchemaIndex(schema_name: &[]u8): usize?;
    fn totalVersionCount(): u32;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readBytesWithLen(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn appendU8(buf: &mut OwnedBytes, alloc: std.mem.Allocator, v: u8): !void;
export fn appendU32Le(buf: &mut OwnedBytes, alloc: std.mem.Allocator, v: u32): !void;
export fn appendU64Le(buf: &mut OwnedBytes, alloc: std.mem.Allocator, v: u64): !void;
export fn appendBytesWithLen(buf: &mut OwnedBytes, alloc: std.mem.Allocator, s: &[]u8): !void;
export fn computeScgFrameChecksum(frame: &[]u8): u64;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export fn serializeTenantBucket(buf: &mut OwnedBytes, alloc: std.mem.Allocator, t: &TenantBucket): !void;
export class SchemaGuardHub {
    alloc: std.mem.Allocator,
    config: HubConfig,
    tenants: ManagedVec<TenantBucket>,
    freed: bool,
    fn init(alloc: std.mem.Allocator): SchemaGuardHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: HubConfig): !SchemaGuardHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut SchemaGuardHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn hasSchema(tenant_id: &[]u8, schema_name: &[]u8, version: &[]u8): bool;
    fn tenantCount(): usize;
    fn schemaCount(): usize;
    fn versionCount(): usize;
    fn registerSchema(_: auto, tenant_id: &[]u8, schema_name: &[]u8, version: &[]u8, schema_json: &[]u8, default_mode: ValidationMode, description: &[]u8): !u64;
    fn setSchemaMode(_: auto, tenant_id: &[]u8, schema_name: &[]u8, version: &[]u8, new_mode: ValidationMode): !void;
    fn deleteSchemaVersion(_: auto, tenant_id: &[]u8, schema_name: &[]u8, version: &[]u8): !void;
    fn deleteTenant(_: auto, tenant_id: &[]u8): !void;
    fn getSchemaInfo(out_alloc: std.mem.Allocator, tenant_id: &[]u8, schema_name: &[]u8, version: &[]u8): !SchemaMetaView;
    fn guardOutput(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, schema_name: &[]u8, version: &[]u8, raw_llm_output: &[]u8): !GuardResult;
    fn guardOutputWithMode(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, schema_name: &[]u8, version: &[]u8, raw_llm_output: &[]u8, mode: ValidationMode): !GuardResult;
    fn getTenantStats(tenant_id: &[]u8): !TenantGuardStats;
    fn getMetrics(): HubMetrics;
    fn renderMarkdownReport(out_alloc: std.mem.Allocator): ![]u8;
    fn encodeRawToScg1Frame(out_alloc: std.mem.Allocator, raw: &[]u8, schema_count: u32, level: i32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

