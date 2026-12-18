// @cap/agent-audit-trail — Pure-CP, zero-FFI enterprise multi-tenant tamper-evident
// SHA-256 hash-chain audit trail for AI agents with automatic secret redaction,
// multi-dimensional filtering, NDJSON export, and RFC 8878 Zstd ("AUD1")
// self-verifying compliance cold archiving for Capdux.
//
// Architecture:
//   1. Multi-Tenant Independent SHA-256 Hash Chains (`AuditTrailHub` / `AuditEvent`):
//      - Uses Zig 0.17 native `std.crypto.hash.sha2.Sha256` (zero external C/FFI).
//      - Maintains strictly isolated, append-only hash chains keyed by `tenant_id`.
//      - Each `AuditEvent` cryptographically commits to `tenant_id`, monotonic `seq`,
//        `ts_ms`, `category` (`ToolExec`, `CodePatch`, `VaultAccess`, `EgressRelay`,
//        `HitlDecision`, `BudgetEvent`, `AuthEvent`), `actor_id`, `action`, `summary`,
//        `redacted_count`, and `prev_hash`, producing `entry_hash: [32]u8`.
//      - `verifyTenantChain(tenant_id)` recomputes every SHA-256 link from genesis;
//        any single-byte mutation, sequence gap, or broken link immediately returns
//        `AuditError.TamperDetected`, while `inspectTenantChain` exposes the full
//        `VerifyReport` (exact `failed_index`, `failed_seq`, `reason`).
//   2. Automatic Secret Redaction Pipeline (`redactSecrets`):
//      - Enabled by default on `AuditTrailHub` (`auto_redact = true`) before hashing
//        and storing events, preventing secondary credential leakage of tenant LLM keys.
//      - Accurately detects and replaces `sk-...`, `sk-ant-...`, `Bearer ...`, `ghp_...`,
//        `github_pat_...`, `AKIA...`, `AIza...`, `xoxb-...`, and common `api_key=` /
//        `access_token=` / `secret_key=` / `x-api-key:` fragments with `[REDACTED]`
//        while tracking `redacted_count`.
//   3. Multi-Dimensional Querying, NDJSON Export & Zstd ("AUD1") Cold Archive:
//      - Filters by `category`, `actor_id`, `action_prefix`, `[from_ts_ms, to_ts_ms]`,
//        and `limit`; exports RFC-compliant NDJSON with full JSON string escaping.
//      - `exportArchive` / `importArchive` serialize a tenant's chain into a deterministic
//        binary payload, compress with `cap:pack` RFC 8878 Zstd into a 36-byte `"AUD1"`
//        self-verifying frame (raw + frame FNV-1a checksums), and automatically re-verify
//        the entire SHA-256 chain on cross-instance restore.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const AUD_MAGIC: []const u8 = "AUD1";
pub const AUD_VERSION: u8 = 1;
pub const AUD_HEADER_SIZE: usize = 36;
pub const AUD_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;
pub const REDACTED_MARKER: []const u8 = "[REDACTED]";
pub const GENESIS_HASH: [32]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];

const HASH_DOMAIN_SEP: []const u8 = "AUD1-ENTRY\x00";
const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err AuditError {
    OutOfMemory,
    EmptyTenantId,
    EmptyActorId,
    EmptyAction,
    TenantNotFound,
    DuplicateTenant,
    EventIndexOutOfBounds,
    TamperDetected,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Enums & Value Types
// ============================================================================

pub enum AuditCategory: u8 {
    ToolExec = 0,
    CodePatch = 1,
    VaultAccess = 2,
    EgressRelay = 3,
    HitlDecision = 4,
    BudgetEvent = 5,
    AuthEvent = 6,

    pub static fn fromU8(v: u8): AuditCategory! {
        return switch (v) {
            0 => .ToolExec,
            1 => .CodePatch,
            2 => .VaultAccess,
            3 => .EgressRelay,
            4 => .HitlDecision,
            5 => .BudgetEvent,
            6 => .AuthEvent,
            else => AuditError.InvalidArchive,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .ToolExec => "tool_exec",
            .CodePatch => "code_patch",
            .VaultAccess => "vault_access",
            .EgressRelay => "egress_relay",
            .HitlDecision => "hitl_decision",
            .BudgetEvent => "budget_event",
            .AuthEvent => "auth_event",
        };
    }
}

pub enum VerifyFailureReason: u8 {
    None = 0,
    SequenceGap = 1,
    PrevHashMismatch = 2,
    EntryHashMismatch = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .None => "none",
            .SequenceGap => "sequence_gap",
            .PrevHashMismatch => "prev_hash_mismatch",
            .EntryHashMismatch => "entry_hash_mismatch",
        };
    }
}

pub struct AuditEventInput {
    pub ts_ms: i64,
    pub category: AuditCategory,
    pub actor_id: []const u8,
    pub action: []const u8,
    pub summary: []const u8,
}

pub struct AuditEvent {
    pub seq: u64,
    pub ts_ms: i64,
    pub category: AuditCategory,
    pub actor_id: []u8,
    pub action: []u8,
    pub summary: []u8,
    pub redacted_count: u32 = 0,
    pub prev_hash: [32]u8,
    pub entry_hash: [32]u8,

    pub fn clone(alloc: std.mem.Allocator): AuditEvent! {
        const actor_copy = dupSlice(alloc, _.actor_id)?;
        errdefer alloc.free(actor_copy);
        const action_copy = dupSlice(alloc, _.action)?;
        errdefer alloc.free(action_copy);
        const summary_copy = dupSlice(alloc, _.summary)?;
        errdefer alloc.free(summary_copy);

        return AuditEvent {
            seq: _.seq,
            ts_ms: _.ts_ms,
            category: _.category,
            actor_id: actor_copy,
            action: action_copy,
            summary: summary_copy,
            redacted_count: _.redacted_count,
            prev_hash: _.prev_hash,
            entry_hash: _.entry_hash,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.actor_id.len > 0) {
            alloc.free(_.actor_id);
        }
        if (_.action.len > 0) {
            alloc.free(_.action);
        }
        if (_.summary.len > 0) {
            alloc.free(_.summary);
        }
        _.actor_id = &[];
        _.action = &[];
        _.summary = &[];
    }
}

pub struct VerifyReport {
    pub ok: bool = false,
    pub total_events: usize = 0,
    pub verified_events: usize = 0,
    pub failed_index: usize? = null,
    pub failed_seq: u64? = null,
    pub reason: VerifyFailureReason = .None,
    pub head_hash: [32]u8 = GENESIS_HASH,
}

pub struct TenantAuditStats {
    pub total_events: usize = 0,
    pub total_redacted: u64 = 0,
    pub first_ts_ms: i64 = 0,
    pub last_ts_ms: i64 = 0,
    pub head_hash: [32]u8 = GENESIS_HASH,
}

pub struct AuditQuery {
    pub category: AuditCategory? = null,
    pub actor_id: ([]const u8)? = null,
    pub action_prefix: ([]const u8)? = null,
    pub from_ts_ms: i64? = null,
    pub to_ts_ms: i64? = null,
    pub limit: usize = 0,
}

pub struct AuditQueryResult {
    pub events: std.ArrayListUnmanaged(AuditEvent),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.events.items.len) {
            _.events.items[i].deinit(alloc);
            i += 1;
        }
        _.events.deinit(alloc);
        _.events = .empty;
    }
}

pub struct RedactionResult {
    pub text: []u8,
    pub redacted_count: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) {
            alloc.free(_.text);
        }
        _.text = &[];
        _.redacted_count = 0;
    }
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub zstd_level: i32,
    pub compressed_payload: []const u8,
}

pub struct AuditArchive {
    pub bytes: []u8,
    pub event_count: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio: f64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub head_hash: [32]u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            alloc.free(_.bytes);
        }
        _.bytes = &[];
    }
}

struct TenantChain {
    tenant_id: []u8,
    events: std.ArrayListUnmanaged(AuditEvent),
    next_seq: u64,
    head_hash: [32]u8,
    total_redacted: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            alloc.free(_.tenant_id);
        }
        _.tenant_id = &[];

        let i: usize = 0;
        while (i < _.events.items.len) {
            _.events.items[i].deinit(alloc);
            i += 1;
        }
        _.events.deinit(alloc);
        _.events = .empty;
    }
}

// ============================================================================
// 2. Cryptographic Hashing, Hex & Binary Encoding Utilities
// ============================================================================

pub fn hashEql(a: [32]u8, b: [32]u8): bool {
    return std.mem.eql(u8, &a, &b);
}

pub fn hashToHex(hash: [32]u8): [64]u8 {
    const hex_chars: []const u8 = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const b = hash[i];
        out[i * 2] = hex_chars[(b >> 4) & 0x0F];
        out[i * 2 + 1] = hex_chars[b & 0x0F];
        i += 1;
    }
    return out;
}

fn feedU32LE(hasher: *std.crypto.hash.sha2.Sha256, v: u32) {
    let buf: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    hasher.update(&buf);
}

fn feedU64LE(hasher: *std.crypto.hash.sha2.Sha256, v: u64) {
    let buf: [8]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
    hasher.update(&buf);
}

fn feedLenPrefixed(hasher: *std.crypto.hash.sha2.Sha256, s: []const u8) {
    feedU32LE(hasher, s.len as u32);
    hasher.update(s);
}

pub fn computeEventHash(
    tenant_id: []const u8,
    seq: u64,
    ts_ms: i64,
    category: AuditCategory,
    actor_id: []const u8,
    action: []const u8,
    summary: []const u8,
    redacted_count: u32,
    prev_hash: [32]u8,
): [32]u8 {
    let hasher = std.crypto.hash.sha2.Sha256.init(.{});
    hasher.update(HASH_DOMAIN_SEP);
    feedLenPrefixed(&hasher, tenant_id);
    feedU64LE(&hasher, seq);
    feedU64LE(&hasher, @bitCast(ts_ms) as u64);
    let cat_buf: [1]u8 = [@intFromEnum(category)];
    hasher.update(&cat_buf);
    feedLenPrefixed(&hasher, actor_id);
    feedLenPrefixed(&hasher, action);
    feedLenPrefixed(&hasher, summary);
    feedU32LE(&hasher, redacted_count);
    hasher.update(&prev_hash);

    let digest: [32]u8 = undefined;
    hasher.final(&digest);
    return digest;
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

fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
}

fn validateZstdLevel(level: i32): void! {
    if (level < 1 || level > 22) {
        return AuditError.InvalidZstdLevel;
    }
}

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    if (s.len == 0) {
        return &[];
    }
    const buf = alloc.alloc(u8, s.len) catch return AuditError.OutOfMemory;
    @memcpy(buf, s);
    return buf;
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
    out.append(alloc, v) catch return AuditError.OutOfMemory;
}

fn appendU32LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): void! {
    let tmp: [4]u8 = undefined;
    writeU32LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return AuditError.OutOfMemory;
}

fn appendU64LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): void! {
    let tmp: [8]u8 = undefined;
    writeU64LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return AuditError.OutOfMemory;
}

fn appendI64LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): void! {
    const u: u64 = @bitCast(v);
    appendU64LE(alloc, out, u)?;
}

fn appendBytes(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    if (s.len > 0xFFFF_FFFF) {
        return AuditError.InvalidArchive;
    }
    appendU32LE(alloc, out, s.len as u32)?;
    out.appendSlice(alloc, s) catch return AuditError.OutOfMemory;
}

// ============================================================================
// 3. Automatic Secret Redaction Pipeline (`redactSecrets`)
// ============================================================================

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiUpperOrDigit(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isWordChar(c: u8): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c) || c == '_';
}

fn isTokenChar(c: u8): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c) || c == '_' || c == '-' || c == '.' || c == '+' || c == '/' || c == '=';
}

fn isBearerTokenChar(c: u8): bool {
    return isTokenChar(c) || c == '~' || c == ':';
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn startsWithCaseInsensitive(s: []const u8, pos: usize, needle: []const u8): bool {
    if (pos + needle.len > s.len) {
        return false;
    }
    let i: usize = 0;
    while (i < needle.len) {
        if (toLowerAscii(s[pos + i]) != toLowerAscii(needle[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn startsWithExact(s: []const u8, pos: usize, needle: []const u8): bool {
    if (pos + needle.len > s.len) {
        return false;
    }
    return std.mem.eql(u8, s[pos..(pos + needle.len)], needle);
}

fn isBoundaryBefore(s: []const u8, pos: usize): bool {
    if (pos == 0) {
        return true;
    }
    const prev = s[pos - 1];
    return !isWordChar(prev);
}

fn scanTokenEnd(s: []const u8, start: usize): usize {
    let end = start;
    while (end < s.len && isTokenChar(s[end])) {
        end += 1;
    }
    // Trim trailing sentence punctuation like '.' if it isn't inside a JWT
    while (end > start && s[end - 1] == '.') {
        end -= 1;
    }
    return end;
}

fn matchBearerSecret(s: []const u8, pos: usize): usize {
    if (!isBoundaryBefore(s, pos)) {
        return 0;
    }
    if (!startsWithCaseInsensitive(s, pos, "bearer")) {
        return 0;
    }
    let cur = pos + 6;
    if (cur >= s.len || (s[cur] != ' ' && s[cur] != '\t')) {
        return 0;
    }
    while (cur < s.len && (s[cur] == ' ' || s[cur] == '\t')) {
        cur += 1;
    }
    // Skip already redacted marker
    if (startsWithExact(s, cur, REDACTED_MARKER)) {
        return 0;
    }
    let end = cur;
    while (end < s.len && isBearerTokenChar(s[end])) {
        end += 1;
    }
    while (end > cur && (s[end - 1] == '.' || s[end - 1] == ':')) {
        end -= 1;
    }
    if (end - cur < 8) {
        return 0;
    }
    return end - pos;
}

fn matchPrefixedSecret(s: []const u8, pos: usize): usize {
    if (!isBoundaryBefore(s, pos)) {
        return 0;
    }

    // 1. OpenAI / Anthropic / Stripe style: sk-ant-..., sk-proj-..., sk-live-..., sk-...
    if (startsWithExact(s, pos, "sk-")) {
        const end = scanTokenEnd(s, pos + 3);
        if (end - (pos + 3) >= 12) {
            return end - pos;
        }
    }

    // 2. GitHub personal / OAuth / fine-grained tokens: ghp_, gho_, ghu_, ghs_, ghr_, github_pat_
    if (startsWithExact(s, pos, "ghp_") ||
        startsWithExact(s, pos, "gho_") ||
        startsWithExact(s, pos, "ghu_") ||
        startsWithExact(s, pos, "ghs_") ||
        startsWithExact(s, pos, "ghr_"))
    {
        const end = scanTokenEnd(s, pos + 4);
        if (end - (pos + 4) >= 12) {
            return end - pos;
        }
    }
    if (startsWithExact(s, pos, "github_pat_")) {
        const end = scanTokenEnd(s, pos + 11);
        if (end - (pos + 11) >= 12) {
            return end - pos;
        }
    }

    // 3. AWS Access Key IDs: AKIA / ASIA / AIDA + 16 uppercase alphanumeric chars
    if (startsWithExact(s, pos, "AKIA") ||
        startsWithExact(s, pos, "ASIA") ||
        startsWithExact(s, pos, "AIDA"))
    {
        let end = pos + 4;
        while (end < s.len && isAsciiUpperOrDigit(s[end])) {
            end += 1;
        }
        if (end - (pos + 4) >= 16) {
            return end - pos;
        }
    }

    // 4. Google / Gemini API keys: AIza...
    if (startsWithExact(s, pos, "AIza")) {
        const end = scanTokenEnd(s, pos + 4);
        if (end - (pos + 4) >= 20) {
            return end - pos;
        }
    }

    // 5. Slack tokens: xoxb-, xoxp-, xoxa-, xoxr-
    if (startsWithExact(s, pos, "xoxb-") ||
        startsWithExact(s, pos, "xoxp-") ||
        startsWithExact(s, pos, "xoxa-") ||
        startsWithExact(s, pos, "xoxr-"))
    {
        const end = scanTokenEnd(s, pos + 5);
        if (end - (pos + 5) >= 12) {
            return end - pos;
        }
    }

    return 0;
}

struct KvSecretMatch {
    prefix_len: usize,
    total_len: usize,
}

fn matchKeyValueSecret(s: []const u8, pos: usize): KvSecretMatch? {
    if (!isBoundaryBefore(s, pos)) {
        return null;
    }

    const keys: [10][]const u8 = [
        "x-api-key",
        "api_key",
        "api-key",
        "apikey",
        "access_token",
        "auth_token",
        "secret_key",
        "client_secret",
        "refresh_token",
        "password",
    ];

    let matched_key_len: usize = 0;
    let k: usize = 0;
    while (k < keys.len) {
        if (startsWithCaseInsensitive(s, pos, keys[k])) {
            matched_key_len = keys[k].len;
            break;
        }
        k += 1;
    }
    if (matched_key_len == 0) {
        return null;
    }

    let cur = pos + matched_key_len;
    // Allow optional closing quote on JSON key name like `"api_key": "..."`
    if (cur < s.len && (s[cur] == '"' || s[cur] == '\'')) {
        cur += 1;
    }
    while (cur < s.len && (s[cur] == ' ' || s[cur] == '\t')) {
        cur += 1;
    }
    if (cur >= s.len || (s[cur] != '=' && s[cur] != ':')) {
        return null;
    }
    cur += 1;
    while (cur < s.len && (s[cur] == ' ' || s[cur] == '\t')) {
        cur += 1;
    }

    let quote: u8 = 0;
    if (cur < s.len && (s[cur] == '"' || s[cur] == '\'')) {
        quote = s[cur];
        cur += 1;
    }

    const val_start = cur;
    if (startsWithExact(s, val_start, REDACTED_MARKER)) {
        return null;
    }

    let val_end = val_start;
    if (quote != 0) {
        while (val_end < s.len && s[val_end] != quote && s[val_end] != '\n' && s[val_end] != '\r') {
            val_end += 1;
        }
    } else {
        while (val_end < s.len &&
            s[val_end] != ' ' &&
            s[val_end] != '\t' &&
            s[val_end] != '\n' &&
            s[val_end] != '\r' &&
            s[val_end] != ',' &&
            s[val_end] != ';' &&
            s[val_end] != '&' &&
            s[val_end] != ')' &&
            s[val_end] != ']' &&
            s[val_end] != '}')
        {
            val_end += 1;
        }
    }

    if (val_end - val_start < 6) {
        return null;
    }

    return KvSecretMatch {
        prefix_len: val_start - pos,
        total_len: val_end - pos,
    };
}

pub fn redactSecrets(alloc: std.mem.Allocator, input: []const u8): RedactionResult! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let count: u32 = 0;
    let i: usize = 0;
    while (i < input.len) {
        const bearer_len = matchBearerSecret(input, i);
        if (bearer_len > 0) {
            out.appendSlice(alloc, REDACTED_MARKER) catch return AuditError.OutOfMemory;
            count += 1;
            i += bearer_len;
            continue;
        }

        const pref_len = matchPrefixedSecret(input, i);
        if (pref_len > 0) {
            out.appendSlice(alloc, REDACTED_MARKER) catch return AuditError.OutOfMemory;
            count += 1;
            i += pref_len;
            continue;
        }

        const kv_opt = matchKeyValueSecret(input, i);
        if (kv_opt != null) {
            const kv = kv_opt.?;
            out.appendSlice(alloc, input[i..(i + kv.prefix_len)]) catch return AuditError.OutOfMemory;
            out.appendSlice(alloc, REDACTED_MARKER) catch return AuditError.OutOfMemory;
            count += 1;
            i += kv.total_len;
            continue;
        }

        out.append(alloc, input[i]) catch return AuditError.OutOfMemory;
        i += 1;
    }

    const owned = out.toOwnedSlice(alloc) catch return AuditError.OutOfMemory;
    return RedactionResult {
        text: owned,
        redacted_count: count,
    };
}

// ============================================================================
// 4. NDJSON Formatting & Archive Binary Codec ("AUD1")
// ============================================================================

fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.append(alloc, '"') catch return AuditError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice(alloc, "\\\"") catch return AuditError.OutOfMemory,
            '\\' => out.appendSlice(alloc, "\\\\") catch return AuditError.OutOfMemory,
            '\n' => out.appendSlice(alloc, "\\n") catch return AuditError.OutOfMemory,
            '\r' => out.appendSlice(alloc, "\\r") catch return AuditError.OutOfMemory,
            '\t' => out.appendSlice(alloc, "\\t") catch return AuditError.OutOfMemory,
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
                    out.appendSlice(alloc, &esc) catch return AuditError.OutOfMemory;
                } else {
                    out.append(alloc, c) catch return AuditError.OutOfMemory;
                }
            },
        }
        i += 1;
    }
    out.append(alloc, '"') catch return AuditError.OutOfMemory;
}

fn appendU64Decimal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: u64): void! {
    let tmp: [24]u8 = undefined;
    let v = val;
    let n: usize = 0;
    if (v == 0) {
        out.append(alloc, '0') catch return AuditError.OutOfMemory;
        return;
    }
    while (v > 0) {
        tmp[n] = ('0' as u8) + ((v % 10) as u8);
        v /= 10;
        n += 1;
    }
    while (n > 0) {
        n -= 1;
        out.append(alloc, tmp[n]) catch return AuditError.OutOfMemory;
    }
}

fn appendI64Decimal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: i64): void! {
    if (val < 0) {
        out.append(alloc, '-') catch return AuditError.OutOfMemory;
        const mag: u64 = @intCast(-(val + 1));
        appendU64Decimal(alloc, out, mag + 1)?;
    } else {
        appendU64Decimal(alloc, out, val as u64)?;
    }
}

fn appendEventNdjsonLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    tenant_id: []const u8,
    ev: *const AuditEvent,
): void! {
    out.appendSlice(alloc, "{\"tenant_id\":") catch return AuditError.OutOfMemory;
    appendJsonEscaped(alloc, out, tenant_id)?;
    out.appendSlice(alloc, ",\"seq\":") catch return AuditError.OutOfMemory;
    appendU64Decimal(alloc, out, ev.seq)?;
    out.appendSlice(alloc, ",\"ts_ms\":") catch return AuditError.OutOfMemory;
    appendI64Decimal(alloc, out, ev.ts_ms)?;
    out.appendSlice(alloc, ",\"category\":") catch return AuditError.OutOfMemory;
    appendJsonEscaped(alloc, out, ev.category.asLabel())?;
    out.appendSlice(alloc, ",\"actor_id\":") catch return AuditError.OutOfMemory;
    appendJsonEscaped(alloc, out, ev.actor_id)?;
    out.appendSlice(alloc, ",\"action\":") catch return AuditError.OutOfMemory;
    appendJsonEscaped(alloc, out, ev.action)?;
    out.appendSlice(alloc, ",\"summary\":") catch return AuditError.OutOfMemory;
    appendJsonEscaped(alloc, out, ev.summary)?;
    out.appendSlice(alloc, ",\"redacted_count\":") catch return AuditError.OutOfMemory;
    appendU64Decimal(alloc, out, ev.redacted_count as u64)?;

    const prev_hex = hashToHex(ev.prev_hash);
    const entry_hex = hashToHex(ev.entry_hash);
    out.appendSlice(alloc, ",\"prev_hash\":\"") catch return AuditError.OutOfMemory;
    out.appendSlice(alloc, &prev_hex) catch return AuditError.OutOfMemory;
    out.appendSlice(alloc, "\",\"entry_hash\":\"") catch return AuditError.OutOfMemory;
    out.appendSlice(alloc, &entry_hex) catch return AuditError.OutOfMemory;
    out.appendSlice(alloc, "\"}\n") catch return AuditError.OutOfMemory;
}

struct BinCursor {
    data: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) {
            return AuditError.InvalidArchive;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) {
            return AuditError.InvalidArchive;
        }
        const v = readU32LE(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) {
            return AuditError.InvalidArchive;
        }
        const v = readU64LE(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        const u = _.readU64()?;
        return @bitCast(u);
    }

    fn readHash(*_): ([32]u8)! {
        if (_.pos + 32 > _.data.len) {
            return AuditError.InvalidArchive;
        }
        let h: [32]u8 = undefined;
        @memcpy(&h, _.data[_.pos..(_.pos + 32)]);
        _.pos += 32;
        return h;
    }

    fn readBytesOwned(*_, alloc: std.mem.Allocator): ([]u8)! {
        const n = (_.readU32()?) as usize;
        if (_.pos + n > _.data.len) {
            return AuditError.InvalidArchive;
        }
        const out = dupSlice(alloc, _.data[_.pos..(_.pos + n)])?;
        _.pos += n;
        return out;
    }
}

fn serializeChainPayload(alloc: std.mem.Allocator, chain: *const TenantChain): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    appendBytes(alloc, &out, chain.tenant_id)?;
    appendU64LE(alloc, &out, chain.next_seq)?;
    appendU64LE(alloc, &out, chain.total_redacted)?;
    out.appendSlice(alloc, &chain.head_hash) catch return AuditError.OutOfMemory;
    appendU32LE(alloc, &out, chain.events.items.len as u32)?;

    let i: usize = 0;
    while (i < chain.events.items.len) {
        const ev = &chain.events.items[i];
        appendU64LE(alloc, &out, ev.seq)?;
        appendI64LE(alloc, &out, ev.ts_ms)?;
        appendU8(alloc, &out, @intFromEnum(ev.category))?;
        appendU32LE(alloc, &out, ev.redacted_count)?;
        out.appendSlice(alloc, &ev.prev_hash) catch return AuditError.OutOfMemory;
        out.appendSlice(alloc, &ev.entry_hash) catch return AuditError.OutOfMemory;
        appendBytes(alloc, &out, ev.actor_id)?;
        appendBytes(alloc, &out, ev.action)?;
        appendBytes(alloc, &out, ev.summary)?;
        i += 1;
    }

    return out.toOwnedSlice(alloc) catch return AuditError.OutOfMemory;
}

fn deserializeChainPayload(alloc: std.mem.Allocator, plain: []const u8): TenantChain! {
    let cur = BinCursor { data: plain };

    const tenant_id = cur.readBytesOwned(alloc)?;
    errdefer alloc.free(tenant_id);
    if (tenant_id.len == 0) {
        return AuditError.InvalidArchive;
    }

    const next_seq = cur.readU64()?;
    const total_redacted = cur.readU64()?;
    const head_hash = cur.readHash()?;
    const event_count = (cur.readU32()?) as usize;

    let chain = TenantChain {
        tenant_id: tenant_id,
        events: .empty,
        next_seq: next_seq,
        head_hash: head_hash,
        total_redacted: total_redacted,
    };
    errdefer {
        // tenant_id is freed by the outer errdefer above if we haven't returned,
        // so clear it before deiniting events to prevent double free.
        chain.tenant_id = &[];
        chain.deinit(alloc);
    }

    let i: usize = 0;
    while (i < event_count) {
        const seq = cur.readU64()?;
        const ts_ms = cur.readI64()?;
        const cat_raw = cur.readU8()?;
        const category = AuditCategory.fromU8(cat_raw)?;
        const redacted_count = cur.readU32()?;
        const prev_hash = cur.readHash()?;
        const entry_hash = cur.readHash()?;
        const actor_id = cur.readBytesOwned(alloc)?;
        errdefer alloc.free(actor_id);
        const action = cur.readBytesOwned(alloc)?;
        errdefer alloc.free(action);
        const summary = cur.readBytesOwned(alloc)?;
        errdefer alloc.free(summary);

        const ev = AuditEvent {
            seq: seq,
            ts_ms: ts_ms,
            category: category,
            actor_id: actor_id,
            action: action,
            summary: summary,
            redacted_count: redacted_count,
            prev_hash: prev_hash,
            entry_hash: entry_hash,
        };
        chain.events.append(alloc, ev) catch return AuditError.OutOfMemory;
        i += 1;
    }

    if (cur.pos != plain.len) {
        return AuditError.InvalidArchive;
    }

    return chain;
}

pub fn inspectArchiveHeader(archive_bytes: []const u8): ArchiveHeader! {
    if (archive_bytes.len < AUD_HEADER_SIZE) {
        return AuditError.InvalidArchive;
    }
    if (!std.mem.eql(u8, archive_bytes[0..4], AUD_MAGIC)) {
        return AuditError.InvalidArchive;
    }
    const version = archive_bytes[4];
    if (version != AUD_VERSION) {
        return AuditError.UnsupportedArchiveVersion;
    }
    const flags = archive_bytes[5];
    if ((flags & AUD_FLAG_ZSTD) == 0) {
        return AuditError.InvalidArchive;
    }
    const raw_size = readU32LE(archive_bytes, 8);
    const compressed_size = readU32LE(archive_bytes, 12);
    const raw_checksum = readU64LE(archive_bytes, 16);
    const frame_checksum = readU64LE(archive_bytes, 24);
    const zstd_level = readI32LE(archive_bytes, 32);

    if (AUD_HEADER_SIZE + (compressed_size as usize) != archive_bytes.len) {
        return AuditError.InvalidArchive;
    }

    const payload = archive_bytes[AUD_HEADER_SIZE..archive_bytes.len];
    let computed_frame = fnv1a64Update(FNV_OFFSET_BASIS, archive_bytes[0..24]);
    computed_frame = fnv1a64Update(computed_frame, archive_bytes[32..AUD_HEADER_SIZE]);
    computed_frame = fnv1a64Update(computed_frame, payload);

    if (computed_frame != frame_checksum) {
        return AuditError.ChecksumMismatch;
    }

    return ArchiveHeader {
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
// 5. Chain Verification Helper
// ============================================================================

fn verifyChainIntegrity(chain: *const TenantChain): VerifyReport {
    let expected_prev: [32]u8 = GENESIS_HASH;
    let expected_seq: u64 = 1;
    let verified: usize = 0;

    let i: usize = 0;
    while (i < chain.events.items.len) {
        const ev = &chain.events.items[i];

        if (ev.seq != expected_seq) {
            return VerifyReport {
                ok: false,
                total_events: chain.events.items.len,
                verified_events: verified,
                failed_index: i,
                failed_seq: ev.seq,
                reason: .SequenceGap,
                head_hash: expected_prev,
            };
        }

        if (!hashEql(ev.prev_hash, expected_prev)) {
            return VerifyReport {
                ok: false,
                total_events: chain.events.items.len,
                verified_events: verified,
                failed_index: i,
                failed_seq: ev.seq,
                reason: .PrevHashMismatch,
                head_hash: expected_prev,
            };
        }

        const recomputed = computeEventHash(
            chain.tenant_id,
            ev.seq,
            ev.ts_ms,
            ev.category,
            ev.actor_id,
            ev.action,
            ev.summary,
            ev.redacted_count,
            ev.prev_hash,
        );

        if (!hashEql(ev.entry_hash, recomputed)) {
            return VerifyReport {
                ok: false,
                total_events: chain.events.items.len,
                verified_events: verified,
                failed_index: i,
                failed_seq: ev.seq,
                reason: .EntryHashMismatch,
                head_hash: expected_prev,
            };
        }

        expected_prev = ev.entry_hash;
        expected_seq += 1;
        verified += 1;
        i += 1;
    }

    return VerifyReport {
        ok: true,
        total_events: chain.events.items.len,
        verified_events: verified,
        failed_index: null,
        failed_seq: null,
        reason: .None,
        head_hash: expected_prev,
    };
}

fn eventMatchesQuery(ev: *const AuditEvent, q: AuditQuery): bool {
    if (q.category != null) {
        if (ev.category != q.category.?) {
            return false;
        }
    }
    if (q.actor_id != null) {
        if (!std.mem.eql(u8, ev.actor_id, q.actor_id.?)) {
            return false;
        }
    }
    if (q.action_prefix != null) {
        const pref = q.action_prefix.?;
        if (ev.action.len < pref.len || !std.mem.eql(u8, ev.action[0..pref.len], pref)) {
            return false;
        }
    }
    if (q.from_ts_ms != null) {
        if (ev.ts_ms < q.from_ts_ms.?) {
            return false;
        }
    }
    if (q.to_ts_ms != null) {
        if (ev.ts_ms > q.to_ts_ms.?) {
            return false;
        }
    }
    return true;
}

// ============================================================================
// 6. Multi-Tenant AuditTrailHub (RAII)
// ============================================================================

pub struct AuditTrailHub {
    alloc: std.mem.Allocator,
    auto_redact: bool,
    zstd_level: i32,
    max_archive_bytes: usize,
    chains: std.ArrayListUnmanaged(TenantChain),
    tenant_index: std.StringHashMapUnmanaged(usize),

    pub static fn init(alloc: std.mem.Allocator): AuditTrailHub {
        return AuditTrailHub {
            alloc: alloc,
            auto_redact: true,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            chains: .empty,
            tenant_index: .empty,
        };
    }

    pub static fn initWithOptions(
        alloc: std.mem.Allocator,
        auto_redact: bool,
        zstd_level: i32,
        max_archive_bytes: usize,
    ): AuditTrailHub! {
        validateZstdLevel(zstd_level)?;
        let hub = AuditTrailHub.init(alloc);
        hub.auto_redact = auto_redact;
        hub.zstd_level = zstd_level;
        hub.max_archive_bytes = if (max_archive_bytes > 0) max_archive_bytes else DEFAULT_MAX_ARCHIVE_BYTES;
        return hub;
    }

    ~init() {
        _.releaseAll();
    }

    pub fn deinit(*_) {
        _.releaseAll();
    }

    fn releaseAll(*_) {
        let it = _.tenant_index.keyIterator();
        while (key_ptr := it.next()) {
            _.alloc.free(key_ptr.*);
        }
        _.tenant_index.deinit(_.alloc);
        _.tenant_index = .empty;

        let i: usize = 0;
        while (i < _.chains.items.len) {
            _.chains.items[i].deinit(_.alloc);
            i += 1;
        }
        _.chains.deinit(_.alloc);
        _.chains = .empty;
    }

    pub fn setAutoRedact(*_, enabled: bool) {
        _.auto_redact = enabled;
    }

    pub fn isAutoRedact(): bool {
        return _.auto_redact;
    }

    fn requireTenantIndex(tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) {
            return AuditError.EmptyTenantId;
        }
        const idx_opt = _.tenant_index.get(tenant_id);
        if (idx_opt == null) {
            return AuditError.TenantNotFound;
        }
        return idx_opt.?;
    }

    fn getOrCreateTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) {
            return AuditError.EmptyTenantId;
        }
        const existing = _.tenant_index.get(tenant_id);
        if (existing != null) {
            return existing.?;
        }

        const key_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(key_copy);
        const chain_tid = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(chain_tid);

        const idx = _.chains.items.len;
        const chain = TenantChain {
            tenant_id: chain_tid,
            events: .empty,
            next_seq: 1,
            head_hash: GENESIS_HASH,
            total_redacted: 0,
        };
        _.chains.append(_.alloc, chain) catch return AuditError.OutOfMemory;
        errdefer {
            * = _.chains.pop();
        }

        _.tenant_index.put(_.alloc, key_copy, idx) catch return AuditError.OutOfMemory;
        return idx;
    }

    // ------------------------------------------------------------------------
    // 6.1 Event Ingestion with Automatic Redaction & SHA-256 Hash Chaining
    // ------------------------------------------------------------------------

    pub fn recordEvent(*_, tenant_id: []const u8, input: AuditEventInput): u64! {
        if (tenant_id.len == 0) {
            return AuditError.EmptyTenantId;
        }
        if (input.actor_id.len == 0) {
            return AuditError.EmptyActorId;
        }
        if (input.action.len == 0) {
            return AuditError.EmptyAction;
        }

        const idx = _.getOrCreateTenantIndex(tenant_id)?;
        let chain = &_.chains.items[idx];

        const actor_owned = dupSlice(_.alloc, input.actor_id)?;
        errdefer _.alloc.free(actor_owned);

        let action_owned: []u8 = &[];
        let summary_owned: []u8 = &[];
        let redacted_count: u32 = 0;

        if (_.auto_redact) {
            let act_res = redactSecrets(_.alloc, input.action)?;
            action_owned = act_res.text;
            redacted_count += act_res.redacted_count;
        } else {
            action_owned = dupSlice(_.alloc, input.action)?;
        }
        errdefer _.alloc.free(action_owned);

        if (_.auto_redact) {
            let sum_res = redactSecrets(_.alloc, input.summary)?;
            summary_owned = sum_res.text;
            redacted_count += sum_res.redacted_count;
        } else {
            summary_owned = dupSlice(_.alloc, input.summary)?;
        }
        errdefer _.alloc.free(summary_owned);

        const seq = chain.next_seq;
        const prev_hash = chain.head_hash;
        const entry_hash = computeEventHash(
            chain.tenant_id,
            seq,
            input.ts_ms,
            input.category,
            actor_owned,
            action_owned,
            summary_owned,
            redacted_count,
            prev_hash,
        );

        const ev = AuditEvent {
            seq: seq,
            ts_ms: input.ts_ms,
            category: input.category,
            actor_id: actor_owned,
            action: action_owned,
            summary: summary_owned,
            redacted_count: redacted_count,
            prev_hash: prev_hash,
            entry_hash: entry_hash,
        };

        chain.events.append(_.alloc, ev) catch return AuditError.OutOfMemory;
        chain.next_seq = seq + 1;
        chain.head_hash = entry_hash;
        chain.total_redacted += redacted_count as u64;
        return seq;
    }

    // ------------------------------------------------------------------------
    // 6.2 Chain Verification & Inspection
    // ------------------------------------------------------------------------

    pub fn inspectTenantChain(tenant_id: []const u8): VerifyReport! {
        const idx = _.requireTenantIndex(tenant_id)?;
        const chain = &_.chains.items[idx];
        return verifyChainIntegrity(chain);
    }

    pub fn verifyTenantChain(tenant_id: []const u8): VerifyReport! {
        const report = _.inspectTenantChain(tenant_id)?;
        if (!report.ok) {
            return AuditError.TamperDetected;
        }
        return report;
    }

    pub fn getEvent(tenant_id: []const u8, index: usize): (*const AuditEvent)! {
        const idx = _.requireTenantIndex(tenant_id)?;
        const chain = &_.chains.items[idx];
        if (index >= chain.events.items.len) {
            return AuditError.EventIndexOutOfBounds;
        }
        return &chain.events.items[index];
    }

    pub fn getEventMut(*_, tenant_id: []const u8, index: usize): (*AuditEvent)! {
        const idx = _.requireTenantIndex(tenant_id)?;
        let chain = &_.chains.items[idx];
        if (index >= chain.events.items.len) {
            return AuditError.EventIndexOutOfBounds;
        }
        return &chain.events.items[index];
    }

    pub fn tenantEventCount(tenant_id: []const u8): usize {
        const idx_opt = _.tenant_index.get(tenant_id);
        if (idx_opt == null) {
            return 0;
        }
        return _.chains.items[idx_opt.?].events.items.len;
    }

    pub fn tenantHeadHash(tenant_id: []const u8): ([32]u8)! {
        const idx = _.requireTenantIndex(tenant_id)?;
        return _.chains.items[idx].head_hash;
    }

    pub fn tenantStats(tenant_id: []const u8): TenantAuditStats! {
        const idx = _.requireTenantIndex(tenant_id)?;
        const chain = &_.chains.items[idx];
        const count = chain.events.items.len;
        let first_ts: i64 = 0;
        let last_ts: i64 = 0;
        if (count > 0) {
            first_ts = chain.events.items[0].ts_ms;
            last_ts = chain.events.items[count - 1].ts_ms;
        }
        return TenantAuditStats {
            total_events: count,
            total_redacted: chain.total_redacted,
            first_ts_ms: first_ts,
            last_ts_ms: last_ts,
            head_hash: chain.head_hash,
        };
    }

    pub fn totalTenants(): usize {
        return _.chains.items.len;
    }

    pub fn totalEvents(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.chains.items.len) {
            total += _.chains.items[i].events.items.len;
            i += 1;
        }
        return total;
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

        let removed_chain = _.chains.orderedRemove(rm_idx);
        removed_chain.deinit(_.alloc);

        // Rebuild index cleanly to reflect shifted indices
        let it = _.tenant_index.keyIterator();
        while (key_ptr := it.next()) {
            _.alloc.free(key_ptr.*);
        }
        _.tenant_index.clearRetainingCapacity();

        let i: usize = 0;
        while (i < _.chains.items.len) {
            const k = dupSlice(_.alloc, _.chains.items[i].tenant_id) catch return true;
            _.tenant_index.put(_.alloc, k, i) catch {
                _.alloc.free(k);
                return true;
            };
            i += 1;
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // 6.3 Multi-Dimensional Querying & NDJSON Export
    // ------------------------------------------------------------------------

    pub fn queryEvents(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        query: AuditQuery,
    ): AuditQueryResult! {
        const idx = _.requireTenantIndex(tenant_id)?;
        const chain = &_.chains.items[idx];

        let result = AuditQueryResult { events: .empty };
        errdefer result.deinit(out_alloc);

        let i: usize = 0;
        while (i < chain.events.items.len) {
            const ev = &chain.events.items[i];
            if (eventMatchesQuery(ev, query)) {
                const cloned = ev.clone(out_alloc)?;
                result.events.append(out_alloc, cloned) catch {
                    let mut_c = cloned;
                    mut_c.deinit(out_alloc);
                    return AuditError.OutOfMemory;
                };
                if (query.limit > 0 && result.events.items.len >= query.limit) {
                    break;
                }
            }
            i += 1;
        }

        return result;
    }

    pub fn exportNdjson(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        query: AuditQuery,
    ): ([]u8)! {
        const idx = _.requireTenantIndex(tenant_id)?;
        const chain = &_.chains.items[idx];

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(out_alloc);

        let emitted: usize = 0;
        let i: usize = 0;
        while (i < chain.events.items.len) {
            const ev = &chain.events.items[i];
            if (eventMatchesQuery(ev, query)) {
                appendEventNdjsonLine(out_alloc, &out, chain.tenant_id, ev)?;
                emitted += 1;
                if (query.limit > 0 && emitted >= query.limit) {
                    break;
                }
            }
            i += 1;
        }

        return out.toOwnedSlice(out_alloc) catch return AuditError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 6.4 RFC 8878 Zstd ("AUD1") Compliance Cold Archive Export / Import
    // ------------------------------------------------------------------------

    pub fn exportArchive(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): AuditArchive! {
        // Never export a tampered chain
        const report = _.verifyTenantChain(tenant_id)?;
        const idx = _.requireTenantIndex(tenant_id)?;
        const chain = &_.chains.items[idx];

        const raw = serializeChainPayload(_.alloc, chain)?;
        defer _.alloc.free(raw);

        if (raw.len > _.max_archive_bytes || raw.len > 0xFFFF_FFFF) {
            return AuditError.InvalidArchive;
        }

        const raw_checksum = fnv1a64(raw);
        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return AuditError.CompressionFailed;
        };
        defer _.alloc.free(compressed);

        if (compressed.len > 0xFFFF_FFFF) {
            return AuditError.CompressionFailed;
        }

        const total_len = AUD_HEADER_SIZE + compressed.len;
        let frame = out_alloc.alloc(u8, total_len) catch return AuditError.OutOfMemory;
        errdefer out_alloc.free(frame);

        @memcpy(frame[0..4], AUD_MAGIC);
        frame[4] = AUD_VERSION;
        frame[5] = AUD_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        writeU32LE(frame, 8, raw.len as u32);
        writeU32LE(frame, 12, compressed.len as u32);
        writeU64LE(frame, 16, raw_checksum);
        writeU64LE(frame, 24, 0);
        writeI32LE(frame, 32, _.zstd_level);
        @memcpy(frame[AUD_HEADER_SIZE..total_len], compressed);

        let fhash = fnv1a64Update(FNV_OFFSET_BASIS, frame[0..24]);
        fhash = fnv1a64Update(fhash, frame[32..AUD_HEADER_SIZE]);
        fhash = fnv1a64Update(fhash, compressed);
        writeU64LE(frame, 24, fhash);

        const ratio = if (frame.len > 0) (raw.len as f64) / (frame.len as f64) else 1.0;

        return AuditArchive {
            bytes: frame,
            event_count: chain.events.items.len,
            raw_size: raw.len,
            compressed_size: compressed.len,
            compression_ratio: ratio,
            raw_checksum: raw_checksum,
            frame_checksum: fhash,
            head_hash: report.head_hash,
        };
    }

    pub fn importArchive(
        *_,
        expected_tenant_id: []const u8,
        archive_bytes: []const u8,
        overwrite_existing: bool,
    ): VerifyReport! {
        if (expected_tenant_id.len == 0) {
            return AuditError.EmptyTenantId;
        }

        const hdr = inspectArchiveHeader(archive_bytes)?;
        const plain = zstdDecompress(_.alloc, hdr.compressed_payload, _.max_archive_bytes) catch {
            return AuditError.DecompressionFailed;
        };
        defer _.alloc.free(plain);

        if (plain.len != (hdr.raw_size as usize)) {
            return AuditError.InvalidArchive;
        }
        if (fnv1a64(plain) != hdr.raw_checksum) {
            return AuditError.ChecksumMismatch;
        }

        let chain = deserializeChainPayload(_.alloc, plain)?;
        errdefer chain.deinit(_.alloc);

        if (!std.mem.eql(u8, chain.tenant_id, expected_tenant_id)) {
            return AuditError.TenantMismatch;
        }

        // Automatically verify full SHA-256 hash chain before admitting into hub
        const report = verifyChainIntegrity(&chain);
        if (!report.ok) {
            return AuditError.TamperDetected;
        }
        if (!hashEql(chain.head_hash, report.head_hash)) {
            return AuditError.TamperDetected;
        }

        const existing_opt = _.tenant_index.get(chain.tenant_id);
        if (existing_opt != null) {
            if (!overwrite_existing) {
                return AuditError.DuplicateTenant;
            }
            const idx = existing_opt.?;
            _.chains.items[idx].deinit(_.alloc);
            _.chains.items[idx] = chain;
            return report;
        }

        const key_copy = dupSlice(_.alloc, chain.tenant_id)?;
        errdefer _.alloc.free(key_copy);

        const idx = _.chains.items.len;
        _.chains.append(_.alloc, chain) catch return AuditError.OutOfMemory;
        errdefer {
            * = _.chains.pop();
        }
        _.tenant_index.put(_.alloc, key_copy, idx) catch return AuditError.OutOfMemory;
        return report;
    }
}
