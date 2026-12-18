// @cap/agent-mcp-hub — Pure-CP, zero-FFI multi-tenant Model Context Protocol (MCP)
// tool catalog, shared read-only schema pool, 3-tier risk & HITL authorization gate,
// JSON-RPC 2.0 codec, and RFC 8878 Zstd ("MCP1") tenant snapshot/restore engine.
//
// Architecture:
//   1. Shared Read-Only Tool Schema Pool + Zero-Copy Tenant Binding
//      (`McpHub` / `McpServerSpec` / `McpToolSpec`):
//      - Public MCP servers (e.g. `filesystem`, `github`, `postgres`) store their
//        tool metadata & JSON input schemas exactly ONCE in memory.
//      - Thousands of tenants bind to shared servers by lightweight index references
//        (zero-copy of tool descriptions & schemas), while maintaining independent
//        allowlists, denylists, per-tool disable flags, per-minute rate limits
//        (`max_calls_per_min`), and isolated private custom tools.
//   2. 3-Tier Risk Gate & HITL Escalation (`ToolRiskLevel` / `AuthDecisionKind`):
//      - Classifies tools into `ReadOnly`, `Mutating`, and `Destructive`.
//      - `authorizeCall(tenant_id, tool_name, now_ms)` enforces tenant status,
//        server binding, denylist/disabled switches, allowlist mode, per-minute
//        sliding/fixed-window rate quota, and risk policy, returning `Allow`,
//        `RequireHitl`, `DenyPolicy`, or `RateLimited`.
//   3. Standard MCP JSON-RPC 2.0 Codec
//      (`encodeToolsListResponse` / `encodeToolCallRequest` / `parseToolCallRequest`):
//      - Encodes MCP-compliant `tools/list` responses exposing strictly the tools
//        visible and enabled for the requesting tenant.
//      - Encodes and parses `tools/call` JSON-RPC 2.0 requests (supporting both
//        string and integer IDs, escaped strings, and arbitrary nested JSON
//        `arguments` objects) with zero external C/FFI dependencies.
//   4. RFC 8878 Zstd ("MCP1") Tenant Configuration Snapshot & Cross-Instance Restore
//      (`exportTenantSnapshot` / `importTenantSnapshot` / `inspectSnapshotHeader`):
//      - Serializes a tenant's complete binding, risk policy, allowlist/denylist,
//        private tools, and rate-limit/audit counters into a deterministic binary
//        payload, compresses with `cap:pack` RFC 8878 Zstd into a 36-byte `"MCP1"`
//        self-verifying frame with dual FNV-1a 64-bit checksums, and restores
//        cleanly across instances with automatic shared-server re-binding.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const MCP_MAGIC: []const u8 = "MCP1";
pub const MCP_VERSION: u8 = 1;
pub const MCP_HEADER_SIZE: usize = 36;
pub const MCP_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_SNAPSHOT_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_CALLS_PER_MIN: u32 = 60;
pub const RATE_WINDOW_MS: i64 = 60_000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err McpError {
    OutOfMemory,
    EmptyServerName,
    EmptyToolName,
    EmptyTenantId,
    DuplicateServer,
    DuplicateTool,
    DuplicateTenant,
    ServerNotFound,
    ToolNotFound,
    TenantNotFound,
    InvalidSchemaJson,
    InvalidJsonRpc,
    UnsupportedMethod,
    MissingField,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidSnapshot,
    UnsupportedSnapshotVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Enums & Public Value Types
// ============================================================================

pub enum ToolRiskLevel: u8 {
    ReadOnly = 0,
    Mutating = 1,
    Destructive = 2,

    pub static fn fromU8(v: u8): ToolRiskLevel! {
        return switch (v) {
            0 => .ReadOnly,
            1 => .Mutating,
            2 => .Destructive,
            else => McpError.InvalidSnapshot,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .ReadOnly => "read_only",
            .Mutating => "mutating",
            .Destructive => "destructive",
        };
    }
}

pub enum AuthDecisionKind: u8 {
    Allow = 0,
    RequireHitl = 1,
    DenyPolicy = 2,
    RateLimited = 3,

    pub static fn fromU8(v: u8): AuthDecisionKind! {
        return switch (v) {
            0 => .Allow,
            1 => .RequireHitl,
            2 => .DenyPolicy,
            3 => .RateLimited,
            else => McpError.InvalidSnapshot,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Allow => "allow",
            .RequireHitl => "require_hitl",
            .DenyPolicy => "deny_policy",
            .RateLimited => "rate_limited",
        };
    }
}

pub struct McpServerSpec {
    pub name: []const u8,
    pub version: []const u8 = "1.0.0",
    pub description: []const u8 = "",
    pub enabled: bool = true,
}

pub struct McpToolSpec {
    pub name: []const u8,
    pub description: []const u8 = "",
    pub input_schema_json: []const u8 = "{\"type\":\"object\",\"properties\":{}}",
    pub risk_level: ToolRiskLevel = .ReadOnly,
    pub enabled: bool = true,
}

pub struct TenantRiskPolicy {
    pub enabled: bool = true,
    pub allow_read_only: bool = true,
    pub mutating_requires_hitl: bool = false,
    pub destructive_requires_hitl: bool = true,
    pub deny_destructive: bool = false,
    pub use_allowlist: bool = false,
    pub max_calls_per_min: u32 = DEFAULT_MAX_CALLS_PER_MIN,
}

pub struct AuthDecision {
    pub kind: AuthDecisionKind,
    pub risk_level: ToolRiskLevel = .ReadOnly,
    pub is_private: bool = false,
    pub server_name: []const u8 = "",
    pub remaining_quota: u32 = 0,
    pub reason: []const u8 = "",
}

pub struct ParsedToolCallRequest {
    pub id: []u8,
    pub id_is_string: bool = true,
    pub tool_name: []u8,
    pub arguments_json: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) {
            alloc.free(_.id);
        }
        if (_.tool_name.len > 0) {
            alloc.free(_.tool_name);
        }
        if (_.arguments_json.len > 0) {
            alloc.free(_.arguments_json);
        }
        _.id = &[];
        _.tool_name = &[];
        _.arguments_json = &[];
    }
}

pub struct SnapshotHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub zstd_level: i32,
    pub compressed_payload: []const u8,
}

pub struct TenantSnapshot {
    pub bytes: []u8,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio: f64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub bound_server_count: usize,
    pub private_tool_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            alloc.free(_.bytes);
        }
        _.bytes = &[];
    }
}

pub struct RestoreReport {
    pub bound_server_count: usize = 0,
    pub allowlist_count: usize = 0,
    pub denylist_count: usize = 0,
    pub disabled_tool_count: usize = 0,
    pub private_tool_count: usize = 0,
    pub max_calls_per_min: u32 = 0,
}

pub struct TenantStats {
    pub bound_server_count: usize = 0,
    pub visible_tool_count: usize = 0,
    pub private_tool_count: usize = 0,
    pub allowlist_count: usize = 0,
    pub denylist_count: usize = 0,
    pub calls_in_window: u32 = 0,
    pub max_calls_per_min: u32 = 0,
    pub total_allowed: u64 = 0,
    pub total_hitl: u64 = 0,
    pub total_denied: u64 = 0,
    pub total_rate_limited: u64 = 0,
}

pub struct HubStats {
    pub shared_server_count: usize = 0,
    pub shared_tool_count: usize = 0,
    pub shared_schema_bytes: usize = 0,
    pub tenant_count: usize = 0,
    pub total_private_tools: usize = 0,
}

pub struct ToolNameList {
    pub names: std.ArrayListUnmanaged([]u8),

    pub fn len(): usize {
        return _.names.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.names.items.len) {
            if (_.names.items[i].len > 0) {
                alloc.free(_.names.items[i]);
            }
            i += 1;
        }
        _.names.deinit(alloc);
        _.names = .empty;
    }
}

// ============================================================================
// 2. Internal Storage Structures
// ============================================================================

struct StoredTool {
    server_idx: usize,
    name: []u8,
    description: []u8,
    input_schema_json: []u8,
    risk_level: ToolRiskLevel,
    enabled: bool,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            alloc.free(_.name);
        }
        if (_.description.len > 0) {
            alloc.free(_.description);
        }
        if (_.input_schema_json.len > 0) {
            alloc.free(_.input_schema_json);
        }
        _.name = &[];
        _.description = &[];
        _.input_schema_json = &[];
    }
}

struct SharedServer {
    name: []u8,
    version: []u8,
    description: []u8,
    enabled: bool,
    tool_indices: std.ArrayListUnmanaged(usize),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            alloc.free(_.name);
        }
        if (_.version.len > 0) {
            alloc.free(_.version);
        }
        if (_.description.len > 0) {
            alloc.free(_.description);
        }
        _.tool_indices.deinit(alloc);
        _.name = &[];
        _.version = &[];
        _.description = &[];
        _.tool_indices = .empty;
    }
}

struct TenantConfig {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            alloc.free(_.tenant_id);
        }
        _.tenant_id = &[];

        _.bound_servers.deinit(alloc);
        _.bound_servers = .empty;

        freeStringSet(alloc, &_.allowlist);
        freeStringSet(alloc, &_.denylist);
        freeStringSet(alloc, &_.disabled_tools);

        let pit = _.private_tool_index.keyIterator();
        while (k_ptr := pit.next()) {
            alloc.free(k_ptr.*);
        }
        _.private_tool_index.deinit(alloc);
        _.private_tool_index = .empty;

        let i: usize = 0;
        while (i < _.private_tools.items.len) {
            _.private_tools.items[i].deinit(alloc);
            i += 1;
        }
        _.private_tools.deinit(alloc);
        _.private_tools = .empty;
    }

    fn hasBoundServer(server_idx: usize): bool {
        let i: usize = 0;
        while (i < _.bound_servers.items.len) {
            if (_.bound_servers.items[i] == server_idx) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

fn freeStringSet(alloc: std.mem.Allocator, set: *std.StringHashMapUnmanaged(void)) {
    let it = set.keyIterator();
    while (k_ptr := it.next()) {
        alloc.free(k_ptr.*);
    }
    set.deinit(alloc);
    set.* = .empty;
}

fn insertStringSet(
    alloc: std.mem.Allocator,
    set: *std.StringHashMapUnmanaged(void),
    val: []const u8,
): void! {
    if (val.len == 0) {
        return McpError.EmptyToolName;
    }
    if (set.contains(val)) {
        return;
    }
    const owned = dupSlice(alloc, val)?;
    errdefer alloc.free(owned);
    set.put(alloc, owned, {}) catch return McpError.OutOfMemory;
}

fn removeStringSet(
    alloc: std.mem.Allocator,
    set: *std.StringHashMapUnmanaged(void),
    val: []const u8,
): bool {
    const removed = set.fetchRemove(val);
    if (removed != null) {
        const kv = removed.?;
        if (kv.key.len > 0) {
            alloc.free(kv.key);
        }
        return true;
    }
    return false;
}

// ============================================================================
// 3. Low-Level Binary, Checksum & Validation Helpers
// ============================================================================

pub fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
}

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

fn validateZstdLevel(level: i32): void! {
    if (level < 1 || level > 22) {
        return McpError.InvalidZstdLevel;
    }
}

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    if (s.len == 0) {
        return &[];
    }
    const buf = alloc.alloc(u8, s.len) catch return McpError.OutOfMemory;
    @memcpy(buf, s);
    return buf;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isJsonWs(s[start])) {
        start += 1;
    }
    let end = s.len;
    while (end > start && isJsonWs(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn validateJsonObjectText(raw: []const u8): ([]const u8)! {
    const trimmed = trimAscii(raw);
    if (trimmed.len < 2 || trimmed[0] != '{' || trimmed[trimmed.len - 1] != '}') {
        return McpError.InvalidSchemaJson;
    }
    return trimmed;
}

fn writeU32LE(buf: []u8, offset: usize, v: u32) {
    buf[offset] = (v & 0xFF) as u8;
    buf[offset + 1] = ((v >> 8) & 0xFF) as u8;
    buf[offset + 2] = ((v >> 16) & 0xFF) as u8;
    buf[offset + 3] = ((v >> 24) & 0xFF) as u8;
}

fn writeI32LE(buf: []u8, offset: usize, v: i32) {
    const u: u32 = @bitCast(v);
    writeU32LE(buf, offset, u);
}

fn writeU64LE(buf: []u8, offset: usize, v: u64) {
    buf[offset] = (v & 0xFF) as u8;
    buf[offset + 1] = ((v >> 8) & 0xFF) as u8;
    buf[offset + 2] = ((v >> 16) & 0xFF) as u8;
    buf[offset + 3] = ((v >> 24) & 0xFF) as u8;
    buf[offset + 4] = ((v >> 32) & 0xFF) as u8;
    buf[offset + 5] = ((v >> 40) & 0xFF) as u8;
    buf[offset + 6] = ((v >> 48) & 0xFF) as u8;
    buf[offset + 7] = ((v >> 56) & 0xFF) as u8;
}

fn readU32LE(buf: []const u8, offset: usize): u32 {
    return (buf[offset] as u32) |
        ((buf[offset + 1] as u32) << 8) |
        ((buf[offset + 2] as u32) << 16) |
        ((buf[offset + 3] as u32) << 24);
}

fn readI32LE(buf: []const u8, offset: usize): i32 {
    const u = readU32LE(buf, offset);
    return @bitCast(u);
}

fn readU64LE(buf: []const u8, offset: usize): u64 {
    return (buf[offset] as u64) |
        ((buf[offset + 1] as u64) << 8) |
        ((buf[offset + 2] as u64) << 16) |
        ((buf[offset + 3] as u64) << 24) |
        ((buf[offset + 4] as u64) << 32) |
        ((buf[offset + 5] as u64) << 40) |
        ((buf[offset + 6] as u64) << 48) |
        ((buf[offset + 7] as u64) << 56);
}

fn appendU8(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u8): void! {
    out.append(alloc, v) catch return McpError.OutOfMemory;
}

fn appendU32LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): void! {
    let tmp: [4]u8 = undefined;
    writeU32LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return McpError.OutOfMemory;
}

fn appendU64LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): void! {
    let tmp: [8]u8 = undefined;
    writeU64LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return McpError.OutOfMemory;
}

fn appendI64LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): void! {
    const u: u64 = @bitCast(v);
    appendU64LE(alloc, out, u)?;
}

fn appendBytes(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    if (s.len > 0xFFFF_FFFF) {
        return McpError.InvalidSnapshot;
    }
    appendU32LE(alloc, out, s.len as u32)?;
    out.appendSlice(alloc, s) catch return McpError.OutOfMemory;
}

struct BinCursor {
    data: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) {
            return McpError.InvalidSnapshot;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) {
            return McpError.InvalidSnapshot;
        }
        const v = readU32LE(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) {
            return McpError.InvalidSnapshot;
        }
        const v = readU64LE(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        const u = _.readU64()?;
        return @bitCast(u);
    }

    fn readSlice(*_): ([]const u8)! {
        const n = (_.readU32()?) as usize;
        if (_.pos + n > _.data.len) {
            return McpError.InvalidSnapshot;
        }
        const slice = _.data[_.pos..(_.pos + n)];
        _.pos += n;
        return slice;
    }

    fn readBytesOwned(*_, alloc: std.mem.Allocator): ([]u8)! {
        const slice = _.readSlice()?;
        return dupSlice(alloc, slice);
    }
}

// ============================================================================
// 4. JSON-RPC 2.0 Encoding & Zero-FFI Parsing Utilities
// ============================================================================

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.append(alloc, '"') catch return McpError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice(alloc, "\\\"") catch return McpError.OutOfMemory,
            '\\' => out.appendSlice(alloc, "\\\\") catch return McpError.OutOfMemory,
            '\n' => out.appendSlice(alloc, "\\n") catch return McpError.OutOfMemory,
            '\r' => out.appendSlice(alloc, "\\r") catch return McpError.OutOfMemory,
            '\t' => out.appendSlice(alloc, "\\t") catch return McpError.OutOfMemory,
            else => {
                if (c < 0x20) {
                    const hex_chars: []const u8 = "0123456789abcdef";
                    let esc: [6]u8 = [
                        '\\',
                        'u',
                        '0',
                        '0',
                        hex_chars[(c >> 4) & 0x0F],
                        hex_chars[c & 0x0F],
                    ];
                    out.appendSlice(alloc, &esc) catch return McpError.OutOfMemory;
                } else {
                    out.append(alloc, c) catch return McpError.OutOfMemory;
                }
            },
        }
        i += 1;
    }
    out.append(alloc, '"') catch return McpError.OutOfMemory;
}

fn appendU64Decimal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: u64): void! {
    let tmp: [24]u8 = undefined;
    let v = val;
    let n: usize = 0;
    if (v == 0) {
        out.append(alloc, '0') catch return McpError.OutOfMemory;
        return;
    }
    while (v > 0) {
        tmp[n] = ('0' as u8) + ((v % 10) as u8);
        v /= 10;
        n += 1;
    }
    while (n > 0) {
        n -= 1;
        out.append(alloc, tmp[n]) catch return McpError.OutOfMemory;
    }
}

fn appendI32Decimal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: i32): void! {
    if (val < 0) {
        out.append(alloc, '-') catch return McpError.OutOfMemory;
        const mag: u64 = @intCast(-(val as i64));
        appendU64Decimal(alloc, out, mag)?;
    } else {
        appendU64Decimal(alloc, out, val as u64)?;
    }
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return 10 + (c - 'a');
    }
    if (c >= 'A' && c <= 'F') {
        return 10 + (c - 'A');
    }
    return null;
}

struct JsonScanner {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isJsonWs(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn expectChar(*_, expected: u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return McpError.InvalidJsonRpc;
        }
        _.pos += 1;
    }

    fn parseStringOwned(*_, alloc: std.mem.Allocator): ([]u8)! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return McpError.InvalidJsonRpc;
        }
        _.pos += 1;

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return McpError.InvalidJsonRpc;
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => out.append(alloc, '"') catch return McpError.OutOfMemory,
                    '\\' => out.append(alloc, '\\') catch return McpError.OutOfMemory,
                    '/' => out.append(alloc, '/') catch return McpError.OutOfMemory,
                    'b' => out.append(alloc, 0x08) catch return McpError.OutOfMemory,
                    'f' => out.append(alloc, 0x0C) catch return McpError.OutOfMemory,
                    'n' => out.append(alloc, '\n') catch return McpError.OutOfMemory,
                    'r' => out.append(alloc, '\r') catch return McpError.OutOfMemory,
                    't' => out.append(alloc, '\t') catch return McpError.OutOfMemory,
                    'u' => {
                        if (_.pos + 4 > _.src.len) {
                            return McpError.InvalidJsonRpc;
                        }
                        const h0 = hexVal(_.src[_.pos]);
                        const h1 = hexVal(_.src[_.pos + 1]);
                        const h2 = hexVal(_.src[_.pos + 2]);
                        const h3 = hexVal(_.src[_.pos + 3]);
                        if (h0 == null || h1 == null || h2 == null || h3 == null) {
                            return McpError.InvalidJsonRpc;
                        }
                        const code: u16 = ((h0.? as u16) << 12) |
                            ((h1.? as u16) << 8) |
                            ((h2.? as u16) << 4) |
                            (h3.? as u16);
                        _.pos += 4;
                        if (code <= 0x7F) {
                            out.append(alloc, code as u8) catch return McpError.OutOfMemory;
                        } else if (code <= 0x7FF) {
                            out.append(alloc, (0xC0 | (code >> 6)) as u8) catch return McpError.OutOfMemory;
                            out.append(alloc, (0x80 | (code & 0x3F)) as u8) catch return McpError.OutOfMemory;
                        } else {
                            out.append(alloc, (0xE0 | (code >> 12)) as u8) catch return McpError.OutOfMemory;
                            out.append(alloc, (0x80 | ((code >> 6) & 0x3F)) as u8) catch return McpError.OutOfMemory;
                            out.append(alloc, (0x80 | (code & 0x3F)) as u8) catch return McpError.OutOfMemory;
                        }
                    },
                    else => return McpError.InvalidJsonRpc,
                }
            } else {
                if (c < 0x20) {
                    return McpError.InvalidJsonRpc;
                }
                out.append(alloc, c) catch return McpError.OutOfMemory;
            }
        }
        return McpError.InvalidJsonRpc;
    }

    fn skipString(*_): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return McpError.InvalidJsonRpc;
        }
        _.pos += 1;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return;
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return McpError.InvalidJsonRpc;
                }
                _.pos += 1;
            }
        }
        return McpError.InvalidJsonRpc;
    }

    fn captureRawValue(*_): ([]const u8)! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return McpError.InvalidJsonRpc;
        }
        const start = _.pos;
        const c = _.src[_.pos];
        if (c == '"') {
            _.skipString()?;
            return _.src[start.._.pos];
        }
        if (c == '{' || c == '[') {
            let depth: usize = 0;
            while (_.pos < _.src.len) {
                const ch = _.src[_.pos];
                if (ch == '"') {
                    _.skipString()?;
                    continue;
                }
                if (ch == '{' || ch == '[') {
                    depth += 1;
                } else if (ch == '}' || ch == ']') {
                    if (depth == 0) {
                        return McpError.InvalidJsonRpc;
                    }
                    depth -= 1;
                    _.pos += 1;
                    if (depth == 0) {
                        return _.src[start.._.pos];
                    }
                    continue;
                }
                _.pos += 1;
            }
            return McpError.InvalidJsonRpc;
        }
        // Primitive: number, true, false, null
        while (_.pos < _.src.len) {
            const ch = _.src[_.pos];
            if (isJsonWs(ch) || ch == ',' || ch == '}' || ch == ']') {
                break;
            }
            _.pos += 1;
        }
        if (_.pos == start) {
            return McpError.InvalidJsonRpc;
        }
        return _.src[start.._.pos];
    }
}

pub fn encodeToolCallRequest(
    out_alloc: std.mem.Allocator,
    request_id: []const u8,
    tool_name: []const u8,
    arguments_json: []const u8,
): ([]u8)! {
    if (tool_name.len == 0) {
        return McpError.EmptyToolName;
    }
    const args_clean = if (trimAscii(arguments_json).len == 0) "{}" else validateJsonObjectText(arguments_json)?;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(out_alloc);

    out.appendSlice(out_alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendJsonEscaped(out_alloc, &out, request_id)?;
    out.appendSlice(out_alloc, ",\"method\":\"tools/call\",\"params\":{\"name\":") catch return McpError.OutOfMemory;
    appendJsonEscaped(out_alloc, &out, tool_name)?;
    out.appendSlice(out_alloc, ",\"arguments\":") catch return McpError.OutOfMemory;
    out.appendSlice(out_alloc, args_clean) catch return McpError.OutOfMemory;
    out.appendSlice(out_alloc, "}}") catch return McpError.OutOfMemory;

    return out.toOwnedSlice(out_alloc) catch return McpError.OutOfMemory;
}

pub fn encodeJsonRpcError(
    out_alloc: std.mem.Allocator,
    request_id: []const u8,
    code: i32,
    message: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(out_alloc);

    out.appendSlice(out_alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendJsonEscaped(out_alloc, &out, request_id)?;
    out.appendSlice(out_alloc, ",\"error\":{\"code\":") catch return McpError.OutOfMemory;
    appendI32Decimal(out_alloc, &out, code)?;
    out.appendSlice(out_alloc, ",\"message\":") catch return McpError.OutOfMemory;
    appendJsonEscaped(out_alloc, &out, message)?;
    out.appendSlice(out_alloc, "}}") catch return McpError.OutOfMemory;

    return out.toOwnedSlice(out_alloc) catch return McpError.OutOfMemory;
}

pub fn parseToolCallRequest(
    out_alloc: std.mem.Allocator,
    payload: []const u8,
): ParsedToolCallRequest! {
    let sc = JsonScanner { src: payload };
    sc.expectChar('{')?;

    let has_jsonrpc = false;
    let has_method = false;
    let has_id = false;
    let id_is_string = true;
    let id_owned: []u8 = &[];
    errdefer {
        if (id_owned.len > 0) {
            out_alloc.free(id_owned);
        }
    }

    let params_raw: []const u8 = "";

    sc.skipWs();
    if (sc.pos < sc.src.len && sc.src[sc.pos] != '}') {
        while (true) {
            const key = sc.parseStringOwned(out_alloc)?;
            defer out_alloc.free(key);
            sc.expectChar(':')?;
            sc.skipWs();

            if (std.mem.eql(u8, key, "jsonrpc")) {
                const ver = sc.parseStringOwned(out_alloc)?;
                defer out_alloc.free(ver);
                if (!std.mem.eql(u8, ver, "2.0")) {
                    return McpError.InvalidJsonRpc;
                }
                has_jsonrpc = true;
            } else if (std.mem.eql(u8, key, "method")) {
                const m = sc.parseStringOwned(out_alloc)?;
                defer out_alloc.free(m);
                if (!std.mem.eql(u8, m, "tools/call")) {
                    return McpError.UnsupportedMethod;
                }
                has_method = true;
            } else if (std.mem.eql(u8, key, "id")) {
                if (id_owned.len > 0) {
                    out_alloc.free(id_owned);
                    id_owned = &[];
                }
                if (sc.pos < sc.src.len && sc.src[sc.pos] == '"') {
                    id_owned = sc.parseStringOwned(out_alloc)?;
                    id_is_string = true;
                } else {
                    const raw_id = sc.captureRawValue()?;
                    id_owned = dupSlice(out_alloc, raw_id)?;
                    id_is_string = false;
                }
                has_id = true;
            } else if (std.mem.eql(u8, key, "params")) {
                params_raw = sc.captureRawValue()?;
            } else {
                * = sc.captureRawValue()?;
            }

            sc.skipWs();
            if (sc.pos < sc.src.len && sc.src[sc.pos] == ',') {
                sc.pos += 1;
                continue;
            }
            break;
        }
    }
    sc.expectChar('}')?;
    sc.skipWs();
    if (sc.pos != sc.src.len) {
        return McpError.InvalidJsonRpc;
    }

    if (!has_jsonrpc || !has_id) {
        return McpError.InvalidJsonRpc;
    }
    if (!has_method) {
        return McpError.MissingField;
    }
    if (params_raw.len == 0) {
        return McpError.MissingField;
    }

    // Parse params object
    let psc = JsonScanner { src: params_raw };
    psc.expectChar('{')?;

    let tool_name_owned: []u8 = &[];
    errdefer {
        if (tool_name_owned.len > 0) {
            out_alloc.free(tool_name_owned);
        }
    }
    let args_owned: []u8 = &[];
    errdefer {
        if (args_owned.len > 0) {
            out_alloc.free(args_owned);
        }
    }

    psc.skipWs();
    if (psc.pos < psc.src.len && psc.src[psc.pos] != '}') {
        while (true) {
            const pkey = psc.parseStringOwned(out_alloc)?;
            defer out_alloc.free(pkey);
            psc.expectChar(':')?;
            psc.skipWs();

            if (std.mem.eql(u8, pkey, "name")) {
                if (tool_name_owned.len > 0) {
                    out_alloc.free(tool_name_owned);
                    tool_name_owned = &[];
                }
                tool_name_owned = psc.parseStringOwned(out_alloc)?;
            } else if (std.mem.eql(u8, pkey, "arguments")) {
                const raw_args = psc.captureRawValue()?;
                const valid_args = validateJsonObjectText(raw_args) catch return McpError.InvalidJsonRpc;
                if (args_owned.len > 0) {
                    out_alloc.free(args_owned);
                    args_owned = &[];
                }
                args_owned = dupSlice(out_alloc, valid_args)?;
            } else {
                * = psc.captureRawValue()?;
            }

            psc.skipWs();
            if (psc.pos < psc.src.len && psc.src[psc.pos] == ',') {
                psc.pos += 1;
                continue;
            }
            break;
        }
    }
    psc.expectChar('}')?;

    if (tool_name_owned.len == 0) {
        return McpError.MissingField;
    }
    if (args_owned.len == 0) {
        args_owned = dupSlice(out_alloc, "{}")?;
    }

    return ParsedToolCallRequest {
        id: id_owned,
        id_is_string: id_is_string,
        tool_name: tool_name_owned,
        arguments_json: args_owned,
    };
}

// ============================================================================
// 5. Snapshot Frame Header Verification ("MCP1")
// ============================================================================

pub fn inspectSnapshotHeader(snapshot_bytes: []const u8): SnapshotHeader! {
    if (snapshot_bytes.len < MCP_HEADER_SIZE) {
        return McpError.InvalidSnapshot;
    }
    if (!std.mem.eql(u8, snapshot_bytes[0..4], MCP_MAGIC)) {
        return McpError.InvalidSnapshot;
    }
    const version = snapshot_bytes[4];
    if (version != MCP_VERSION) {
        return McpError.UnsupportedSnapshotVersion;
    }
    const flags = snapshot_bytes[5];
    if ((flags & MCP_FLAG_ZSTD) == 0) {
        return McpError.InvalidSnapshot;
    }
    const raw_size = readU32LE(snapshot_bytes, 8);
    const compressed_size = readU32LE(snapshot_bytes, 12);
    const raw_checksum = readU64LE(snapshot_bytes, 16);
    const frame_checksum = readU64LE(snapshot_bytes, 24);
    const zstd_level = readI32LE(snapshot_bytes, 32);

    if (MCP_HEADER_SIZE + (compressed_size as usize) != snapshot_bytes.len) {
        return McpError.InvalidSnapshot;
    }

    const payload = snapshot_bytes[MCP_HEADER_SIZE..snapshot_bytes.len];
    let computed_frame = fnv1a64Update(FNV_OFFSET_BASIS, snapshot_bytes[0..24]);
    computed_frame = fnv1a64Update(computed_frame, snapshot_bytes[32..MCP_HEADER_SIZE]);
    computed_frame = fnv1a64Update(computed_frame, payload);

    if (computed_frame != frame_checksum) {
        return McpError.ChecksumMismatch;
    }

    return SnapshotHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
        zstd_level: zstd_level,
        compressed_payload: payload,
    };
}

// ============================================================================
// 6. Multi-Tenant McpHub (RAII)
// ============================================================================

pub struct McpHub {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_snapshot_bytes: usize,
    shared_servers: std.ArrayListUnmanaged(SharedServer),
    shared_server_index: std.StringHashMapUnmanaged(usize),
    shared_tools: std.ArrayListUnmanaged(StoredTool),
    shared_tool_index: std.StringHashMapUnmanaged(usize),
    tenants: std.ArrayListUnmanaged(TenantConfig),
    tenant_index: std.StringHashMapUnmanaged(usize),

    pub static fn init(alloc: std.mem.Allocator): McpHub {
        return McpHub {
            alloc: alloc,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_snapshot_bytes: DEFAULT_MAX_SNAPSHOT_BYTES,
            shared_servers: .empty,
            shared_server_index: .empty,
            shared_tools: .empty,
            shared_tool_index: .empty,
            tenants: .empty,
            tenant_index: .empty,
        };
    }

    pub static fn initWithOptions(
        alloc: std.mem.Allocator,
        zstd_level: i32,
        max_snapshot_bytes: usize,
    ): McpHub! {
        validateZstdLevel(zstd_level)?;
        let hub = McpHub.init(alloc);
        hub.zstd_level = zstd_level;
        hub.max_snapshot_bytes = if (max_snapshot_bytes > 0) max_snapshot_bytes else DEFAULT_MAX_SNAPSHOT_BYTES;
        return hub;
    }

    ~init() {
        _.releaseAll();
    }

    pub fn deinit(*_) {
        _.releaseAll();
    }

    fn releaseAll(*_) {
        let sit = _.shared_server_index.keyIterator();
        while (k_ptr := sit.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.shared_server_index.deinit(_.alloc);
        _.shared_server_index = .empty;

        let tit = _.shared_tool_index.keyIterator();
        while (k_ptr := tit.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.shared_tool_index.deinit(_.alloc);
        _.shared_tool_index = .empty;

        let tnit = _.tenant_index.keyIterator();
        while (k_ptr := tnit.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.tenant_index.deinit(_.alloc);
        _.tenant_index = .empty;

        let i: usize = 0;
        while (i < _.shared_servers.items.len) {
            _.shared_servers.items[i].deinit(_.alloc);
            i += 1;
        }
        _.shared_servers.deinit(_.alloc);
        _.shared_servers = .empty;

        i = 0;
        while (i < _.shared_tools.items.len) {
            _.shared_tools.items[i].deinit(_.alloc);
            i += 1;
        }
        _.shared_tools.deinit(_.alloc);
        _.shared_tools = .empty;

        i = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
        _.tenants = .empty;
    }

    // ------------------------------------------------------------------------
    // 6.1 Shared Read-Only MCP Server & Tool Schema Pool
    // ------------------------------------------------------------------------

    pub fn registerSharedServer(*_, spec: McpServerSpec): usize! {
        if (spec.name.len == 0) {
            return McpError.EmptyServerName;
        }
        if (_.shared_server_index.contains(spec.name)) {
            return McpError.DuplicateServer;
        }

        const key_copy = dupSlice(_.alloc, spec.name)?;
        errdefer _.alloc.free(key_copy);
        const name_copy = dupSlice(_.alloc, spec.name)?;
        errdefer _.alloc.free(name_copy);
        const ver_copy = dupSlice(_.alloc, spec.version)?;
        errdefer _.alloc.free(ver_copy);
        const desc_copy = dupSlice(_.alloc, spec.description)?;
        errdefer _.alloc.free(desc_copy);

        const idx = _.shared_servers.items.len;
        const srv = SharedServer {
            name: name_copy,
            version: ver_copy,
            description: desc_copy,
            enabled: spec.enabled,
            tool_indices: .empty,
        };
        _.shared_servers.append(_.alloc, srv) catch return McpError.OutOfMemory;
        errdefer {
            * = _.shared_servers.pop();
        }

        _.shared_server_index.put(_.alloc, key_copy, idx) catch return McpError.OutOfMemory;
        return idx;
    }

    pub fn setSharedServerEnabled(*_, server_name: []const u8, enabled: bool): void! {
        const sidx = _.requireSharedServerIndex(server_name)?;
        _.shared_servers.items[sidx].enabled = enabled;
    }

    pub fn registerSharedTool(*_, server_name: []const u8, spec: McpToolSpec): usize! {
        const sidx = _.requireSharedServerIndex(server_name)?;
        if (spec.name.len == 0) {
            return McpError.EmptyToolName;
        }
        if (_.shared_tool_index.contains(spec.name)) {
            return McpError.DuplicateTool;
        }
        const valid_schema = validateJsonObjectText(spec.input_schema_json)?;

        const key_copy = dupSlice(_.alloc, spec.name)?;
        errdefer _.alloc.free(key_copy);
        const name_copy = dupSlice(_.alloc, spec.name)?;
        errdefer _.alloc.free(name_copy);
        const desc_copy = dupSlice(_.alloc, spec.description)?;
        errdefer _.alloc.free(desc_copy);
        const schema_copy = dupSlice(_.alloc, valid_schema)?;
        errdefer _.alloc.free(schema_copy);

        const tidx = _.shared_tools.items.len;
        const tool = StoredTool {
            server_idx: sidx,
            name: name_copy,
            description: desc_copy,
            input_schema_json: schema_copy,
            risk_level: spec.risk_level,
            enabled: spec.enabled,
        };
        _.shared_tools.append(_.alloc, tool) catch return McpError.OutOfMemory;
        errdefer {
            * = _.shared_tools.pop();
        }

        _.shared_servers.items[sidx].tool_indices.append(_.alloc, tidx) catch return McpError.OutOfMemory;
        errdefer {
            * = _.shared_servers.items[sidx].tool_indices.pop();
        }

        _.shared_tool_index.put(_.alloc, key_copy, tidx) catch return McpError.OutOfMemory;
        return tidx;
    }

    pub fn setSharedToolEnabled(*_, tool_name: []const u8, enabled: bool): void! {
        const idx_opt = _.shared_tool_index.get(tool_name);
        if (idx_opt == null) {
            return McpError.ToolNotFound;
        }
        _.shared_tools.items[idx_opt.?].enabled = enabled;
    }

    pub fn getSharedToolSchema(tool_name: []const u8): ([]const u8)! {
        const idx_opt = _.shared_tool_index.get(tool_name);
        if (idx_opt == null) {
            return McpError.ToolNotFound;
        }
        return _.shared_tools.items[idx_opt.?].input_schema_json;
    }

    fn requireSharedServerIndex(server_name: []const u8): usize! {
        if (server_name.len == 0) {
            return McpError.EmptyServerName;
        }
        const idx_opt = _.shared_server_index.get(server_name);
        if (idx_opt == null) {
            return McpError.ServerNotFound;
        }
        return idx_opt.?;
    }

    fn requireTenantIndex(tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) {
            return McpError.EmptyTenantId;
        }
        const idx_opt = _.tenant_index.get(tenant_id);
        if (idx_opt == null) {
            return McpError.TenantNotFound;
        }
        return idx_opt.?;
    }

    // ------------------------------------------------------------------------
    // 6.2 Tenant Registration, Zero-Copy Server Binding & Policy Control
    // ------------------------------------------------------------------------

    pub fn registerTenant(*_, tenant_id: []const u8, policy: TenantRiskPolicy): usize! {
        if (tenant_id.len == 0) {
            return McpError.EmptyTenantId;
        }
        if (_.tenant_index.contains(tenant_id)) {
            return McpError.DuplicateTenant;
        }

        const key_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(key_copy);
        const tid_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(tid_copy);

        const idx = _.tenants.items.len;
        const tenant = TenantConfig {
            tenant_id: tid_copy,
            policy: policy,
            bound_servers: .empty,
            allowlist: .empty,
            denylist: .empty,
            disabled_tools: .empty,
            private_tools: .empty,
            private_tool_index: .empty,
            window_start_ms: 0,
            calls_in_window: 0,
            total_allowed: 0,
            total_hitl: 0,
            total_denied: 0,
            total_rate_limited: 0,
        };
        _.tenants.append(_.alloc, tenant) catch return McpError.OutOfMemory;
        errdefer {
            * = _.tenants.pop();
        }

        _.tenant_index.put(_.alloc, key_copy, idx) catch return McpError.OutOfMemory;
        return idx;
    }

    pub fn setTenantPolicy(*_, tenant_id: []const u8, policy: TenantRiskPolicy): void! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        _.tenants.items[tidx].policy = policy;
    }

    pub fn getTenantPolicy(tenant_id: []const u8): TenantRiskPolicy! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        return _.tenants.items[tidx].policy;
    }

    pub fn bindSharedServer(*_, tenant_id: []const u8, server_name: []const u8): void! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const sidx = _.requireSharedServerIndex(server_name)?;
        let tenant = &_.tenants.items[tidx];
        if (tenant.hasBoundServer(sidx)) {
            return;
        }
        tenant.bound_servers.append(_.alloc, sidx) catch return McpError.OutOfMemory;
    }

    pub fn unbindSharedServer(*_, tenant_id: []const u8, server_name: []const u8): bool! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const sidx = _.requireSharedServerIndex(server_name)?;
        let tenant = &_.tenants.items[tidx];
        let i: usize = 0;
        while (i < tenant.bound_servers.items.len) {
            if (tenant.bound_servers.items[i] == sidx) {
                * = tenant.bound_servers.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn allowTool(*_, tenant_id: []const u8, tool_name: []const u8): void! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        insertStringSet(_.alloc, &_.tenants.items[tidx].allowlist, tool_name)?;
    }

    pub fn removeAllowTool(*_, tenant_id: []const u8, tool_name: []const u8): bool! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        return removeStringSet(_.alloc, &_.tenants.items[tidx].allowlist, tool_name);
    }

    pub fn denyTool(*_, tenant_id: []const u8, tool_name: []const u8): void! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        insertStringSet(_.alloc, &_.tenants.items[tidx].denylist, tool_name)?;
    }

    pub fn removeDenyTool(*_, tenant_id: []const u8, tool_name: []const u8): bool! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        return removeStringSet(_.alloc, &_.tenants.items[tidx].denylist, tool_name);
    }

    pub fn setTenantToolDisabled(*_, tenant_id: []const u8, tool_name: []const u8, disabled: bool): void! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        if (disabled) {
            insertStringSet(_.alloc, &_.tenants.items[tidx].disabled_tools, tool_name)?;
        } else {
            * = removeStringSet(_.alloc, &_.tenants.items[tidx].disabled_tools, tool_name);
        }
    }

    pub fn registerPrivateTool(*_, tenant_id: []const u8, spec: McpToolSpec): usize! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        if (spec.name.len == 0) {
            return McpError.EmptyToolName;
        }
        let tenant = &_.tenants.items[tidx];
        if (tenant.private_tool_index.contains(spec.name)) {
            return McpError.DuplicateTool;
        }
        const valid_schema = validateJsonObjectText(spec.input_schema_json)?;

        const key_copy = dupSlice(_.alloc, spec.name)?;
        errdefer _.alloc.free(key_copy);
        const name_copy = dupSlice(_.alloc, spec.name)?;
        errdefer _.alloc.free(name_copy);
        const desc_copy = dupSlice(_.alloc, spec.description)?;
        errdefer _.alloc.free(desc_copy);
        const schema_copy = dupSlice(_.alloc, valid_schema)?;
        errdefer _.alloc.free(schema_copy);

        const pidx = tenant.private_tools.items.len;
        const tool = StoredTool {
            server_idx: 0,
            name: name_copy,
            description: desc_copy,
            input_schema_json: schema_copy,
            risk_level: spec.risk_level,
            enabled: spec.enabled,
        };
        tenant.private_tools.append(_.alloc, tool) catch return McpError.OutOfMemory;
        errdefer {
            * = tenant.private_tools.pop();
        }

        tenant.private_tool_index.put(_.alloc, key_copy, pidx) catch return McpError.OutOfMemory;
        return pidx;
    }

    pub fn deleteTenant(*_, tenant_id: []const u8): bool {
        if (tenant_id.len == 0) {
            return false;
        }
        const idx_opt = _.tenant_index.get(tenant_id);
        if (idx_opt == null) {
            return false;
        }
        const rm_idx = idx_opt.?;

        let removed = _.tenants.orderedRemove(rm_idx);
        removed.deinit(_.alloc);

        // Rebuild tenant index cleanly after orderedRemove
        let it = _.tenant_index.keyIterator();
        while (k_ptr := it.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.tenant_index.clearRetainingCapacity();

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const k = dupSlice(_.alloc, _.tenants.items[i].tenant_id) catch return true;
            _.tenant_index.put(_.alloc, k, i) catch {
                _.alloc.free(k);
                return true;
            };
            i += 1;
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // 6.3 3-Tier Risk Gate, Rate Limiter & HITL Authorization
    // ------------------------------------------------------------------------

    fn isToolVisibleForTenant(tenant: *const TenantConfig, tool_name: []const u8, tool_enabled: bool): bool {
        if (!tenant.policy.enabled || !tool_enabled) {
            return false;
        }
        if (tenant.denylist.contains(tool_name) || tenant.disabled_tools.contains(tool_name)) {
            return false;
        }
        if (tenant.policy.use_allowlist && !tenant.allowlist.contains(tool_name)) {
            return false;
        }
        return true;
    }

    pub fn authorizeCall(
        *_,
        tenant_id: []const u8,
        tool_name: []const u8,
        now_ms: i64,
    ): AuthDecision! {
        if (tool_name.len == 0) {
            return McpError.EmptyToolName;
        }
        const tidx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];

        if (!tenant.policy.enabled) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: .ReadOnly,
                is_private: false,
                server_name: "",
                remaining_quota: 0,
                reason: "tenant_disabled",
            };
        }

        // Resolve tool: private tools take precedence over shared tools
        let found = false;
        let is_private = false;
        let tool_risk: ToolRiskLevel = .ReadOnly;
        let tool_enabled = false;
        let server_enabled = true;
        let server_name: []const u8 = "private";

        const priv_opt = tenant.private_tool_index.get(tool_name);
        if (priv_opt != null) {
            const pt = &tenant.private_tools.items[priv_opt.?];
            found = true;
            is_private = true;
            tool_risk = pt.risk_level;
            tool_enabled = pt.enabled;
            server_enabled = true;
            server_name = "private";
        } else {
            const shared_opt = _.shared_tool_index.get(tool_name);
            if (shared_opt != null) {
                const st = &_.shared_tools.items[shared_opt.?];
                if (tenant.hasBoundServer(st.server_idx)) {
                    const srv = &_.shared_servers.items[st.server_idx];
                    found = true;
                    is_private = false;
                    tool_risk = st.risk_level;
                    tool_enabled = st.enabled;
                    server_enabled = srv.enabled;
                    server_name = srv.name;
                }
            }
        }

        if (!found) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: .ReadOnly,
                is_private: false,
                server_name: "",
                remaining_quota: 0,
                reason: "tool_not_bound",
            };
        }

        if (!server_enabled || !tool_enabled) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: 0,
                reason: "tool_or_server_disabled",
            };
        }

        if (tenant.denylist.contains(tool_name)) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: 0,
                reason: "tool_in_denylist",
            };
        }

        if (tenant.disabled_tools.contains(tool_name)) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: 0,
                reason: "tool_disabled_for_tenant",
            };
        }

        if (tenant.policy.use_allowlist && !tenant.allowlist.contains(tool_name)) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: 0,
                reason: "tool_not_in_allowlist",
            };
        }

        // Risk-level hard deny checks before consuming rate quota
        if (tool_risk == .ReadOnly && !tenant.policy.allow_read_only) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: 0,
                reason: "readonly_disallowed",
            };
        }
        if (tool_risk == .Destructive && tenant.policy.deny_destructive) {
            tenant.total_denied += 1;
            return AuthDecision {
                kind: .DenyPolicy,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: 0,
                reason: "destructive_denied",
            };
        }

        // Per-minute rate limit window check
        let remaining: u32 = 0xFFFF_FFFF;
        if (tenant.policy.max_calls_per_min > 0) {
            if (tenant.window_start_ms == 0 || now_ms < tenant.window_start_ms || (now_ms - tenant.window_start_ms) >= RATE_WINDOW_MS) {
                tenant.window_start_ms = now_ms;
                tenant.calls_in_window = 0;
            }
            if (tenant.calls_in_window >= tenant.policy.max_calls_per_min) {
                tenant.total_rate_limited += 1;
                return AuthDecision {
                    kind: .RateLimited,
                    risk_level: tool_risk,
                    is_private: is_private,
                    server_name: server_name,
                    remaining_quota: 0,
                    reason: "rate_limit_exceeded",
                };
            }
            tenant.calls_in_window += 1;
            remaining = tenant.policy.max_calls_per_min - tenant.calls_in_window;
        }

        // HITL escalation vs Allow
        if (tool_risk == .Destructive && tenant.policy.destructive_requires_hitl) {
            tenant.total_hitl += 1;
            return AuthDecision {
                kind: .RequireHitl,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: remaining,
                reason: "destructive_requires_hitl",
            };
        }
        if (tool_risk == .Mutating && tenant.policy.mutating_requires_hitl) {
            tenant.total_hitl += 1;
            return AuthDecision {
                kind: .RequireHitl,
                risk_level: tool_risk,
                is_private: is_private,
                server_name: server_name,
                remaining_quota: remaining,
                reason: "mutating_requires_hitl",
            };
        }

        tenant.total_allowed += 1;
        return AuthDecision {
            kind: .Allow,
            risk_level: tool_risk,
            is_private: is_private,
            server_name: server_name,
            remaining_quota: remaining,
            reason: "allowed",
        };
    }

    // ------------------------------------------------------------------------
    // 6.4 MCP JSON-RPC 2.0 `tools/list` Response & Visibility Queries
    // ------------------------------------------------------------------------

    pub fn listVisibleTools(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): ToolNameList! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];

        let list = ToolNameList { names: .empty };
        errdefer list.deinit(out_alloc);

        // 1. Shared tools from bound servers (skip shadowed by private tool)
        let si: usize = 0;
        while (si < tenant.bound_servers.items.len) {
            const sidx = tenant.bound_servers.items[si];
            const srv = &_.shared_servers.items[sidx];
            if (srv.enabled) {
                let ti: usize = 0;
                while (ti < srv.tool_indices.items.len) {
                    const tool = &_.shared_tools.items[srv.tool_indices.items[ti]];
                    if (!tenant.private_tool_index.contains(tool.name) &&
                        _.isToolVisibleForTenant(tenant, tool.name, tool.enabled))
                    {
                        const name_copy = dupSlice(out_alloc, tool.name)?;
                        list.names.append(out_alloc, name_copy) catch {
                            out_alloc.free(name_copy);
                            return McpError.OutOfMemory;
                        };
                    }
                    ti += 1;
                }
            }
            si += 1;
        }

        // 2. Tenant private tools
        let pi: usize = 0;
        while (pi < tenant.private_tools.items.len) {
            const pt = &tenant.private_tools.items[pi];
            if (_.isToolVisibleForTenant(tenant, pt.name, pt.enabled)) {
                const name_copy = dupSlice(out_alloc, pt.name)?;
                list.names.append(out_alloc, name_copy) catch {
                    out_alloc.free(name_copy);
                    return McpError.OutOfMemory;
                };
            }
            pi += 1;
        }

        return list;
    }

    static fn appendToolJsonItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        tool: *const StoredTool,
        server_name: []const u8,
        is_private: bool,
    ): void! {
        out.appendSlice(alloc, "{\"name\":") catch return McpError.OutOfMemory;
        appendJsonEscaped(alloc, out, tool.name)?;
        out.appendSlice(alloc, ",\"description\":") catch return McpError.OutOfMemory;
        appendJsonEscaped(alloc, out, tool.description)?;
        out.appendSlice(alloc, ",\"inputSchema\":") catch return McpError.OutOfMemory;
        out.appendSlice(alloc, tool.input_schema_json) catch return McpError.OutOfMemory;
        out.appendSlice(alloc, ",\"annotations\":{\"riskLevel\":") catch return McpError.OutOfMemory;
        appendJsonEscaped(alloc, out, tool.risk_level.asLabel())?;
        out.appendSlice(alloc, ",\"readOnlyHint\":") catch return McpError.OutOfMemory;
        out.appendSlice(alloc, if (tool.risk_level == .ReadOnly) "true" else "false") catch return McpError.OutOfMemory;
        out.appendSlice(alloc, ",\"destructiveHint\":") catch return McpError.OutOfMemory;
        out.appendSlice(alloc, if (tool.risk_level == .Destructive) "true" else "false") catch return McpError.OutOfMemory;
        out.appendSlice(alloc, ",\"private\":") catch return McpError.OutOfMemory;
        out.appendSlice(alloc, if (is_private) "true" else "false") catch return McpError.OutOfMemory;
        out.appendSlice(alloc, ",\"server\":") catch return McpError.OutOfMemory;
        appendJsonEscaped(alloc, out, server_name)?;
        out.appendSlice(alloc, "}}") catch return McpError.OutOfMemory;
    }

    pub fn encodeToolsListResponse(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        request_id: []const u8,
    ): ([]u8)! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(out_alloc);

        out.appendSlice(out_alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
        appendJsonEscaped(out_alloc, &out, request_id)?;
        out.appendSlice(out_alloc, ",\"result\":{\"tools\":[") catch return McpError.OutOfMemory;

        let emitted: usize = 0;

        // 1. Bound shared servers' tools (zero-copy read from shared_tools)
        let si: usize = 0;
        while (si < tenant.bound_servers.items.len) {
            const sidx = tenant.bound_servers.items[si];
            const srv = &_.shared_servers.items[sidx];
            if (srv.enabled) {
                let ti: usize = 0;
                while (ti < srv.tool_indices.items.len) {
                    const tool = &_.shared_tools.items[srv.tool_indices.items[ti]];
                    if (!tenant.private_tool_index.contains(tool.name) &&
                        _.isToolVisibleForTenant(tenant, tool.name, tool.enabled))
                    {
                        if (emitted > 0) {
                            out.append(out_alloc, ',') catch return McpError.OutOfMemory;
                        }
                        McpHub.appendToolJsonItem(out_alloc, &out, tool, srv.name, false)?;
                        emitted += 1;
                    }
                    ti += 1;
                }
            }
            si += 1;
        }

        // 2. Tenant private tools
        let pi: usize = 0;
        while (pi < tenant.private_tools.items.len) {
            const pt = &tenant.private_tools.items[pi];
            if (_.isToolVisibleForTenant(tenant, pt.name, pt.enabled)) {
                if (emitted > 0) {
                    out.append(out_alloc, ',') catch return McpError.OutOfMemory;
                }
                McpHub.appendToolJsonItem(out_alloc, &out, pt, "private", true)?;
                emitted += 1;
            }
            pi += 1;
        }

        out.appendSlice(out_alloc, "]}}") catch return McpError.OutOfMemory;
        return out.toOwnedSlice(out_alloc) catch return McpError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 6.5 Observability & Stats
    // ------------------------------------------------------------------------

    pub fn tenantStats(tenant_id: []const u8): TenantStats! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];

        let visible: usize = 0;
        let si: usize = 0;
        while (si < tenant.bound_servers.items.len) {
            const sidx = tenant.bound_servers.items[si];
            const srv = &_.shared_servers.items[sidx];
            if (srv.enabled) {
                let ti: usize = 0;
                while (ti < srv.tool_indices.items.len) {
                    const tool = &_.shared_tools.items[srv.tool_indices.items[ti]];
                    if (!tenant.private_tool_index.contains(tool.name) &&
                        _.isToolVisibleForTenant(tenant, tool.name, tool.enabled))
                    {
                        visible += 1;
                    }
                    ti += 1;
                }
            }
            si += 1;
        }

        let pi: usize = 0;
        while (pi < tenant.private_tools.items.len) {
            const pt = &tenant.private_tools.items[pi];
            if (_.isToolVisibleForTenant(tenant, pt.name, pt.enabled)) {
                visible += 1;
            }
            pi += 1;
        }

        return TenantStats {
            bound_server_count: tenant.bound_servers.items.len,
            visible_tool_count: visible,
            private_tool_count: tenant.private_tools.items.len,
            allowlist_count: tenant.allowlist.count() as usize,
            denylist_count: tenant.denylist.count() as usize,
            calls_in_window: tenant.calls_in_window,
            max_calls_per_min: tenant.policy.max_calls_per_min,
            total_allowed: tenant.total_allowed,
            total_hitl: tenant.total_hitl,
            total_denied: tenant.total_denied,
            total_rate_limited: tenant.total_rate_limited,
        };
    }

    pub fn hubStats(): HubStats {
        let schema_bytes: usize = 0;
        let i: usize = 0;
        while (i < _.shared_tools.items.len) {
            const t = &_.shared_tools.items[i];
            schema_bytes += t.name.len + t.description.len + t.input_schema_json.len;
            i += 1;
        }

        let total_priv: usize = 0;
        i = 0;
        while (i < _.tenants.items.len) {
            total_priv += _.tenants.items[i].private_tools.items.len;
            i += 1;
        }

        return HubStats {
            shared_server_count: _.shared_servers.items.len,
            shared_tool_count: _.shared_tools.items.len,
            shared_schema_bytes: schema_bytes,
            tenant_count: _.tenants.items.len,
            total_private_tools: total_priv,
        };
    }

    // ------------------------------------------------------------------------
    // 6.6 RFC 8878 Zstd ("MCP1") Tenant Configuration Snapshot & Restore
    // ------------------------------------------------------------------------

    fn serializeTenantPayload(alloc: std.mem.Allocator, tenant: *const TenantConfig): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        appendBytes(alloc, &out, tenant.tenant_id)?;

        // Policy flags packed into 1 byte + max_calls_per_min
        let pflags: u8 = 0;
        if (tenant.policy.enabled) { pflags |= 1 << 0; }
        if (tenant.policy.allow_read_only) { pflags |= 1 << 1; }
        if (tenant.policy.mutating_requires_hitl) { pflags |= 1 << 2; }
        if (tenant.policy.destructive_requires_hitl) { pflags |= 1 << 3; }
        if (tenant.policy.deny_destructive) { pflags |= 1 << 4; }
        if (tenant.policy.use_allowlist) { pflags |= 1 << 5; }
        appendU8(alloc, &out, pflags)?;
        appendU32LE(alloc, &out, tenant.policy.max_calls_per_min)?;

        // Rate window & stats counters
        appendI64LE(alloc, &out, tenant.window_start_ms)?;
        appendU32LE(alloc, &out, tenant.calls_in_window)?;
        appendU64LE(alloc, &out, tenant.total_allowed)?;
        appendU64LE(alloc, &out, tenant.total_hitl)?;
        appendU64LE(alloc, &out, tenant.total_denied)?;
        appendU64LE(alloc, &out, tenant.total_rate_limited)?;

        // Bound shared server names (portable across instances)
        appendU32LE(alloc, &out, tenant.bound_servers.items.len as u32)?;
        let i: usize = 0;
        while (i < tenant.bound_servers.items.len) {
            const sidx = tenant.bound_servers.items[i];
            appendBytes(alloc, &out, _.shared_servers.items[sidx].name)?;
            i += 1;
        }

        // Allowlist
        appendU32LE(alloc, &out, tenant.allowlist.count())?;
        let ait = tenant.allowlist.keyIterator();
        while (k_ptr := ait.next()) {
            appendBytes(alloc, &out, k_ptr.*)?;
        }

        // Denylist
        appendU32LE(alloc, &out, tenant.denylist.count())?;
        let dit = tenant.denylist.keyIterator();
        while (k_ptr := dit.next()) {
            appendBytes(alloc, &out, k_ptr.*)?;
        }

        // Disabled tools
        appendU32LE(alloc, &out, tenant.disabled_tools.count())?;
        let dis_it = tenant.disabled_tools.keyIterator();
        while (k_ptr := dis_it.next()) {
            appendBytes(alloc, &out, k_ptr.*)?;
        }

        // Private tools
        appendU32LE(alloc, &out, tenant.private_tools.items.len as u32)?;
        i = 0;
        while (i < tenant.private_tools.items.len) {
            const pt = &tenant.private_tools.items[i];
            appendBytes(alloc, &out, pt.name)?;
            appendBytes(alloc, &out, pt.description)?;
            appendBytes(alloc, &out, pt.input_schema_json)?;
            appendU8(alloc, &out, @intFromEnum(pt.risk_level))?;
            appendU8(alloc, &out, if (pt.enabled) 1 else 0)?;
            i += 1;
        }

        return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
    }

    pub fn exportTenantSnapshot(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): TenantSnapshot! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];

        const raw = _.serializeTenantPayload(_.alloc, tenant)?;
        defer _.alloc.free(raw);

        if (raw.len > _.max_snapshot_bytes || raw.len > 0xFFFF_FFFF) {
            return McpError.InvalidSnapshot;
        }

        const raw_checksum = fnv1a64(raw);
        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return McpError.CompressionFailed;
        };
        defer _.alloc.free(compressed);

        if (compressed.len > 0xFFFF_FFFF) {
            return McpError.CompressionFailed;
        }

        const total_len = MCP_HEADER_SIZE + compressed.len;
        let frame = out_alloc.alloc(u8, total_len) catch return McpError.OutOfMemory;
        errdefer out_alloc.free(frame);

        @memcpy(frame[0..4], MCP_MAGIC);
        frame[4] = MCP_VERSION;
        frame[5] = MCP_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        writeU32LE(frame, 8, raw.len as u32);
        writeU32LE(frame, 12, compressed.len as u32);
        writeU64LE(frame, 16, raw_checksum);
        writeU64LE(frame, 24, 0);
        writeI32LE(frame, 32, _.zstd_level);
        @memcpy(frame[MCP_HEADER_SIZE..total_len], compressed);

        let fhash = fnv1a64Update(FNV_OFFSET_BASIS, frame[0..24]);
        fhash = fnv1a64Update(fhash, frame[32..MCP_HEADER_SIZE]);
        fhash = fnv1a64Update(fhash, compressed);
        writeU64LE(frame, 24, fhash);

        const ratio = if (frame.len > 0) (raw.len as f64) / (frame.len as f64) else 1.0;

        return TenantSnapshot {
            bytes: frame,
            raw_size: raw.len,
            compressed_size: compressed.len,
            compression_ratio: ratio,
            raw_checksum: raw_checksum,
            frame_checksum: fhash,
            bound_server_count: tenant.bound_servers.items.len,
            private_tool_count: tenant.private_tools.items.len,
        };
    }

    pub fn importTenantSnapshot(
        *_,
        expected_tenant_id: []const u8,
        snapshot_bytes: []const u8,
        overwrite_existing: bool,
    ): RestoreReport! {
        if (expected_tenant_id.len == 0) {
            return McpError.EmptyTenantId;
        }

        const hdr = inspectSnapshotHeader(snapshot_bytes)?;
        const plain = zstdDecompress(_.alloc, hdr.compressed_payload, _.max_snapshot_bytes) catch {
            return McpError.DecompressionFailed;
        };
        defer _.alloc.free(plain);

        if (plain.len != (hdr.raw_size as usize)) {
            return McpError.InvalidSnapshot;
        }
        if (fnv1a64(plain) != hdr.raw_checksum) {
            return McpError.ChecksumMismatch;
        }

        let cur = BinCursor { data: plain };
        const tid_slice = cur.readSlice()?;
        if (tid_slice.len == 0) {
            return McpError.InvalidSnapshot;
        }
        if (!std.mem.eql(u8, tid_slice, expected_tenant_id)) {
            return McpError.TenantMismatch;
        }

        const pflags = cur.readU8()?;
        const max_calls = cur.readU32()?;
        const policy = TenantRiskPolicy {
            enabled: (pflags & (1 << 0)) != 0,
            allow_read_only: (pflags & (1 << 1)) != 0,
            mutating_requires_hitl: (pflags & (1 << 2)) != 0,
            destructive_requires_hitl: (pflags & (1 << 3)) != 0,
            deny_destructive: (pflags & (1 << 4)) != 0,
            use_allowlist: (pflags & (1 << 5)) != 0,
            max_calls_per_min: max_calls,
        };

        const window_start_ms = cur.readI64()?;
        const calls_in_window = cur.readU32()?;
        const total_allowed = cur.readU64()?;
        const total_hitl = cur.readU64()?;
        const total_denied = cur.readU64()?;
        const total_rate_limited = cur.readU64()?;

        const tid_owned = dupSlice(_.alloc, tid_slice)?;
        let tenant = TenantConfig {
            tenant_id: tid_owned,
            policy: policy,
            bound_servers: .empty,
            allowlist: .empty,
            denylist: .empty,
            disabled_tools: .empty,
            private_tools: .empty,
            private_tool_index: .empty,
            window_start_ms: window_start_ms,
            calls_in_window: calls_in_window,
            total_allowed: total_allowed,
            total_hitl: total_hitl,
            total_denied: total_denied,
            total_rate_limited: total_rate_limited,
        };
        errdefer tenant.deinit(_.alloc);

        // Bound servers -> map server names onto destination hub's shared server indices
        const bound_count = (cur.readU32()?) as usize;
        let i: usize = 0;
        while (i < bound_count) {
            const sname = cur.readSlice()?;
            const sidx = _.requireSharedServerIndex(sname)?;
            if (!tenant.hasBoundServer(sidx)) {
                tenant.bound_servers.append(_.alloc, sidx) catch return McpError.OutOfMemory;
            }
            i += 1;
        }

        // Allowlist
        const allow_count = (cur.readU32()?) as usize;
        i = 0;
        while (i < allow_count) {
            const item = cur.readSlice()?;
            insertStringSet(_.alloc, &tenant.allowlist, item)?;
            i += 1;
        }

        // Denylist
        const deny_count = (cur.readU32()?) as usize;
        i = 0;
        while (i < deny_count) {
            const item = cur.readSlice()?;
            insertStringSet(_.alloc, &tenant.denylist, item)?;
            i += 1;
        }

        // Disabled tools
        const dis_count = (cur.readU32()?) as usize;
        i = 0;
        while (i < dis_count) {
            const item = cur.readSlice()?;
            insertStringSet(_.alloc, &tenant.disabled_tools, item)?;
            i += 1;
        }

        // Private tools
        const priv_count = (cur.readU32()?) as usize;
        i = 0;
        while (i < priv_count) {
            const pname = cur.readBytesOwned(_.alloc)?;
            errdefer _.alloc.free(pname);
            const pdesc = cur.readBytesOwned(_.alloc)?;
            errdefer _.alloc.free(pdesc);
            const pschema = cur.readBytesOwned(_.alloc)?;
            errdefer _.alloc.free(pschema);
            const risk_raw = cur.readU8()?;
            const enabled_raw = cur.readU8()?;

            if (pname.len == 0) {
                return McpError.InvalidSnapshot;
            }
            * = validateJsonObjectText(pschema) catch return McpError.InvalidSnapshot;
            const risk = ToolRiskLevel.fromU8(risk_raw)?;
            const key_copy = dupSlice(_.alloc, pname)?;
            errdefer _.alloc.free(key_copy);

            const pidx = tenant.private_tools.items.len;
            const ptool = StoredTool {
                server_idx: 0,
                name: pname,
                description: pdesc,
                input_schema_json: pschema,
                risk_level: risk,
                enabled: enabled_raw != 0,
            };
            tenant.private_tools.append(_.alloc, ptool) catch return McpError.OutOfMemory;
            errdefer {
                * = tenant.private_tools.pop();
            }
            tenant.private_tool_index.put(_.alloc, key_copy, pidx) catch return McpError.OutOfMemory;
            i += 1;
        }

        if (cur.pos != plain.len) {
            return McpError.InvalidSnapshot;
        }

        const report = RestoreReport {
            bound_server_count: tenant.bound_servers.items.len,
            allowlist_count: tenant.allowlist.count() as usize,
            denylist_count: tenant.denylist.count() as usize,
            disabled_tool_count: tenant.disabled_tools.count() as usize,
            private_tool_count: tenant.private_tools.items.len,
            max_calls_per_min: tenant.policy.max_calls_per_min,
        };

        const existing_opt = _.tenant_index.get(tenant.tenant_id);
        if (existing_opt != null) {
            if (!overwrite_existing) {
                return McpError.DuplicateTenant;
            }
            const idx = existing_opt.?;
            _.tenants.items[idx].deinit(_.alloc);
            _.tenants.items[idx] = tenant;
            return report;
        }

        const tkey = dupSlice(_.alloc, tenant.tenant_id)?;
        errdefer _.alloc.free(tkey);

        const idx = _.tenants.items.len;
        _.tenants.append(_.alloc, tenant) catch return McpError.OutOfMemory;
        errdefer {
            * = _.tenants.pop();
        }
        _.tenant_index.put(_.alloc, tkey, idx) catch return McpError.OutOfMemory;
        return report;
    }
}
