// @cap/agent-schema-guard — Pure-CP, zero-FFI multi-tenant LLM structured-output
// JSON extraction & auto-repair, recursive JSON Schema validator with JSONPath diagnostics,
// self-healing retry prompt generator, versioned schema registry, and RFC 8878 Zstd ("SCG1")
// cold archive engine for CapClaw / CapCode / CapSurf / Harness DAG pipelines.
//
// Architecture:
//   1. Deterministic LLM JSON Extraction & Auto-Repair (`extractAndRepairJson`):
//      - Strips leading/trailing natural language chatter and Markdown ```json ... ``` fences
//        (including unclosed fences from streamed truncation).
//      - Repairs trailing commas, single-quoted strings, unquoted object keys, unescaped
//        newlines/tabs/control chars inside strings, line/block comments, Python literals
//        (True/False/None), dangling keys/commas, and missing closing `}`/`]` from truncation.
//      - Re-validates the output with the strict RFC 8259 parser so every successful repair
//        returns strictly valid JSON plus a structured `RepairAction` audit trail.
//   2. Recursive JSON Schema Validator & Self-Healing Prompt Generator
//      (`validateJsonAgainstSchema` & `renderRepairPrompt`):
//      - Validates `type` (object/array/string/integer/number/boolean/null or union array),
//        `required`, `properties`, `additionalProperties: false`, `items`, `enum` (deep equality),
//        `minLength`/`maxLength` (UTF-8 codepoint length), `minimum`/`maximum`, `minItems`/`maxItems`.
//      - Produces exact JSONPath diagnostics (e.g. `$.steps[1].action`) and renders a concise,
//        high-signal self-healing retry prompt (`renderRepairPrompt`) for single-turn LLM recovery.
//   3. Multi-Tenant Versioned Schema Registry (`SchemaGuardHub`) & RFC 8878 Zstd ("SCG1") Archive:
//      - Strict tenant isolation with versioned schemas, `Strict` vs `AutoRepair` validation modes,
//        per-tenant and hub-wide pass/repair/reject telemetry, and Markdown status reporting.
//      - 36-byte dual FNV-1a64 self-verifying `"SCG1"` frame compressed via `cap:pack`
//        `zstdCompressWithLevel`/`zstdDecompress`, supporting full and single-tenant export,
//        single-bit tamper detection (`ChecksumMismatch`), and lossless cross-instance restore.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const SCG_MAGIC: []const u8 = "SCG1";
pub const SCG_VERSION: u8 = 1;
pub const SCG_HEADER_SIZE: usize = 36;
pub const SCG_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_MAX_INPUT_BYTES: usize = 4 * 1024 * 1024;
pub const DEFAULT_MAX_DEPTH: usize = 64;
pub const DEFAULT_MAX_REPAIR_ACTIONS: usize = 256;
pub const DEFAULT_MAX_ERRORS: usize = 128;
pub const DEFAULT_MAX_TENANTS: usize = 2_048;
pub const DEFAULT_MAX_SCHEMAS_PER_TENANT: usize = 512;
pub const DEFAULT_MAX_VERSIONS_PER_SCHEMA: usize = 64;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;
pub const BPS_SCALE: u32 = 10_000;
pub const NO_NODE: u32 = 0xffff_ffff;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err SchemaGuardError {
    OutOfMemory,
    InvalidConfig,
    EmptyInput,
    InputTooLarge,
    NoJsonFound,
    MaxDepthExceeded,
    InvalidJsonSyntax,
    InvalidSchema,
    EmptyTenantId,
    EmptySchemaName,
    EmptySchemaVersion,
    TenantNotFound,
    TenantCapacityExceeded,
    SchemaNotFound,
    SchemaCapacityExceeded,
    VersionCapacityExceeded,
    DuplicateSchemaVersion,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    UnsupportedArchiveFlags,
    ChecksumMismatch,
    CorruptArchive,
    ZstdError,
}

pub enum ValidationMode: u8 {
    Strict = 0,
    AutoRepair = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            ValidationMode.Strict => "strict",
            ValidationMode.AutoRepair => "auto_repair",
        };
    }

    pub static fn fromU8(v: u8): ValidationMode! {
        return switch (v) {
            0 => ValidationMode.Strict,
            1 => ValidationMode.AutoRepair,
            else => error.CorruptArchive,
        };
    }
}

pub enum GuardOutcome: u8 {
    PassedClean = 0,
    PassedAfterRepair = 1,
    Rejected = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            GuardOutcome.PassedClean => "passed_clean",
            GuardOutcome.PassedAfterRepair => "passed_after_repair",
            GuardOutcome.Rejected => "rejected",
        };
    }
}

pub enum RepairActionKind: u8 {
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
    DroppedDanglingProperty = 11,

    pub fn asStr(): []const u8 {
        return switch (_) {
            RepairActionKind.StrippedCodeFence => "stripped_code_fence",
            RepairActionKind.StrippedLeadingProse => "stripped_leading_prose",
            RepairActionKind.StrippedTrailingProse => "stripped_trailing_prose",
            RepairActionKind.ConvertedSingleQuotes => "converted_single_quotes",
            RepairActionKind.EscapedControlChar => "escaped_control_char",
            RepairActionKind.RemovedTrailingComma => "removed_trailing_comma",
            RepairActionKind.QuotedUnquotedKey => "quoted_unquoted_key",
            RepairActionKind.NormalizedLiteral => "normalized_literal",
            RepairActionKind.RemovedComment => "removed_comment",
            RepairActionKind.ClosedTruncatedString => "closed_truncated_string",
            RepairActionKind.ClosedTruncatedContainer => "closed_truncated_container",
            RepairActionKind.DroppedDanglingProperty => "dropped_dangling_property",
        };
    }
}

pub enum JsonType: u8 {
    Null = 0,
    Boolean = 1,
    Integer = 2,
    Number = 3,
    String = 4,
    Array = 5,
    Object = 6,
    Any = 7,

    pub fn asStr(): []const u8 {
        return switch (_) {
            JsonType.Null => "null",
            JsonType.Boolean => "boolean",
            JsonType.Integer => "integer",
            JsonType.Number => "number",
            JsonType.String => "string",
            JsonType.Array => "array",
            JsonType.Object => "object",
            JsonType.Any => "any",
        };
    }

    pub static fn fromStr(s: []const u8): JsonType? {
        if (std.mem.eql(u8, s, "null")) { return JsonType.Null; }
        if (std.mem.eql(u8, s, "boolean")) { return JsonType.Boolean; }
        if (std.mem.eql(u8, s, "integer")) { return JsonType.Integer; }
        if (std.mem.eql(u8, s, "number")) { return JsonType.Number; }
        if (std.mem.eql(u8, s, "string")) { return JsonType.String; }
        if (std.mem.eql(u8, s, "array")) { return JsonType.Array; }
        if (std.mem.eql(u8, s, "object")) { return JsonType.Object; }
        return null;
    }
}

pub enum ViolationKind: u8 {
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
    RepairRequiredInStrictMode = 11,

    pub fn asStr(): []const u8 {
        return switch (_) {
            ViolationKind.TypeMismatch => "type_mismatch",
            ViolationKind.MissingRequired => "missing_required",
            ViolationKind.AdditionalPropertyForbidden => "additional_property_forbidden",
            ViolationKind.EnumMismatch => "enum_mismatch",
            ViolationKind.MinLengthViolation => "min_length_violation",
            ViolationKind.MaxLengthViolation => "max_length_violation",
            ViolationKind.MinimumViolation => "minimum_violation",
            ViolationKind.MaximumViolation => "maximum_violation",
            ViolationKind.MinItemsViolation => "min_items_violation",
            ViolationKind.MaxItemsViolation => "max_items_violation",
            ViolationKind.JsonSyntaxError => "json_syntax_error",
            ViolationKind.RepairRequiredInStrictMode => "repair_required_in_strict_mode",
        };
    }
}

pub struct RepairOptions {
    pub allow_single_quotes: bool = true,
    pub allow_trailing_commas: bool = true,
    pub allow_unquoted_keys: bool = true,
    pub allow_comments: bool = true,
    pub allow_python_literals: bool = true,
    pub escape_raw_newlines: bool = true,
    pub auto_close_truncated: bool = true,
    pub max_input_bytes: usize = DEFAULT_MAX_INPUT_BYTES,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
    pub max_actions: usize = DEFAULT_MAX_REPAIR_ACTIONS,

    pub fn validate(): void! {
        if (_.max_input_bytes == 0) {
            return error.InvalidConfig;
        }
        if (_.max_depth == 0 or _.max_depth > 256) {
            return error.InvalidConfig;
        }
        if (_.max_actions == 0) {
            return error.InvalidConfig;
        }
    }
}

pub struct ValidationOptions {
    pub max_errors: usize = DEFAULT_MAX_ERRORS,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
    pub strict_integer_type: bool = true,

    pub fn validate(): void! {
        if (_.max_errors == 0) {
            return error.InvalidConfig;
        }
        if (_.max_depth == 0 or _.max_depth > 256) {
            return error.InvalidConfig;
        }
    }
}

pub struct RepairPromptOptions {
    pub max_errors_in_prompt: usize = 16,
    pub include_schema: bool = true,
    pub include_previous_output: bool = true,
    pub max_output_preview_bytes: usize = 1024,
}

pub struct HubConfig {
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub max_schemas_per_tenant: usize = DEFAULT_MAX_SCHEMAS_PER_TENANT,
    pub max_versions_per_schema: usize = DEFAULT_MAX_VERSIONS_PER_SCHEMA,
    pub max_input_bytes: usize = DEFAULT_MAX_INPUT_BYTES,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0 or _.max_schemas_per_tenant == 0 or _.max_versions_per_schema == 0) {
            return error.InvalidConfig;
        }
        if (_.max_input_bytes == 0 or _.max_depth == 0 or _.max_depth > 256) {
            return error.InvalidConfig;
        }
        if (_.max_archive_bytes < SCG_HEADER_SIZE) {
            return error.InvalidConfig;
        }
    }
}

// ============================================================================
// 2. Public Result & Telemetry Types (Deterministic RAII)
// ============================================================================

pub struct RepairAction {
    pub kind: RepairActionKind,
    pub offset: u32,
    pub detail: []u8,

    pub fn clone(alloc: std.mem.Allocator): RepairAction! {
        const d = dupBytes(alloc, _.detail)?;
        return RepairAction {
            kind: _.kind,
            offset: _.offset,
            detail: d,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) {
            alloc.free(_.detail);
            _.detail = &.{};
        }
    }
}

pub struct RepairResult {
    alloc: std.mem.Allocator,
    pub repaired_json: []u8,
    pub was_repaired: bool,
    pub had_markdown_fence: bool,
    pub was_truncated: bool,
    pub actions: []RepairAction,
    freed: bool = false,

    pub fn actionCount(): usize {
        return _.actions.len;
    }

    pub fn hasAction(kind: RepairActionKind): bool {
        let i: usize = 0;
        while (i < _.actions.len) {
            if (_.actions[i].kind == kind) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        if (_.repaired_json.len > 0) {
            _.alloc.free(_.repaired_json);
            _.repaired_json = &.{};
        }
        let i: usize = 0;
        while (i < _.actions.len) {
            _.actions[i].deinit(_.alloc);
            i += 1;
        }
        if (_.actions.len > 0) {
            _.alloc.free(_.actions);
            _.actions = &.{};
        }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct SchemaViolation {
    pub kind: ViolationKind,
    pub path: []u8,
    pub expected: []u8,
    pub actual: []u8,
    pub message: []u8,

    pub fn clone(alloc: std.mem.Allocator): SchemaViolation! {
        const p = dupBytes(alloc, _.path)?;
        errdefer freeSlice(alloc, p);
        const e = dupBytes(alloc, _.expected)?;
        errdefer freeSlice(alloc, e);
        const a = dupBytes(alloc, _.actual)?;
        errdefer freeSlice(alloc, a);
        const m = dupBytes(alloc, _.message)?;
        return SchemaViolation {
            kind: _.kind,
            path: p,
            expected: e,
            actual: a,
            message: m,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.path);
        freeSlice(alloc, _.expected);
        freeSlice(alloc, _.actual);
        freeSlice(alloc, _.message);
        _.path = &.{};
        _.expected = &.{};
        _.actual = &.{};
        _.message = &.{};
    }
}

pub struct ValidationResult {
    alloc: std.mem.Allocator,
    pub valid: bool,
    pub violations: []SchemaViolation,
    pub checked_nodes: u32,
    freed: bool = false,

    pub fn violationCount(): usize {
        return _.violations.len;
    }

    pub fn hasViolationAt(path: []const u8, kind: ViolationKind): bool {
        let i: usize = 0;
        while (i < _.violations.len) {
            if (_.violations[i].kind == kind and std.mem.eql(u8, _.violations[i].path, path)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        let i: usize = 0;
        while (i < _.violations.len) {
            _.violations[i].deinit(_.alloc);
            i += 1;
        }
        if (_.violations.len > 0) {
            _.alloc.free(_.violations);
            _.violations = &.{};
        }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct GuardResult {
    alloc: std.mem.Allocator,
    pub outcome: GuardOutcome,
    pub mode_used: ValidationMode,
    pub valid: bool,
    pub was_repaired: bool,
    pub normalized_json: []u8,
    pub repair_actions: []RepairAction,
    pub violations: []SchemaViolation,
    pub repair_prompt: []u8,
    pub schema_hash: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        freeSlice(_.alloc, _.normalized_json);
        _.normalized_json = &.{};
        let i: usize = 0;
        while (i < _.repair_actions.len) {
            _.repair_actions[i].deinit(_.alloc);
            i += 1;
        }
        if (_.repair_actions.len > 0) {
            _.alloc.free(_.repair_actions);
            _.repair_actions = &.{};
        }
        let j: usize = 0;
        while (j < _.violations.len) {
            _.violations[j].deinit(_.alloc);
            j += 1;
        }
        if (_.violations.len > 0) {
            _.alloc.free(_.violations);
            _.violations = &.{};
        }
        freeSlice(_.alloc, _.repair_prompt);
        _.repair_prompt = &.{};
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct SchemaMetaView {
    alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub schema_name: []u8,
    pub version: []u8,
    pub description: []u8,
    pub schema_json: []u8,
    pub default_mode: ValidationMode,
    pub schema_hash: u64,
    pub total_requests: u64,
    pub clean_pass_count: u64,
    pub repaired_pass_count: u64,
    pub rejected_count: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        freeSlice(_.alloc, _.tenant_id);
        freeSlice(_.alloc, _.schema_name);
        freeSlice(_.alloc, _.version);
        freeSlice(_.alloc, _.description);
        freeSlice(_.alloc, _.schema_json);
        _.tenant_id = &.{};
        _.schema_name = &.{};
        _.version = &.{};
        _.description = &.{};
        _.schema_json = &.{};
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct TenantGuardStats {
    pub schema_count: u32,
    pub version_count: u32,
    pub total_requests: u64,
    pub clean_pass_count: u64,
    pub repaired_pass_count: u64,
    pub rejected_count: u64,
    pub total_repairs_applied: u64,
    pub total_violations: u64,
}

pub struct HubMetrics {
    pub tenant_count: u32,
    pub total_schemas: u32,
    pub total_versions: u32,
    pub total_requests: u64,
    pub clean_pass_count: u64,
    pub repaired_pass_count: u64,
    pub rejected_count: u64,
    pub total_repairs_applied: u64,
    pub total_violations: u64,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_len: u64,
    pub compressed_len: u64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub schema_count: u32,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) {
            return BPS_SCALE;
        }
        const scaled = (_.compressed_len * @as(u64, BPS_SCALE)) / _.raw_len;
        if (scaled > @as(u64, BPS_SCALE)) {
            return BPS_SCALE;
        }
        return @as(u32, @intCast(scaled));
    }
}

pub struct ArchiveImportReport {
    pub tenants_imported: u32,
    pub schemas_imported: u32,
    pub versions_imported: u32,
    pub raw_bytes: u64,
    pub compressed_bytes: u64,
}

// ============================================================================
// 3. Low-Level Utilities, Hashing & UTF-8 Helpers
// ============================================================================

pub fn computeFnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

pub fn countUtf8Codepoints(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if ((s[i] & 0xc0) != 0x80) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn dupBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return &.{};
    }
    const out = alloc.alloc(u8, src.len) catch return error.OutOfMemory;
    @memcpy(out, src);
    return out;
}

fn freeSlice(alloc: std.mem.Allocator, s: []u8) {
    if (s.len > 0) {
        alloc.free(s);
    }
}

fn isJsonWs(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\r' or b == '\n';
}

fn isIdentStart(b: u8): bool {
    return (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z') or b == '_' or b == '$';
}

fn isIdentContinue(b: u8): bool {
    return isIdentStart(b) or (b >= '0' and b <= '9') or b == '-';
}

fn isHexDigit(b: u8): bool {
    return (b >= '0' and b <= '9') or (b >= 'a' and b <= 'f') or (b >= 'A' and b <= 'F');
}

fn hexVal(b: u8): u16 {
    if (b >= '0' and b <= '9') { return @as(u16, b - '0'); }
    if (b >= 'a' and b <= 'f') { return @as(u16, 10 + (b - 'a')); }
    return @as(u16, 10 + (b - 'A'));
}

fn appendEscapedJsonString(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    buf.append(alloc, '"') catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => buf.appendSlice(alloc, "\\\"") catch return error.OutOfMemory,
            '\\' => buf.appendSlice(alloc, "\\\\") catch return error.OutOfMemory,
            '\n' => buf.appendSlice(alloc, "\\n") catch return error.OutOfMemory,
            '\r' => buf.appendSlice(alloc, "\\r") catch return error.OutOfMemory,
            '\t' => buf.appendSlice(alloc, "\\t") catch return error.OutOfMemory,
            0x08 => buf.appendSlice(alloc, "\\b") catch return error.OutOfMemory,
            0x0c => buf.appendSlice(alloc, "\\f") catch return error.OutOfMemory,
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    let esc: [6]u8 = undefined;
                    esc[0] = '\\';
                    esc[1] = 'u';
                    esc[2] = '0';
                    esc[3] = '0';
                    esc[4] = hex[(c >> 4) & 0x0f];
                    esc[5] = hex[c & 0x0f];
                    buf.appendSlice(alloc, &esc) catch return error.OutOfMemory;
                } else {
                    buf.append(alloc, c) catch return error.OutOfMemory;
                }
            },
        }
        i += 1;
    }
    buf.append(alloc, '"') catch return error.OutOfMemory;
}

fn appendUtf8Codepoint(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, cp: u21): void! {
    let tmp: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(cp, &tmp) catch return error.InvalidJsonSyntax;
    buf.appendSlice(alloc, tmp[0..len]) catch return error.OutOfMemory;
}

fn appendU64Dec(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
    buf.appendSlice(alloc, s) catch return error.OutOfMemory;
}

fn appendI64Dec(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
    buf.appendSlice(alloc, s) catch return error.OutOfMemory;
}

fn appendF64Dec(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: f64): void! {
    let tmp: [64]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
    buf.appendSlice(alloc, s) catch return error.OutOfMemory;
}

// ============================================================================
// 4. Flat-Pool RFC 8259 Strict JSON DOM (`JsonDoc`) & Parser
// ============================================================================

enum JsonNodeTag: u8 {
    Null = 0,
    Bool = 1,
    Int = 2,
    Float = 3,
    Str = 4,
    Array = 5,
    Object = 6,
}

struct JsonEntry {
    key_off: u32,
    key_len: u32,
    val_idx: u32,
}

struct JsonNode {
    tag: JsonNodeTag,
    bool_val: bool = false,
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    start: u32 = 0,
    len: u32 = 0,
}

pub struct JsonDoc {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(JsonNode),
    entries: std.ArrayListUnmanaged(JsonEntry),
    elems: std.ArrayListUnmanaged(u32),
    str_buf: std.ArrayListUnmanaged(u8),
    pub root: u32,
    freed: bool = false,

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn rootType(): JsonType {
        if (_.root >= _.nodes.items.len) {
            return JsonType.Null;
        }
        return nodeTagToJsonType(_.nodes.items[_.root].tag);
    }

    fn nodeStr(idx: u32): []const u8 {
        const n = _.nodes.items[idx];
        return _.str_buf.items[n.start .. n.start + n.len];
    }

    fn entryKey(e: JsonEntry): []const u8 {
        return _.str_buf.items[e.key_off .. e.key_off + e.key_len];
    }

    fn findObjectField(obj_idx: u32, key: []const u8): u32? {
        const n = _.nodes.items[obj_idx];
        if (n.tag != JsonNodeTag.Object) {
            return null;
        }
        let i: u32 = 0;
        while (i < n.len) {
            const e = _.entries.items[n.start + i];
            if (std.mem.eql(u8, _.entryKey(e), key)) {
                return e.val_idx;
            }
            i += 1;
        }
        return null;
    }

    fn nodeNumberAsF64(idx: u32): f64? {
        const n = _.nodes.items[idx];
        return switch (n.tag) {
            JsonNodeTag.Int => @as(f64, @floatFromInt(n.int_val)),
            JsonNodeTag.Float => n.float_val,
            else => null,
        };
    }

    pub fn toCompactJson(out_alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(out_alloc);
        _.writeNodeJson(&out, out_alloc, _.root)?;
        return out.toOwnedSlice(out_alloc) catch return error.OutOfMemory;
    }

    fn writeNodeJson(out: *std.ArrayListUnmanaged(u8), out_alloc: std.mem.Allocator, idx: u32): void! {
        const n = _.nodes.items[idx];
        switch (n.tag) {
            JsonNodeTag.Null => out.appendSlice(out_alloc, "null") catch return error.OutOfMemory,
            JsonNodeTag.Bool => {
                if (n.bool_val) {
                    out.appendSlice(out_alloc, "true") catch return error.OutOfMemory;
                } else {
                    out.appendSlice(out_alloc, "false") catch return error.OutOfMemory;
                }
            },
            JsonNodeTag.Int => appendI64Dec(out, out_alloc, n.int_val)?,
            JsonNodeTag.Float => appendF64Dec(out, out_alloc, n.float_val)?,
            JsonNodeTag.Str => appendEscapedJsonString(out, out_alloc, _.nodeStr(idx))?,
            JsonNodeTag.Array => {
                out.append(out_alloc, '[') catch return error.OutOfMemory;
                let i: u32 = 0;
                while (i < n.len) {
                    if (i > 0) {
                        out.append(out_alloc, ',') catch return error.OutOfMemory;
                    }
                    _.writeNodeJson(out, out_alloc, _.elems.items[n.start + i])?;
                    i += 1;
                }
                out.append(out_alloc, ']') catch return error.OutOfMemory;
            },
            JsonNodeTag.Object => {
                out.append(out_alloc, '{') catch return error.OutOfMemory;
                let i: u32 = 0;
                while (i < n.len) {
                    if (i > 0) {
                        out.append(out_alloc, ',') catch return error.OutOfMemory;
                    }
                    const e = _.entries.items[n.start + i];
                    appendEscapedJsonString(out, out_alloc, _.entryKey(e))?;
                    out.append(out_alloc, ':') catch return error.OutOfMemory;
                    _.writeNodeJson(out, out_alloc, e.val_idx)?;
                    i += 1;
                }
                out.append(out_alloc, '}') catch return error.OutOfMemory;
            },
        }
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        _.nodes.deinit(_.alloc);
        _.entries.deinit(_.alloc);
        _.elems.deinit(_.alloc);
        _.str_buf.deinit(_.alloc);
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

fn nodeTagToJsonType(tag: JsonNodeTag): JsonType {
    return switch (tag) {
        JsonNodeTag.Null => JsonType.Null,
        JsonNodeTag.Bool => JsonType.Boolean,
        JsonNodeTag.Int => JsonType.Integer,
        JsonNodeTag.Float => JsonType.Number,
        JsonNodeTag.Str => JsonType.String,
        JsonNodeTag.Array => JsonType.Array,
        JsonNodeTag.Object => JsonType.Object,
    };
}

struct StrictJsonParser {
    src: []const u8,
    pos: usize,
    max_depth: usize,
    doc: *JsonDoc,

    fn skipWs(*_) {
        while (_.pos < _.src.len and isJsonWs(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn parseValue(*_, depth: usize): u32! {
        if (depth > _.max_depth) {
            return error.MaxDepthExceeded;
        }
        _.skipWs();
        if (_.pos >= _.src.len) {
            return error.InvalidJsonSyntax;
        }
        const ch = _.src[_.pos];
        if (ch == '{') {
            return _.parseObject(depth);
        }
        if (ch == '[') {
            return _.parseArray(depth);
        }
        if (ch == '"') {
            const span = _.parseStringSpan()?;
            const idx = @as(u32, @intCast(_.doc.nodes.items.len));
            _.doc.nodes.append(_.doc.alloc, JsonNode {
                tag: JsonNodeTag.Str,
                start: span.off,
                len: span.len,
            }) catch return error.OutOfMemory;
            return idx;
        }
        if (ch == 't') {
            if (_.pos + 4 <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                const idx = @as(u32, @intCast(_.doc.nodes.items.len));
                _.doc.nodes.append(_.doc.alloc, JsonNode {
                    tag: JsonNodeTag.Bool,
                    bool_val: true,
                }) catch return error.OutOfMemory;
                return idx;
            }
            return error.InvalidJsonSyntax;
        }
        if (ch == 'f') {
            if (_.pos + 5 <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                const idx = @as(u32, @intCast(_.doc.nodes.items.len));
                _.doc.nodes.append(_.doc.alloc, JsonNode {
                    tag: JsonNodeTag.Bool,
                    bool_val: false,
                }) catch return error.OutOfMemory;
                return idx;
            }
            return error.InvalidJsonSyntax;
        }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                const idx = @as(u32, @intCast(_.doc.nodes.items.len));
                _.doc.nodes.append(_.doc.alloc, JsonNode {
                    tag: JsonNodeTag.Null,
                }) catch return error.OutOfMemory;
                return idx;
            }
            return error.InvalidJsonSyntax;
        }
        if (ch == '-' or (ch >= '0' and ch <= '9')) {
            return _.parseNumber();
        }
        return error.InvalidJsonSyntax;
    }

    fn parseObject(*_, depth: usize): u32! {
        _.pos += 1; // '{'
        _.skipWs();

        let local_entries: std.ArrayListUnmanaged(JsonEntry) = .empty;
        defer local_entries.deinit(_.doc.alloc);

        if (_.pos < _.src.len and _.src[_.pos] == '}') {
            _.pos += 1;
        } else {
            while (true) {
                _.skipWs();
                if (_.pos >= _.src.len or _.src[_.pos] != '"') {
                    return error.InvalidJsonSyntax;
                }
                const key_span = _.parseStringSpan()?;
                _.skipWs();
                if (_.pos >= _.src.len or _.src[_.pos] != ':') {
                    return error.InvalidJsonSyntax;
                }
                _.pos += 1;
                const val_idx = _.parseValue(depth + 1)?;
                local_entries.append(_.doc.alloc, JsonEntry {
                    key_off: key_span.off,
                    key_len: key_span.len,
                    val_idx: val_idx,
                }) catch return error.OutOfMemory;

                _.skipWs();
                if (_.pos >= _.src.len) {
                    return error.InvalidJsonSyntax;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    break;
                }
                return error.InvalidJsonSyntax;
            }
        }

        const start = @as(u32, @intCast(_.doc.entries.items.len));
        if (local_entries.items.len > 0) {
            _.doc.entries.appendSlice(_.doc.alloc, local_entries.items) catch return error.OutOfMemory;
        }
        const idx = @as(u32, @intCast(_.doc.nodes.items.len));
        _.doc.nodes.append(_.doc.alloc, JsonNode {
            tag: JsonNodeTag.Object,
            start: start,
            len: @as(u32, @intCast(local_entries.items.len)),
        }) catch return error.OutOfMemory;
        return idx;
    }

    fn parseArray(*_, depth: usize): u32! {
        _.pos += 1; // '['
        _.skipWs();

        let local_elems: std.ArrayListUnmanaged(u32) = .empty;
        defer local_elems.deinit(_.doc.alloc);

        if (_.pos < _.src.len and _.src[_.pos] == ']') {
            _.pos += 1;
        } else {
            while (true) {
                const val_idx = _.parseValue(depth + 1)?;
                local_elems.append(_.doc.alloc, val_idx) catch return error.OutOfMemory;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return error.InvalidJsonSyntax;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    break;
                }
                return error.InvalidJsonSyntax;
            }
        }

        const start = @as(u32, @intCast(_.doc.elems.items.len));
        if (local_elems.items.len > 0) {
            _.doc.elems.appendSlice(_.doc.alloc, local_elems.items) catch return error.OutOfMemory;
        }
        const idx = @as(u32, @intCast(_.doc.nodes.items.len));
        _.doc.nodes.append(_.doc.alloc, JsonNode {
            tag: JsonNodeTag.Array,
            start: start,
            len: @as(u32, @intCast(local_elems.items.len)),
        }) catch return error.OutOfMemory;
        return idx;
    }

    fn parseHex4(*_): u16! {
        if (_.pos + 4 > _.src.len) {
            return error.InvalidJsonSyntax;
        }
        let v: u16 = 0;
        let i: usize = 0;
        while (i < 4) {
            const c = _.src[_.pos + i];
            if (!isHexDigit(c)) {
                return error.InvalidJsonSyntax;
            }
            v = (v << 4) | hexVal(c);
            i += 1;
        }
        _.pos += 4;
        return v;
    }

    fn parseStringSpan(*_): StrSpan! {
        if (_.pos >= _.src.len or _.src[_.pos] != '"') {
            return error.InvalidJsonSyntax;
        }
        _.pos += 1;
        const off = @as(u32, @intCast(_.doc.str_buf.items.len));
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                _.pos += 1;
                const end_off = @as(u32, @intCast(_.doc.str_buf.items.len));
                return StrSpan { off: off, len: end_off - off };
            }
            if (c < 0x20) {
                return error.InvalidJsonSyntax;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) {
                    return error.InvalidJsonSyntax;
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => _.doc.str_buf.append(_.doc.alloc, '"') catch return error.OutOfMemory,
                    '\\' => _.doc.str_buf.append(_.doc.alloc, '\\') catch return error.OutOfMemory,
                    '/' => _.doc.str_buf.append(_.doc.alloc, '/') catch return error.OutOfMemory,
                    'b' => _.doc.str_buf.append(_.doc.alloc, 0x08) catch return error.OutOfMemory,
                    'f' => _.doc.str_buf.append(_.doc.alloc, 0x0c) catch return error.OutOfMemory,
                    'n' => _.doc.str_buf.append(_.doc.alloc, '\n') catch return error.OutOfMemory,
                    'r' => _.doc.str_buf.append(_.doc.alloc, '\r') catch return error.OutOfMemory,
                    't' => _.doc.str_buf.append(_.doc.alloc, '\t') catch return error.OutOfMemory,
                    'u' => {
                        const hi = _.parseHex4()?;
                        if (hi >= 0xd800 and hi <= 0xdbff) {
                            if (_.pos + 2 > _.src.len or _.src[_.pos] != '\\' or _.src[_.pos + 1] != 'u') {
                                return error.InvalidJsonSyntax;
                            }
                            _.pos += 2;
                            const lo = _.parseHex4()?;
                            if (lo < 0xdc00 or lo > 0xdfff) {
                                return error.InvalidJsonSyntax;
                            }
                            const cp: u21 = 0x10000 + (@as(u21, hi - 0xd800) << 10) + @as(u21, lo - 0xdc00);
                            appendUtf8Codepoint(&_.doc.str_buf, _.doc.alloc, cp)?;
                        } else if (hi >= 0xdc00 and hi <= 0xdfff) {
                            return error.InvalidJsonSyntax;
                        } else {
                            appendUtf8Codepoint(&_.doc.str_buf, _.doc.alloc, @as(u21, hi))?;
                        }
                    },
                    else => return error.InvalidJsonSyntax,
                }
            } else {
                _.doc.str_buf.append(_.doc.alloc, c) catch return error.OutOfMemory;
                _.pos += 1;
            }
        }
        return error.InvalidJsonSyntax;
    }

    fn parseNumber(*_): u32! {
        const start_pos = _.pos;
        if (_.pos < _.src.len and _.src[_.pos] == '-') {
            _.pos += 1;
        }
        if (_.pos >= _.src.len) {
            return error.InvalidJsonSyntax;
        }
        if (_.src[_.pos] == '0') {
            _.pos += 1;
            if (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
                return error.InvalidJsonSyntax;
            }
        } else if (_.src[_.pos] >= '1' and _.src[_.pos] <= '9') {
            while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        } else {
            return error.InvalidJsonSyntax;
        }

        let is_float = false;
        if (_.pos < _.src.len and _.src[_.pos] == '.') {
            is_float = true;
            _.pos += 1;
            if (_.pos >= _.src.len or !(_.src[_.pos] >= '0' and _.src[_.pos] <= '9')) {
                return error.InvalidJsonSyntax;
            }
            while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        if (_.pos < _.src.len and (_.src[_.pos] == 'e' or _.src[_.pos] == 'E')) {
            is_float = true;
            _.pos += 1;
            if (_.pos < _.src.len and (_.src[_.pos] == '+' or _.src[_.pos] == '-')) {
                _.pos += 1;
            }
            if (_.pos >= _.src.len or !(_.src[_.pos] >= '0' and _.src[_.pos] <= '9')) {
                return error.InvalidJsonSyntax;
            }
            while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }

        const slice = _.src[start_pos.._.pos];
        const idx = @as(u32, @intCast(_.doc.nodes.items.len));
        if (!is_float) {
            if (iv := std.fmt.parseInt(i64, slice, 10) catch null) {
                _.doc.nodes.append(_.doc.alloc, JsonNode {
                    tag: JsonNodeTag.Int,
                    int_val: iv,
                }) catch return error.OutOfMemory;
                return idx;
            } else {
                // Fall back to f64 for huge integers outside i64 range
                const fv = std.fmt.parseFloat(f64, slice) catch return error.InvalidJsonSyntax;
                _.doc.nodes.append(_.doc.alloc, JsonNode {
                    tag: JsonNodeTag.Float,
                    float_val: fv,
                }) catch return error.OutOfMemory;
                return idx;
            }
        }
        const fv = std.fmt.parseFloat(f64, slice) catch return error.InvalidJsonSyntax;
        _.doc.nodes.append(_.doc.alloc, JsonNode {
            tag: JsonNodeTag.Float,
            float_val: fv,
        }) catch return error.OutOfMemory;
        return idx;
    }
}

struct StrSpan {
    off: u32,
    len: u32,
}

pub fn parseStrictJson(alloc: std.mem.Allocator, input: []const u8, max_depth: usize): JsonDoc! {
    if (input.len == 0) {
        return error.EmptyInput;
    }
    let doc = JsonDoc {
        alloc: alloc,
        nodes: .empty,
        entries: .empty,
        elems: .empty,
        str_buf: .empty,
        root: 0,
        freed: false,
    };
    errdefer doc.deinit();

    let parser = StrictJsonParser {
        src: input,
        pos: 0,
        max_depth: max_depth,
        doc: &doc,
    };
    doc.root = parser.parseValue(0)?;
    parser.skipWs();
    if (parser.pos != input.len) {
        return error.InvalidJsonSyntax;
    }
    return doc;
}

fn jsonNodesEqual(a_doc: *const JsonDoc, a_idx: u32, b_doc: *const JsonDoc, b_idx: u32, depth: usize): bool {
    if (depth > DEFAULT_MAX_DEPTH) {
        return false;
    }
    const a = a_doc.nodes.items[a_idx];
    const b = b_doc.nodes.items[b_idx];

    // Allow integer and float with identical numeric value to match in JSON Schema enum
    if ((a.tag == JsonNodeTag.Int or a.tag == JsonNodeTag.Float) and
        (b.tag == JsonNodeTag.Int or b.tag == JsonNodeTag.Float))
    {
        if (a.tag == JsonNodeTag.Int and b.tag == JsonNodeTag.Int) {
            return a.int_val == b.int_val;
        }
        const af = a_doc.nodeNumberAsF64(a_idx).?;
        const bf = b_doc.nodeNumberAsF64(b_idx).?;
        return af == bf;
    }

    if (a.tag != b.tag) {
        return false;
    }
    return switch (a.tag) {
        JsonNodeTag.Null => true,
        JsonNodeTag.Bool => a.bool_val == b.bool_val,
        JsonNodeTag.Int => a.int_val == b.int_val,
        JsonNodeTag.Float => a.float_val == b.float_val,
        JsonNodeTag.Str => std.mem.eql(u8, a_doc.nodeStr(a_idx), b_doc.nodeStr(b_idx)),
        JsonNodeTag.Array => {
            if (a.len != b.len) {
                return false;
            }
            let i: u32 = 0;
            while (i < a.len) {
                if (!jsonNodesEqual(a_doc, a_doc.elems.items[a.start + i], b_doc, b_doc.elems.items[b.start + i], depth + 1)) {
                    return false;
                }
                i += 1;
            }
            return true;
        },
        JsonNodeTag.Object => {
            if (a.len != b.len) {
                return false;
            }
            let i: u32 = 0;
            while (i < a.len) {
                const ae = a_doc.entries.items[a.start + i];
                const akey = a_doc.entryKey(ae);
                const bval = b_doc.findObjectField(b_idx, akey) orelse return false;
                if (!jsonNodesEqual(a_doc, ae.val_idx, b_doc, bval, depth + 1)) {
                    return false;
                }
                i += 1;
            }
            return true;
        },
    };
}

// ============================================================================
// 5. Deterministic LLM JSON Extraction & Auto-Repair Engine
// ============================================================================

enum ContainerKind: u8 {
    Object = 0,
    Array = 1,
}

enum ParseExpect: u8 {
    Root = 0,
    ObjKeyOrEnd = 1,
    ObjColon = 2,
    ObjValue = 3,
    ObjCommaOrEnd = 4,
    ArrValueOrEnd = 5,
    ArrCommaOrEnd = 6,
}

struct ContainerFrame {
    kind: ContainerKind,
    expect: ParseExpect,
    last_comma_out_pos: usize,
    has_pending_comma: bool,
    prop_start_out_pos: usize,
    has_prop_start: bool,
}

struct ExtractSlice {
    slice: []const u8,
    base_offset: usize,
    had_fence: bool,
    stripped_leading: bool,
    stripped_trailing: bool,
}

fn pushRepairAction(
    actions: *std.ArrayListUnmanaged(RepairAction),
    alloc: std.mem.Allocator,
    max_actions: usize,
    kind: RepairActionKind,
    offset: usize,
    detail: []const u8,
): void! {
    if (actions.items.len >= max_actions) {
        return;
    }
    const d = dupBytes(alloc, detail)?;
    actions.append(alloc, RepairAction {
        kind: kind,
        offset: @as(u32, @intCast(offset)),
        detail: d,
    }) catch {
        freeSlice(alloc, d);
        return error.OutOfMemory;
    };
}

fn findCodeFenceSlice(input: []const u8): ExtractSlice? {
    let i: usize = 0;
    while (i + 3 <= input.len) {
        if (input[i] == '`' and input[i + 1] == '`' and input[i + 2] == '`') {
            let line_end = i + 3;
            while (line_end < input.len and input[line_end] != '\n' and input[line_end] != '\r') {
                line_end += 1;
            }
            const tag = std.mem.trim(u8, input[i + 3 .. line_end], " \t");
            // Advance past newline after opening fence
            let content_start = line_end;
            if (content_start < input.len and input[content_start] == '\r') {
                content_start += 1;
            }
            if (content_start < input.len and input[content_start] == '\n') {
                content_start += 1;
            }

            // Accept json/JSON/jsonc/json5/empty fence, or any fence whose first non-ws char is '{' or '['
            let is_json_fence = tag.len == 0 or
                std.ascii.eqlIgnoreCase(tag, "json") or
                std.ascii.eqlIgnoreCase(tag, "jsonc") or
                std.ascii.eqlIgnoreCase(tag, "json5");
            if (!is_json_fence) {
                let p = content_start;
                while (p < input.len and isJsonWs(input[p])) {
                    p += 1;
                }
                if (p < input.len and (input[p] == '{' or input[p] == '[')) {
                    is_json_fence = true;
                }
            }

            if (is_json_fence) {
                // Find closing ``` outside string literals
                let close_pos: usize? = null;
                let j = content_start;
                let in_str = false;
                let str_quote: u8 = 0;
                let escaped = false;
                while (j < input.len) {
                    const c = input[j];
                    if (in_str) {
                        if (escaped) {
                            escaped = false;
                        } else if (c == '\\') {
                            escaped = true;
                        } else if (c == str_quote) {
                            in_str = false;
                        }
                        j += 1;
                        continue;
                    }
                    if (c == '"' or c == '\'') {
                        in_str = true;
                        str_quote = c;
                        j += 1;
                        continue;
                    }
                    if (j + 3 <= input.len and input[j] == '`' and input[j + 1] == '`' and input[j + 2] == '`') {
                        close_pos = j;
                        break;
                    }
                    j += 1;
                }

                const content_end = close_pos orelse input.len;
                const trimmed_start = trimLeadingWsOffset(input, content_start, content_end);
                const trimmed_end = trimTrailingWsOffset(input, trimmed_start, content_end);
                if (trimmed_start < trimmed_end) {
                    const has_leading = i > 0;
                    let has_trailing = false;
                    if (cp := close_pos) {
                        has_trailing = cp + 3 < input.len;
                    }
                    return ExtractSlice {
                        slice: input[trimmed_start..trimmed_end],
                        base_offset: trimmed_start,
                        had_fence: true,
                        stripped_leading: has_leading,
                        stripped_trailing: has_trailing,
                    };
                }
            }
            i = content_start;
            continue;
        }
        i += 1;
    }
    return null;
}

fn trimLeadingWsOffset(s: []const u8, start: usize, end: usize): usize {
    let p = start;
    while (p < end and isJsonWs(s[p])) {
        p += 1;
    }
    return p;
}

fn trimTrailingWsOffset(s: []const u8, start: usize, end: usize): usize {
    let p = end;
    while (p > start and isJsonWs(s[p - 1])) {
        p -= 1;
    }
    return p;
}

fn locateJsonBoundary(input: []const u8): ExtractSlice! {
    if (fenced := findCodeFenceSlice(input)) {
        // Inside the fence, still strip any prose before the first '{' or '[' if present
        let first_delim: usize? = null;
        let k: usize = 0;
        while (k < fenced.slice.len) {
            if (fenced.slice[k] == '{' or fenced.slice[k] == '[') {
                first_delim = k;
                break;
            }
            k += 1;
        }
        if (fd := first_delim) {
            const sub = fenced.slice[fd..];
            const end_rel = findMatchingContainerEnd(sub);
            return ExtractSlice {
                slice: sub[0..end_rel],
                base_offset: fenced.base_offset + fd,
                had_fence: true,
                stripped_leading: fenced.stripped_leading or fd > 0,
                stripped_trailing: fenced.stripped_trailing or end_rel < sub.len,
            };
        }
        return fenced;
    }

    const trimmed_start = trimLeadingWsOffset(input, 0, input.len);
    const trimmed_end = trimTrailingWsOffset(input, trimmed_start, input.len);
    if (trimmed_start >= trimmed_end) {
        return error.NoJsonFound;
    }

    // If the trimmed input starts directly with a JSON primitive or container
    let start_pos: usize? = null;
    let i = trimmed_start;
    while (i < trimmed_end) {
        const c = input[i];
        if (c == '{' or c == '[') {
            start_pos = i;
            break;
        }
        i += 1;
    }

    if (sp := start_pos) {
        const sub = input[sp..trimmed_end];
        const end_rel = findMatchingContainerEnd(sub);
        return ExtractSlice {
            slice: sub[0..end_rel],
            base_offset: sp,
            had_fence: false,
            stripped_leading: sp > trimmed_start,
            stripped_trailing: sp + end_rel < trimmed_end,
        };
    }

    // Allow bare scalar JSON (e.g. "hello", 42, true, false, null) when no prose surrounds it
    const first_c = input[trimmed_start];
    if (first_c == '"' or first_c == '-' or (first_c >= '0' and first_c <= '9') or
        std.mem.eql(u8, input[trimmed_start..trimmed_end], "true") or
        std.mem.eql(u8, input[trimmed_start..trimmed_end], "false") or
        std.mem.eql(u8, input[trimmed_start..trimmed_end], "null"))
    {
        return ExtractSlice {
            slice: input[trimmed_start..trimmed_end],
            base_offset: trimmed_start,
            had_fence: false,
            stripped_leading: false,
            stripped_trailing: false,
        };
    }

    return error.NoJsonFound;
}

fn findMatchingContainerEnd(src: []const u8): usize {
    if (src.len == 0) {
        return 0;
    }
    const open = src[0];
    if (open != '{' and open != '[') {
        return src.len;
    }
    let depth: usize = 0;
    let i: usize = 0;
    let in_str = false;
    let quote: u8 = 0;
    let escaped = false;
    while (i < src.len) {
        const c = src[i];
        if (in_str) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == quote) {
                in_str = false;
            }
            i += 1;
            continue;
        }
        // Skip comments while scanning container balance
        if (c == '/' and i + 1 < src.len and src[i + 1] == '/') {
            i += 2;
            while (i < src.len and src[i] != '\n') {
                i += 1;
            }
            continue;
        }
        if (c == '/' and i + 1 < src.len and src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) {
                i += 1;
            }
            if (i + 1 < src.len) {
                i += 2;
            } else {
                return src.len;
            }
            continue;
        }
        if (c == '"' or c == '\'') {
            in_str = true;
            quote = c;
            i += 1;
            continue;
        }
        if (c == '{' or c == '[') {
            depth += 1;
        } else if (c == '}' or c == ']') {
            if (depth > 0) {
                depth -= 1;
                if (depth == 0) {
                    return i + 1;
                }
            }
        }
        i += 1;
    }
    // Truncated before balanced close
    return src.len;
}

fn markValueCompleted(stack: *std.ArrayListUnmanaged(ContainerFrame)) {
    if (stack.items.len == 0) {
        return;
    }
    let top = &stack.items[stack.items.len - 1];
    if (top.kind == ContainerKind.Object) {
        top.expect = ParseExpect.ObjCommaOrEnd;
        top.has_pending_comma = false;
        top.has_prop_start = false;
    } else {
        top.expect = ParseExpect.ArrCommaOrEnd;
        top.has_pending_comma = false;
    }
}

fn isExpectingObjectKey(stack: *const std.ArrayListUnmanaged(ContainerFrame)): bool {
    if (stack.items.len == 0) {
        return false;
    }
    const top = stack.items[stack.items.len - 1];
    return top.kind == ContainerKind.Object and top.expect == ParseExpect.ObjKeyOrEnd;
}

fn isWordBoundaryByte(b: u8): bool {
    return isJsonWs(b) or b == ',' or b == '}' or b == ']' or b == ':' or b == '/';
}

fn repairStringToken(
    src: []const u8,
    pos_ptr: *usize,
    base_offset: usize,
    out: *std.ArrayListUnmanaged(u8),
    actions: *std.ArrayListUnmanaged(RepairAction),
    alloc: std.mem.Allocator,
    opts: RepairOptions,
    was_truncated: *bool,
): void! {
    const start_pos = pos_ptr.*;
    const quote = src[start_pos];
    const is_single = quote == '\'';
    if (is_single) {
        pushRepairAction(actions, alloc, opts.max_actions, RepairActionKind.ConvertedSingleQuotes, base_offset + start_pos, "converted single-quoted string to double quotes")?;
    }
    pos_ptr.* += 1;
    out.append(alloc, '"') catch return error.OutOfMemory;

    let closed = false;
    while (pos_ptr.* < src.len) {
        const c = src[pos_ptr.*];
        if (c == '\\') {
            if (pos_ptr.* + 1 >= src.len) {
                // Truncated trailing backslash inside string
                pos_ptr.* += 1;
                break;
            }
            const nxt = src[pos_ptr.* + 1];
            if (is_single and nxt == '\'') {
                // Unescape \' inside single-quoted string
                out.append(alloc, '\'') catch return error.OutOfMemory;
                pos_ptr.* += 2;
                continue;
            }
            if (nxt == '"' or nxt == '\\' or nxt == '/' or nxt == 'b' or nxt == 'f' or nxt == 'n' or nxt == 'r' or nxt == 't') {
                out.append(alloc, '\\') catch return error.OutOfMemory;
                out.append(alloc, nxt) catch return error.OutOfMemory;
                pos_ptr.* += 2;
                continue;
            }
            if (nxt == 'u' and pos_ptr.* + 6 <= src.len and
                isHexDigit(src[pos_ptr.* + 2]) and isHexDigit(src[pos_ptr.* + 3]) and
                isHexDigit(src[pos_ptr.* + 4]) and isHexDigit(src[pos_ptr.* + 5]))
            {
                out.appendSlice(alloc, src[pos_ptr.* .. pos_ptr.* + 6]) catch return error.OutOfMemory;
                pos_ptr.* += 6;
                continue;
            }
            // Invalid escape sequence: escape the backslash itself
            out.appendSlice(alloc, "\\\\") catch return error.OutOfMemory;
            pos_ptr.* += 1;
            continue;
        }
        if (c == quote) {
            pos_ptr.* += 1;
            out.append(alloc, '"') catch return error.OutOfMemory;
            closed = true;
            break;
        }
        if (is_single and c == '"') {
            out.appendSlice(alloc, "\\\"") catch return error.OutOfMemory;
            pos_ptr.* += 1;
            continue;
        }
        if (c < 0x20) {
            if (!opts.escape_raw_newlines) {
                return error.InvalidJsonSyntax;
            }
            pushRepairAction(actions, alloc, opts.max_actions, RepairActionKind.EscapedControlChar, base_offset + pos_ptr.*, "escaped raw control character inside string literal")?;
            switch (c) {
                '\n' => out.appendSlice(alloc, "\\n") catch return error.OutOfMemory,
                '\r' => out.appendSlice(alloc, "\\r") catch return error.OutOfMemory,
                '\t' => out.appendSlice(alloc, "\\t") catch return error.OutOfMemory,
                0x08 => out.appendSlice(alloc, "\\b") catch return error.OutOfMemory,
                0x0c => out.appendSlice(alloc, "\\f") catch return error.OutOfMemory,
                else => {
                    const hex = "0123456789abcdef";
                    let esc: [6]u8 = undefined;
                    esc[0] = '\\';
                    esc[1] = 'u';
                    esc[2] = '0';
                    esc[3] = '0';
                    esc[4] = hex[(c >> 4) & 0x0f];
                    esc[5] = hex[c & 0x0f];
                    out.appendSlice(alloc, &esc) catch return error.OutOfMemory;
                },
            }
            pos_ptr.* += 1;
            continue;
        }
        out.append(alloc, c) catch return error.OutOfMemory;
        pos_ptr.* += 1;
    }

    if (!closed) {
        if (!opts.auto_close_truncated) {
            return error.InvalidJsonSyntax;
        }
        out.append(alloc, '"') catch return error.OutOfMemory;
        was_truncated.* = true;
        pushRepairAction(actions, alloc, opts.max_actions, RepairActionKind.ClosedTruncatedString, base_offset + pos_ptr.*, "closed truncated string literal at EOF")?;
    }
}

fn isStrictValidJson(alloc: std.mem.Allocator, input: []const u8, max_depth: usize): bool {
    let doc = parseStrictJson(alloc, input, max_depth) catch return false;
    doc.deinit();
    return true;
}

pub fn extractAndRepairJson(
    alloc: std.mem.Allocator,
    raw_input: []const u8,
    opts: RepairOptions,
): RepairResult! {
    opts.validate()?;
    if (raw_input.len == 0) {
        return error.EmptyInput;
    }
    if (raw_input.len > opts.max_input_bytes) {
        return error.InputTooLarge;
    }

    // Fast path: if raw_input is already strictly valid RFC 8259 JSON, return clean copy
    const trimmed_s = trimLeadingWsOffset(raw_input, 0, raw_input.len);
    const trimmed_e = trimTrailingWsOffset(raw_input, trimmed_s, raw_input.len);
    if (trimmed_s < trimmed_e and isStrictValidJson(alloc, raw_input[trimmed_s..trimmed_e], opts.max_depth)) {
        const clean_copy = dupBytes(alloc, raw_input[trimmed_s..trimmed_e])?;
        return RepairResult {
            alloc: alloc,
            repaired_json: clean_copy,
            was_repaired: false,
            had_markdown_fence: false,
            was_truncated: false,
            actions: &.{},
            freed: false,
        };
    }

    let actions: std.ArrayListUnmanaged(RepairAction) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < actions.items.len) {
            actions.items[k].deinit(alloc);
            k += 1;
        }
        actions.deinit(alloc);
    }

    const extracted = locateJsonBoundary(raw_input)?;
    if (extracted.had_fence) {
        pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.StrippedCodeFence, extracted.base_offset, "stripped markdown code fence around JSON payload")?;
    }
    if (extracted.stripped_leading) {
        pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.StrippedLeadingProse, extracted.base_offset, "stripped leading natural language text before JSON")?;
    }
    if (extracted.stripped_trailing) {
        pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.StrippedTrailingProse, extracted.base_offset + extracted.slice.len, "stripped trailing natural language text after JSON")?;
    }

    const src = extracted.slice;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let stack: std.ArrayListUnmanaged(ContainerFrame) = .empty;
    defer stack.deinit(alloc);

    let pos: usize = 0;
    let was_truncated = false;

    while (pos < src.len) {
        const c = src[pos];

        // Skip whitespace
        if (isJsonWs(c)) {
            pos += 1;
            continue;
        }

        // Comments: // ... and /* ... */
        if (c == '/' and pos + 1 < src.len and src[pos + 1] == '/') {
            if (!opts.allow_comments) {
                return error.InvalidJsonSyntax;
            }
            pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.RemovedComment, extracted.base_offset + pos, "removed single-line comment")?;
            pos += 2;
            while (pos < src.len and src[pos] != '\n') {
                pos += 1;
            }
            continue;
        }
        if (c == '/' and pos + 1 < src.len and src[pos + 1] == '*') {
            if (!opts.allow_comments) {
                return error.InvalidJsonSyntax;
            }
            pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.RemovedComment, extracted.base_offset + pos, "removed block comment")?;
            pos += 2;
            while (pos + 1 < src.len and !(src[pos] == '*' and src[pos + 1] == '/')) {
                pos += 1;
            }
            if (pos + 1 < src.len) {
                pos += 2;
            } else {
                pos = src.len;
            }
            continue;
        }

        // Opening containers
        if (c == '{') {
            if (stack.items.len >= opts.max_depth) {
                return error.MaxDepthExceeded;
            }
            out.append(alloc, '{') catch return error.OutOfMemory;
            stack.append(alloc, ContainerFrame {
                kind: ContainerKind.Object,
                expect: ParseExpect.ObjKeyOrEnd,
                last_comma_out_pos: 0,
                has_pending_comma: false,
                prop_start_out_pos: out.items.len,
                has_prop_start: false,
            }) catch return error.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == '[') {
            if (stack.items.len >= opts.max_depth) {
                return error.MaxDepthExceeded;
            }
            out.append(alloc, '[') catch return error.OutOfMemory;
            stack.append(alloc, ContainerFrame {
                kind: ContainerKind.Array,
                expect: ParseExpect.ArrValueOrEnd,
                last_comma_out_pos: 0,
                has_pending_comma: false,
                prop_start_out_pos: 0,
                has_prop_start: false,
            }) catch return error.OutOfMemory;
            pos += 1;
            continue;
        }

        // Closing containers (handles trailing comma removal)
        if (c == '}' or c == ']') {
            if (stack.items.len == 0) {
                return error.InvalidJsonSyntax;
            }
            let top = &stack.items[stack.items.len - 1];
            if (top.has_pending_comma) {
                if (!opts.allow_trailing_commas) {
                    return error.InvalidJsonSyntax;
                }
                out.items.len = top.last_comma_out_pos;
                top.has_pending_comma = false;
                pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.RemovedTrailingComma, extracted.base_offset + pos, "removed trailing comma before closing bracket")?;
            }
            const expected_close: u8 = if (top.kind == ContainerKind.Object) '}' else ']';
            if (c != expected_close) {
                return error.InvalidJsonSyntax;
            }
            out.append(alloc, expected_close) catch return error.OutOfMemory;
            * = stack.pop();
            markValueCompleted(&stack);
            pos += 1;
            continue;
        }

        // Colon inside object
        if (c == ':') {
            out.append(alloc, ':') catch return error.OutOfMemory;
            if (stack.items.len > 0) {
                let top = &stack.items[stack.items.len - 1];
                if (top.kind == ContainerKind.Object) {
                    top.expect = ParseExpect.ObjValue;
                }
            }
            pos += 1;
            continue;
        }

        // Comma inside object or array
        if (c == ',') {
            if (stack.items.len == 0) {
                return error.InvalidJsonSyntax;
            }
            let top = &stack.items[stack.items.len - 1];
            const comma_pos = out.items.len;
            out.append(alloc, ',') catch return error.OutOfMemory;
            top.last_comma_out_pos = comma_pos;
            top.has_pending_comma = true;
            if (top.kind == ContainerKind.Object) {
                top.expect = ParseExpect.ObjKeyOrEnd;
                top.prop_start_out_pos = comma_pos;
                top.has_prop_start = true;
            } else {
                top.expect = ParseExpect.ArrValueOrEnd;
            }
            pos += 1;
            continue;
        }

        // String literal (double-quoted or single-quoted)
        if (c == '"' or (c == '\'' and opts.allow_single_quotes)) {
            const expecting_key = isExpectingObjectKey(&stack);
            if (expecting_key and stack.items.len > 0) {
                let top = &stack.items[stack.items.len - 1];
                if (!top.has_prop_start) {
                    top.prop_start_out_pos = out.items.len;
                    top.has_prop_start = true;
                }
            }
            repairStringToken(src, &pos, extracted.base_offset, &out, &actions, alloc, opts, &was_truncated)?;
            if (expecting_key and stack.items.len > 0) {
                stack.items[stack.items.len - 1].expect = ParseExpect.ObjColon;
            } else {
                markValueCompleted(&stack);
            }
            continue;
        }

        // Numbers
        if (c == '-' or (c >= '0' and c <= '9')) {
            const num_start = pos;
            if (src[pos] == '-') {
                pos += 1;
            }
            while (pos < src.len and src[pos] >= '0' and src[pos] <= '9') {
                pos += 1;
            }
            if (pos < src.len and src[pos] == '.') {
                pos += 1;
                while (pos < src.len and src[pos] >= '0' and src[pos] <= '9') {
                    pos += 1;
                }
            }
            if (pos < src.len and (src[pos] == 'e' or src[pos] == 'E')) {
                pos += 1;
                if (pos < src.len and (src[pos] == '+' or src[pos] == '-')) {
                    pos += 1;
                }
                while (pos < src.len and src[pos] >= '0' and src[pos] <= '9') {
                    pos += 1;
                }
            }
            let num_slice = src[num_start..pos];
            // Strip truncated trailing decimal point or exponent marker at EOF
            while (num_slice.len > 0 and (num_slice[num_slice.len - 1] == '.' or
                num_slice[num_slice.len - 1] == 'e' or num_slice[num_slice.len - 1] == 'E' or
                num_slice[num_slice.len - 1] == '+' or num_slice[num_slice.len - 1] == '-'))
            {
                num_slice = num_slice[0 .. num_slice.len - 1];
                was_truncated = true;
            }
            if (num_slice.len == 0) {
                if (opts.auto_close_truncated and pos >= src.len) {
                    out.appendSlice(alloc, "0") catch return error.OutOfMemory;
                } else {
                    return error.InvalidJsonSyntax;
                }
            } else {
                out.appendSlice(alloc, num_slice) catch return error.OutOfMemory;
            }
            markValueCompleted(&stack);
            continue;
        }

        // Identifiers: true/false/null, Python True/False/None, or unquoted object keys
        if (isIdentStart(c)) {
            const id_start = pos;
            while (pos < src.len and isIdentContinue(src[pos])) {
                pos += 1;
            }
            const ident = src[id_start..pos];

            if (isExpectingObjectKey(&stack)) {
                if (!opts.allow_unquoted_keys) {
                    return error.InvalidJsonSyntax;
                }
                let top = &stack.items[stack.items.len - 1];
                if (!top.has_prop_start) {
                    top.prop_start_out_pos = out.items.len;
                    top.has_prop_start = true;
                }
                pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.QuotedUnquotedKey, extracted.base_offset + id_start, "wrapped unquoted object key in double quotes")?;
                appendEscapedJsonString(&out, alloc, ident)?;
                top.expect = ParseExpect.ObjColon;
                continue;
            }

            if (std.mem.eql(u8, ident, "true") or std.mem.eql(u8, ident, "false") or std.mem.eql(u8, ident, "null")) {
                out.appendSlice(alloc, ident) catch return error.OutOfMemory;
                markValueCompleted(&stack);
                continue;
            }

            if (opts.allow_python_literals) {
                if (std.mem.eql(u8, ident, "True")) {
                    out.appendSlice(alloc, "true") catch return error.OutOfMemory;
                    pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.NormalizedLiteral, extracted.base_offset + id_start, "normalized Python literal True -> true")?;
                    markValueCompleted(&stack);
                    continue;
                }
                if (std.mem.eql(u8, ident, "False")) {
                    out.appendSlice(alloc, "false") catch return error.OutOfMemory;
                    pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.NormalizedLiteral, extracted.base_offset + id_start, "normalized Python literal False -> false")?;
                    markValueCompleted(&stack);
                    continue;
                }
                if (std.mem.eql(u8, ident, "None")) {
                    out.appendSlice(alloc, "null") catch return error.OutOfMemory;
                    pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.NormalizedLiteral, extracted.base_offset + id_start, "normalized Python literal None -> null")?;
                    markValueCompleted(&stack);
                    continue;
                }
            }

            // Truncated literal prefix at EOF (e.g. "tru", "fal", "nul")
            if (opts.auto_close_truncated and pos >= src.len) {
                if (std.mem.startsWith(u8, "true", ident)) {
                    out.appendSlice(alloc, "true") catch return error.OutOfMemory;
                    was_truncated = true;
                    markValueCompleted(&stack);
                    continue;
                }
                if (std.mem.startsWith(u8, "false", ident)) {
                    out.appendSlice(alloc, "false") catch return error.OutOfMemory;
                    was_truncated = true;
                    markValueCompleted(&stack);
                    continue;
                }
                if (std.mem.startsWith(u8, "null", ident)) {
                    out.appendSlice(alloc, "null") catch return error.OutOfMemory;
                    was_truncated = true;
                    markValueCompleted(&stack);
                    continue;
                }
            }

            return error.InvalidJsonSyntax;
        }

        return error.InvalidJsonSyntax;
    }

    // Handle streaming truncation: clean dangling commas/properties and close open containers
    if (stack.items.len > 0) {
        if (!opts.auto_close_truncated) {
            return error.InvalidJsonSyntax;
        }
        was_truncated = true;
        while (stack.items.len > 0) {
            const top = stack.items[stack.items.len - 1];
            if (top.kind == ContainerKind.Object) {
                if (top.expect == ParseExpect.ObjColon or top.expect == ParseExpect.ObjValue) {
                    if (top.has_prop_start and top.prop_start_out_pos <= out.items.len) {
                        out.items.len = top.prop_start_out_pos;
                        pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.DroppedDanglingProperty, extracted.base_offset + src.len, "dropped incomplete truncated object property at EOF")?;
                    }
                } else if (top.has_pending_comma and top.last_comma_out_pos <= out.items.len) {
                    out.items.len = top.last_comma_out_pos;
                    pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.RemovedTrailingComma, extracted.base_offset + src.len, "removed dangling comma before auto-closing object")?;
                }
                out.append(alloc, '}') catch return error.OutOfMemory;
                pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.ClosedTruncatedContainer, extracted.base_offset + src.len, "auto-closed truncated JSON object with '}'")?;
            } else {
                if (top.has_pending_comma and top.last_comma_out_pos <= out.items.len) {
                    out.items.len = top.last_comma_out_pos;
                    pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.RemovedTrailingComma, extracted.base_offset + src.len, "removed dangling comma before auto-closing array")?;
                }
                out.append(alloc, ']') catch return error.OutOfMemory;
                pushRepairAction(&actions, alloc, opts.max_actions, RepairActionKind.ClosedTruncatedContainer, extracted.base_offset + src.len, "auto-closed truncated JSON array with ']'")?;
            }
            * = stack.pop();
        }
    }

    // Zero-Trust Gate: strictly validate the repaired output against RFC 8259
    let verified = parseStrictJson(alloc, out.items, opts.max_depth)?;
    verified.deinit();

    const final_json = out.toOwnedSlice(alloc) catch return error.OutOfMemory;
    errdefer alloc.free(final_json);
    const final_actions = actions.toOwnedSlice(alloc) catch return error.OutOfMemory;

    return RepairResult {
        alloc: alloc,
        repaired_json: final_json,
        was_repaired: final_actions.len > 0 or was_truncated or extracted.had_fence or extracted.stripped_leading or extracted.stripped_trailing,
        had_markdown_fence: extracted.had_fence,
        was_truncated: was_truncated,
        actions: final_actions,
        freed: false,
    };
}

// ============================================================================
// 6. Recursive JSON Schema Validator & Self-Healing Prompt Generator
// ============================================================================

pub fn validateSchemaJson(alloc: std.mem.Allocator, schema_json: []const u8, max_depth: usize): void! {
    if (schema_json.len == 0) {
        return error.InvalidSchema;
    }
    let sdoc = parseStrictJson(alloc, schema_json, max_depth) catch return error.InvalidSchema;
    defer sdoc.deinit();
    tryValidateSchemaNode(&sdoc, sdoc.root, 0, max_depth)?;
}

fn tryValidateSchemaNode(sdoc: *const JsonDoc, idx: u32, depth: usize, max_depth: usize): void! {
    if (depth > max_depth) {
        return error.MaxDepthExceeded;
    }
    const n = sdoc.nodes.items[idx];
    if (n.tag != JsonNodeTag.Object) {
        return error.InvalidSchema;
    }

    if (t_idx := sdoc.findObjectField(idx, "type")) {
        const tn = sdoc.nodes.items[t_idx];
        if (tn.tag == JsonNodeTag.Str) {
            if (JsonType.fromStr(sdoc.nodeStr(t_idx)) == null) {
                return error.InvalidSchema;
            }
        } else if (tn.tag == JsonNodeTag.Array) {
            if (tn.len == 0) {
                return error.InvalidSchema;
            }
            let i: u32 = 0;
            while (i < tn.len) {
                const elem_idx = sdoc.elems.items[tn.start + i];
                if (sdoc.nodes.items[elem_idx].tag != JsonNodeTag.Str or JsonType.fromStr(sdoc.nodeStr(elem_idx)) == null) {
                    return error.InvalidSchema;
                }
                i += 1;
            }
        } else {
            return error.InvalidSchema;
        }
    }

    if (r_idx := sdoc.findObjectField(idx, "required")) {
        const rn = sdoc.nodes.items[r_idx];
        if (rn.tag != JsonNodeTag.Array) {
            return error.InvalidSchema;
        }
        let i: u32 = 0;
        while (i < rn.len) {
            if (sdoc.nodes.items[sdoc.elems.items[rn.start + i]].tag != JsonNodeTag.Str) {
                return error.InvalidSchema;
            }
            i += 1;
        }
    }

    if (p_idx := sdoc.findObjectField(idx, "properties")) {
        const pn = sdoc.nodes.items[p_idx];
        if (pn.tag != JsonNodeTag.Object) {
            return error.InvalidSchema;
        }
        let i: u32 = 0;
        while (i < pn.len) {
            const e = sdoc.entries.items[pn.start + i];
            tryValidateSchemaNode(sdoc, e.val_idx, depth + 1, max_depth)?;
            i += 1;
        }
    }

    if (ap_idx := sdoc.findObjectField(idx, "additionalProperties")) {
        const apn = sdoc.nodes.items[ap_idx];
        if (apn.tag != JsonNodeTag.Bool and apn.tag != JsonNodeTag.Object) {
            return error.InvalidSchema;
        }
        if (apn.tag == JsonNodeTag.Object) {
            tryValidateSchemaNode(sdoc, ap_idx, depth + 1, max_depth)?;
        }
    }

    if (it_idx := sdoc.findObjectField(idx, "items")) {
        tryValidateSchemaNode(sdoc, it_idx, depth + 1, max_depth)?;
    }

    if (en_idx := sdoc.findObjectField(idx, "enum")) {
        if (sdoc.nodes.items[en_idx].tag != JsonNodeTag.Array or sdoc.nodes.items[en_idx].len == 0) {
            return error.InvalidSchema;
        }
    }

    if (ml_idx := sdoc.findObjectField(idx, "minLength")) {
        if (sdoc.nodes.items[ml_idx].tag != JsonNodeTag.Int or sdoc.nodes.items[ml_idx].int_val < 0) {
            return error.InvalidSchema;
        }
    }
    if (ml_idx := sdoc.findObjectField(idx, "maxLength")) {
        if (sdoc.nodes.items[ml_idx].tag != JsonNodeTag.Int or sdoc.nodes.items[ml_idx].int_val < 0) {
            return error.InvalidSchema;
        }
    }
    if (mn_idx := sdoc.findObjectField(idx, "minimum")) {
        if (sdoc.nodeNumberAsF64(mn_idx) == null) {
            return error.InvalidSchema;
        }
    }
    if (mx_idx := sdoc.findObjectField(idx, "maximum")) {
        if (sdoc.nodeNumberAsF64(mx_idx) == null) {
            return error.InvalidSchema;
        }
    }
    if (mi_idx := sdoc.findObjectField(idx, "minItems")) {
        if (sdoc.nodes.items[mi_idx].tag != JsonNodeTag.Int or sdoc.nodes.items[mi_idx].int_val < 0) {
            return error.InvalidSchema;
        }
    }
    if (mi_idx := sdoc.findObjectField(idx, "maxItems")) {
        if (sdoc.nodes.items[mi_idx].tag != JsonNodeTag.Int or sdoc.nodes.items[mi_idx].int_val < 0) {
            return error.InvalidSchema;
        }
    }
}

struct SchemaValidatorCtx {
    alloc: std.mem.Allocator,
    data_doc: *const JsonDoc,
    schema_doc: *const JsonDoc,
    opts: ValidationOptions,
    violations: std.ArrayListUnmanaged(SchemaViolation),
    checked_nodes: u32,

    fn addViolation(
        *_,
        kind: ViolationKind,
        path: []const u8,
        expected: []const u8,
        actual: []const u8,
        message: []const u8,
    ): void! {
        if (_.violations.items.len >= _.opts.max_errors) {
            return;
        }
        const p = dupBytes(_.alloc, path)?;
        errdefer freeSlice(_.alloc, p);
        const e = dupBytes(_.alloc, expected)?;
        errdefer freeSlice(_.alloc, e);
        const a = dupBytes(_.alloc, actual)?;
        errdefer freeSlice(_.alloc, a);
        const m = dupBytes(_.alloc, message)?;
        _.violations.append(_.alloc, SchemaViolation {
            kind: kind,
            path: p,
            expected: e,
            actual: a,
            message: m,
        }) catch {
            freeSlice(_.alloc, m);
            return error.OutOfMemory;
        };
    }

    fn matchesExpectedType(val_idx: u32, expected: JsonType): bool {
        const n = _.data_doc.nodes.items[val_idx];
        return switch (expected) {
            JsonType.Any => true,
            JsonType.Null => n.tag == JsonNodeTag.Null,
            JsonType.Boolean => n.tag == JsonNodeTag.Bool,
            JsonType.Integer => {
                if (n.tag == JsonNodeTag.Int) {
                    return true;
                }
                if (!_.opts.strict_integer_type and n.tag == JsonNodeTag.Float) {
                    return @floor(n.float_val) == n.float_val;
                }
                return false;
            },
            JsonType.Number => n.tag == JsonNodeTag.Int or n.tag == JsonNodeTag.Float,
            JsonType.String => n.tag == JsonNodeTag.Str,
            JsonType.Array => n.tag == JsonNodeTag.Array,
            JsonType.Object => n.tag == JsonNodeTag.Object,
        };
    }

    fn validateNode(*_, val_idx: u32, schema_idx: u32, path: []const u8, depth: usize): void! {
        if (depth > _.opts.max_depth) {
            return error.MaxDepthExceeded;
        }
        if (_.violations.items.len >= _.opts.max_errors) {
            return;
        }
        _.checked_nodes += 1;

        const val_node = _.data_doc.nodes.items[val_idx];
        const actual_type = nodeTagToJsonType(val_node.tag);

        // 1. type check
        if (type_idx := _.schema_doc.findObjectField(schema_idx, "type")) {
            const tn = _.schema_doc.nodes.items[type_idx];
            if (tn.tag == JsonNodeTag.Str) {
                const t_str = _.schema_doc.nodeStr(type_idx);
                if (exp_t := JsonType.fromStr(t_str)) {
                    if (!_.matchesExpectedType(val_idx, exp_t)) {
                        let msg_buf: [256]u8 = undefined;
                        const msg = std.fmt.bufPrint(&msg_buf, "expected type '{s}', got '{s}'", .{ t_str, actual_type.asStr() }) catch "type mismatch";
                        _.addViolation(ViolationKind.TypeMismatch, path, t_str, actual_type.asStr(), msg)?;
                        return;
                    }
                }
            } else if (tn.tag == JsonNodeTag.Array) {
                let matched = false;
                let exp_buf: std.ArrayListUnmanaged(u8) = .empty;
                defer exp_buf.deinit(_.alloc);
                let i: u32 = 0;
                while (i < tn.len) {
                    const elem_idx = _.schema_doc.elems.items[tn.start + i];
                    const t_str = _.schema_doc.nodeStr(elem_idx);
                    if (i > 0) {
                        exp_buf.appendSlice(_.alloc, "|") catch return error.OutOfMemory;
                    }
                    exp_buf.appendSlice(_.alloc, t_str) catch return error.OutOfMemory;
                    if (exp_t := JsonType.fromStr(t_str)) {
                        if (_.matchesExpectedType(val_idx, exp_t)) {
                            matched = true;
                        }
                    }
                    i += 1;
                }
                if (!matched) {
                    let msg_buf: [256]u8 = undefined;
                    const msg = std.fmt.bufPrint(&msg_buf, "expected one of [{s}], got '{s}'", .{ exp_buf.items, actual_type.asStr() }) catch "type mismatch";
                    _.addViolation(ViolationKind.TypeMismatch, path, exp_buf.items, actual_type.asStr(), msg)?;
                    return;
                }
            }
        }

        // 2. enum check
        if (enum_idx := _.schema_doc.findObjectField(schema_idx, "enum")) {
            const en = _.schema_doc.nodes.items[enum_idx];
            if (en.tag == JsonNodeTag.Array) {
                let found = false;
                let i: u32 = 0;
                while (i < en.len) {
                    const cand_idx = _.schema_doc.elems.items[en.start + i];
                    if (jsonNodesEqual(_.data_doc, val_idx, _.schema_doc, cand_idx, 0)) {
                        found = true;
                        break;
                    }
                    i += 1;
                }
                if (!found) {
                    let exp_list: std.ArrayListUnmanaged(u8) = .empty;
                    defer exp_list.deinit(_.alloc);
                    _.schema_doc.writeNodeJson(&exp_list, _.alloc, enum_idx)?;
                    let act_val: std.ArrayListUnmanaged(u8) = .empty;
                    defer act_val.deinit(_.alloc);
                    _.data_doc.writeNodeJson(&act_val, _.alloc, val_idx)?;
                    let msg_buf: [512]u8 = undefined;
                    const msg = std.fmt.bufPrint(&msg_buf, "value {s} is not in allowed enum {s}", .{ act_val.items, exp_list.items }) catch "value not in allowed enum";
                    _.addViolation(ViolationKind.EnumMismatch, path, exp_list.items, act_val.items, msg)?;
                }
            }
        }

        // 3. String constraints: minLength / maxLength (UTF-8 codepoint count)
        if (val_node.tag == JsonNodeTag.Str) {
            const s = _.data_doc.nodeStr(val_idx);
            const cp_len = countUtf8Codepoints(s);
            if (ml_idx := _.schema_doc.findObjectField(schema_idx, "minLength")) {
                const min_l = @as(usize, @intCast(_.schema_doc.nodes.items[ml_idx].int_val));
                if (cp_len < min_l) {
                    let eb: [32]u8 = undefined;
                    let ab: [32]u8 = undefined;
                    let mb: [160]u8 = undefined;
                    const es = std.fmt.bufPrint(&eb, ">={d}", .{min_l}) catch "minLength";
                    const as_str = std.fmt.bufPrint(&ab, "{d}", .{cp_len}) catch "0";
                    const msg = std.fmt.bufPrint(&mb, "string length {d} is shorter than minLength {d}", .{ cp_len, min_l }) catch "string too short";
                    _.addViolation(ViolationKind.MinLengthViolation, path, es, as_str, msg)?;
                }
            }
            if (ml_idx := _.schema_doc.findObjectField(schema_idx, "maxLength")) {
                const max_l = @as(usize, @intCast(_.schema_doc.nodes.items[ml_idx].int_val));
                if (cp_len > max_l) {
                    let eb: [32]u8 = undefined;
                    let ab: [32]u8 = undefined;
                    let mb: [160]u8 = undefined;
                    const es = std.fmt.bufPrint(&eb, "<={d}", .{max_l}) catch "maxLength";
                    const as_str = std.fmt.bufPrint(&ab, "{d}", .{cp_len}) catch "0";
                    const msg = std.fmt.bufPrint(&mb, "string length {d} exceeds maxLength {d}", .{ cp_len, max_l }) catch "string too long";
                    _.addViolation(ViolationKind.MaxLengthViolation, path, es, as_str, msg)?;
                }
            }
        }

        // 4. Numeric constraints: minimum / maximum
        if (val_node.tag == JsonNodeTag.Int or val_node.tag == JsonNodeTag.Float) {
            const num_val = _.data_doc.nodeNumberAsF64(val_idx).?;
            if (mn_idx := _.schema_doc.findObjectField(schema_idx, "minimum")) {
                const min_v = _.schema_doc.nodeNumberAsF64(mn_idx).?;
                if (num_val < min_v) {
                    let eb: [64]u8 = undefined;
                    let ab: [64]u8 = undefined;
                    let mb: [200]u8 = undefined;
                    const es = std.fmt.bufPrint(&eb, ">={d}", .{min_v}) catch "minimum";
                    const as_str = std.fmt.bufPrint(&ab, "{d}", .{num_val}) catch "0";
                    const msg = std.fmt.bufPrint(&mb, "number {d} is less than minimum {d}", .{ num_val, min_v }) catch "below minimum";
                    _.addViolation(ViolationKind.MinimumViolation, path, es, as_str, msg)?;
                }
            }
            if (mx_idx := _.schema_doc.findObjectField(schema_idx, "maximum")) {
                const max_v = _.schema_doc.nodeNumberAsF64(mx_idx).?;
                if (num_val > max_v) {
                    let eb: [64]u8 = undefined;
                    let ab: [64]u8 = undefined;
                    let mb: [200]u8 = undefined;
                    const es = std.fmt.bufPrint(&eb, "<={d}", .{max_v}) catch "maximum";
                    const as_str = std.fmt.bufPrint(&ab, "{d}", .{num_val}) catch "0";
                    const msg = std.fmt.bufPrint(&mb, "number {d} exceeds maximum {d}", .{ num_val, max_v }) catch "above maximum";
                    _.addViolation(ViolationKind.MaximumViolation, path, es, as_str, msg)?;
                }
            }
        }

        // 5. Array constraints: minItems / maxItems / items
        if (val_node.tag == JsonNodeTag.Array) {
            const item_cnt = @as(usize, val_node.len);
            if (mi_idx := _.schema_doc.findObjectField(schema_idx, "minItems")) {
                const min_i = @as(usize, @intCast(_.schema_doc.nodes.items[mi_idx].int_val));
                if (item_cnt < min_i) {
                    let eb: [32]u8 = undefined;
                    let ab: [32]u8 = undefined;
                    let mb: [160]u8 = undefined;
                    const es = std.fmt.bufPrint(&eb, ">={d}", .{min_i}) catch "minItems";
                    const as_str = std.fmt.bufPrint(&ab, "{d}", .{item_cnt}) catch "0";
                    const msg = std.fmt.bufPrint(&mb, "array has {d} items, minimum required is {d}", .{ item_cnt, min_i }) catch "too few items";
                    _.addViolation(ViolationKind.MinItemsViolation, path, es, as_str, msg)?;
                }
            }
            if (mi_idx := _.schema_doc.findObjectField(schema_idx, "maxItems")) {
                const max_i = @as(usize, @intCast(_.schema_doc.nodes.items[mi_idx].int_val));
                if (item_cnt > max_i) {
                    let eb: [32]u8 = undefined;
                    let ab: [32]u8 = undefined;
                    let mb: [160]u8 = undefined;
                    const es = std.fmt.bufPrint(&eb, "<={d}", .{max_i}) catch "maxItems";
                    const as_str = std.fmt.bufPrint(&ab, "{d}", .{item_cnt}) catch "0";
                    const msg = std.fmt.bufPrint(&mb, "array has {d} items, maximum allowed is {d}", .{ item_cnt, max_i }) catch "too many items";
                    _.addViolation(ViolationKind.MaxItemsViolation, path, es, as_str, msg)?;
                }
            }
            if (item_schema_idx := _.schema_doc.findObjectField(schema_idx, "items")) {
                let i: u32 = 0;
                while (i < val_node.len) {
                    if (_.violations.items.len >= _.opts.max_errors) {
                        break;
                    }
                    let child_path: std.ArrayListUnmanaged(u8) = .empty;
                    defer child_path.deinit(_.alloc);
                    child_path.appendSlice(_.alloc, path) catch return error.OutOfMemory;
                    child_path.append(_.alloc, '[') catch return error.OutOfMemory;
                    appendU64Dec(&child_path, _.alloc, @as(u64, i))?;
                    child_path.append(_.alloc, ']') catch return error.OutOfMemory;

                    const elem_val_idx = _.data_doc.elems.items[val_node.start + i];
                    _.validateNode(elem_val_idx, item_schema_idx, child_path.items, depth + 1)?;
                    i += 1;
                }
            }
        }

        // 6. Object constraints: required / properties / additionalProperties
        if (val_node.tag == JsonNodeTag.Object) {
            if (req_idx := _.schema_doc.findObjectField(schema_idx, "required")) {
                const rn = _.schema_doc.nodes.items[req_idx];
                if (rn.tag == JsonNodeTag.Array) {
                    let i: u32 = 0;
                    while (i < rn.len) {
                        if (_.violations.items.len >= _.opts.max_errors) {
                            break;
                        }
                        const req_key_idx = _.schema_doc.elems.items[rn.start + i];
                        const req_key = _.schema_doc.nodeStr(req_key_idx);
                        if (_.data_doc.findObjectField(val_idx, req_key) == null) {
                            let child_path: std.ArrayListUnmanaged(u8) = .empty;
                            defer child_path.deinit(_.alloc);
                            appendChildFieldPath(&child_path, _.alloc, path, req_key)?;
                            let msg_buf: [256]u8 = undefined;
                            const msg = std.fmt.bufPrint(&msg_buf, "missing required property '{s}'", .{req_key}) catch "missing required property";
                            _.addViolation(ViolationKind.MissingRequired, child_path.items, req_key, "<missing>", msg)?;
                        }
                        i += 1;
                    }
                }
            }

            const props_idx_opt = _.schema_doc.findObjectField(schema_idx, "properties");
            const addl_idx_opt = _.schema_doc.findObjectField(schema_idx, "additionalProperties");
            let forbid_additional = false;
            let addl_schema_idx: u32? = null;
            if (ap_idx := addl_idx_opt) {
                const apn = _.schema_doc.nodes.items[ap_idx];
                if (apn.tag == JsonNodeTag.Bool and !apn.bool_val) {
                    forbid_additional = true;
                } else if (apn.tag == JsonNodeTag.Object) {
                    addl_schema_idx = ap_idx;
                }
            }

            let i: u32 = 0;
            while (i < val_node.len) {
                if (_.violations.items.len >= _.opts.max_errors) {
                    break;
                }
                const entry = _.data_doc.entries.items[val_node.start + i];
                const key = _.data_doc.entryKey(entry);

                let child_path: std.ArrayListUnmanaged(u8) = .empty;
                defer child_path.deinit(_.alloc);
                appendChildFieldPath(&child_path, _.alloc, path, key)?;

                let matched_prop_schema: u32? = null;
                if (p_idx := props_idx_opt) {
                    matched_prop_schema = _.schema_doc.findObjectField(p_idx, key);
                }

                if (ps_idx := matched_prop_schema) {
                    _.validateNode(entry.val_idx, ps_idx, child_path.items, depth + 1)?;
                } else if (forbid_additional) {
                    let msg_buf: [256]u8 = undefined;
                    const msg = std.fmt.bufPrint(&msg_buf, "unexpected additional property '{s}' is forbidden by schema", .{key}) catch "additional property forbidden";
                    _.addViolation(ViolationKind.AdditionalPropertyForbidden, child_path.items, "no additional properties", key, msg)?;
                } else if (as_idx := addl_schema_idx) {
                    _.validateNode(entry.val_idx, as_idx, child_path.items, depth + 1)?;
                }
                i += 1;
            }
        }
    }
}

fn appendChildFieldPath(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, parent: []const u8, key: []const u8): void! {
    buf.appendSlice(alloc, parent) catch return error.OutOfMemory;
    let simple = key.len > 0 and isIdentStart(key[0]);
    let i: usize = 1;
    while (simple and i < key.len) {
        const c = key[i];
        if (!((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_')) {
            simple = false;
        }
        i += 1;
    }
    if (simple) {
        buf.append(alloc, '.') catch return error.OutOfMemory;
        buf.appendSlice(alloc, key) catch return error.OutOfMemory;
    } else {
        buf.appendSlice(alloc, "[\"") catch return error.OutOfMemory;
        buf.appendSlice(alloc, key) catch return error.OutOfMemory;
        buf.appendSlice(alloc, "\"]") catch return error.OutOfMemory;
    }
}

pub fn validateJsonAgainstSchema(
    alloc: std.mem.Allocator,
    json_bytes: []const u8,
    schema_json: []const u8,
    opts: ValidationOptions,
): ValidationResult! {
    opts.validate()?;
    let schema_doc = parseStrictJson(alloc, schema_json, opts.max_depth) catch return error.InvalidSchema;
    defer schema_doc.deinit();
    tryValidateSchemaNode(&schema_doc, schema_doc.root, 0, opts.max_depth)?;

    let data_doc = parseStrictJson(alloc, json_bytes, opts.max_depth)?;
    defer data_doc.deinit();

    let ctx = SchemaValidatorCtx {
        alloc: alloc,
        data_doc: &data_doc,
        schema_doc: &schema_doc,
        opts: opts,
        violations: .empty,
        checked_nodes: 0,
    };
    errdefer {
        let k: usize = 0;
        while (k < ctx.violations.items.len) {
            ctx.violations.items[k].deinit(alloc);
            k += 1;
        }
        ctx.violations.deinit(alloc);
    }

    ctx.validateNode(data_doc.root, schema_doc.root, "$", 0)?;

    const final_violations = ctx.violations.toOwnedSlice(alloc) catch return error.OutOfMemory;
    return ValidationResult {
        alloc: alloc,
        valid: final_violations.len == 0,
        violations: final_violations,
        checked_nodes: ctx.checked_nodes,
        freed: false,
    };
}

pub fn renderRepairPrompt(
    out_alloc: std.mem.Allocator,
    previous_output: []const u8,
    schema_json: []const u8,
    violations: []const SchemaViolation,
    opts: RepairPromptOptions,
): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(out_alloc);

    buf.appendSlice(out_alloc, "Your previous JSON response failed schema validation. Fix ALL errors below and return ONLY a single strictly valid RFC 8259 JSON value with NO markdown code fences and NO explanatory prose.\n\n") catch return error.OutOfMemory;

    buf.appendSlice(out_alloc, "## Validation Errors (") catch return error.OutOfMemory;
    appendU64Dec(&buf, out_alloc, @as(u64, violations.len))?;
    buf.appendSlice(out_alloc, ")\n") catch return error.OutOfMemory;

    const limit = @min(violations.len, opts.max_errors_in_prompt);
    let i: usize = 0;
    while (i < limit) {
        const v = violations[i];
        appendU64Dec(&buf, out_alloc, @as(u64, i + 1))?;
        buf.appendSlice(out_alloc, ". Path `") catch return error.OutOfMemory;
        buf.appendSlice(out_alloc, v.path) catch return error.OutOfMemory;
        buf.appendSlice(out_alloc, "` [") catch return error.OutOfMemory;
        buf.appendSlice(out_alloc, v.kind.asStr()) catch return error.OutOfMemory;
        buf.appendSlice(out_alloc, "]: ") catch return error.OutOfMemory;
        buf.appendSlice(out_alloc, v.message) catch return error.OutOfMemory;
        if (v.expected.len > 0 or v.actual.len > 0) {
            buf.appendSlice(out_alloc, " (expected: ") catch return error.OutOfMemory;
            buf.appendSlice(out_alloc, v.expected) catch return error.OutOfMemory;
            buf.appendSlice(out_alloc, ", actual: ") catch return error.OutOfMemory;
            buf.appendSlice(out_alloc, v.actual) catch return error.OutOfMemory;
            buf.appendSlice(out_alloc, ")") catch return error.OutOfMemory;
        }
        buf.append(out_alloc, '\n') catch return error.OutOfMemory;
        i += 1;
    }

    if (violations.len > limit) {
        buf.appendSlice(out_alloc, "... and ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, violations.len - limit))?;
        buf.appendSlice(out_alloc, " more error(s).\n") catch return error.OutOfMemory;
    }

    if (opts.include_schema and schema_json.len > 0) {
        buf.appendSlice(out_alloc, "\n## Target JSON Schema\n") catch return error.OutOfMemory;
        buf.appendSlice(out_alloc, schema_json) catch return error.OutOfMemory;
        buf.append(out_alloc, '\n') catch return error.OutOfMemory;
    }

    if (opts.include_previous_output and previous_output.len > 0) {
        buf.appendSlice(out_alloc, "\n## Previous Invalid Output\n") catch return error.OutOfMemory;
        const preview_len = @min(previous_output.len, opts.max_output_preview_bytes);
        buf.appendSlice(out_alloc, previous_output[0..preview_len]) catch return error.OutOfMemory;
        if (previous_output.len > preview_len) {
            buf.appendSlice(out_alloc, "\n...[truncated]") catch return error.OutOfMemory;
        }
        buf.append(out_alloc, '\n') catch return error.OutOfMemory;
    }

    buf.appendSlice(out_alloc, "\nRespond with ONLY the corrected JSON:") catch return error.OutOfMemory;
    return buf.toOwnedSlice(out_alloc) catch return error.OutOfMemory;
}

// ============================================================================
// 7. Multi-Tenant Versioned Schema Registry (`SchemaGuardHub`)
// ============================================================================

struct SchemaVersionEntry {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.version);
        freeSlice(alloc, _.description);
        freeSlice(alloc, _.schema_json);
        _.version = &.{};
        _.description = &.{};
        _.schema_json = &.{};
    }
}

struct SchemaGroup {
    schema_name: []u8,
    versions: std.ArrayListUnmanaged(SchemaVersionEntry),

    fn findVersionIndex(version: []const u8): usize? {
        let i: usize = 0;
        while (i < _.versions.items.len) {
            if (std.mem.eql(u8, _.versions.items[i].version, version)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.schema_name);
        _.schema_name = &.{};
        let i: usize = 0;
        while (i < _.versions.items.len) {
            _.versions.items[i].deinit(alloc);
            i += 1;
        }
        _.versions.deinit(alloc);
    }
}

struct TenantBucket {
    tenant_id: []u8,
    schemas: std.ArrayListUnmanaged(SchemaGroup),

    fn findSchemaIndex(schema_name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.schemas.items.len) {
            if (std.mem.eql(u8, _.schemas.items[i].schema_name, schema_name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn totalVersionCount(): u32 {
        let total: u32 = 0;
        let i: usize = 0;
        while (i < _.schemas.items.len) {
            total += @as(u32, @intCast(_.schemas.items[i].versions.items.len));
            i += 1;
        }
        return total;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        _.tenant_id = &.{};
        let i: usize = 0;
        while (i < _.schemas.items.len) {
            _.schemas.items[i].deinit(alloc);
            i += 1;
        }
        _.schemas.deinit(alloc);
    }
}

// ============================================================================
// 8. Binary Codec & RFC 8878 Zstd ("SCG1") Frame Helpers
// ============================================================================

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readBytesWithLen(*_, alloc: std.mem.Allocator): []u8! {
        const len = @as(usize, _.readU32Le()?);
        if (_.pos + len > _.data.len) {
            return error.CorruptArchive;
        }
        const out = dupBytes(alloc, _.data[_.pos .. _.pos + len])?;
        _.pos += len;
        return out;
    }
}

fn appendU8(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    buf.append(alloc, v) catch return error.OutOfMemory;
}

fn appendU32Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return error.OutOfMemory;
}

fn appendU64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(u64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return error.OutOfMemory;
}

fn appendBytesWithLen(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    appendU32Le(buf, alloc, @as(u32, @intCast(s.len)))?;
    if (s.len > 0) {
        buf.appendSlice(alloc, s) catch return error.OutOfMemory;
    }
}

fn computeScgFrameChecksum(frame: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < frame.len) {
        const b: u8 = if (i >= 24 and i < 32) 0 else frame[i];
        h ^= @as(u64, b);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < SCG_HEADER_SIZE) {
        return error.ArchiveTooSmall;
    }
    if (!std.mem.eql(u8, archive[0..4], SCG_MAGIC)) {
        return error.InvalidArchiveMagic;
    }
    const version = archive[4];
    if (version != SCG_VERSION) {
        return error.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if (flags != SCG_FLAG_ZSTD) {
        return error.UnsupportedArchiveFlags;
    }
    const raw_len = @as(u64, std.mem.readInt(u32, archive[8..12][0..4], .little));
    const comp_len = @as(u64, std.mem.readInt(u32, archive[12..16][0..4], .little));
    const raw_checksum = std.mem.readInt(u64, archive[16..24][0..8], .little);
    const stored_frame_checksum = std.mem.readInt(u64, archive[24..32][0..8], .little);
    const schema_count = std.mem.readInt(u32, archive[32..36][0..4], .little);

    if (@as(u64, SCG_HEADER_SIZE) + comp_len != @as(u64, archive.len)) {
        return error.CorruptArchive;
    }
    const computed_frame_checksum = computeScgFrameChecksum(archive);
    if (computed_frame_checksum != stored_frame_checksum) {
        return error.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_len: raw_len,
        compressed_len: comp_len,
        raw_checksum: raw_checksum,
        frame_checksum: stored_frame_checksum,
        schema_count: schema_count,
    };
}

fn serializeTenantBucket(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, t: *const TenantBucket): void! {
    appendBytesWithLen(buf, alloc, t.tenant_id)?;
    appendU32Le(buf, alloc, @as(u32, @intCast(t.schemas.items.len)))?;
    let si: usize = 0;
    while (si < t.schemas.items.len) {
        const sg = &t.schemas.items[si];
        appendBytesWithLen(buf, alloc, sg.schema_name)?;
        appendU32Le(buf, alloc, @as(u32, @intCast(sg.versions.items.len)))?;
        let vi: usize = 0;
        while (vi < sg.versions.items.len) {
            const ve = &sg.versions.items[vi];
            appendBytesWithLen(buf, alloc, ve.version)?;
            appendBytesWithLen(buf, alloc, ve.description)?;
            appendBytesWithLen(buf, alloc, ve.schema_json)?;
            appendU8(buf, alloc, @intFromEnum(ve.default_mode))?;
            appendU64Le(buf, alloc, ve.schema_hash)?;
            appendU64Le(buf, alloc, ve.total_requests)?;
            appendU64Le(buf, alloc, ve.clean_pass_count)?;
            appendU64Le(buf, alloc, ve.repaired_pass_count)?;
            appendU64Le(buf, alloc, ve.rejected_count)?;
            appendU64Le(buf, alloc, ve.total_repairs_applied)?;
            appendU64Le(buf, alloc, ve.total_violations)?;
            vi += 1;
        }
        si += 1;
    }
}

pub struct SchemaGuardHub {
    alloc: std.mem.Allocator,
    config: HubConfig,
    tenants: std.ArrayListUnmanaged(TenantBucket),
    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): SchemaGuardHub {
        return SchemaGuardHub {
            alloc: alloc,
            config: HubConfig {},
            tenants: .empty,
            freed: false,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: HubConfig): SchemaGuardHub! {
        config.validate()?;
        return SchemaGuardHub {
            alloc: alloc,
            config: config,
            tenants: .empty,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.findTenantIndex(tenant_id) != null;
    }

    pub fn hasSchema(tenant_id: []const u8, schema_name: []const u8, version: []const u8): bool {
        const tidx = _.findTenantIndex(tenant_id) orelse return false;
        const sidx = _.tenants.items[tidx].findSchemaIndex(schema_name) orelse return false;
        return _.tenants.items[tidx].schemas.items[sidx].findVersionIndex(version) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn schemaCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            total += _.tenants.items[i].schemas.items.len;
            i += 1;
        }
        return total;
    }

    pub fn versionCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            total += @as(usize, _.tenants.items[i].totalVersionCount());
            i += 1;
        }
        return total;
    }

    pub fn registerSchema(
        *_,
        tenant_id: []const u8,
        schema_name: []const u8,
        version: []const u8,
        schema_json: []const u8,
        default_mode: ValidationMode,
        description: []const u8,
    ): u64! {
        if (tenant_id.len == 0) {
            return error.EmptyTenantId;
        }
        if (schema_name.len == 0) {
            return error.EmptySchemaName;
        }
        if (version.len == 0) {
            return error.EmptySchemaVersion;
        }
        validateSchemaJson(_.alloc, schema_json, _.config.max_depth)?;

        const schema_hash = computeFnv1a64(schema_json);

        // Locate or create tenant
        let tidx: usize = 0;
        if (existing_t := _.findTenantIndex(tenant_id)) {
            tidx = existing_t;
        } else {
            if (_.tenants.items.len >= _.config.max_tenants) {
                return error.TenantCapacityExceeded;
            }
            const t_copy = dupBytes(_.alloc, tenant_id)?;
            _.tenants.append(_.alloc, TenantBucket {
                tenant_id: t_copy,
                schemas: .empty,
            }) catch {
                freeSlice(_.alloc, t_copy);
                return error.OutOfMemory;
            };
            tidx = _.tenants.items.len - 1;
        }

        let tenant = &_.tenants.items[tidx];
        let sidx: usize = 0;
        if (existing_s := tenant.findSchemaIndex(schema_name)) {
            sidx = existing_s;
        } else {
            if (tenant.schemas.items.len >= _.config.max_schemas_per_tenant) {
                return error.SchemaCapacityExceeded;
            }
            const s_copy = dupBytes(_.alloc, schema_name)?;
            tenant.schemas.append(_.alloc, SchemaGroup {
                schema_name: s_copy,
                versions: .empty,
            }) catch {
                freeSlice(_.alloc, s_copy);
                return error.OutOfMemory;
            };
            sidx = tenant.schemas.items.len - 1;
        }

        let sg = &tenant.schemas.items[sidx];
        if (sg.findVersionIndex(version) != null) {
            return error.DuplicateSchemaVersion;
        }
        if (sg.versions.items.len >= _.config.max_versions_per_schema) {
            return error.VersionCapacityExceeded;
        }

        const v_copy = dupBytes(_.alloc, version)?;
        errdefer freeSlice(_.alloc, v_copy);
        const d_copy = dupBytes(_.alloc, description)?;
        errdefer freeSlice(_.alloc, d_copy);
        const j_copy = dupBytes(_.alloc, schema_json)?;
        errdefer freeSlice(_.alloc, j_copy);

        sg.versions.append(_.alloc, SchemaVersionEntry {
            version: v_copy,
            description: d_copy,
            schema_json: j_copy,
            default_mode: default_mode,
            schema_hash: schema_hash,
            total_requests: 0,
            clean_pass_count: 0,
            repaired_pass_count: 0,
            rejected_count: 0,
            total_repairs_applied: 0,
            total_violations: 0,
        }) catch return error.OutOfMemory;

        return schema_hash;
    }

    pub fn setSchemaMode(
        *_,
        tenant_id: []const u8,
        schema_name: []const u8,
        version: []const u8,
        new_mode: ValidationMode,
    ): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSchemaIndex(schema_name) orelse return error.SchemaNotFound;
        const vidx = _.tenants.items[tidx].schemas.items[sidx].findVersionIndex(version) orelse return error.SchemaNotFound;
        _.tenants.items[tidx].schemas.items[sidx].versions.items[vidx].default_mode = new_mode;
    }

    pub fn deleteSchemaVersion(
        *_,
        tenant_id: []const u8,
        schema_name: []const u8,
        version: []const u8,
    ): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const sidx = tenant.findSchemaIndex(schema_name) orelse return error.SchemaNotFound;
        let sg = &tenant.schemas.items[sidx];
        const vidx = sg.findVersionIndex(version) orelse return error.SchemaNotFound;

        sg.versions.items[vidx].deinit(_.alloc);
        * = sg.versions.orderedRemove(vidx);
        if (sg.versions.items.len == 0) {
            sg.deinit(_.alloc);
            * = tenant.schemas.orderedRemove(sidx);
        }
    }

    pub fn deleteTenant(*_, tenant_id: []const u8): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        _.tenants.items[tidx].deinit(_.alloc);
        * = _.tenants.orderedRemove(tidx);
    }

    pub fn getSchemaInfo(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        schema_name: []const u8,
        version: []const u8,
    ): SchemaMetaView! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSchemaIndex(schema_name) orelse return error.SchemaNotFound;
        const vidx = _.tenants.items[tidx].schemas.items[sidx].findVersionIndex(version) orelse return error.SchemaNotFound;
        const ve = &_.tenants.items[tidx].schemas.items[sidx].versions.items[vidx];

        const t_dup = dupBytes(out_alloc, tenant_id)?;
        errdefer freeSlice(out_alloc, t_dup);
        const s_dup = dupBytes(out_alloc, schema_name)?;
        errdefer freeSlice(out_alloc, s_dup);
        const v_dup = dupBytes(out_alloc, ve.version)?;
        errdefer freeSlice(out_alloc, v_dup);
        const d_dup = dupBytes(out_alloc, ve.description)?;
        errdefer freeSlice(out_alloc, d_dup);
        const j_dup = dupBytes(out_alloc, ve.schema_json)?;

        return SchemaMetaView {
            alloc: out_alloc,
            tenant_id: t_dup,
            schema_name: s_dup,
            version: v_dup,
            description: d_dup,
            schema_json: j_dup,
            default_mode: ve.default_mode,
            schema_hash: ve.schema_hash,
            total_requests: ve.total_requests,
            clean_pass_count: ve.clean_pass_count,
            repaired_pass_count: ve.repaired_pass_count,
            rejected_count: ve.rejected_count,
            freed: false,
        };
    }

    pub fn guardOutput(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        schema_name: []const u8,
        version: []const u8,
        raw_llm_output: []const u8,
    ): GuardResult! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSchemaIndex(schema_name) orelse return error.SchemaNotFound;
        const vidx = _.tenants.items[tidx].schemas.items[sidx].findVersionIndex(version) orelse return error.SchemaNotFound;
        const mode = _.tenants.items[tidx].schemas.items[sidx].versions.items[vidx].default_mode;
        return _.guardOutputWithMode(out_alloc, tenant_id, schema_name, version, raw_llm_output, mode);
    }

    pub fn guardOutputWithMode(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        schema_name: []const u8,
        version: []const u8,
        raw_llm_output: []const u8,
        mode: ValidationMode,
    ): GuardResult! {
        if (raw_llm_output.len == 0) {
            return error.EmptyInput;
        }
        if (raw_llm_output.len > _.config.max_input_bytes) {
            return error.InputTooLarge;
        }

        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSchemaIndex(schema_name) orelse return error.SchemaNotFound;
        const vidx = _.tenants.items[tidx].schemas.items[sidx].findVersionIndex(version) orelse return error.SchemaNotFound;
        let ve = &_.tenants.items[tidx].schemas.items[sidx].versions.items[vidx];
        ve.total_requests += 1;

        const val_opts = ValidationOptions {
            max_errors: DEFAULT_MAX_ERRORS,
            max_depth: _.config.max_depth,
            strict_integer_type: true,
        };

        if (mode == ValidationMode.Strict) {
            // Strict mode: input must parse directly as RFC 8259 JSON without repair
            const trimmed_s = trimLeadingWsOffset(raw_llm_output, 0, raw_llm_output.len);
            const trimmed_e = trimTrailingWsOffset(raw_llm_output, trimmed_s, raw_llm_output.len);
            const candidate = if (trimmed_s < trimmed_e) raw_llm_output[trimmed_s..trimmed_e] else raw_llm_output;

            let vres = validateJsonAgainstSchema(out_alloc, candidate, ve.schema_json, val_opts) catch {
                // Invalid RFC 8259 JSON in strict mode
                let vlist: std.ArrayListUnmanaged(SchemaViolation) = .empty;
                errdefer {
                    let k: usize = 0;
                    while (k < vlist.items.len) {
                        vlist.items[k].deinit(out_alloc);
                        k += 1;
                    }
                    vlist.deinit(out_alloc);
                }
                const p_s = dupBytes(out_alloc, "$")?;
                errdefer freeSlice(out_alloc, p_s);
                const e_s = dupBytes(out_alloc, "strict RFC 8259 JSON")?;
                errdefer freeSlice(out_alloc, e_s);
                const a_s = dupBytes(out_alloc, "malformed or fenced output")?;
                errdefer freeSlice(out_alloc, a_s);
                const m_s = dupBytes(out_alloc, "output is not strictly valid RFC 8259 JSON; auto-repair is disabled in Strict mode")?;
                vlist.append(out_alloc, SchemaViolation {
                    kind: ViolationKind.RepairRequiredInStrictMode,
                    path: p_s,
                    expected: e_s,
                    actual: a_s,
                    message: m_s,
                }) catch {
                    freeSlice(out_alloc, m_s);
                    return error.OutOfMemory;
                };
                const viols = vlist.toOwnedSlice(out_alloc) catch return error.OutOfMemory;
                errdefer {
                    let k: usize = 0;
                    while (k < viols.len) {
                        viols[k].deinit(out_alloc);
                        k += 1;
                    }
                    out_alloc.free(viols);
                }
                const prompt = renderRepairPrompt(out_alloc, raw_llm_output, ve.schema_json, viols, RepairPromptOptions {})?;

                ve.rejected_count += 1;
                ve.total_violations += 1;
                return GuardResult {
                    alloc: out_alloc,
                    outcome: GuardOutcome.Rejected,
                    mode_used: mode,
                    valid: false,
                    was_repaired: false,
                    normalized_json: &.{},
                    repair_actions: &.{},
                    violations: viols,
                    repair_prompt: prompt,
                    schema_hash: ve.schema_hash,
                    freed: false,
                };
            };

            if (vres.valid) {
                vres.deinit();
                const norm = dupBytes(out_alloc, candidate)?;
                ve.clean_pass_count += 1;
                return GuardResult {
                    alloc: out_alloc,
                    outcome: GuardOutcome.PassedClean,
                    mode_used: mode,
                    valid: true,
                    was_repaired: false,
                    normalized_json: norm,
                    repair_actions: &.{},
                    violations: &.{},
                    repair_prompt: &.{},
                    schema_hash: ve.schema_hash,
                    freed: false,
                };
            }

            // Schema validation failed in strict mode
            const viols = vres.violations;
            vres.violations = viols[0..0];
            vres.deinit();
            errdefer {
                let k: usize = 0;
                while (k < viols.len) {
                    viols[k].deinit(out_alloc);
                    k += 1;
                }
                if (viols.len > 0) {
                    out_alloc.free(viols);
                }
            }
            const norm = dupBytes(out_alloc, candidate)?;
            errdefer freeSlice(out_alloc, norm);
            const prompt = renderRepairPrompt(out_alloc, candidate, ve.schema_json, viols, RepairPromptOptions {})?;

            ve.rejected_count += 1;
            ve.total_violations += @as(u64, viols.len);
            return GuardResult {
                alloc: out_alloc,
                outcome: GuardOutcome.Rejected,
                mode_used: mode,
                valid: false,
                was_repaired: false,
                normalized_json: norm,
                repair_actions: &.{},
                violations: viols,
                repair_prompt: prompt,
                schema_hash: ve.schema_hash,
                freed: false,
            };
        }

        // AutoRepair mode
        const repair_opts = RepairOptions {
            max_input_bytes: _.config.max_input_bytes,
            max_depth: _.config.max_depth,
        };
        let rep = extractAndRepairJson(out_alloc, raw_llm_output, repair_opts) catch {
            // Unrecoverable JSON syntax error even after AutoRepair
            let vlist: std.ArrayListUnmanaged(SchemaViolation) = .empty;
            errdefer {
                let k: usize = 0;
                while (k < vlist.items.len) {
                    vlist.items[k].deinit(out_alloc);
                    k += 1;
                }
                vlist.deinit(out_alloc);
            }
            const p_s = dupBytes(out_alloc, "$")?;
            errdefer freeSlice(out_alloc, p_s);
            const e_s = dupBytes(out_alloc, "valid JSON payload")?;
            errdefer freeSlice(out_alloc, e_s);
            const a_s = dupBytes(out_alloc, "unparseable text")?;
            errdefer freeSlice(out_alloc, a_s);
            const m_s = dupBytes(out_alloc, "could not extract or repair a valid JSON value from model output")?;
            vlist.append(out_alloc, SchemaViolation {
                kind: ViolationKind.JsonSyntaxError,
                path: p_s,
                expected: e_s,
                actual: a_s,
                message: m_s,
            }) catch {
                freeSlice(out_alloc, m_s);
                return error.OutOfMemory;
            };
            const viols = vlist.toOwnedSlice(out_alloc) catch return error.OutOfMemory;
            errdefer {
                let k: usize = 0;
                while (k < viols.len) {
                    viols[k].deinit(out_alloc);
                    k += 1;
                }
                out_alloc.free(viols);
            }
            const prompt = renderRepairPrompt(out_alloc, raw_llm_output, ve.schema_json, viols, RepairPromptOptions {})?;

            ve.rejected_count += 1;
            ve.total_violations += 1;
            return GuardResult {
                alloc: out_alloc,
                outcome: GuardOutcome.Rejected,
                mode_used: mode,
                valid: false,
                was_repaired: false,
                normalized_json: &.{},
                repair_actions: &.{},
                violations: viols,
                repair_prompt: prompt,
                schema_hash: ve.schema_hash,
                freed: false,
            };
        };

        let norm = rep.repaired_json;
        let rep_actions = rep.actions;
        const was_rep = rep.was_repaired;
        rep.repaired_json = norm[0..0];
        rep.actions = rep_actions[0..0];
        rep.deinit();

        errdefer {
            freeSlice(out_alloc, norm);
            let k: usize = 0;
            while (k < rep_actions.len) {
                rep_actions[k].deinit(out_alloc);
                k += 1;
            }
            if (rep_actions.len > 0) {
                out_alloc.free(rep_actions);
            }
        }

        if (was_rep) {
            ve.total_repairs_applied += @as(u64, rep_actions.len);
        }

        let vres = validateJsonAgainstSchema(out_alloc, norm, ve.schema_json, val_opts)?;
        if (vres.valid) {
            vres.deinit();
            if (was_rep) {
                ve.repaired_pass_count += 1;
            } else {
                ve.clean_pass_count += 1;
            }
            return GuardResult {
                alloc: out_alloc,
                outcome: if (was_rep) GuardOutcome.PassedAfterRepair else GuardOutcome.PassedClean,
                mode_used: mode,
                valid: true,
                was_repaired: was_rep,
                normalized_json: norm,
                repair_actions: rep_actions,
                violations: &.{},
                repair_prompt: &.{},
                schema_hash: ve.schema_hash,
                freed: false,
            };
        }

        const viols = vres.violations;
        vres.violations = viols[0..0];
        vres.deinit();
        errdefer {
            let k: usize = 0;
            while (k < viols.len) {
                viols[k].deinit(out_alloc);
                k += 1;
            }
            if (viols.len > 0) {
                out_alloc.free(viols);
            }
        }
        const prompt = renderRepairPrompt(out_alloc, norm, ve.schema_json, viols, RepairPromptOptions {})?;

        ve.rejected_count += 1;
        ve.total_violations += @as(u64, viols.len);
        return GuardResult {
            alloc: out_alloc,
            outcome: GuardOutcome.Rejected,
            mode_used: mode,
            valid: false,
            was_repaired: was_rep,
            normalized_json: norm,
            repair_actions: rep_actions,
            violations: viols,
            repair_prompt: prompt,
            schema_hash: ve.schema_hash,
            freed: false,
        };
    }

    pub fn getTenantStats(tenant_id: []const u8): TenantGuardStats! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const t = &_.tenants.items[tidx];
        let stats = TenantGuardStats {
            schema_count: @as(u32, @intCast(t.schemas.items.len)),
            version_count: 0,
            total_requests: 0,
            clean_pass_count: 0,
            repaired_pass_count: 0,
            rejected_count: 0,
            total_repairs_applied: 0,
            total_violations: 0,
        };
        let si: usize = 0;
        while (si < t.schemas.items.len) {
            const sg = &t.schemas.items[si];
            stats.version_count += @as(u32, @intCast(sg.versions.items.len));
            let vi: usize = 0;
            while (vi < sg.versions.items.len) {
                const ve = &sg.versions.items[vi];
                stats.total_requests += ve.total_requests;
                stats.clean_pass_count += ve.clean_pass_count;
                stats.repaired_pass_count += ve.repaired_pass_count;
                stats.rejected_count += ve.rejected_count;
                stats.total_repairs_applied += ve.total_repairs_applied;
                stats.total_violations += ve.total_violations;
                vi += 1;
            }
            si += 1;
        }
        return stats;
    }

    pub fn getMetrics(): HubMetrics {
        let m = HubMetrics {
            tenant_count: @as(u32, @intCast(_.tenants.items.len)),
            total_schemas: 0,
            total_versions: 0,
            total_requests: 0,
            clean_pass_count: 0,
            repaired_pass_count: 0,
            rejected_count: 0,
            total_repairs_applied: 0,
            total_violations: 0,
        };
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const t = &_.tenants.items[ti];
            m.total_schemas += @as(u32, @intCast(t.schemas.items.len));
            let si: usize = 0;
            while (si < t.schemas.items.len) {
                const sg = &t.schemas.items[si];
                m.total_versions += @as(u32, @intCast(sg.versions.items.len));
                let vi: usize = 0;
                while (vi < sg.versions.items.len) {
                    const ve = &sg.versions.items[vi];
                    m.total_requests += ve.total_requests;
                    m.clean_pass_count += ve.clean_pass_count;
                    m.repaired_pass_count += ve.repaired_pass_count;
                    m.rejected_count += ve.rejected_count;
                    m.total_repairs_applied += ve.total_repairs_applied;
                    m.total_violations += ve.total_violations;
                    vi += 1;
                }
                si += 1;
            }
            ti += 1;
        }
        return m;
    }

    pub fn renderMarkdownReport(out_alloc: std.mem.Allocator): []u8! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(out_alloc);
        const m = _.getMetrics();

        buf.appendSlice(out_alloc, "# SchemaGuardHub Report\n\n") catch return error.OutOfMemory;
        buf.appendSlice(out_alloc, "- Tenants: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.tenant_count))?;
        buf.appendSlice(out_alloc, "\n- Registered Schemas: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.total_schemas))?;
        buf.appendSlice(out_alloc, " (") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.total_versions))?;
        buf.appendSlice(out_alloc, " versions)\n- Total Requests: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, m.total_requests)?;
        buf.appendSlice(out_alloc, " (clean=") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, m.clean_pass_count)?;
        buf.appendSlice(out_alloc, ", repaired=") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, m.repaired_pass_count)?;
        buf.appendSlice(out_alloc, ", rejected=") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, m.rejected_count)?;
        buf.appendSlice(out_alloc, ")\n\n| Tenant | Schemas | Versions | Requests | Clean | Repaired | Rejected |\n| --- | ---: | ---: | ---: | ---: | ---: | ---: |\n") catch return error.OutOfMemory;

        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const t = &_.tenants.items[ti];
            const ts = _.getTenantStats(t.tenant_id) catch unreachable;
            buf.appendSlice(out_alloc, "| ") catch return error.OutOfMemory;
            buf.appendSlice(out_alloc, t.tenant_id) catch return error.OutOfMemory;
            buf.appendSlice(out_alloc, " | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, @as(u64, ts.schema_count))?;
            buf.appendSlice(out_alloc, " | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, @as(u64, ts.version_count))?;
            buf.appendSlice(out_alloc, " | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, ts.total_requests)?;
            buf.appendSlice(out_alloc, " | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, ts.clean_pass_count)?;
            buf.appendSlice(out_alloc, " | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, ts.repaired_pass_count)?;
            buf.appendSlice(out_alloc, " | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, ts.rejected_count)?;
            buf.appendSlice(out_alloc, " |\n") catch return error.OutOfMemory;
            ti += 1;
        }

        return buf.toOwnedSlice(out_alloc) catch return error.OutOfMemory;
    }

    fn encodeRawToScg1Frame(
        out_alloc: std.mem.Allocator,
        raw: []const u8,
        schema_count: u32,
        level: i32,
    ): []u8! {
        const raw_checksum = computeFnv1a64(raw);
        const compressed = zstdCompressWithLevel(out_alloc, raw, level, true) catch return error.ZstdError;
        defer out_alloc.free(compressed);

        const total_len = SCG_HEADER_SIZE + compressed.len;
        if (total_len > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }

        let frame = out_alloc.alloc(u8, total_len) catch return error.OutOfMemory;
        errdefer out_alloc.free(frame);

        @memcpy(frame[0..4], SCG_MAGIC);
        frame[4] = SCG_VERSION;
        frame[5] = SCG_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12][0..4], @as(u32, @intCast(raw.len)), .little);
        std.mem.writeInt(u32, frame[12..16][0..4], @as(u32, @intCast(compressed.len)), .little);
        std.mem.writeInt(u64, frame[16..24][0..8], raw_checksum, .little);
        std.mem.writeInt(u64, frame[24..32][0..8], 0, .little);
        std.mem.writeInt(u32, frame[32..36][0..4], schema_count, .little);
        if (compressed.len > 0) {
            @memcpy(frame[SCG_HEADER_SIZE..], compressed);
        }

        const frame_checksum = computeScgFrameChecksum(frame);
        std.mem.writeInt(u64, frame[24..32][0..8], frame_checksum, .little);
        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, level: i32): []u8! {
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(out_alloc);

        appendU32Le(&raw, out_alloc, @as(u32, @intCast(_.tenants.items.len)))?;
        let total_versions: u32 = 0;
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            total_versions += _.tenants.items[ti].totalVersionCount();
            serializeTenantBucket(&raw, out_alloc, &_.tenants.items[ti])?;
            ti += 1;
        }
        return _.encodeRawToScg1Frame(out_alloc, raw.items, total_versions, level);
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: []const u8, level: i32): []u8! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(out_alloc);

        appendU32Le(&raw, out_alloc, 1)?;
        const t = &_.tenants.items[tidx];
        serializeTenantBucket(&raw, out_alloc, t)?;
        return _.encodeRawToScg1Frame(out_alloc, raw.items, t.totalVersionCount(), level);
    }

    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }
        const hdr = inspectArchiveHeader(archive)?;
        if (hdr.raw_len > @as(u64, _.config.max_archive_bytes)) {
            return error.ArchiveTooLarge;
        }

        const comp_payload = archive[SCG_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer _.alloc.free(raw);

        if (@as(u64, raw.len) != hdr.raw_len) {
            return error.CorruptArchive;
        }
        const actual_raw_checksum = computeFnv1a64(raw);
        if (actual_raw_checksum != hdr.raw_checksum) {
            return error.ChecksumMismatch;
        }

        // Decode into staged buckets first for atomic all-or-nothing import
        let reader = BinReader { data: raw, pos: 0 };
        const tenant_cnt = @as(usize, reader.readU32Le()?);
        if (tenant_cnt > _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }

        let staged: std.ArrayListUnmanaged(TenantBucket) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < staged.items.len) {
                staged.items[k].deinit(_.alloc);
                k += 1;
            }
            staged.deinit(_.alloc);
        }

        let total_schemas: u32 = 0;
        let total_versions: u32 = 0;

        let ti: usize = 0;
        while (ti < tenant_cnt) {
            const tenant_id = reader.readBytesWithLen(_.alloc)?;
            if (tenant_id.len == 0) {
                freeSlice(_.alloc, tenant_id);
                return error.CorruptArchive;
            }
            let tb = TenantBucket {
                tenant_id: tenant_id,
                schemas: .empty,
            };
            errdefer tb.deinit(_.alloc);

            const sc_cnt = @as(usize, reader.readU32Le()?);
            if (sc_cnt > _.config.max_schemas_per_tenant) {
                return error.SchemaCapacityExceeded;
            }

            let si: usize = 0;
            while (si < sc_cnt) {
                const schema_name = reader.readBytesWithLen(_.alloc)?;
                if (schema_name.len == 0) {
                    freeSlice(_.alloc, schema_name);
                    return error.CorruptArchive;
                }
                let sg = SchemaGroup {
                    schema_name: schema_name,
                    versions: .empty,
                };
                errdefer sg.deinit(_.alloc);

                const ver_cnt = @as(usize, reader.readU32Le()?);
                if (ver_cnt > _.config.max_versions_per_schema) {
                    return error.VersionCapacityExceeded;
                }

                let vi: usize = 0;
                while (vi < ver_cnt) {
                    const ver_str = reader.readBytesWithLen(_.alloc)?;
                    errdefer freeSlice(_.alloc, ver_str);
                    const desc_str = reader.readBytesWithLen(_.alloc)?;
                    errdefer freeSlice(_.alloc, desc_str);
                    const json_str = reader.readBytesWithLen(_.alloc)?;
                    errdefer freeSlice(_.alloc, json_str);

                    if (ver_str.len == 0 or json_str.len == 0) {
                        return error.CorruptArchive;
                    }
                    const mode = ValidationMode.fromU8(reader.readU8()?)?;
                    const schema_hash = reader.readU64Le()?;
                    const total_req = reader.readU64Le()?;
                    const clean_cnt = reader.readU64Le()?;
                    const rep_cnt = reader.readU64Le()?;
                    const rej_cnt = reader.readU64Le()?;
                    const rep_applied = reader.readU64Le()?;
                    const tot_viols = reader.readU64Le()?;

                    if (computeFnv1a64(json_str) != schema_hash) {
                        return error.CorruptArchive;
                    }

                    sg.versions.append(_.alloc, SchemaVersionEntry {
                        version: ver_str,
                        description: desc_str,
                        schema_json: json_str,
                        default_mode: mode,
                        schema_hash: schema_hash,
                        total_requests: total_req,
                        clean_pass_count: clean_cnt,
                        repaired_pass_count: rep_cnt,
                        rejected_count: rej_cnt,
                        total_repairs_applied: rep_applied,
                        total_violations: tot_viols,
                    }) catch return error.OutOfMemory;
                    total_versions += 1;
                    vi += 1;
                }

                tb.schemas.append(_.alloc, sg) catch return error.OutOfMemory;
                total_schemas += 1;
                si += 1;
            }

            staged.append(_.alloc, tb) catch return error.OutOfMemory;
            ti += 1;
        }

        if (reader.pos != raw.len) {
            return error.CorruptArchive;
        }

        // Merge staged tenants into hub (replace existing tenant bucket on collision)
        let mi: usize = 0;
        while (mi < staged.items.len) {
            const incoming = staged.items[mi];
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                if (_.tenants.items.len >= _.config.max_tenants) {
                    // Clean remaining staged buckets before erroring
                    let rem = mi;
                    while (rem < staged.items.len) {
                        staged.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged.deinit(_.alloc);
                    return error.TenantCapacityExceeded;
                }
                _.tenants.append(_.alloc, incoming) catch {
                    let rem = mi;
                    while (rem < staged.items.len) {
                        staged.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged.deinit(_.alloc);
                    return error.OutOfMemory;
                };
            }
            mi += 1;
        }
        staged.deinit(_.alloc);

        return ArchiveImportReport {
            tenants_imported: @as(u32, @intCast(tenant_cnt)),
            schemas_imported: total_schemas,
            versions_imported: total_versions,
            raw_bytes: hdr.raw_len,
            compressed_bytes: hdr.compressed_len,
        };
    }
}
