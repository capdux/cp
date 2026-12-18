// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error PromptError { OutOfMemory, EmptyPromptName, EmptyTenantId, EmptyTemplate, EmptyTag, EmptySessionId, DuplicateGlobalPrompt, DuplicateTenant, PromptNotFound, TenantNotFound, VersionNotFound, TagNotFound, NoPreviousTagTarget, ExperimentNotFound, InvalidCanaryBps, MissingVariable, InvalidPlaceholder, UnclosedPlaceholder, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, TenantMismatch }

export enum ExperimentVariant {
    Prod = 0,
    Canary = 1
}

export class PromptVar {
    name: &[]u8,
    value: &[]u8,
}

export class RenderOptions {
    escape_delimiters: bool,
    strict_syntax: bool,
}

export class RenderedPrompt {
    text: []u8,
    substituted_count: usize,
    default_fallback_count: usize,
    escaped_delimiter_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PromptVersionView {
    prompt_name: &[]u8,
    version: u32,
    template: &[]u8,
    sha256_hex: [64]u8,
    author: &[]u8,
    commit_message: &[]u8,
    created_at_ms: i64,
    is_global: bool,
}

export class ExperimentSpec {
    prod_tag: &[]u8,
    canary_tag: &[]u8,
    canary_bps: u32,
    enabled: bool,
}

export class VariantStats {
    calls: u64,
    successes: u64,
    total_latency_ms: u64,
    total_tokens: u64,
    fn successRate(): f64;
    fn avgLatencyMs(): f64;
    fn avgTokens(): f64;
}

export class ExperimentReport {
    prompt_name: &[]u8,
    prod_tag: &[]u8,
    canary_tag: &[]u8,
    canary_bps: u32,
    enabled: bool,
    prod_stats: VariantStats,
    canary_stats: VariantStats,
}

export class ResolvedPrompt {
    prompt_name: &[]u8,
    version: u32,
    template: &[]u8,
    sha256_hex: [64]u8,
    resolved_tag: &[]u8,
    variant: ExperimentVariant,
    bucket: u32,
    is_global: bool,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    raw_checksum: u64,
    frame_checksum: u64,
    zstd_level: i32,
    compressed_payload: &[]u8,
}

export class TenantArchive {
    bytes: []u8,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio: f64,
    raw_checksum: u64,
    frame_checksum: u64,
    prompt_count: usize,
    version_count: usize,
    tag_count: usize,
    experiment_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RestoreReport {
    prompt_count: usize,
    version_count: usize,
    tag_count: usize,
    experiment_count: usize,
    raw_size: usize,
    compressed_size: usize,
}

export class RegistryStats {
    global_prompt_count: usize,
    tenant_count: usize,
    total_tenant_prompts: usize,
    total_tenant_versions: usize,
    total_experiments: usize,
}

export class StoredVersion {
    version: u32,
    template: []u8,
    sha256_hex: [64]u8,
    author: []u8,
    commit_message: []u8,
    created_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GlobalPromptEntry {
    name: []u8,
    version_data: StoredVersion,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TagBinding {
    tag: []u8,
    current_version: u32,
    history: std.ArrayListUnmanaged(u32),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StoredExperiment {
    prod_tag: []u8,
    canary_tag: []u8,
    canary_bps: u32,
    enabled: bool,
    prod_stats: VariantStats,
    canary_stats: VariantStats,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantPromptChain {
    name: []u8,
    versions: std.ArrayListUnmanaged(StoredVersion),
    tags: std.ArrayListUnmanaged(TagBinding),
    has_experiment: bool,
    experiment: StoredExperiment,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantStore {
    tenant_id: []u8,
    prompts: std.ArrayListUnmanaged(TenantPromptChain),
    prompt_index: std.StringHashMapUnmanaged(usize),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn validateZstdLevel(level: i32): !void;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn computeExperimentBucket(tenant_id: &[]u8, session_id: &[]u8): u32;
export fn computeTemplateSha256Hex(template: &[]u8): [64]u8;
export fn writeU32LE(buf: []u8, offset: usize, v: u32);
export fn writeI32LE(buf: []u8, offset: usize, v: i32);
export fn writeU64LE(buf: []u8, offset: usize, v: u64);
export fn readU32LE(buf: &[]u8, offset: usize): u32;
export fn readI32LE(buf: &[]u8, offset: usize): i32;
export fn readU64LE(buf: &[]u8, offset: usize): u64;
export fn appendU8(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): !void;
export fn appendU32LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn appendU64LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn appendI64LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn appendStr(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
    fn readFixed64(_: auto): ![64]u8;
}

export fn trimAscii(s: &[]u8): &[]u8;
export fn toLowerAscii(c: u8): u8;
export fn startsWithIgnoreCase(haystack: &[]u8, pos: usize, needle_lower: &[]u8): bool;
export fn findVar(vars: &[]PromptVar, name: &[]u8): (&[]u8)?;
export fn appendEscapedValue(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: &[]u8, escaped_count: &mut usize): !void;
export fn renderTemplate(alloc: std.mem.Allocator, template: &[]u8, vars: &[]PromptVar, opts: RenderOptions): !RenderedPrompt;
export fn inspectArchiveHeader(archive_bytes: &[]u8): !ArchiveHeader;
export class PromptRegistry {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    global_prompts: std.ArrayListUnmanaged(GlobalPromptEntry),
    global_index: std.StringHashMapUnmanaged(usize),
    tenants: std.ArrayListUnmanaged(TenantStore),
    tenant_index: std.StringHashMapUnmanaged(usize),
    fn init(alloc: std.mem.Allocator): PromptRegistry;
    fn initWithOptions(alloc: std.mem.Allocator, zstd_level: i32, max_archive_bytes: usize): !PromptRegistry;
    fn __cp_deinit(_: &mut PromptRegistry);
    fn deinit(_: auto);
    fn releaseAll(_: auto);
    fn registerGlobalPrompt(_: auto, prompt_name: &[]u8, template: &[]u8, author: &[]u8, commit_message: &[]u8, created_at_ms: i64): ![64]u8;
    fn hasGlobalPrompt(prompt_name: &[]u8): bool;
    fn getGlobalPrompt(prompt_name: &[]u8): !PromptVersionView;
    fn registerTenant(_: auto, tenant_id: &[]u8): !void;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn requireTenantIndex(tenant_id: &[]u8): !usize;
    fn getOrCreateChain(_: auto, tenant: &mut TenantStore, prompt_name: &[]u8): !usize;
    fn findTagIndex(chain: &TenantPromptChain, tag: &[]u8): usize?;
    fn findVersionIndex(chain: &TenantPromptChain, version: u32): usize?;
    fn publishVersion(_: auto, tenant_id: &[]u8, prompt_name: &[]u8, template: &[]u8, author: &[]u8, commit_message: &[]u8, created_at_ms: i64): !u32;
    fn getVersion(tenant_id: &[]u8, prompt_name: &[]u8, version: u32): !PromptVersionView;
    fn versionCount(tenant_id: &[]u8, prompt_name: &[]u8): !usize;
    fn promoteTag(_: auto, tenant_id: &[]u8, prompt_name: &[]u8, tag: &[]u8, version: u32): !void;
    fn rollbackTag(_: auto, tenant_id: &[]u8, prompt_name: &[]u8, tag: &[]u8): !u32;
    fn getTagVersion(tenant_id: &[]u8, prompt_name: &[]u8, tag: &[]u8): !u32;
    fn setExperiment(_: auto, tenant_id: &[]u8, prompt_name: &[]u8, spec: ExperimentSpec): !void;
    fn resolvePrompt(tenant_id: &[]u8, prompt_name: &[]u8, session_id: &[]u8): !ResolvedPrompt;
    fn recordExperimentOutcome(_: auto, tenant_id: &[]u8, prompt_name: &[]u8, variant: ExperimentVariant, success: bool, latency_ms: u64, tokens: u64): !void;
    fn getExperimentReport(tenant_id: &[]u8, prompt_name: &[]u8): !ExperimentReport;
    fn stats(): RegistryStats;
    fn serializeTenantPayload(alloc: std.mem.Allocator, tenant: &TenantStore): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantArchive;
    fn importTenantArchive(_: auto, expected_tenant_id: &[]u8, archive_bytes: &[]u8, overwrite_existing: bool): !RestoreReport;
}

