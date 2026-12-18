// @cap/agent-prompt-registry — Pure-CP, zero-FFI multi-tenant versioned prompt
// template registry, injection-safe variable interpolation engine, deterministic
// FNV-1a A/B canary traffic router, and RFC 8878 Zstd ("PRM1") archive/restore.
//
// Architecture:
//   1. Global Read-Only Prompt Pool + Tenant Immutable Version Chains
//      (`PromptRegistry` / `PromptVersionView`):
//      - Public base prompts (e.g. `coding-system`, `critique-reviewer`) are stored
//        once in a shared read-only pool and inherited zero-copy by thousands of tenants.
//      - Each tenant can override any prompt with an append-only immutable version
//        chain (`version = 1, 2, ...`) with automatic native SHA-256 content hashes,
//        named mutable tags (`prod`, `canary`, `draft`, ...), and stack-backed
//        one-click `rollbackTag`.
//   2. Zero-FFI Injection-Safe Variable Interpolation Engine (`renderTemplate`):
//      - Supports required `{{var}}` placeholders (failing with `MissingVariable`
//        when omitted) and default fallback `{{var|default_val}}`.
//      - Optional `escape_delimiters: bool` neutralizes high-risk prompt boundary
//        tokens (`</system>`, `<system>`, `<|im_end|>`, `<|im_start|>`, `<|...|>`,
//        triple backticks `` ``` ``) inside user-supplied variable values.
//   3. Deterministic FNV-1a A/B Canary Routing & Experiment Telemetry
//      (`setExperiment` / `resolvePrompt` / `recordExperimentOutcome`):
//      - Routes sessions deterministically via `FNV-1a(tenant_id + ":" + session_id) % 10000`
//        against `canary_bps` (`0..=10000`), tracking per-variant calls, success rate,
//        average latency, and average token usage.
//   4. RFC 8878 Zstd ("PRM1") Tenant Archive & Cross-Instance Lossless Restore
//      (`exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader`):
//      - Serializes a tenant's prompt version chains, tag bindings + rollback histories,
//        and experiment configs/telemetry into a deterministic binary payload, compresses
//        with `cap:pack` RFC 8878 Zstd into a 36-byte `"PRM1"` self-verifying frame with
//        dual FNV-1a 64-bit checksums, and restores losslessly across instances.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const PRM_MAGIC: []const u8 = "PRM1";
pub const PRM_VERSION: u8 = 1;
pub const PRM_HEADER_SIZE: usize = 36;
pub const PRM_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const MAX_CANARY_BPS: u32 = 10_000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err PromptError {
    OutOfMemory,
    EmptyPromptName,
    EmptyTenantId,
    EmptyTemplate,
    EmptyTag,
    EmptySessionId,
    DuplicateGlobalPrompt,
    DuplicateTenant,
    PromptNotFound,
    TenantNotFound,
    VersionNotFound,
    TagNotFound,
    NoPreviousTagTarget,
    ExperimentNotFound,
    InvalidCanaryBps,
    MissingVariable,
    InvalidPlaceholder,
    UnclosedPlaceholder,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Enums & Public Value Types
// ============================================================================

pub enum ExperimentVariant: u8 {
    Prod = 0,
    Canary = 1,

    pub static fn fromU8(v: u8): ExperimentVariant! {
        return switch (v) {
            0 => .Prod,
            1 => .Canary,
            else => PromptError.InvalidArchive,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Prod => "prod",
            .Canary => "canary",
        };
    }
}

pub struct PromptVar {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct RenderOptions {
    pub escape_delimiters: bool = false,
    pub strict_syntax: bool = true,
}

pub struct RenderedPrompt {
    pub text: []u8,
    pub substituted_count: usize,
    pub default_fallback_count: usize,
    pub escaped_delimiter_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) {
            alloc.free(_.text);
            _.text = "";
        }
    }
}

pub struct PromptVersionView {
    pub prompt_name: []const u8,
    pub version: u32,
    pub template: []const u8,
    pub sha256_hex: [64]u8,
    pub author: []const u8,
    pub commit_message: []const u8,
    pub created_at_ms: i64,
    pub is_global: bool,
}

pub struct ExperimentSpec {
    pub prod_tag: []const u8 = "prod",
    pub canary_tag: []const u8 = "canary",
    pub canary_bps: u32 = 0,
    pub enabled: bool = true,
}

pub struct VariantStats {
    pub calls: u64 = 0,
    pub successes: u64 = 0,
    pub total_latency_ms: u64 = 0,
    pub total_tokens: u64 = 0,

    pub fn successRate(): f64 {
        if (_.calls == 0) return 0.0;
        return (_.successes as f64) / (_.calls as f64);
    }

    pub fn avgLatencyMs(): f64 {
        if (_.calls == 0) return 0.0;
        return (_.total_latency_ms as f64) / (_.calls as f64);
    }

    pub fn avgTokens(): f64 {
        if (_.calls == 0) return 0.0;
        return (_.total_tokens as f64) / (_.calls as f64);
    }
}

pub struct ExperimentReport {
    pub prompt_name: []const u8,
    pub prod_tag: []const u8,
    pub canary_tag: []const u8,
    pub canary_bps: u32,
    pub enabled: bool,
    pub prod_stats: VariantStats,
    pub canary_stats: VariantStats,
}

pub struct ResolvedPrompt {
    pub prompt_name: []const u8,
    pub version: u32,
    pub template: []const u8,
    pub sha256_hex: [64]u8,
    pub resolved_tag: []const u8,
    pub variant: ExperimentVariant,
    pub bucket: u32,
    pub is_global: bool,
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

pub struct TenantArchive {
    pub bytes: []u8,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio: f64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub prompt_count: usize,
    pub version_count: usize,
    pub tag_count: usize,
    pub experiment_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            alloc.free(_.bytes);
            _.bytes = "";
        }
    }
}

pub struct RestoreReport {
    pub prompt_count: usize,
    pub version_count: usize,
    pub tag_count: usize,
    pub experiment_count: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
}

pub struct RegistryStats {
    pub global_prompt_count: usize,
    pub tenant_count: usize,
    pub total_tenant_prompts: usize,
    pub total_tenant_versions: usize,
    pub total_experiments: usize,
}

// ============================================================================
// 2. Internal Storage Structures
// ============================================================================

struct StoredVersion {
    version: u32,
    template: []u8,
    sha256_hex: [64]u8,
    author: []u8,
    commit_message: []u8,
    created_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.template.len > 0) alloc.free(_.template);
        if (_.author.len > 0) alloc.free(_.author);
        if (_.commit_message.len > 0) alloc.free(_.commit_message);
        _.template = "";
        _.author = "";
        _.commit_message = "";
    }
}

struct GlobalPromptEntry {
    name: []u8,
    version_data: StoredVersion,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) alloc.free(_.name);
        _.name = "";
        _.version_data.deinit(alloc);
    }
}

struct TagBinding {
    tag: []u8,
    current_version: u32,
    history: std.ArrayListUnmanaged(u32),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag.len > 0) alloc.free(_.tag);
        _.tag = "";
        _.history.deinit(alloc);
        _.history = .empty;
    }
}

struct StoredExperiment {
    prod_tag: []u8,
    canary_tag: []u8,
    canary_bps: u32,
    enabled: bool,
    prod_stats: VariantStats,
    canary_stats: VariantStats,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.prod_tag.len > 0) alloc.free(_.prod_tag);
        if (_.canary_tag.len > 0) alloc.free(_.canary_tag);
        _.prod_tag = "";
        _.canary_tag = "";
    }
}

struct TenantPromptChain {
    name: []u8,
    versions: std.ArrayListUnmanaged(StoredVersion),
    tags: std.ArrayListUnmanaged(TagBinding),
    has_experiment: bool,
    experiment: StoredExperiment,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) alloc.free(_.name);
        _.name = "";
        let i: usize = 0;
        while (i < _.versions.items.len) {
            _.versions.items[i].deinit(alloc);
            i += 1;
        }
        _.versions.deinit(alloc);
        _.versions = .empty;

        let j: usize = 0;
        while (j < _.tags.items.len) {
            _.tags.items[j].deinit(alloc);
            j += 1;
        }
        _.tags.deinit(alloc);
        _.tags = .empty;

        if (_.has_experiment) {
            _.experiment.deinit(alloc);
            _.has_experiment = false;
        }
    }
}

struct TenantStore {
    tenant_id: []u8,
    prompts: std.ArrayListUnmanaged(TenantPromptChain),
    prompt_index: std.StringHashMapUnmanaged(usize),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        _.tenant_id = "";

        let pit = _.prompt_index.keyIterator();
        while (k_ptr := pit.next()) {
            alloc.free(k_ptr.*);
        }
        _.prompt_index.deinit(alloc);
        _.prompt_index = .empty;

        let i: usize = 0;
        while (i < _.prompts.items.len) {
            _.prompts.items[i].deinit(alloc);
            i += 1;
        }
        _.prompts.deinit(alloc);
        _.prompts = .empty;
    }
}

// ============================================================================
// 3. Hashing, Encoding & Binary Helpers
// ============================================================================

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    if (s.len == 0) {
        return "";
    }
    return alloc.dupe(u8, s) catch return PromptError.OutOfMemory;
}

fn validateZstdLevel(level: i32): void! {
    if (level < -7 || level > 22) {
        return PromptError.InvalidZstdLevel;
    }
}

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
}

pub fn computeExperimentBucket(tenant_id: []const u8, session_id: []const u8): u32 {
    let h = fnv1a64Update(FNV_OFFSET_BASIS, tenant_id);
    h = fnv1a64Update(h, ":");
    h = fnv1a64Update(h, session_id);
    return (h % (MAX_CANARY_BPS as u64)) as u32;
}

pub fn computeTemplateSha256Hex(template: []const u8): [64]u8 {
    let hasher = std.crypto.hash.sha2.Sha256.init(.{});
    hasher.update(template);
    let digest: [32]u8 = undefined;
    hasher.final(&digest);

    const hex_chars = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const b = digest[i];
        out[i * 2] = hex_chars[(b >> 4) & 0x0f];
        out[i * 2 + 1] = hex_chars[b & 0x0f];
        i += 1;
    }
    return out;
}

fn writeU32LE(buf: []u8, offset: usize, v: u32) {
    buf[offset] = (v & 0xff) as u8;
    buf[offset + 1] = ((v >> 8) & 0xff) as u8;
    buf[offset + 2] = ((v >> 16) & 0xff) as u8;
    buf[offset + 3] = ((v >> 24) & 0xff) as u8;
}

fn writeI32LE(buf: []u8, offset: usize, v: i32) {
    writeU32LE(buf, offset, @bitCast(v));
}

fn writeU64LE(buf: []u8, offset: usize, v: u64) {
    buf[offset] = (v & 0xff) as u8;
    buf[offset + 1] = ((v >> 8) & 0xff) as u8;
    buf[offset + 2] = ((v >> 16) & 0xff) as u8;
    buf[offset + 3] = ((v >> 24) & 0xff) as u8;
    buf[offset + 4] = ((v >> 32) & 0xff) as u8;
    buf[offset + 5] = ((v >> 40) & 0xff) as u8;
    buf[offset + 6] = ((v >> 48) & 0xff) as u8;
    buf[offset + 7] = ((v >> 56) & 0xff) as u8;
}

fn readU32LE(buf: []const u8, offset: usize): u32 {
    return (buf[offset] as u32) |
        ((buf[offset + 1] as u32) << 8) |
        ((buf[offset + 2] as u32) << 16) |
        ((buf[offset + 3] as u32) << 24);
}

fn readI32LE(buf: []const u8, offset: usize): i32 {
    return @bitCast(readU32LE(buf, offset));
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

fn appendU8(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    out.append(alloc, v) catch return PromptError.OutOfMemory;
}

fn appendU32LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    writeU32LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return PromptError.OutOfMemory;
}

fn appendU64LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    writeU64LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return PromptError.OutOfMemory;
}

fn appendI64LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    appendU64LE(out, alloc, @bitCast(v))?;
}

fn appendStr(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    if (s.len > 0xFFFF_FFFF) {
        return PromptError.InvalidArchive;
    }
    appendU32LE(out, alloc, s.len as u32)?;
    if (s.len > 0) {
        out.appendSlice(alloc, s) catch return PromptError.OutOfMemory;
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return PromptError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return PromptError.InvalidArchive;
        const v = readU32LE(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return PromptError.InvalidArchive;
        const v = readU64LE(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        const u = _.readU64()?;
        return @bitCast(u);
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return PromptError.InvalidArchive;
        const s = _.data[_.pos..(_.pos + len)];
        _.pos += len;
        return s;
    }

    fn readFixed64(*_): [64]u8! {
        if (_.pos + 64 > _.data.len) return PromptError.InvalidArchive;
        let out: [64]u8 = undefined;
        @memcpy(&out, _.data[_.pos..(_.pos + 64)]);
        _.pos += 64;
        return out;
    }
}

// ============================================================================
// 4. Zero-FFI Injection-Safe Variable Interpolation Engine
// ============================================================================

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start += 1;
    }
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end -= 1;
    }
    return s[start..end];
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn startsWithIgnoreCase(haystack: []const u8, pos: usize, needle_lower: []const u8): bool {
    if (pos + needle_lower.len > haystack.len) return false;
    let i: usize = 0;
    while (i < needle_lower.len) {
        if (toLowerAscii(haystack[pos + i]) != needle_lower[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn findVar(vars: []const PromptVar, name: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < vars.len) {
        if (std.mem.eql(u8, vars[i].name, name)) {
            return vars[i].value;
        }
        i += 1;
    }
    return null;
}

fn appendEscapedValue(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    value: []const u8,
    escaped_count: *usize,
): void! {
    let i: usize = 0;
    while (i < value.len) {
        // 1. Triple backticks (code-fence boundary)
        if (i + 3 <= value.len && value[i] == '`' && value[i + 1] == '`' && value[i + 2] == '`') {
            out.appendSlice(alloc, "\\`\\`\\`") catch return PromptError.OutOfMemory;
            escaped_count.* += 1;
            i += 3;
            continue;
        }
        // 2. ChatML / LLM special token boundaries: `<|` and `|>`
        if (i + 2 <= value.len && value[i] == '<' && value[i + 1] == '|') {
            out.appendSlice(alloc, "&lt;|") catch return PromptError.OutOfMemory;
            escaped_count.* += 1;
            i += 2;
            continue;
        }
        if (i + 2 <= value.len && value[i] == '|' && value[i + 1] == '>') {
            out.appendSlice(alloc, "|&gt;") catch return PromptError.OutOfMemory;
            escaped_count.* += 1;
            i += 2;
            continue;
        }
        // 3. System / instruction XML-style boundary tags (case-insensitive)
        if (startsWithIgnoreCase(value, i, "</system>")) {
            out.appendSlice(alloc, "&lt;/system&gt;") catch return PromptError.OutOfMemory;
            escaped_count.* += 1;
            i += 9;
            continue;
        }
        if (startsWithIgnoreCase(value, i, "<system>")) {
            out.appendSlice(alloc, "&lt;system&gt;") catch return PromptError.OutOfMemory;
            escaped_count.* += 1;
            i += 8;
            continue;
        }
        if (startsWithIgnoreCase(value, i, "</instructions>")) {
            out.appendSlice(alloc, "&lt;/instructions&gt;") catch return PromptError.OutOfMemory;
            escaped_count.* += 1;
            i += 15;
            continue;
        }
        if (startsWithIgnoreCase(value, i, "<instructions>")) {
            out.appendSlice(alloc, "&lt;instructions&gt;") catch return PromptError.OutOfMemory;
            escaped_count.* += 1;
            i += 14;
            continue;
        }

        out.append(alloc, value[i]) catch return PromptError.OutOfMemory;
        i += 1;
    }
}

pub fn renderTemplate(
    alloc: std.mem.Allocator,
    template: []const u8,
    vars: []const PromptVar,
    opts: RenderOptions,
): RenderedPrompt! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let substituted_count: usize = 0;
    let default_fallback_count: usize = 0;
    let escaped_delimiter_count: usize = 0;

    let i: usize = 0;
    while (i < template.len) {
        if (i + 1 < template.len && template[i] == '{' && template[i + 1] == '{') {
            // Find closing `}}`
            let close_pos: usize? = null;
            let j: usize = i + 2;
            while (j + 1 < template.len) {
                if (template[j] == '}' && template[j + 1] == '}') {
                    close_pos = j;
                    break;
                }
                j += 1;
            }

            if (close_pos == null) {
                if (opts.strict_syntax) {
                    return PromptError.UnclosedPlaceholder;
                }
                out.appendSlice(alloc, template[i..template.len]) catch return PromptError.OutOfMemory;
                break;
            }

            const end_idx = close_pos.?;
            const inner = template[(i + 2)..end_idx];

            // Check optional `|` default separator
            let pipe_pos: usize? = null;
            let k: usize = 0;
            while (k < inner.len) {
                if (inner[k] == '|') {
                    pipe_pos = k;
                    break;
                }
                k += 1;
            }

            const raw_name = if (pipe_pos != null) inner[0..(pipe_pos.?)] else inner;
            const var_name = trimAscii(raw_name);
            if (var_name.len == 0) {
                return PromptError.InvalidPlaceholder;
            }

            const maybe_val = findVar(vars, var_name);
            if (maybe_val != null) {
                const val = maybe_val.?;
                if (opts.escape_delimiters) {
                    appendEscapedValue(&out, alloc, val, &escaped_delimiter_count)?;
                } else {
                    out.appendSlice(alloc, val) catch return PromptError.OutOfMemory;
                }
                substituted_count += 1;
            } else if (pipe_pos != null) {
                const default_val = inner[(pipe_pos.? + 1)..inner.len];
                if (opts.escape_delimiters) {
                    appendEscapedValue(&out, alloc, default_val, &escaped_delimiter_count)?;
                } else {
                    out.appendSlice(alloc, default_val) catch return PromptError.OutOfMemory;
                }
                default_fallback_count += 1;
            } else {
                return PromptError.MissingVariable;
            }

            i = end_idx + 2;
        } else {
            out.append(alloc, template[i]) catch return PromptError.OutOfMemory;
            i += 1;
        }
    }

    const text = out.toOwnedSlice(alloc) catch return PromptError.OutOfMemory;
    return RenderedPrompt {
        text: text,
        substituted_count: substituted_count,
        default_fallback_count: default_fallback_count,
        escaped_delimiter_count: escaped_delimiter_count,
    };
}

// ============================================================================
// 5. Archive Frame Header Verification ("PRM1")
// ============================================================================

pub fn inspectArchiveHeader(archive_bytes: []const u8): ArchiveHeader! {
    if (archive_bytes.len < PRM_HEADER_SIZE) {
        return PromptError.InvalidArchive;
    }
    if (!std.mem.eql(u8, archive_bytes[0..4], PRM_MAGIC)) {
        return PromptError.InvalidArchive;
    }
    const version = archive_bytes[4];
    if (version != PRM_VERSION) {
        return PromptError.UnsupportedArchiveVersion;
    }
    const flags = archive_bytes[5];
    if ((flags & PRM_FLAG_ZSTD) == 0) {
        return PromptError.InvalidArchive;
    }

    const raw_size = readU32LE(archive_bytes, 8);
    const compressed_size = readU32LE(archive_bytes, 12);
    const raw_checksum = readU64LE(archive_bytes, 16);
    const frame_checksum = readU64LE(archive_bytes, 24);
    const zstd_level = readI32LE(archive_bytes, 32);

    if (PRM_HEADER_SIZE + (compressed_size as usize) != archive_bytes.len) {
        return PromptError.InvalidArchive;
    }

    const payload = archive_bytes[PRM_HEADER_SIZE..archive_bytes.len];
    let computed = fnv1a64Update(FNV_OFFSET_BASIS, archive_bytes[0..24]);
    computed = fnv1a64Update(computed, archive_bytes[32..PRM_HEADER_SIZE]);
    computed = fnv1a64Update(computed, payload);

    if (computed != frame_checksum) {
        return PromptError.ChecksumMismatch;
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
// 6. Multi-Tenant PromptRegistry (Deterministic RAII)
// ============================================================================

pub struct PromptRegistry {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    global_prompts: std.ArrayListUnmanaged(GlobalPromptEntry),
    global_index: std.StringHashMapUnmanaged(usize),
    tenants: std.ArrayListUnmanaged(TenantStore),
    tenant_index: std.StringHashMapUnmanaged(usize),

    pub static fn init(alloc: std.mem.Allocator): PromptRegistry {
        return PromptRegistry {
            alloc: alloc,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            global_prompts: .empty,
            global_index: .empty,
            tenants: .empty,
            tenant_index: .empty,
        };
    }

    pub static fn initWithOptions(
        alloc: std.mem.Allocator,
        zstd_level: i32,
        max_archive_bytes: usize,
    ): PromptRegistry! {
        validateZstdLevel(zstd_level)?;
        let reg = PromptRegistry.init(alloc);
        reg.zstd_level = zstd_level;
        reg.max_archive_bytes = if (max_archive_bytes > 0) max_archive_bytes else DEFAULT_MAX_ARCHIVE_BYTES;
        return reg;
    }

    ~init() {
        _.releaseAll();
    }

    pub fn deinit(*_) {
        _.releaseAll();
    }

    fn releaseAll(*_) {
        let git = _.global_index.keyIterator();
        while (k_ptr := git.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.global_index.deinit(_.alloc);
        _.global_index = .empty;

        let gi: usize = 0;
        while (gi < _.global_prompts.items.len) {
            _.global_prompts.items[gi].deinit(_.alloc);
            gi += 1;
        }
        _.global_prompts.deinit(_.alloc);
        _.global_prompts = .empty;

        let tit = _.tenant_index.keyIterator();
        while (k_ptr := tit.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.tenant_index.deinit(_.alloc);
        _.tenant_index = .empty;

        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            _.tenants.items[ti].deinit(_.alloc);
            ti += 1;
        }
        _.tenants.deinit(_.alloc);
        _.tenants = .empty;
    }

    // ------------------------------------------------------------------------
    // 6.1 Global Shared Read-Only Prompt Pool
    // ------------------------------------------------------------------------

    pub fn registerGlobalPrompt(
        *_,
        prompt_name: []const u8,
        template: []const u8,
        author: []const u8,
        commit_message: []const u8,
        created_at_ms: i64,
    ): [64]u8! {
        if (prompt_name.len == 0) return PromptError.EmptyPromptName;
        if (template.len == 0) return PromptError.EmptyTemplate;
        if (_.global_index.get(prompt_name) != null) {
            return PromptError.DuplicateGlobalPrompt;
        }

        const sha = computeTemplateSha256Hex(template);

        const name_copy = dupSlice(_.alloc, prompt_name)?;
        errdefer _.alloc.free(name_copy);
        const tmpl_copy = dupSlice(_.alloc, template)?;
        errdefer _.alloc.free(tmpl_copy);
        const author_copy = dupSlice(_.alloc, author)?;
        errdefer if (author_copy.len > 0) _.alloc.free(author_copy);
        const msg_copy = dupSlice(_.alloc, commit_message)?;
        errdefer if (msg_copy.len > 0) _.alloc.free(msg_copy);
        const key_copy = dupSlice(_.alloc, prompt_name)?;
        errdefer _.alloc.free(key_copy);

        const idx = _.global_prompts.items.len;
        _.global_prompts.append(_.alloc, GlobalPromptEntry {
            name: name_copy,
            version_data: StoredVersion {
                version: 1,
                template: tmpl_copy,
                sha256_hex: sha,
                author: author_copy,
                commit_message: msg_copy,
                created_at_ms: created_at_ms,
            },
        }) catch return PromptError.OutOfMemory;

        _.global_index.put(_.alloc, key_copy, idx) catch {
            let popped = _.global_prompts.pop().?;
            popped.deinit(_.alloc);
            return PromptError.OutOfMemory;
        };

        return sha;
    }

    pub fn hasGlobalPrompt(prompt_name: []const u8): bool {
        return _.global_index.get(prompt_name) != null;
    }

    pub fn getGlobalPrompt(prompt_name: []const u8): PromptVersionView! {
        const idx = _.global_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        const g = &_.global_prompts.items[idx];
        return PromptVersionView {
            prompt_name: g.name,
            version: g.version_data.version,
            template: g.version_data.template,
            sha256_hex: g.version_data.sha256_hex,
            author: g.version_data.author,
            commit_message: g.version_data.commit_message,
            created_at_ms: g.version_data.created_at_ms,
            is_global: true,
        };
    }

    // ------------------------------------------------------------------------
    // 6.2 Tenant Registration & Management
    // ------------------------------------------------------------------------

    pub fn registerTenant(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return PromptError.EmptyTenantId;
        if (_.tenant_index.get(tenant_id) != null) {
            return PromptError.DuplicateTenant;
        }

        const tid_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(tid_copy);
        const key_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(key_copy);

        const idx = _.tenants.items.len;
        _.tenants.append(_.alloc, TenantStore {
            tenant_id: tid_copy,
            prompts: .empty,
            prompt_index: .empty,
        }) catch return PromptError.OutOfMemory;

        _.tenant_index.put(_.alloc, key_copy, idx) catch {
            let popped = _.tenants.pop().?;
            popped.deinit(_.alloc);
            return PromptError.OutOfMemory;
        };
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.tenant_index.get(tenant_id) != null;
    }

    fn requireTenantIndex(tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return PromptError.EmptyTenantId;
        return _.tenant_index.get(tenant_id) orelse return PromptError.TenantNotFound;
    }

    fn getOrCreateChain(*_, tenant: *TenantStore, prompt_name: []const u8): usize! {
        if (idx := tenant.prompt_index.get(prompt_name)) {
            return idx;
        }
        const name_copy = dupSlice(_.alloc, prompt_name)?;
        errdefer _.alloc.free(name_copy);
        const key_copy = dupSlice(_.alloc, prompt_name)?;
        errdefer _.alloc.free(key_copy);

        const idx = tenant.prompts.items.len;
        tenant.prompts.append(_.alloc, TenantPromptChain {
            name: name_copy,
            versions: .empty,
            tags: .empty,
            has_experiment: false,
            experiment: StoredExperiment {
                prod_tag: "",
                canary_tag: "",
                canary_bps: 0,
                enabled: false,
                prod_stats: VariantStats {},
                canary_stats: VariantStats {},
            },
        }) catch return PromptError.OutOfMemory;

        tenant.prompt_index.put(_.alloc, key_copy, idx) catch {
            let popped = tenant.prompts.pop().?;
            popped.deinit(_.alloc);
            return PromptError.OutOfMemory;
        };
        return idx;
    }

    fn findTagIndex(chain: *const TenantPromptChain, tag: []const u8): usize? {
        let i: usize = 0;
        while (i < chain.tags.items.len) {
            if (std.mem.eql(u8, chain.tags.items[i].tag, tag)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findVersionIndex(chain: *const TenantPromptChain, version: u32): usize? {
        if (version == 0) return null;
        const idx = (version - 1) as usize;
        if (idx < chain.versions.items.len && chain.versions.items[idx].version == version) {
            return idx;
        }
        let i: usize = 0;
        while (i < chain.versions.items.len) {
            if (chain.versions.items[i].version == version) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    // ------------------------------------------------------------------------
    // 6.3 Immutable Version Chain, Tag Promotion & One-Click Rollback
    // ------------------------------------------------------------------------

    pub fn publishVersion(
        *_,
        tenant_id: []const u8,
        prompt_name: []const u8,
        template: []const u8,
        author: []const u8,
        commit_message: []const u8,
        created_at_ms: i64,
    ): u32! {
        if (prompt_name.len == 0) return PromptError.EmptyPromptName;
        if (template.len == 0) return PromptError.EmptyTemplate;

        const tidx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];
        const cidx = _.getOrCreateChain(tenant, prompt_name)?;
        let chain = &tenant.prompts.items[cidx];

        const next_ver = (chain.versions.items.len + 1) as u32;
        const sha = computeTemplateSha256Hex(template);

        const tmpl_copy = dupSlice(_.alloc, template)?;
        errdefer _.alloc.free(tmpl_copy);
        const author_copy = dupSlice(_.alloc, author)?;
        errdefer if (author_copy.len > 0) _.alloc.free(author_copy);
        const msg_copy = dupSlice(_.alloc, commit_message)?;
        errdefer if (msg_copy.len > 0) _.alloc.free(msg_copy);

        chain.versions.append(_.alloc, StoredVersion {
            version: next_ver,
            template: tmpl_copy,
            sha256_hex: sha,
            author: author_copy,
            commit_message: msg_copy,
            created_at_ms: created_at_ms,
        }) catch return PromptError.OutOfMemory;

        return next_ver;
    }

    pub fn getVersion(
        tenant_id: []const u8,
        prompt_name: []const u8,
        version: u32,
    ): PromptVersionView! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        const chain = &tenant.prompts.items[cidx];
        const vidx = _.findVersionIndex(chain, version) orelse return PromptError.VersionNotFound;
        const v = &chain.versions.items[vidx];
        return PromptVersionView {
            prompt_name: chain.name,
            version: v.version,
            template: v.template,
            sha256_hex: v.sha256_hex,
            author: v.author,
            commit_message: v.commit_message,
            created_at_ms: v.created_at_ms,
            is_global: false,
        };
    }

    pub fn versionCount(tenant_id: []const u8, prompt_name: []const u8): usize! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return 0;
        return tenant.prompts.items[cidx].versions.items.len;
    }

    pub fn promoteTag(
        *_,
        tenant_id: []const u8,
        prompt_name: []const u8,
        tag: []const u8,
        version: u32,
    ): void! {
        if (prompt_name.len == 0) return PromptError.EmptyPromptName;
        if (tag.len == 0) return PromptError.EmptyTag;

        const tidx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        let chain = &tenant.prompts.items[cidx];

        if (_.findVersionIndex(chain, version) == null) {
            return PromptError.VersionNotFound;
        }

        if (tag_idx := _.findTagIndex(chain, tag)) {
            let binding = &chain.tags.items[tag_idx];
            if (binding.current_version != version) {
                binding.history.append(_.alloc, binding.current_version) catch return PromptError.OutOfMemory;
                binding.current_version = version;
            }
            return;
        }

        const tag_copy = dupSlice(_.alloc, tag)?;
        errdefer _.alloc.free(tag_copy);

        chain.tags.append(_.alloc, TagBinding {
            tag: tag_copy,
            current_version: version,
            history: .empty,
        }) catch return PromptError.OutOfMemory;
    }

    pub fn rollbackTag(
        *_,
        tenant_id: []const u8,
        prompt_name: []const u8,
        tag: []const u8,
    ): u32! {
        if (prompt_name.len == 0) return PromptError.EmptyPromptName;
        if (tag.len == 0) return PromptError.EmptyTag;

        const tidx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        let chain = &tenant.prompts.items[cidx];
        const tag_idx = _.findTagIndex(chain, tag) orelse return PromptError.TagNotFound;
        let binding = &chain.tags.items[tag_idx];

        if (binding.history.items.len == 0) {
            return PromptError.NoPreviousTagTarget;
        }

        const prev_ver = binding.history.pop().?;
        binding.current_version = prev_ver;
        return prev_ver;
    }

    pub fn getTagVersion(
        tenant_id: []const u8,
        prompt_name: []const u8,
        tag: []const u8,
    ): u32! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        const chain = &tenant.prompts.items[cidx];
        const tag_idx = _.findTagIndex(chain, tag) orelse return PromptError.TagNotFound;
        return chain.tags.items[tag_idx].current_version;
    }

    // ------------------------------------------------------------------------
    // 6.4 Deterministic FNV-1a A/B Canary Routing & Telemetry
    // ------------------------------------------------------------------------

    pub fn setExperiment(
        *_,
        tenant_id: []const u8,
        prompt_name: []const u8,
        spec: ExperimentSpec,
    ): void! {
        if (prompt_name.len == 0) return PromptError.EmptyPromptName;
        if (spec.prod_tag.len == 0 || spec.canary_tag.len == 0) return PromptError.EmptyTag;
        if (spec.canary_bps > MAX_CANARY_BPS) return PromptError.InvalidCanaryBps;

        const tidx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        let chain = &tenant.prompts.items[cidx];

        if (_.findTagIndex(chain, spec.prod_tag) == null) {
            return PromptError.TagNotFound;
        }
        if (spec.canary_bps > 0 && _.findTagIndex(chain, spec.canary_tag) == null) {
            return PromptError.TagNotFound;
        }

        const prod_copy = dupSlice(_.alloc, spec.prod_tag)?;
        errdefer _.alloc.free(prod_copy);
        const canary_copy = dupSlice(_.alloc, spec.canary_tag)?;
        errdefer _.alloc.free(canary_copy);

        if (chain.has_experiment) {
            chain.experiment.deinit(_.alloc);
        }

        chain.experiment = StoredExperiment {
            prod_tag: prod_copy,
            canary_tag: canary_copy,
            canary_bps: spec.canary_bps,
            enabled: spec.enabled,
            prod_stats: VariantStats {},
            canary_stats: VariantStats {},
        };
        chain.has_experiment = true;
    }

    pub fn resolvePrompt(
        tenant_id: []const u8,
        prompt_name: []const u8,
        session_id: []const u8,
    ): ResolvedPrompt! {
        if (tenant_id.len == 0) return PromptError.EmptyTenantId;
        if (prompt_name.len == 0) return PromptError.EmptyPromptName;
        if (session_id.len == 0) return PromptError.EmptySessionId;

        const bucket = computeExperimentBucket(tenant_id, session_id);

        if (tidx := _.tenant_index.get(tenant_id)) {
            const tenant = &_.tenants.items[tidx];
            if (cidx := tenant.prompt_index.get(prompt_name)) {
                const chain = &tenant.prompts.items[cidx];
                if (chain.versions.items.len > 0) {
                    // 1. Active A/B experiment routing
                    if (chain.has_experiment && chain.experiment.enabled) {
                        const is_canary = bucket < chain.experiment.canary_bps;
                        const target_tag = if (is_canary) chain.experiment.canary_tag else chain.experiment.prod_tag;
                        const tag_idx = _.findTagIndex(chain, target_tag) orelse return PromptError.TagNotFound;
                        const ver_num = chain.tags.items[tag_idx].current_version;
                        const vidx = _.findVersionIndex(chain, ver_num) orelse return PromptError.VersionNotFound;
                        const v = &chain.versions.items[vidx];
                        return ResolvedPrompt {
                            prompt_name: chain.name,
                            version: v.version,
                            template: v.template,
                            sha256_hex: v.sha256_hex,
                            resolved_tag: target_tag,
                            variant: if (is_canary) .Canary else .Prod,
                            bucket: bucket,
                            is_global: false,
                        };
                    }

                    // 2. Default "prod" tag if present
                    if (prod_idx := _.findTagIndex(chain, "prod")) {
                        const ver_num = chain.tags.items[prod_idx].current_version;
                        const vidx = _.findVersionIndex(chain, ver_num) orelse return PromptError.VersionNotFound;
                        const v = &chain.versions.items[vidx];
                        return ResolvedPrompt {
                            prompt_name: chain.name,
                            version: v.version,
                            template: v.template,
                            sha256_hex: v.sha256_hex,
                            resolved_tag: "prod",
                            variant: .Prod,
                            bucket: bucket,
                            is_global: false,
                        };
                    }

                    // 3. Fallback to latest tenant version
                    const latest = &chain.versions.items[chain.versions.items.len - 1];
                    return ResolvedPrompt {
                        prompt_name: chain.name,
                        version: latest.version,
                        template: latest.template,
                        sha256_hex: latest.sha256_hex,
                        resolved_tag: "latest",
                        variant: .Prod,
                        bucket: bucket,
                        is_global: false,
                    };
                }
            }
        }

        // 4. Zero-copy inheritance from global shared read-only prompt pool
        const gidx = _.global_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        const g = &_.global_prompts.items[gidx];
        return ResolvedPrompt {
            prompt_name: g.name,
            version: g.version_data.version,
            template: g.version_data.template,
            sha256_hex: g.version_data.sha256_hex,
            resolved_tag: "global",
            variant: .Prod,
            bucket: bucket,
            is_global: true,
        };
    }

    pub fn recordExperimentOutcome(
        *_,
        tenant_id: []const u8,
        prompt_name: []const u8,
        variant: ExperimentVariant,
        success: bool,
        latency_ms: u64,
        tokens: u64,
    ): void! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        let chain = &tenant.prompts.items[cidx];
        if (!chain.has_experiment) return PromptError.ExperimentNotFound;

        let target = switch (variant) {
            .Prod => &chain.experiment.prod_stats,
            .Canary => &chain.experiment.canary_stats,
        };
        target.calls += 1;
        if (success) target.successes += 1;
        target.total_latency_ms += latency_ms;
        target.total_tokens += tokens;
    }

    pub fn getExperimentReport(
        tenant_id: []const u8,
        prompt_name: []const u8,
    ): ExperimentReport! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];
        const cidx = tenant.prompt_index.get(prompt_name) orelse return PromptError.PromptNotFound;
        const chain = &tenant.prompts.items[cidx];
        if (!chain.has_experiment) return PromptError.ExperimentNotFound;

        return ExperimentReport {
            prompt_name: chain.name,
            prod_tag: chain.experiment.prod_tag,
            canary_tag: chain.experiment.canary_tag,
            canary_bps: chain.experiment.canary_bps,
            enabled: chain.experiment.enabled,
            prod_stats: chain.experiment.prod_stats,
            canary_stats: chain.experiment.canary_stats,
        };
    }

    pub fn stats(): RegistryStats {
        let total_prompts: usize = 0;
        let total_versions: usize = 0;
        let total_experiments: usize = 0;

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const t = &_.tenants.items[i];
            total_prompts += t.prompts.items.len;
            let j: usize = 0;
            while (j < t.prompts.items.len) {
                const c = &t.prompts.items[j];
                total_versions += c.versions.items.len;
                if (c.has_experiment) total_experiments += 1;
                j += 1;
            }
            i += 1;
        }

        return RegistryStats {
            global_prompt_count: _.global_prompts.items.len,
            tenant_count: _.tenants.items.len,
            total_tenant_prompts: total_prompts,
            total_tenant_versions: total_versions,
            total_experiments: total_experiments,
        };
    }

    // ------------------------------------------------------------------------
    // 6.5 RFC 8878 Zstd ("PRM1") Tenant Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    static fn serializeTenantPayload(alloc: std.mem.Allocator, tenant: *const TenantStore): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        appendStr(&out, alloc, tenant.tenant_id)?;
        appendU32LE(&out, alloc, tenant.prompts.items.len as u32)?;

        let i: usize = 0;
        while (i < tenant.prompts.items.len) {
            const chain = &tenant.prompts.items[i];
            appendStr(&out, alloc, chain.name)?;

            // Versions
            appendU32LE(&out, alloc, chain.versions.items.len as u32)?;
            let v: usize = 0;
            while (v < chain.versions.items.len) {
                const ver = &chain.versions.items[v];
                appendU32LE(&out, alloc, ver.version)?;
                appendI64LE(&out, alloc, ver.created_at_ms)?;
                out.appendSlice(alloc, &ver.sha256_hex) catch return PromptError.OutOfMemory;
                appendStr(&out, alloc, ver.author)?;
                appendStr(&out, alloc, ver.commit_message)?;
                appendStr(&out, alloc, ver.template)?;
                v += 1;
            }

            // Tags + rollback history
            appendU32LE(&out, alloc, chain.tags.items.len as u32)?;
            let t: usize = 0;
            while (t < chain.tags.items.len) {
                const tb = &chain.tags.items[t];
                appendStr(&out, alloc, tb.tag)?;
                appendU32LE(&out, alloc, tb.current_version)?;
                appendU32LE(&out, alloc, tb.history.items.len as u32)?;
                let h: usize = 0;
                while (h < tb.history.items.len) {
                    appendU32LE(&out, alloc, tb.history.items[h])?;
                    h += 1;
                }
                t += 1;
            }

            // Experiment config & telemetry
            appendU8(&out, alloc, if (chain.has_experiment) 1 else 0)?;
            if (chain.has_experiment) {
                const exp = &chain.experiment;
                appendStr(&out, alloc, exp.prod_tag)?;
                appendStr(&out, alloc, exp.canary_tag)?;
                appendU32LE(&out, alloc, exp.canary_bps)?;
                appendU8(&out, alloc, if (exp.enabled) 1 else 0)?;

                appendU64LE(&out, alloc, exp.prod_stats.calls)?;
                appendU64LE(&out, alloc, exp.prod_stats.successes)?;
                appendU64LE(&out, alloc, exp.prod_stats.total_latency_ms)?;
                appendU64LE(&out, alloc, exp.prod_stats.total_tokens)?;

                appendU64LE(&out, alloc, exp.canary_stats.calls)?;
                appendU64LE(&out, alloc, exp.canary_stats.successes)?;
                appendU64LE(&out, alloc, exp.canary_stats.total_latency_ms)?;
                appendU64LE(&out, alloc, exp.canary_stats.total_tokens)?;
            }
            i += 1;
        }

        return out.toOwnedSlice(alloc) catch return PromptError.OutOfMemory;
    }

    pub fn exportTenantArchive(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): TenantArchive! {
        const tidx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[tidx];

        const raw = PromptRegistry.serializeTenantPayload(_.alloc, tenant)?;
        defer _.alloc.free(raw);

        if (raw.len > _.max_archive_bytes || raw.len > 0xFFFF_FFFF) {
            return PromptError.InvalidArchive;
        }

        const raw_checksum = fnv1a64(raw);
        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return PromptError.CompressionFailed;
        };
        defer _.alloc.free(compressed);

        if (compressed.len > 0xFFFF_FFFF) {
            return PromptError.CompressionFailed;
        }

        const total_len = PRM_HEADER_SIZE + compressed.len;
        let frame = out_alloc.alloc(u8, total_len) catch return PromptError.OutOfMemory;
        errdefer out_alloc.free(frame);

        @memcpy(frame[0..4], PRM_MAGIC);
        frame[4] = PRM_VERSION;
        frame[5] = PRM_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        writeU32LE(frame, 8, raw.len as u32);
        writeU32LE(frame, 12, compressed.len as u32);
        writeU64LE(frame, 16, raw_checksum);
        writeU64LE(frame, 24, 0);
        writeI32LE(frame, 32, _.zstd_level);
        @memcpy(frame[PRM_HEADER_SIZE..total_len], compressed);

        let fhash = fnv1a64Update(FNV_OFFSET_BASIS, frame[0..24]);
        fhash = fnv1a64Update(fhash, frame[32..PRM_HEADER_SIZE]);
        fhash = fnv1a64Update(fhash, compressed);
        writeU64LE(frame, 24, fhash);

        let ver_total: usize = 0;
        let tag_total: usize = 0;
        let exp_total: usize = 0;
        let pi: usize = 0;
        while (pi < tenant.prompts.items.len) {
            const c = &tenant.prompts.items[pi];
            ver_total += c.versions.items.len;
            tag_total += c.tags.items.len;
            if (c.has_experiment) exp_total += 1;
            pi += 1;
        }

        const ratio = if (frame.len > 0) (raw.len as f64) / (frame.len as f64) else 1.0;

        return TenantArchive {
            bytes: frame,
            raw_size: raw.len,
            compressed_size: compressed.len,
            compression_ratio: ratio,
            raw_checksum: raw_checksum,
            frame_checksum: fhash,
            prompt_count: tenant.prompts.items.len,
            version_count: ver_total,
            tag_count: tag_total,
            experiment_count: exp_total,
        };
    }

    pub fn importTenantArchive(
        *_,
        expected_tenant_id: []const u8,
        archive_bytes: []const u8,
        overwrite_existing: bool,
    ): RestoreReport! {
        if (expected_tenant_id.len == 0) return PromptError.EmptyTenantId;

        const hdr = inspectArchiveHeader(archive_bytes)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) {
            return PromptError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, hdr.compressed_payload, _.max_archive_bytes) catch {
            return PromptError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len != (hdr.raw_size as usize)) {
            return PromptError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_checksum) {
            return PromptError.ChecksumMismatch;
        }

        let reader = BinReader { data: raw, pos: 0 };
        const decoded_tid = reader.readSlice()?;
        if (!std.mem.eql(u8, decoded_tid, expected_tenant_id)) {
            return PromptError.TenantMismatch;
        }

        const existing_idx = _.tenant_index.get(expected_tenant_id);
        if (existing_idx != null && !overwrite_existing) {
            return PromptError.DuplicateTenant;
        }

        const tid_copy = dupSlice(_.alloc, decoded_tid)?;
        let restored = TenantStore {
            tenant_id: tid_copy,
            prompts: .empty,
            prompt_index: .empty,
        };
        errdefer restored.deinit(_.alloc);

        const prompt_count = (reader.readU32()?) as usize;
        let version_total: usize = 0;
        let tag_total: usize = 0;
        let exp_total: usize = 0;

        let i: usize = 0;
        while (i < prompt_count) {
            const p_name = reader.readSlice()?;
            if (p_name.len == 0) return PromptError.InvalidArchive;

            const name_copy = dupSlice(_.alloc, p_name)?;
            let chain = TenantPromptChain {
                name: name_copy,
                versions: .empty,
                tags: .empty,
                has_experiment: false,
                experiment: StoredExperiment {
                    prod_tag: "",
                    canary_tag: "",
                    canary_bps: 0,
                    enabled: false,
                    prod_stats: VariantStats {},
                    canary_stats: VariantStats {},
                },
            };
            errdefer chain.deinit(_.alloc);

            // Versions
            const v_count = (reader.readU32()?) as usize;
            let v: usize = 0;
            while (v < v_count) {
                const ver_num = reader.readU32()?;
                const created_at = reader.readI64()?;
                const stored_sha = reader.readFixed64()?;
                const author = reader.readSlice()?;
                const msg = reader.readSlice()?;
                const tmpl = reader.readSlice()?;
                if (tmpl.len == 0) return PromptError.InvalidArchive;

                // Verify SHA-256 content integrity on restore
                const recomputed = computeTemplateSha256Hex(tmpl);
                if (!std.mem.eql(u8, &stored_sha, &recomputed)) {
                    return PromptError.ChecksumMismatch;
                }

                const tmpl_copy = dupSlice(_.alloc, tmpl)?;
                errdefer _.alloc.free(tmpl_copy);
                const author_copy = dupSlice(_.alloc, author)?;
                errdefer if (author_copy.len > 0) _.alloc.free(author_copy);
                const msg_copy = dupSlice(_.alloc, msg)?;
                errdefer if (msg_copy.len > 0) _.alloc.free(msg_copy);

                chain.versions.append(_.alloc, StoredVersion {
                    version: ver_num,
                    template: tmpl_copy,
                    sha256_hex: stored_sha,
                    author: author_copy,
                    commit_message: msg_copy,
                    created_at_ms: created_at,
                }) catch return PromptError.OutOfMemory;
                version_total += 1;
                v += 1;
            }

            // Tags + history
            const t_count = (reader.readU32()?) as usize;
            let t: usize = 0;
            while (t < t_count) {
                const tag_name = reader.readSlice()?;
                if (tag_name.len == 0) return PromptError.InvalidArchive;
                const cur_ver = reader.readU32()?;
                const hist_len = (reader.readU32()?) as usize;

                const tag_copy = dupSlice(_.alloc, tag_name)?;
                let binding = TagBinding {
                    tag: tag_copy,
                    current_version: cur_ver,
                    history: .empty,
                };
                errdefer binding.deinit(_.alloc);

                let h: usize = 0;
                while (h < hist_len) {
                    const hv = reader.readU32()?;
                    binding.history.append(_.alloc, hv) catch return PromptError.OutOfMemory;
                    h += 1;
                }

                chain.tags.append(_.alloc, binding) catch return PromptError.OutOfMemory;
                tag_total += 1;
                t += 1;
            }

            // Experiment
            const has_exp = reader.readU8()?;
            if (has_exp == 1) {
                const prod_tag = reader.readSlice()?;
                const canary_tag = reader.readSlice()?;
                const canary_bps = reader.readU32()?;
                if (canary_bps > MAX_CANARY_BPS) return PromptError.InvalidArchive;
                const enabled = (reader.readU8()?) != 0;

                const p_calls = reader.readU64()?;
                const p_succ = reader.readU64()?;
                const p_lat = reader.readU64()?;
                const p_tok = reader.readU64()?;

                const c_calls = reader.readU64()?;
                const c_succ = reader.readU64()?;
                const c_lat = reader.readU64()?;
                const c_tok = reader.readU64()?;

                const prod_copy = dupSlice(_.alloc, prod_tag)?;
                errdefer _.alloc.free(prod_copy);
                const canary_copy = dupSlice(_.alloc, canary_tag)?;
                errdefer _.alloc.free(canary_copy);

                chain.experiment = StoredExperiment {
                    prod_tag: prod_copy,
                    canary_tag: canary_copy,
                    canary_bps: canary_bps,
                    enabled: enabled,
                    prod_stats: VariantStats {
                        calls: p_calls,
                        successes: p_succ,
                        total_latency_ms: p_lat,
                        total_tokens: p_tok,
                    },
                    canary_stats: VariantStats {
                        calls: c_calls,
                        successes: c_succ,
                        total_latency_ms: c_lat,
                        total_tokens: c_tok,
                    },
                };
                chain.has_experiment = true;
                exp_total += 1;
            } else if (has_exp != 0) {
                return PromptError.InvalidArchive;
            }

            const key_copy = dupSlice(_.alloc, p_name)?;
            errdefer _.alloc.free(key_copy);

            const cidx = restored.prompts.items.len;
            restored.prompts.append(_.alloc, chain) catch return PromptError.OutOfMemory;
            restored.prompt_index.put(_.alloc, key_copy, cidx) catch {
                // `chain` is now owned by `restored.prompts`, so `restored.deinit` will free it
                return PromptError.OutOfMemory;
            };
            i += 1;
        }

        if (reader.pos != raw.len) {
            return PromptError.InvalidArchive;
        }

        if (eidx := existing_idx) {
            _.tenants.items[eidx].deinit(_.alloc);
            _.tenants.items[eidx] = restored;
        } else {
            const key_copy = dupSlice(_.alloc, expected_tenant_id)?;
            errdefer _.alloc.free(key_copy);
            const new_idx = _.tenants.items.len;
            _.tenants.append(_.alloc, restored) catch return PromptError.OutOfMemory;
            _.tenant_index.put(_.alloc, key_copy, new_idx) catch {
                let popped = _.tenants.pop().?;
                popped.deinit(_.alloc);
                return PromptError.OutOfMemory;
            };
        }

        return RestoreReport {
            prompt_count: prompt_count,
            version_count: version_total,
            tag_count: tag_total,
            experiment_count: exp_total,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
        };
    }
}
