// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error GuardrailError { OutOfMemory, InvalidConfig, EmptyTenantId, TenantNotFound, TenantMismatch, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum GuardDecision {
    Allow,
    Flag,
    Block
}

export enum OutputDecision {
    Allow,
    Redact,
    Block
}

export enum RuleCategory {
    InstructionOverride,
    BoundaryDelimiter,
    SystemPromptProbe,
    RoleplayBypass,
    HighRiskKeyword,
    CustomBlockedTerm,
    CanaryLeak,
    SecretLeak
}

export enum PiiKind {
    Email,
    Phone,
    CreditCard,
    Ipv4,
    ApiKey
}

export class GuardrailConfig {
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class TenantGuardPolicy {
    block_score_threshold: u32,
    flag_score_threshold: u32,
    block_injections: bool,
    mask_pii: bool,
    allow_api_key_unmask: bool,
    block_on_canary_leak: bool,
    redact_output_secrets: bool,
    system_prompt_canary: &[]u8,
    custom_blocked_terms: &[]&[]u8,
    fn validate(): !void;
}

export class RuleHit {
    category: RuleCategory,
    rule_id: &[]u8,
    score_bps: u32,
    offset: usize,
    match_len: usize,
}

export class InputInspectionResult {
    alloc: std.mem.Allocator,
    decision: GuardDecision,
    risk_score_bps: u32,
    hits: std.ArrayListUnmanaged(RuleHit),
    fn __cp_deinit(_: &mut InputInspectionResult);
    fn deinit(_: auto);
    fn hitCount(): usize;
    fn hasCategory(cat: RuleCategory): bool;
}

export class OutputInspectionResult {
    alloc: std.mem.Allocator,
    decision: OutputDecision,
    canary_leaked: bool,
    secrets_redacted: usize,
    blocked_terms_matched: usize,
    sanitized_text: []u8,
    hits: std.ArrayListUnmanaged(RuleHit),
    fn __cp_deinit(_: &mut OutputInspectionResult);
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
}

export class TenantGuardStats {
    inputs_inspected: u64,
    inputs_allowed: u64,
    inputs_flagged: u64,
    inputs_blocked: u64,
    outputs_inspected: u64,
    outputs_allowed: u64,
    outputs_redacted: u64,
    outputs_blocked: u64,
    canary_leaks_blocked: u64,
    pii_tokens_masked: u64,
}

export class PiiMaskOptions {
    mask_email: bool,
    mask_phone: bool,
    mask_credit_card: bool,
    mask_ipv4: bool,
    mask_api_key: bool,
    allow_api_key_unmask: bool,
    allow_credit_card_unmask: bool,
}

export class MaskResult {
    alloc: std.mem.Allocator,
    masked_text: []u8,
    replacements: usize,
    email_count: usize,
    phone_count: usize,
    card_count: usize,
    ipv4_count: usize,
    api_key_count: usize,
    fn __cp_deinit(_: &mut MaskResult);
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
}

export class UnmaskResult {
    alloc: std.mem.Allocator,
    restored_text: []u8,
    restored_count: usize,
    skipped_oneway_count: usize,
    fn __cp_deinit(_: &mut UnmaskResult);
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    custom_term_count: u16,
    reserved: u16,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
    fn compressionRatioBps(): u32;
}

export class RestoreReport {
    custom_terms_restored: usize,
    inputs_inspected_restored: u64,
    outputs_inspected_restored: u64,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio_bps: u32,
}

export fn fnv1a64(data: &[]u8): u64;
export fn toLowerAscii(ch: u8): u8;
export fn isAsciiDigit(ch: u8): bool;
export fn isAsciiAlpha(ch: u8): bool;
export fn isAsciiAlnum(ch: u8): bool;
export fn isWordChar(ch: u8): bool;
export fn isApiKeyChar(ch: u8): bool;
export fn isUpperAlnum(ch: u8): bool;
export fn isEmailLocalChar(ch: u8): bool;
export fn isEmailDomainChar(ch: u8): bool;
export fn eqlIgnoreCaseAt(haystack: &[]u8, pos: usize, needle: &[]u8): bool;
export fn findIgnoreCase(haystack: &[]u8, needle: &[]u8, start: usize): usize?;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, buf: []u8);
export fn zeroAndFreeSlice(alloc: std.mem.Allocator, buf: []u8);
export fn formatU32Dec(buf: &mut [16]u8, value: u32): &[]u8;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readSlice(_: auto): !&[]u8;
}

export class DetectionRule {
    category: RuleCategory,
    rule_id: &[]u8,
    pattern: &[]u8,
    score_bps: u32,
}

export fn luhnValid(digits: &[]u8): bool;
export fn matchApiKeyAt(text: &[]u8, pos: usize): usize;
export fn matchEmailAt(text: &[]u8, pos: usize): usize;
export fn matchCreditCardAt(text: &[]u8, pos: usize): usize;
export fn matchIpv4At(text: &[]u8, pos: usize): usize;
export fn matchPhoneAt(text: &[]u8, pos: usize): usize;
export fn piiKindLabel(kind: PiiKind): &[]u8;
export class PiiVaultEntry {
    kind: PiiKind,
    placeholder: []u8,
    original: []u8,
    reversible: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PiiMaskSession {
    alloc: std.mem.Allocator,
    opts: PiiMaskOptions,
    next_seq: u32,
    entries: std.ArrayListUnmanaged(PiiVaultEntry),
    fn init(alloc: std.mem.Allocator, opts: PiiMaskOptions): PiiMaskSession;
    fn __cp_deinit(_: &mut PiiMaskSession);
    fn deinit(_: auto);
    fn tokenCount(): usize;
    fn isReversibleKind(kind: PiiKind): bool;
    fn internToken(_: auto, kind: PiiKind, raw_val: &[]u8): !&[]u8;
    fn maskText(_: auto, out_alloc: std.mem.Allocator, input: &[]u8): !MaskResult;
    fn unmaskText(out_alloc: std.mem.Allocator, text: &[]u8): !UnmaskResult;
}

export class TenantGuardState {
    tenant_id: []u8,
    block_score_threshold: u32,
    flag_score_threshold: u32,
    block_injections: bool,
    mask_pii: bool,
    allow_api_key_unmask: bool,
    block_on_canary_leak: bool,
    redact_output_secrets: bool,
    system_prompt_canary: []u8,
    custom_blocked_terms: std.ArrayListUnmanaged([]u8),
    stats: TenantGuardStats,
    fn initFromPolicy(alloc: std.mem.Allocator, tenant_id: &[]u8, policy: TenantGuardPolicy): !TenantGuardState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class GuardrailHub {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    tenants: std.ArrayListUnmanaged(TenantGuardState),
    fn init(alloc: std.mem.Allocator, cfg: GuardrailConfig): !GuardrailHub;
    fn __cp_deinit(_: &mut GuardrailHub);
    fn deinit(_: auto);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn setTenantPolicy(_: auto, tenant_id: &[]u8, policy: TenantGuardPolicy): !void;
    fn getTenantStats(tenant_id: &[]u8): !TenantGuardStats;
    fn createMaskSession(tenant_id: &[]u8): !PiiMaskSession;
    fn maskInputForTenant(_: auto, session: &mut PiiMaskSession, out_alloc: std.mem.Allocator, tenant_id: &[]u8, text: &[]u8): !MaskResult;
    fn inspectInput(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, prompt: &[]u8): !InputInspectionResult;
    fn inspectOutput(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, output: &[]u8): !OutputInspectionResult;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn importTenantArchive(_: auto, expected_tenant_id: &[]u8, archive: &[]u8): !RestoreReport;
}

export fn findControlCharAnomaly(text: string): usize?;
export enum GuardAction {
    Allow,
    Warn,
    Block
}

export enum GuardReason {
    None,
    RuleBlocked,
    SecretLeak,
    MaxLengthExceeded,
    NestingTooDeep,
    ControlCharAnomaly
}

export class GuardRule {
    id: u32,
    pattern: string,
    case_insensitive: bool,
    action: GuardAction,
    weight: u16,
}

export class GuardVerdict {
    action: GuardAction,
    reason: GuardReason,
    matched_rule_id: u32,
    risk_score: u32,
    match_offset: usize,
}

export class GuardConfig {
    max_bytes: usize,
    max_json_depth: u16,
    block_secret_leaks: bool,
    warn_risk_threshold: u32,
    block_risk_threshold: u32,
    fn default(): GuardConfig;
}

export class JsonDepthReport {
    valid_balance: bool,
    max_depth: u16,
    string_count: u32,
}

export fn inspectJsonPayloadDepth(payload: string, max_allowed_depth: u16): JsonDepthReport;
export fn evaluateGuardrails(text: string, rules: &[]GuardRule, cfg: GuardConfig): GuardVerdict;
