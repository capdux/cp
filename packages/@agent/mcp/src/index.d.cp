// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error McpError { OutOfMemory, EmptyServerName, EmptyToolName, EmptyTenantId, DuplicateServer, DuplicateTool, DuplicateTenant, ServerNotFound, ToolNotFound, TenantNotFound, InvalidSchemaJson, InvalidJsonRpc, UnsupportedMethod, MissingField, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidSnapshot, UnsupportedSnapshotVersion, ChecksumMismatch, TenantMismatch }

export enum ToolRiskLevel {
    ReadOnly = 0,
    Mutating = 1,
    Destructive = 2
}

export enum AuthDecisionKind {
    Allow = 0,
    RequireHitl = 1,
    DenyPolicy = 2,
    RateLimited = 3
}

export class McpServerSpec {
    name: &[]u8,
    version: &[]u8,
    description: &[]u8,
    enabled: bool,
}

export class McpToolSpec {
    name: &[]u8,
    description: &[]u8,
    input_schema_json: &[]u8,
    risk_level: ToolRiskLevel,
    enabled: bool,
}

export class TenantRiskPolicy {
    enabled: bool,
    allow_read_only: bool,
    mutating_requires_hitl: bool,
    destructive_requires_hitl: bool,
    deny_destructive: bool,
    use_allowlist: bool,
    max_calls_per_min: u32,
}

export class AuthDecision {
    kind: AuthDecisionKind,
    risk_level: ToolRiskLevel,
    is_private: bool,
    server_name: &[]u8,
    remaining_quota: u32,
    reason: &[]u8,
}

export class ParsedToolCallRequest {
    id: []u8,
    id_is_string: bool,
    tool_name: []u8,
    arguments_json: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SnapshotHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    raw_checksum: u64,
    frame_checksum: u64,
    zstd_level: i32,
    compressed_payload: &[]u8,
}

export class TenantSnapshot {
    bytes: []u8,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio: f64,
    raw_checksum: u64,
    frame_checksum: u64,
    bound_server_count: usize,
    private_tool_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RestoreReport {
    bound_server_count: usize,
    allowlist_count: usize,
    denylist_count: usize,
    disabled_tool_count: usize,
    private_tool_count: usize,
    max_calls_per_min: u32,
}

export class TenantStats {
    bound_server_count: usize,
    visible_tool_count: usize,
    private_tool_count: usize,
    allowlist_count: usize,
    denylist_count: usize,
    calls_in_window: u32,
    max_calls_per_min: u32,
    total_allowed: u64,
    total_hitl: u64,
    total_denied: u64,
    total_rate_limited: u64,
}

export class HubStats {
    shared_server_count: usize,
    shared_tool_count: usize,
    shared_schema_bytes: usize,
    tenant_count: usize,
    total_private_tools: usize,
}

export class ToolNameList {
    names: std.ArrayListUnmanaged([]u8),
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StoredTool {
    server_idx: usize,
    name: []u8,
    description: []u8,
    input_schema_json: []u8,
    risk_level: ToolRiskLevel,
    enabled: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SharedServer {
    name: []u8,
    version: []u8,
    description: []u8,
    enabled: bool,
    tool_indices: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantConfig {
    tenant_id: []u8,
    policy: TenantRiskPolicy,
    bound_servers: std.ArrayListUnmanaged(usize),
    allowlist: std.StringHashMapUnmanaged(void),
    denylist: std.StringHashMapUnmanaged(void),
    disabled_tools: std.StringHashMapUnmanaged(void),
    private_tools: std.ArrayListUnmanaged(StoredTool),
    private_tool_index: std.StringHashMapUnmanaged(usize),
    window_start_ms: i64,
    calls_in_window: u32,
    total_allowed: u64,
    total_hitl: u64,
    total_denied: u64,
    total_rate_limited: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasBoundServer(server_idx: usize): bool;
}

export fn freeStringSet(alloc: std.mem.Allocator, set: &mut std.StringHashMapUnmanaged(void));
export fn insertStringSet(alloc: std.mem.Allocator, set: &mut std.StringHashMapUnmanaged(void), val: &[]u8): !void;
export fn removeStringSet(alloc: std.mem.Allocator, set: &mut std.StringHashMapUnmanaged(void), val: &[]u8): bool;
export fn fnv1a64(data: &[]u8): u64;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn validateZstdLevel(level: i32): !void;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn trimAscii(s: &[]u8): &[]u8;
export fn validateJsonObjectText(raw: &[]u8): !&[]u8;
export fn writeU32LE(buf: []u8, offset: usize, v: u32);
export fn writeI32LE(buf: []u8, offset: usize, v: i32);
export fn writeU64LE(buf: []u8, offset: usize, v: u64);
export fn readU32LE(buf: &[]u8, offset: usize): u32;
export fn readI32LE(buf: &[]u8, offset: usize): i32;
export fn readU64LE(buf: &[]u8, offset: usize): u64;
export fn appendU8(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u8): !void;
export fn appendU32LE(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u32): !void;
export fn appendU64LE(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u64): !void;
export fn appendI64LE(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: i64): !void;
export fn appendBytes(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export class BinCursor {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
    fn readBytesOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn isJsonWs(c: u8): bool;
export fn appendJsonEscaped(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn appendU64Decimal(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: u64): !void;
export fn appendI32Decimal(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: i32): !void;
export fn hexVal(c: u8): u8?;
export class JsonScanner {
    src: &[]u8,
    pos: usize,
    fn skipWs(_: auto);
    fn expectChar(_: auto, expected: u8): !void;
    fn parseStringOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn skipString(_: auto): !void;
    fn captureRawValue(_: auto): !&[]u8;
}

export fn encodeToolCallRequest(out_alloc: std.mem.Allocator, request_id: &[]u8, tool_name: &[]u8, arguments_json: &[]u8): ![]u8;
export fn encodeJsonRpcError(out_alloc: std.mem.Allocator, request_id: &[]u8, code: i32, message: &[]u8): ![]u8;
export fn parseToolCallRequest(out_alloc: std.mem.Allocator, payload: &[]u8): !ParsedToolCallRequest;
export fn inspectSnapshotHeader(snapshot_bytes: &[]u8): !SnapshotHeader;
export class McpHub {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_snapshot_bytes: usize,
    shared_servers: std.ArrayListUnmanaged(SharedServer),
    shared_server_index: std.StringHashMapUnmanaged(usize),
    shared_tools: std.ArrayListUnmanaged(StoredTool),
    shared_tool_index: std.StringHashMapUnmanaged(usize),
    tenants: std.ArrayListUnmanaged(TenantConfig),
    tenant_index: std.StringHashMapUnmanaged(usize),
    fn init(alloc: std.mem.Allocator): McpHub;
    fn initWithOptions(alloc: std.mem.Allocator, zstd_level: i32, max_snapshot_bytes: usize): !McpHub;
    fn __cp_deinit(_: &mut McpHub);
    fn deinit(_: auto);
    fn releaseAll(_: auto);
    fn registerSharedServer(_: auto, spec: McpServerSpec): !usize;
    fn setSharedServerEnabled(_: auto, server_name: &[]u8, enabled: bool): !void;
    fn registerSharedTool(_: auto, server_name: &[]u8, spec: McpToolSpec): !usize;
    fn setSharedToolEnabled(_: auto, tool_name: &[]u8, enabled: bool): !void;
    fn getSharedToolSchema(tool_name: &[]u8): !&[]u8;
    fn requireSharedServerIndex(server_name: &[]u8): !usize;
    fn requireTenantIndex(tenant_id: &[]u8): !usize;
    fn registerTenant(_: auto, tenant_id: &[]u8, policy: TenantRiskPolicy): !usize;
    fn setTenantPolicy(_: auto, tenant_id: &[]u8, policy: TenantRiskPolicy): !void;
    fn getTenantPolicy(tenant_id: &[]u8): !TenantRiskPolicy;
    fn bindSharedServer(_: auto, tenant_id: &[]u8, server_name: &[]u8): !void;
    fn unbindSharedServer(_: auto, tenant_id: &[]u8, server_name: &[]u8): !bool;
    fn allowTool(_: auto, tenant_id: &[]u8, tool_name: &[]u8): !void;
    fn removeAllowTool(_: auto, tenant_id: &[]u8, tool_name: &[]u8): !bool;
    fn denyTool(_: auto, tenant_id: &[]u8, tool_name: &[]u8): !void;
    fn removeDenyTool(_: auto, tenant_id: &[]u8, tool_name: &[]u8): !bool;
    fn setTenantToolDisabled(_: auto, tenant_id: &[]u8, tool_name: &[]u8, disabled: bool): !void;
    fn registerPrivateTool(_: auto, tenant_id: &[]u8, spec: McpToolSpec): !usize;
    fn deleteTenant(_: auto, tenant_id: &[]u8): bool;
    fn isToolVisibleForTenant(tenant: &TenantConfig, tool_name: &[]u8, tool_enabled: bool): bool;
    fn authorizeCall(_: auto, tenant_id: &[]u8, tool_name: &[]u8, now_ms: i64): !AuthDecision;
    fn listVisibleTools(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !ToolNameList;
    fn appendToolJsonItem(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), tool: &StoredTool, server_name: &[]u8, is_private: bool): !void;
    fn encodeToolsListResponse(out_alloc: std.mem.Allocator, tenant_id: &[]u8, request_id: &[]u8): ![]u8;
    fn tenantStats(tenant_id: &[]u8): !TenantStats;
    fn hubStats(): HubStats;
    fn serializeTenantPayload(alloc: std.mem.Allocator, tenant: &TenantConfig): ![]u8;
    fn exportTenantSnapshot(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantSnapshot;
    fn importTenantSnapshot(_: auto, expected_tenant_id: &[]u8, snapshot_bytes: &[]u8, overwrite_existing: bool): !RestoreReport;
}

