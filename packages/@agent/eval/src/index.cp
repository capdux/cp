// @agent/eval — Pure-CP, zero-FFI multi-tenant AI agent offline/online
// evaluation benchmark suite, unbiased Pass@k estimator, tool-call trajectory
// assertions, release regression gate, Markdown scorecard exporter, and RFC 8878
// Zstd ("EVL1") lossless archive/restore.
//
// Architecture:
//   1. Multi-Tenant Evaluation Dataset & Assertion Rule Engine (`EvalSuiteHub` / `EvalCase` / `AssertionKind`):
//      - Strict isolation by `tenant_id` for private suites and runs, plus shared
//        global read-only benchmark suites (`owner_tenant_id == ""`) referenced
//        across all tenants without mutation.
//      - Deterministic zero-FFI assertion rules: `ExactMatch`, `ContainsSubstring`,
//        `NotContains` (sensitive/refusal keyword guard), `ToolSequenceMatch`
//        (verifies ordered tool-call trajectory), `MaxLatencyMs`, `MaxTokens`, and
//        normalized weighted scoring in `0..10000 bps`.
//   2. Multi-Trial Execution & Exact Unbiased `Pass@k` Estimator (`computePassAtK` / `EvalRunReport`):
//      - Standard Codex / HumanEval exact unbiased estimator:
//          pass@k = 1 - C(n - c, k) / C(n, k) = 1 - prod_{i=0..k-1} (n - c - i) / (n - i)
//        implemented with numerically stable log-product accumulation (zero factorial overflow).
//      - Aggregates `pass@1`, `pass@k`, average weighted score (bps), P50/P95 latency,
//        and average token cost by `(tenant_id, suite_id, model_id, prompt_version)`.
//   3. Release Regression Gate (`compareRuns` / `RegressionVerdict`):
//      - Compares `baseline_run_id` vs `candidate_run_id` against configurable
//        thresholds (`max_pass_drop_bps`, `max_latency_increase_bps`,
//        `max_cost_increase_bps`), emitting `Pass` / `Warn` / `BlockRelease` and
//        an exact per-case `regressed_cases` breakdown.
//   4. Markdown Scorecard & RFC 8878 Zstd ("EVL1") Self-Verifying Archive:
//      - Exports human- and CI-readable Markdown scorecards (`exportMarkdownScorecard`).
//      - Serializes tenant suites, referenced global suites, runs, and trial records
//        into a deterministic binary payload compressed via `cap:pack` RFC 8878 Zstd
//        with a 36-byte `"EVL1"` dual FNV-1a 64-bit checksum frame for cross-instance
//        lossless restore and verification.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const EVL_MAGIC: []const u8 = "EVL1";
pub const EVL_VERSION: u8 = 1;
pub const EVL_HEADER_SIZE: usize = 36;
pub const EVL_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const BPS_SCALE: u32 = 10000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err EvalError {
    OutOfMemory,
    EmptyTenantId,
    EmptySuiteId,
    EmptyCaseId,
    EmptyRunId,
    EmptyModelId,
    EmptyPromptVersion,
    DuplicateSuite,
    DuplicateCase,
    DuplicateRun,
    SuiteNotFound,
    CaseNotFound,
    RunNotFound,
    TenantNotFound,
    TenantAccessDenied,
    InvalidAssertion,
    InvalidWeight,
    InvalidPassAtK,
    InvalidThreshold,
    SuiteMismatch,
    NoCasesInSuite,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Public Enums & Data Contracts
// ============================================================================

pub enum AssertionKind: u8 {
    ExactMatch = 0,
    ContainsSubstring = 1,
    NotContains = 2,
    ToolSequenceMatch = 3,
    MaxLatencyMs = 4,
    MaxTokens = 5,
}

pub enum RegressionVerdict: u8 {
    Pass = 0,
    Warn = 1,
    BlockRelease = 2,
}

pub fn verdictName(v: RegressionVerdict): []const u8 {
    return switch (v) {
        .Pass => "PASS",
        .Warn => "WARN",
        .BlockRelease => "BLOCK_RELEASE",
    };
}

pub struct AssertionRuleSpec {
    pub kind: AssertionKind,
    pub weight_bps: u32 = BPS_SCALE,
    pub expected_text: []const u8 = "",
    pub expected_tools: []const []const u8 = &.{},
    pub max_value: u64 = 0,
    pub required: bool = true,
}

pub struct EvalCaseSpec {
    pub case_id: []const u8,
    pub input_prompt: []const u8,
    pub category: []const u8 = "general",
    pub pass_threshold_bps: u32 = BPS_SCALE,
    pub assertions: []const AssertionRuleSpec,
}

pub struct EvalSuiteSpec {
    pub suite_id: []const u8,
    pub owner_tenant_id: []const u8 = "",
    pub title: []const u8 = "",
    pub description: []const u8 = "",
}

pub struct EvalRunSpec {
    pub run_id: []const u8,
    pub tenant_id: []const u8,
    pub suite_id: []const u8,
    pub model_id: []const u8,
    pub prompt_version: []const u8,
    pub created_at_ms: i64 = 0,
}

pub struct EvalTrialInput {
    pub case_id: []const u8,
    pub trial_index: u32 = 0,
    pub output_text: []const u8,
    pub tool_calls: []const []const u8 = &.{},
    pub latency_ms: u64 = 0,
    pub prompt_tokens: u64 = 0,
    pub completion_tokens: u64 = 0,
}

pub struct TrialEvalResult {
    pub trial_index: u32,
    pub passed: bool,
    pub score_bps: u32,
    pub passed_assertions: u32,
    pub total_assertions: u32,
    pub latency_ms: u64,
    pub total_tokens: u64,
}

pub struct CaseEvalSummary {
    pub case_id: []u8,
    pub trials_n: u32,
    pub passed_c: u32,
    pub pass_at_1_bps: u32,
    pub pass_at_k_bps: u32,
    pub avg_score_bps: u32,
    pub avg_latency_ms: u64,
    pub avg_tokens: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.case_id.len > 0) {
            alloc.free(_.case_id);
            _.case_id = &.{};
        }
    }
}

pub struct EvalRunReport {
    pub run_id: []u8,
    pub tenant_id: []u8,
    pub suite_id: []u8,
    pub model_id: []u8,
    pub prompt_version: []u8,
    pub k: u32,
    pub total_cases: usize,
    pub total_trials: usize,
    pub pass_at_1: f64,
    pub pass_at_k: f64,
    pub pass_at_1_bps: u32,
    pub pass_at_k_bps: u32,
    pub avg_score_bps: u32,
    pub p50_latency_ms: u64,
    pub p95_latency_ms: u64,
    pub avg_tokens: f64,
    pub case_summaries: []CaseEvalSummary,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.run_id.len > 0) alloc.free(_.run_id);
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        if (_.suite_id.len > 0) alloc.free(_.suite_id);
        if (_.model_id.len > 0) alloc.free(_.model_id);
        if (_.prompt_version.len > 0) alloc.free(_.prompt_version);
        let i: usize = 0;
        while (i < _.case_summaries.len) {
            _.case_summaries[i].deinit(alloc);
            i += 1;
        }
        if (_.case_summaries.len > 0) alloc.free(_.case_summaries);
        _.run_id = &.{};
        _.tenant_id = &.{};
        _.suite_id = &.{};
        _.model_id = &.{};
        _.prompt_version = &.{};
        _.case_summaries = &.{};
    }
}

pub struct RegressionPolicy {
    pub k: u32 = 1,
    pub max_pass_drop_bps: u32 = 200,
    pub warn_pass_drop_bps: u32 = 50,
    pub max_latency_increase_bps: u32 = 2000,
    pub warn_latency_increase_bps: u32 = 1000,
    pub max_cost_increase_bps: u32 = 1500,
    pub warn_cost_increase_bps: u32 = 500,
}

pub struct RegressedCase {
    pub case_id: []u8,
    pub baseline_pass_at_k_bps: u32,
    pub candidate_pass_at_k_bps: u32,
    pub pass_drop_bps: u32,
    pub baseline_score_bps: u32,
    pub candidate_score_bps: u32,
    pub score_drop_bps: u32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.case_id.len > 0) {
            alloc.free(_.case_id);
            _.case_id = &.{};
        }
    }
}

pub struct RegressionReport {
    pub baseline_run_id: []u8,
    pub candidate_run_id: []u8,
    pub verdict: RegressionVerdict,
    pub k: u32,
    pub baseline_pass_at_k_bps: u32,
    pub candidate_pass_at_k_bps: u32,
    pub pass_delta_bps: i32,
    pub baseline_p95_latency_ms: u64,
    pub candidate_p95_latency_ms: u64,
    pub latency_increase_bps: i32,
    pub baseline_avg_tokens: f64,
    pub candidate_avg_tokens: f64,
    pub cost_increase_bps: i32,
    pub regressed_cases: []RegressedCase,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.baseline_run_id.len > 0) alloc.free(_.baseline_run_id);
        if (_.candidate_run_id.len > 0) alloc.free(_.candidate_run_id);
        let i: usize = 0;
        while (i < _.regressed_cases.len) {
            _.regressed_cases[i].deinit(alloc);
            i += 1;
        }
        if (_.regressed_cases.len > 0) alloc.free(_.regressed_cases);
        _.baseline_run_id = &.{};
        _.candidate_run_id = &.{};
        _.regressed_cases = &.{};
    }
}

pub struct EvalArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub zstd_level: i32,
    pub compressed_payload: []const u8,
}

pub struct EvalArchive {
    pub bytes: []u8,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio: f64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub suite_count: usize,
    pub run_count: usize,
    pub trial_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            alloc.free(_.bytes);
            _.bytes = &.{};
        }
    }
}

pub struct RestoreReport {
    pub suites_restored: usize,
    pub runs_restored: usize,
    pub trials_restored: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
}

pub struct HubStats {
    pub global_suite_count: usize,
    pub private_suite_count: usize,
    pub total_case_count: usize,
    pub total_run_count: usize,
    pub total_trial_count: usize,
}

// ============================================================================
// 2. Exact Unbiased Pass@k Estimator (Codex / HumanEval)
// ============================================================================

/// Exact unbiased estimator for pass@k:
///   pass@k = 1 - C(n - c, k) / C(n, k)
///          = 1 - prod_{i=0..k-1} (n - c - i) / (n - i)
/// Uses log-space accumulation to prevent factorial overflow and preserve
/// double-precision accuracy even for large n and k.
pub fn computePassAtK(n: u32, c: u32, k: u32): f64! {
    if (n == 0 || k == 0 || k > n || c > n) {
        return EvalError.InvalidPassAtK;
    }
    if (c == 0) {
        return 0.0;
    }
    if ((n - c) < k) {
        return 1.0;
    }

    let log_fail_prob: f64 = 0.0;
    let i: u32 = 0;
    while (i < k) {
        const num = (n - c - i) as f64;
        const den = (n - i) as f64;
        log_fail_prob += @log(num / den);
        i += 1;
    }
    const fail_prob = @exp(log_fail_prob);
    let pass_prob = 1.0 - fail_prob;
    if (pass_prob < 0.0) pass_prob = 0.0;
    if (pass_prob > 1.0) pass_prob = 1.0;
    return pass_prob;
}

pub fn probToBps(prob: f64): u32 {
    if (prob <= 0.0) return 0;
    if (prob >= 1.0) return BPS_SCALE;
    const scaled = @round(prob * (BPS_SCALE as f64));
    if (scaled <= 0.0) return 0;
    if (scaled >= (BPS_SCALE as f64)) return BPS_SCALE;
    return scaled as u32;
}

// ============================================================================
// 3. Internal Owned Storage Types
// ============================================================================

struct StoredAssertion {
    kind: AssertionKind,
    weight_bps: u32,
    expected_text: []u8,
    expected_tools: std.ArrayListUnmanaged([]u8),
    max_value: u64,
    required: bool,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.expected_text.len > 0) alloc.free(_.expected_text);
        freeStringList(alloc, &_.expected_tools);
        _.expected_text = &.{};
    }
}

struct StoredEvalCase {
    case_id: []u8,
    input_prompt: []u8,
    category: []u8,
    pass_threshold_bps: u32,
    assertions: std.ArrayListUnmanaged(StoredAssertion),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.case_id.len > 0) alloc.free(_.case_id);
        if (_.input_prompt.len > 0) alloc.free(_.input_prompt);
        if (_.category.len > 0) alloc.free(_.category);
        let i: usize = 0;
        while (i < _.assertions.items.len) {
            _.assertions.items[i].deinit(alloc);
            i += 1;
        }
        _.assertions.deinit(alloc);
        _.assertions = .empty;
        _.case_id = &.{};
        _.input_prompt = &.{};
        _.category = &.{};
    }
}

struct StoredEvalSuite {
    suite_id: []u8,
    owner_tenant_id: []u8,
    title: []u8,
    description: []u8,
    cases: std.ArrayListUnmanaged(StoredEvalCase),
    case_index: std.StringHashMapUnmanaged(usize),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.suite_id.len > 0) alloc.free(_.suite_id);
        if (_.owner_tenant_id.len > 0) alloc.free(_.owner_tenant_id);
        if (_.title.len > 0) alloc.free(_.title);
        if (_.description.len > 0) alloc.free(_.description);
        let it = _.case_index.keyIterator();
        while (k_ptr := it.next()) {
            alloc.free(k_ptr.*);
        }
        _.case_index.deinit(alloc);
        _.case_index = .empty;

        let i: usize = 0;
        while (i < _.cases.items.len) {
            _.cases.items[i].deinit(alloc);
            i += 1;
        }
        _.cases.deinit(alloc);
        _.cases = .empty;

        _.suite_id = &.{};
        _.owner_tenant_id = &.{};
        _.title = &.{};
        _.description = &.{};
    }

    fn isGlobal(): bool {
        return _.owner_tenant_id.len == 0;
    }
}

struct StoredTrial {
    case_id: []u8,
    trial_index: u32,
    output_text: []u8,
    tool_calls: std.ArrayListUnmanaged([]u8),
    latency_ms: u64,
    prompt_tokens: u64,
    completion_tokens: u64,
    passed: bool,
    score_bps: u32,
    passed_assertions: u32,
    total_assertions: u32,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.case_id.len > 0) alloc.free(_.case_id);
        if (_.output_text.len > 0) alloc.free(_.output_text);
        freeStringList(alloc, &_.tool_calls);
        _.case_id = &.{};
        _.output_text = &.{};
    }
}

struct StoredRun {
    run_id: []u8,
    tenant_id: []u8,
    suite_id: []u8,
    suite_key: []u8,
    model_id: []u8,
    prompt_version: []u8,
    created_at_ms: i64,
    trials: std.ArrayListUnmanaged(StoredTrial),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.run_id.len > 0) alloc.free(_.run_id);
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        if (_.suite_id.len > 0) alloc.free(_.suite_id);
        if (_.suite_key.len > 0) alloc.free(_.suite_key);
        if (_.model_id.len > 0) alloc.free(_.model_id);
        if (_.prompt_version.len > 0) alloc.free(_.prompt_version);
        let i: usize = 0;
        while (i < _.trials.items.len) {
            _.trials.items[i].deinit(alloc);
            i += 1;
        }
        _.trials.deinit(alloc);
        _.trials = .empty;
        _.run_id = &.{};
        _.tenant_id = &.{};
        _.suite_id = &.{};
        _.suite_key = &.{};
        _.model_id = &.{};
        _.prompt_version = &.{};
    }
}

// ============================================================================
// 4. Low-Level Helpers (FNV-1a, Binary Codec, Sorting, Assertions)
// ============================================================================

fn validateZstdLevel(level: i32): void! {
    if (level < 1 || level > 22) {
        return EvalError.InvalidZstdLevel;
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

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    if (s.len == 0) {
        return &.{};
    }
    return alloc.dupe(u8, s) catch return EvalError.OutOfMemory;
}

fn freeStringList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged([]u8)) {
    let i: usize = 0;
    while (i < list.items.len) {
        if (list.items[i].len > 0) {
            alloc.free(list.items[i]);
        }
        i += 1;
    }
    list.deinit(alloc);
    list.* = .empty;
}

fn cloneStringList(alloc: std.mem.Allocator, items: []const []const u8): std.ArrayListUnmanaged([]u8)! {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer freeStringList(alloc, &out);
    let i: usize = 0;
    while (i < items.len) {
        const copy = dupSlice(alloc, items[i])?;
        out.append(alloc, copy) catch {
            if (copy.len > 0) alloc.free(copy);
            return EvalError.OutOfMemory;
        };
        i += 1;
    }
    return out;
}

fn makeScopedKey(alloc: std.mem.Allocator, tenant_id: []const u8, id: []const u8): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, tenant_id) catch return EvalError.OutOfMemory;
    out.append(alloc, 0x1F) catch return EvalError.OutOfMemory;
    out.appendSlice(alloc, id) catch return EvalError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return EvalError.OutOfMemory;
}

fn writeU32LE(buf: []u8, offset: usize, v: u32) {
    buf[offset + 0] = (v & 0xFF) as u8;
    buf[offset + 1] = ((v >> 8) & 0xFF) as u8;
    buf[offset + 2] = ((v >> 16) & 0xFF) as u8;
    buf[offset + 3] = ((v >> 24) & 0xFF) as u8;
}

fn readU32LE(buf: []const u8, offset: usize): u32 {
    return (buf[offset + 0] as u32) |
        ((buf[offset + 1] as u32) << 8) |
        ((buf[offset + 2] as u32) << 16) |
        ((buf[offset + 3] as u32) << 24);
}

fn writeI32LE(buf: []u8, offset: usize, v: i32) {
    writeU32LE(buf, offset, @bitCast(v));
}

fn readI32LE(buf: []const u8, offset: usize): i32 {
    return @bitCast(readU32LE(buf, offset));
}

fn writeU64LE(buf: []u8, offset: usize, v: u64) {
    buf[offset + 0] = (v & 0xFF) as u8;
    buf[offset + 1] = ((v >> 8) & 0xFF) as u8;
    buf[offset + 2] = ((v >> 16) & 0xFF) as u8;
    buf[offset + 3] = ((v >> 24) & 0xFF) as u8;
    buf[offset + 4] = ((v >> 32) & 0xFF) as u8;
    buf[offset + 5] = ((v >> 40) & 0xFF) as u8;
    buf[offset + 6] = ((v >> 48) & 0xFF) as u8;
    buf[offset + 7] = ((v >> 56) & 0xFF) as u8;
}

fn readU64LE(buf: []const u8, offset: usize): u64 {
    return (buf[offset + 0] as u64) |
        ((buf[offset + 1] as u64) << 8) |
        ((buf[offset + 2] as u64) << 16) |
        ((buf[offset + 3] as u64) << 24) |
        ((buf[offset + 4] as u64) << 32) |
        ((buf[offset + 5] as u64) << 40) |
        ((buf[offset + 6] as u64) << 48) |
        ((buf[offset + 7] as u64) << 56);
}

fn appendU8(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    out.append(alloc, v) catch return EvalError.OutOfMemory;
}

fn appendU32LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    writeU32LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return EvalError.OutOfMemory;
}

fn appendU64LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    writeU64LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return EvalError.OutOfMemory;
}

fn appendI64LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    appendU64LE(out, alloc, @bitCast(v))?;
}

fn appendStr(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    if (s.len > 0xFFFF_FFFF) return EvalError.InvalidArchive;
    appendU32LE(out, alloc, s.len as u32)?;
    if (s.len > 0) {
        out.appendSlice(alloc, s) catch return EvalError.OutOfMemory;
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return EvalError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return EvalError.InvalidArchive;
        const v = readU32LE(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return EvalError.InvalidArchive;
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
        if (_.pos + len > _.data.len) return EvalError.InvalidArchive;
        const slice = _.data[_.pos..(_.pos + len)];
        _.pos += len;
        return slice;
    }
}

fn sortU64Ascending(values: []u64) {
    // Shell sort: O(n log n) typical, zero allocations, deterministic
    let gap: usize = values.len / 2;
    while (gap > 0) {
        let i: usize = gap;
        while (i < values.len) {
            const temp = values[i];
            let j: usize = i;
            while (j >= gap && values[j - gap] > temp) {
                values[j] = values[j - gap];
                j -= gap;
            }
            values[j] = temp;
            i += 1;
        }
        gap /= 2;
    }
}

fn computePercentileU64(sorted: []const u64, pct_num: usize, pct_den: usize): u64 {
    if (sorted.len == 0) return 0;
    // Nearest-rank percentile: ceil(p * N) - 1
    const raw_rank = (sorted.len * pct_num + pct_den - 1) / pct_den;
    const idx = if (raw_rank == 0) 0 else if (raw_rank > sorted.len) sorted.len - 1 else raw_rank - 1;
    return sorted[idx];
}

fn evalSingleAssertion(
    rule: *const StoredAssertion,
    output_text: []const u8,
    tool_calls: []const []const u8,
    latency_ms: u64,
    total_tokens: u64,
): bool {
    return switch (rule.kind) {
        .ExactMatch => std.mem.eql(u8, output_text, rule.expected_text),
        .ContainsSubstring => std.mem.indexOf(u8, output_text, rule.expected_text) != null,
        .NotContains => std.mem.indexOf(u8, output_text, rule.expected_text) == null,
        .ToolSequenceMatch => {
            if (tool_calls.len != rule.expected_tools.items.len) {
                return false;
            }
            let i: usize = 0;
            while (i < tool_calls.len) {
                if (!std.mem.eql(u8, tool_calls[i], rule.expected_tools.items[i])) {
                    return false;
                }
                i += 1;
            }
            return true;
        },
        .MaxLatencyMs => latency_ms <= rule.max_value,
        .MaxTokens => total_tokens <= rule.max_value,
    };
}

fn evaluateCaseAssertions(
    eval_case: *const StoredEvalCase,
    input: EvalTrialInput,
): TrialEvalResult {
    const total_tokens = input.prompt_tokens + input.completion_tokens;
    const total_assertions = eval_case.assertions.items.len as u32;

    let passed_assertions: u32 = 0;
    let earned_weight: u64 = 0;
    let total_weight: u64 = 0;
    let all_required_passed = true;

    let i: usize = 0;
    while (i < eval_case.assertions.items.len) {
        const rule = &eval_case.assertions.items[i];
        total_weight += rule.weight_bps as u64;
        const ok = evalSingleAssertion(
            rule,
            input.output_text,
            input.tool_calls,
            input.latency_ms,
            total_tokens,
        );
        if (ok) {
            passed_assertions += 1;
            earned_weight += rule.weight_bps as u64;
        } else if (rule.required) {
            all_required_passed = false;
        }
        i += 1;
    }

    const score_bps: u32 = if (total_weight == 0)
        BPS_SCALE
    else
        (((earned_weight * (BPS_SCALE as u64)) + (total_weight / 2)) / total_weight) as u32;

    const passed = all_required_passed && score_bps >= eval_case.pass_threshold_bps;

    return TrialEvalResult {
        trial_index: input.trial_index,
        passed: passed,
        score_bps: score_bps,
        passed_assertions: passed_assertions,
        total_assertions: total_assertions,
        latency_ms: input.latency_ms,
        total_tokens: total_tokens,
    };
}

fn assertionKindFromU8(raw: u8): AssertionKind! {
    return switch (raw) {
        0 => .ExactMatch,
        1 => .ContainsSubstring,
        2 => .NotContains,
        3 => .ToolSequenceMatch,
        4 => .MaxLatencyMs,
        5 => .MaxTokens,
        else => EvalError.InvalidArchive,
    };
}

// ============================================================================
// 5. Archive Header Inspector & Markdown Scorecard Formatter
// ============================================================================

pub fn inspectArchiveHeader(archive_bytes: []const u8): EvalArchiveHeader! {
    if (archive_bytes.len < EVL_HEADER_SIZE) {
        return EvalError.InvalidArchive;
    }
    if (!std.mem.eql(u8, archive_bytes[0..4], EVL_MAGIC)) {
        return EvalError.InvalidArchive;
    }
    const version = archive_bytes[4];
    if (version != EVL_VERSION) {
        return EvalError.UnsupportedArchiveVersion;
    }
    const flags = archive_bytes[5];
    if ((flags & EVL_FLAG_ZSTD) == 0) {
        return EvalError.InvalidArchive;
    }

    const raw_size = readU32LE(archive_bytes, 8);
    const compressed_size = readU32LE(archive_bytes, 12);
    const raw_checksum = readU64LE(archive_bytes, 16);
    const frame_checksum = readU64LE(archive_bytes, 24);
    const zstd_level = readI32LE(archive_bytes, 32);

    if (EVL_HEADER_SIZE + (compressed_size as usize) != archive_bytes.len) {
        return EvalError.InvalidArchive;
    }

    let computed = fnv1a64Update(FNV_OFFSET_BASIS, archive_bytes[0..24]);
    computed = fnv1a64Update(computed, archive_bytes[32..EVL_HEADER_SIZE]);
    computed = fnv1a64Update(computed, archive_bytes[EVL_HEADER_SIZE..archive_bytes.len]);
    if (computed != frame_checksum) {
        return EvalError.ChecksumMismatch;
    }

    return EvalArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
        zstd_level: zstd_level,
        compressed_payload: archive_bytes[EVL_HEADER_SIZE..archive_bytes.len],
    };
}

fn appendBpsPercent(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, bps: u32): void! {
    const whole = bps / 100;
    const frac = bps % 100;
    const s = std.fmt.allocPrint(alloc, "{d}.{d:0>2}%", .{ whole, frac }) catch return EvalError.OutOfMemory;
    defer alloc.free(s);
    out.appendSlice(alloc, s) catch return EvalError.OutOfMemory;
}

/// Renders a human- and CI-friendly Markdown scorecard for an `EvalRunReport`.
pub fn exportMarkdownScorecard(
    report: *const EvalRunReport,
    alloc: std.mem.Allocator,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const header = std.fmt.allocPrint(
        alloc,
        "# Agent Evaluation Scorecard: `{s}`\n\n- **Tenant**: `{s}`\n- **Suite**: `{s}`\n- **Model**: `{s}`\n- **Prompt Version**: `{s}`\n- **Cases / Trials**: {d} cases / {d} trials\n\n## Summary Metrics\n\n| Metric | Value |\n| --- | --- |\n| Pass@1 | ",
        .{
            report.run_id,
            report.tenant_id,
            report.suite_id,
            report.model_id,
            report.prompt_version,
            report.total_cases,
            report.total_trials,
        },
    ) catch return EvalError.OutOfMemory;
    defer alloc.free(header);
    out.appendSlice(alloc, header) catch return EvalError.OutOfMemory;

    appendBpsPercent(&out, alloc, report.pass_at_1_bps)?;
    const p1_tail = std.fmt.allocPrint(alloc, " ({d} bps) |\n| Pass@{d} | ", .{ report.pass_at_1_bps, report.k }) catch return EvalError.OutOfMemory;
    defer alloc.free(p1_tail);
    out.appendSlice(alloc, p1_tail) catch return EvalError.OutOfMemory;

    appendBpsPercent(&out, alloc, report.pass_at_k_bps)?;
    const pk_tail = std.fmt.allocPrint(alloc, " ({d} bps) |\n| Avg Score | ", .{report.pass_at_k_bps}) catch return EvalError.OutOfMemory;
    defer alloc.free(pk_tail);
    out.appendSlice(alloc, pk_tail) catch return EvalError.OutOfMemory;

    appendBpsPercent(&out, alloc, report.avg_score_bps)?;
    const avg_tokens_int = @round(report.avg_tokens) as u64;
    const lat_block = std.fmt.allocPrint(
        alloc,
        " ({d} bps) |\n| P50 Latency | {d} ms |\n| P95 Latency | {d} ms |\n| Avg Tokens | {d} |\n\n## Per-Case Breakdown\n\n| Case ID | Passed / Trials | Pass@1 | Pass@{d} | Avg Score | Avg Latency (ms) | Avg Tokens |\n| --- | --- | --- | --- | --- | --- | --- |\n",
        .{
            report.avg_score_bps,
            report.p50_latency_ms,
            report.p95_latency_ms,
            avg_tokens_int,
            report.k,
        },
    ) catch return EvalError.OutOfMemory;
    defer alloc.free(lat_block);
    out.appendSlice(alloc, lat_block) catch return EvalError.OutOfMemory;

    let i: usize = 0;
    while (i < report.case_summaries.len) {
        const cs = &report.case_summaries[i];
        const row_prefix = std.fmt.allocPrint(alloc, "| `{s}` | {d}/{d} | ", .{ cs.case_id, cs.passed_c, cs.trials_n }) catch return EvalError.OutOfMemory;
        defer alloc.free(row_prefix);
        out.appendSlice(alloc, row_prefix) catch return EvalError.OutOfMemory;

        appendBpsPercent(&out, alloc, cs.pass_at_1_bps)?;
        out.appendSlice(alloc, " | ") catch return EvalError.OutOfMemory;
        appendBpsPercent(&out, alloc, cs.pass_at_k_bps)?;
        out.appendSlice(alloc, " | ") catch return EvalError.OutOfMemory;
        appendBpsPercent(&out, alloc, cs.avg_score_bps)?;

        const row_suffix = std.fmt.allocPrint(alloc, " | {d} | {d} |\n", .{ cs.avg_latency_ms, cs.avg_tokens }) catch return EvalError.OutOfMemory;
        defer alloc.free(row_suffix);
        out.appendSlice(alloc, row_suffix) catch return EvalError.OutOfMemory;
        i += 1;
    }

    return out.toOwnedSlice(alloc) catch return EvalError.OutOfMemory;
}

// ============================================================================
// 6. Multi-Tenant EvalSuiteHub (Deterministic ~init / deinit RAII)
// ============================================================================

pub struct EvalSuiteHub {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    suites: std.ArrayListUnmanaged(StoredEvalSuite),
    suite_index: std.StringHashMapUnmanaged(usize),
    runs: std.ArrayListUnmanaged(StoredRun),
    run_index: std.StringHashMapUnmanaged(usize),

    pub static fn init(alloc: std.mem.Allocator): EvalSuiteHub {
        return EvalSuiteHub {
            alloc: alloc,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            suites: .empty,
            suite_index: .empty,
            runs: .empty,
            run_index: .empty,
        };
    }

    pub static fn initWithOptions(
        alloc: std.mem.Allocator,
        zstd_level: i32,
        max_archive_bytes: usize,
    ): EvalSuiteHub! {
        validateZstdLevel(zstd_level)?;
        let hub = EvalSuiteHub.init(alloc);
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
        let sit = _.suite_index.keyIterator();
        while (k_ptr := sit.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.suite_index.deinit(_.alloc);
        _.suite_index = .empty;

        let i: usize = 0;
        while (i < _.suites.items.len) {
            _.suites.items[i].deinit(_.alloc);
            i += 1;
        }
        _.suites.deinit(_.alloc);
        _.suites = .empty;

        let rit = _.run_index.keyIterator();
        while (k_ptr := rit.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.run_index.deinit(_.alloc);
        _.run_index = .empty;

        let r: usize = 0;
        while (r < _.runs.items.len) {
            _.runs.items[r].deinit(_.alloc);
            r += 1;
        }
        _.runs.deinit(_.alloc);
        _.runs = .empty;
    }

    // ------------------------------------------------------------------------
    // 6.1 Suite & Case Registration (Global Read-Only + Tenant Private)
    // ------------------------------------------------------------------------

    pub fn createSuite(*_, spec: EvalSuiteSpec): usize! {
        if (spec.suite_id.len == 0) return EvalError.EmptySuiteId;

        const key = makeScopedKey(_.alloc, spec.owner_tenant_id, spec.suite_id)?;
        errdefer _.alloc.free(key);

        if (_.suite_index.contains(key)) {
            return EvalError.DuplicateSuite;
        }

        const suite_id_copy = dupSlice(_.alloc, spec.suite_id)?;
        errdefer if (suite_id_copy.len > 0) _.alloc.free(suite_id_copy);

        const owner_copy = dupSlice(_.alloc, spec.owner_tenant_id)?;
        errdefer if (owner_copy.len > 0) _.alloc.free(owner_copy);

        const title_copy = dupSlice(_.alloc, spec.title)?;
        errdefer if (title_copy.len > 0) _.alloc.free(title_copy);

        const desc_copy = dupSlice(_.alloc, spec.description)?;
        errdefer if (desc_copy.len > 0) _.alloc.free(desc_copy);

        const new_idx = _.suites.items.len;
        _.suites.append(_.alloc, StoredEvalSuite {
            suite_id: suite_id_copy,
            owner_tenant_id: owner_copy,
            title: title_copy,
            description: desc_copy,
            cases: .empty,
            case_index: .empty,
        }) catch return EvalError.OutOfMemory;

        _.suite_index.put(_.alloc, key, new_idx) catch {
            let popped = _.suites.pop().?;
            popped.deinit(_.alloc);
            return EvalError.OutOfMemory;
        };

        return new_idx;
    }

    /// Convenience helper to register a global read-only benchmark suite (`owner_tenant_id == ""`).
    pub fn registerGlobalSuite(*_, suite_id: []const u8, title: []const u8, description: []const u8): usize! {
        return _.createSuite(EvalSuiteSpec {
            suite_id: suite_id,
            owner_tenant_id: "",
            title: title,
            description: description,
        });
    }

    /// Convenience helper to register a tenant-private benchmark suite.
    pub fn createTenantSuite(*_, tenant_id: []const u8, suite_id: []const u8, title: []const u8, description: []const u8): usize! {
        if (tenant_id.len == 0) return EvalError.EmptyTenantId;
        return _.createSuite(EvalSuiteSpec {
            suite_id: suite_id,
            owner_tenant_id: tenant_id,
            title: title,
            description: description,
        });
    }

    fn resolveWritableSuiteIdx(caller_tenant_id: []const u8, suite_id: []const u8): usize! {
        if (suite_id.len == 0) return EvalError.EmptySuiteId;
        const key = makeScopedKey(_.alloc, caller_tenant_id, suite_id)?;
        defer _.alloc.free(key);

        if (idx := _.suite_index.get(key)) {
            return idx;
        }

        // If a tenant attempts to mutate a global suite or another tenant's suite, deny access.
        if (caller_tenant_id.len > 0) {
            const global_key = makeScopedKey(_.alloc, "", suite_id)?;
            defer _.alloc.free(global_key);
            if (_.suite_index.contains(global_key)) {
                return EvalError.TenantAccessDenied;
            }
            let i: usize = 0;
            while (i < _.suites.items.len) {
                if (std.mem.eql(u8, _.suites.items[i].suite_id, suite_id)) {
                    return EvalError.TenantAccessDenied;
                }
                i += 1;
            }
        }
        return EvalError.SuiteNotFound;
    }

    fn resolveReadableSuiteIdx(tenant_id: []const u8, suite_id: []const u8): usize! {
        if (tenant_id.len == 0) return EvalError.EmptyTenantId;
        if (suite_id.len == 0) return EvalError.EmptySuiteId;

        // 1. Prefer tenant's own private suite
        const priv_key = makeScopedKey(_.alloc, tenant_id, suite_id)?;
        defer _.alloc.free(priv_key);
        if (idx := _.suite_index.get(priv_key)) {
            return idx;
        }

        // 2. Fallback to shared global read-only suite
        const glob_key = makeScopedKey(_.alloc, "", suite_id)?;
        defer _.alloc.free(glob_key);
        if (idx := _.suite_index.get(glob_key)) {
            return idx;
        }

        // 3. Check if it exists under another tenant -> TenantAccessDenied
        let i: usize = 0;
        while (i < _.suites.items.len) {
            if (std.mem.eql(u8, _.suites.items[i].suite_id, suite_id)) {
                return EvalError.TenantAccessDenied;
            }
            i += 1;
        }
        return EvalError.SuiteNotFound;
    }

    pub fn addCase(*_, caller_tenant_id: []const u8, suite_id: []const u8, spec: EvalCaseSpec): usize! {
        if (spec.case_id.len == 0) return EvalError.EmptyCaseId;
        if (spec.assertions.len == 0) return EvalError.InvalidAssertion;
        if (spec.pass_threshold_bps > BPS_SCALE) return EvalError.InvalidThreshold;

        const s_idx = _.resolveWritableSuiteIdx(caller_tenant_id, suite_id)?;
        let suite = &_.suites.items[s_idx];

        if (suite.case_index.contains(spec.case_id)) {
            return EvalError.DuplicateCase;
        }

        let stored_assertions: std.ArrayListUnmanaged(StoredAssertion) = .empty;
        errdefer {
            let ai: usize = 0;
            while (ai < stored_assertions.items.len) {
                stored_assertions.items[ai].deinit(_.alloc);
                ai += 1;
            }
            stored_assertions.deinit(_.alloc);
        }

        let total_weight: u64 = 0;
        let a: usize = 0;
        while (a < spec.assertions.len) {
            const rule = spec.assertions[a];
            if (rule.weight_bps == 0) return EvalError.InvalidWeight;
            if ((rule.kind == .ContainsSubstring || rule.kind == .NotContains) && rule.expected_text.len == 0) {
                return EvalError.InvalidAssertion;
            }
            total_weight += rule.weight_bps as u64;

            const text_copy = dupSlice(_.alloc, rule.expected_text)?;
            errdefer if (text_copy.len > 0) _.alloc.free(text_copy);

            let tools_copy = cloneStringList(_.alloc, rule.expected_tools)?;
            errdefer freeStringList(_.alloc, &tools_copy);

            stored_assertions.append(_.alloc, StoredAssertion {
                kind: rule.kind,
                weight_bps: rule.weight_bps,
                expected_text: text_copy,
                expected_tools: tools_copy,
                max_value: rule.max_value,
                required: rule.required,
            }) catch return EvalError.OutOfMemory;
            a += 1;
        }
        if (total_weight == 0) return EvalError.InvalidWeight;

        const case_id_copy = dupSlice(_.alloc, spec.case_id)?;
        errdefer if (case_id_copy.len > 0) _.alloc.free(case_id_copy);

        const prompt_copy = dupSlice(_.alloc, spec.input_prompt)?;
        errdefer if (prompt_copy.len > 0) _.alloc.free(prompt_copy);

        const cat_copy = dupSlice(_.alloc, spec.category)?;
        errdefer if (cat_copy.len > 0) _.alloc.free(cat_copy);

        const key_copy = dupSlice(_.alloc, spec.case_id)?;
        errdefer if (key_copy.len > 0) _.alloc.free(key_copy);

        const new_c_idx = suite.cases.items.len;
        suite.cases.append(_.alloc, StoredEvalCase {
            case_id: case_id_copy,
            input_prompt: prompt_copy,
            category: cat_copy,
            pass_threshold_bps: spec.pass_threshold_bps,
            assertions: stored_assertions,
        }) catch return EvalError.OutOfMemory;

        suite.case_index.put(_.alloc, key_copy, new_c_idx) catch {
            let popped = suite.cases.pop().?;
            popped.deinit(_.alloc);
            return EvalError.OutOfMemory;
        };

        return new_c_idx;
    }

    // ------------------------------------------------------------------------
    // 6.2 Evaluation Runs & Trial Recording
    // ------------------------------------------------------------------------

    pub fn startRun(*_, spec: EvalRunSpec): usize! {
        if (spec.run_id.len == 0) return EvalError.EmptyRunId;
        if (spec.tenant_id.len == 0) return EvalError.EmptyTenantId;
        if (spec.suite_id.len == 0) return EvalError.EmptySuiteId;
        if (spec.model_id.len == 0) return EvalError.EmptyModelId;
        if (spec.prompt_version.len == 0) return EvalError.EmptyPromptVersion;

        const s_idx = _.resolveReadableSuiteIdx(spec.tenant_id, spec.suite_id)?;
        const suite = &_.suites.items[s_idx];
        if (suite.cases.items.len == 0) return EvalError.NoCasesInSuite;

        const run_key = makeScopedKey(_.alloc, spec.tenant_id, spec.run_id)?;
        errdefer _.alloc.free(run_key);
        if (_.run_index.contains(run_key)) {
            return EvalError.DuplicateRun;
        }

        const suite_key = makeScopedKey(_.alloc, suite.owner_tenant_id, suite.suite_id)?;
        errdefer _.alloc.free(suite_key);

        const run_id_copy = dupSlice(_.alloc, spec.run_id)?;
        errdefer if (run_id_copy.len > 0) _.alloc.free(run_id_copy);

        const tenant_id_copy = dupSlice(_.alloc, spec.tenant_id)?;
        errdefer if (tenant_id_copy.len > 0) _.alloc.free(tenant_id_copy);

        const suite_id_copy = dupSlice(_.alloc, spec.suite_id)?;
        errdefer if (suite_id_copy.len > 0) _.alloc.free(suite_id_copy);

        const model_id_copy = dupSlice(_.alloc, spec.model_id)?;
        errdefer if (model_id_copy.len > 0) _.alloc.free(model_id_copy);

        const pv_copy = dupSlice(_.alloc, spec.prompt_version)?;
        errdefer if (pv_copy.len > 0) _.alloc.free(pv_copy);

        const new_r_idx = _.runs.items.len;
        _.runs.append(_.alloc, StoredRun {
            run_id: run_id_copy,
            tenant_id: tenant_id_copy,
            suite_id: suite_id_copy,
            suite_key: suite_key,
            model_id: model_id_copy,
            prompt_version: pv_copy,
            created_at_ms: spec.created_at_ms,
            trials: .empty,
        }) catch return EvalError.OutOfMemory;

        _.run_index.put(_.alloc, run_key, new_r_idx) catch {
            let popped = _.runs.pop().?;
            popped.deinit(_.alloc);
            return EvalError.OutOfMemory;
        };

        return new_r_idx;
    }

    fn resolveRunIdx(tenant_id: []const u8, run_id: []const u8): usize! {
        if (tenant_id.len == 0) return EvalError.EmptyTenantId;
        if (run_id.len == 0) return EvalError.EmptyRunId;

        const key = makeScopedKey(_.alloc, tenant_id, run_id)?;
        defer _.alloc.free(key);
        if (idx := _.run_index.get(key)) {
            return idx;
        }

        let i: usize = 0;
        while (i < _.runs.items.len) {
            if (std.mem.eql(u8, _.runs.items[i].run_id, run_id)) {
                return EvalError.TenantAccessDenied;
            }
            i += 1;
        }
        return EvalError.RunNotFound;
    }

    pub fn recordTrial(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        input: EvalTrialInput,
    ): TrialEvalResult! {
        if (input.case_id.len == 0) return EvalError.EmptyCaseId;
        const r_idx = _.resolveRunIdx(tenant_id, run_id)?;
        const run = &_.runs.items[r_idx];
        const s_idx = _.suite_index.get(run.suite_key) orelse return EvalError.SuiteNotFound;
        const suite = &_.suites.items[s_idx];
        const c_idx = suite.case_index.get(input.case_id) orelse return EvalError.CaseNotFound;
        const eval_case = &suite.cases.items[c_idx];

        const res = evaluateCaseAssertions(eval_case, input);

        const case_id_copy = dupSlice(_.alloc, input.case_id)?;
        errdefer if (case_id_copy.len > 0) _.alloc.free(case_id_copy);

        const out_copy = dupSlice(_.alloc, input.output_text)?;
        errdefer if (out_copy.len > 0) _.alloc.free(out_copy);

        let tools_copy = cloneStringList(_.alloc, input.tool_calls)?;
        errdefer freeStringList(_.alloc, &tools_copy);

        _.runs.items[r_idx].trials.append(_.alloc, StoredTrial {
            case_id: case_id_copy,
            trial_index: input.trial_index,
            output_text: out_copy,
            tool_calls: tools_copy,
            latency_ms: input.latency_ms,
            prompt_tokens: input.prompt_tokens,
            completion_tokens: input.completion_tokens,
            passed: res.passed,
            score_bps: res.score_bps,
            passed_assertions: res.passed_assertions,
            total_assertions: res.total_assertions,
        }) catch return EvalError.OutOfMemory;

        return res;
    }

    // ------------------------------------------------------------------------
    // 6.3 Run Aggregation & Pass@k Report
    // ------------------------------------------------------------------------

    pub fn buildRunReport(
        tenant_id: []const u8,
        run_id: []const u8,
        k: u32,
        out_alloc: std.mem.Allocator,
    ): EvalRunReport! {
        if (k == 0) return EvalError.InvalidPassAtK;
        const r_idx = _.resolveRunIdx(tenant_id, run_id)?;
        const run = &_.runs.items[r_idx];
        const s_idx = _.suite_index.get(run.suite_key) orelse return EvalError.SuiteNotFound;
        const suite = &_.suites.items[s_idx];
        const num_cases = suite.cases.items.len;
        if (num_cases == 0) return EvalError.NoCasesInSuite;

        let case_trials_n = _.alloc.alloc(u32, num_cases) catch return EvalError.OutOfMemory;
        defer _.alloc.free(case_trials_n);
        let case_passed_c = _.alloc.alloc(u32, num_cases) catch return EvalError.OutOfMemory;
        defer _.alloc.free(case_passed_c);
        let case_score_sum = _.alloc.alloc(u64, num_cases) catch return EvalError.OutOfMemory;
        defer _.alloc.free(case_score_sum);
        let case_latency_sum = _.alloc.alloc(u64, num_cases) catch return EvalError.OutOfMemory;
        defer _.alloc.free(case_latency_sum);
        let case_tokens_sum = _.alloc.alloc(u64, num_cases) catch return EvalError.OutOfMemory;
        defer _.alloc.free(case_tokens_sum);

        @memset(case_trials_n, 0);
        @memset(case_passed_c, 0);
        @memset(case_score_sum, 0);
        @memset(case_latency_sum, 0);
        @memset(case_tokens_sum, 0);

        let all_latencies: std.ArrayListUnmanaged(u64) = .empty;
        defer all_latencies.deinit(_.alloc);

        let total_tokens_all: u64 = 0;
        let total_score_all: u64 = 0;

        let t: usize = 0;
        while (t < run.trials.items.len) {
            const tr = &run.trials.items[t];
            const c_idx = suite.case_index.get(tr.case_id) orelse return EvalError.CaseNotFound;
            case_trials_n[c_idx] += 1;
            if (tr.passed) {
                case_passed_c[c_idx] += 1;
            }
            case_score_sum[c_idx] += tr.score_bps as u64;
            case_latency_sum[c_idx] += tr.latency_ms;
            const tr_tokens = tr.prompt_tokens + tr.completion_tokens;
            case_tokens_sum[c_idx] += tr_tokens;

            total_tokens_all += tr_tokens;
            total_score_all += tr.score_bps as u64;
            all_latencies.append(_.alloc, tr.latency_ms) catch return EvalError.OutOfMemory;
            t += 1;
        }

        sortU64Ascending(all_latencies.items);
        const p50_lat = computePercentileU64(all_latencies.items, 50, 100);
        const p95_lat = computePercentileU64(all_latencies.items, 95, 100);

        let summaries = out_alloc.alloc(CaseEvalSummary, num_cases) catch return EvalError.OutOfMemory;
        let built_summaries: usize = 0;
        errdefer {
            let bi: usize = 0;
            while (bi < built_summaries) {
                summaries[bi].deinit(out_alloc);
                bi += 1;
            }
            out_alloc.free(summaries);
        }

        let sum_pass_at_1: f64 = 0.0;
        let sum_pass_at_k: f64 = 0.0;

        let ci: usize = 0;
        while (ci < num_cases) {
            const n = case_trials_n[ci];
            const c = case_passed_c[ci];
            let p1: f64 = 0.0;
            let pk: f64 = 0.0;
            if (n > 0) {
                p1 = computePassAtK(n, c, 1)?;
                const eff_k = if (k <= n) k else n;
                pk = computePassAtK(n, c, eff_k)?;
            }
            sum_pass_at_1 += p1;
            sum_pass_at_k += pk;

            const avg_case_score: u32 = if (n == 0) 0 else ((case_score_sum[ci] + (n as u64) / 2) / (n as u64)) as u32;
            const avg_case_lat: u64 = if (n == 0) 0 else case_latency_sum[ci] / (n as u64);
            const avg_case_tok: u64 = if (n == 0) 0 else case_tokens_sum[ci] / (n as u64);

            const cid_copy = dupSlice(out_alloc, suite.cases.items[ci].case_id)?;
            summaries[ci] = CaseEvalSummary {
                case_id: cid_copy,
                trials_n: n,
                passed_c: c,
                pass_at_1_bps: probToBps(p1),
                pass_at_k_bps: probToBps(pk),
                avg_score_bps: avg_case_score,
                avg_latency_ms: avg_case_lat,
                avg_tokens: avg_case_tok,
            };
            built_summaries += 1;
            ci += 1;
        }

        const macro_p1 = sum_pass_at_1 / (num_cases as f64);
        const macro_pk = sum_pass_at_k / (num_cases as f64);
        const total_trials = run.trials.items.len;
        const avg_score_bps: u32 = if (total_trials == 0)
            0
        else
            ((total_score_all + (total_trials as u64) / 2) / (total_trials as u64)) as u32;
        const avg_tokens: f64 = if (total_trials == 0)
            0.0
        else
            (total_tokens_all as f64) / (total_trials as f64);

        const run_id_out = dupSlice(out_alloc, run.run_id)?;
        errdefer if (run_id_out.len > 0) out_alloc.free(run_id_out);
        const tenant_id_out = dupSlice(out_alloc, run.tenant_id)?;
        errdefer if (tenant_id_out.len > 0) out_alloc.free(tenant_id_out);
        const suite_id_out = dupSlice(out_alloc, run.suite_id)?;
        errdefer if (suite_id_out.len > 0) out_alloc.free(suite_id_out);
        const model_id_out = dupSlice(out_alloc, run.model_id)?;
        errdefer if (model_id_out.len > 0) out_alloc.free(model_id_out);
        const pv_out = dupSlice(out_alloc, run.prompt_version)?;
        errdefer if (pv_out.len > 0) out_alloc.free(pv_out);

        return EvalRunReport {
            run_id: run_id_out,
            tenant_id: tenant_id_out,
            suite_id: suite_id_out,
            model_id: model_id_out,
            prompt_version: pv_out,
            k: k,
            total_cases: num_cases,
            total_trials: total_trials,
            pass_at_1: macro_p1,
            pass_at_k: macro_pk,
            pass_at_1_bps: probToBps(macro_p1),
            pass_at_k_bps: probToBps(macro_pk),
            avg_score_bps: avg_score_bps,
            p50_latency_ms: p50_lat,
            p95_latency_ms: p95_lat,
            avg_tokens: avg_tokens,
            case_summaries: summaries,
        };
    }

    // ------------------------------------------------------------------------
    // 6.4 Release Regression Gate (`compareRuns`)
    // ------------------------------------------------------------------------

    pub fn compareRuns(
        tenant_id: []const u8,
        baseline_run_id: []const u8,
        candidate_run_id: []const u8,
        policy: RegressionPolicy,
        out_alloc: std.mem.Allocator,
    ): RegressionReport! {
        if (policy.k == 0) return EvalError.InvalidPassAtK;

        let base_rep = _.buildRunReport(tenant_id, baseline_run_id, policy.k, _.alloc)?;
        defer base_rep.deinit(_.alloc);

        let cand_rep = _.buildRunReport(tenant_id, candidate_run_id, policy.k, _.alloc)?;
        defer cand_rep.deinit(_.alloc);

        if (!std.mem.eql(u8, base_rep.suite_id, cand_rep.suite_id)) {
            return EvalError.SuiteMismatch;
        }

        const pass_delta_bps: i32 = (cand_rep.pass_at_k_bps as i32) - (base_rep.pass_at_k_bps as i32);
        const pass_drop_bps: u32 = if (base_rep.pass_at_k_bps > cand_rep.pass_at_k_bps)
            base_rep.pass_at_k_bps - cand_rep.pass_at_k_bps
        else
            0;

        const lat_increase_bps: i32 = if (base_rep.p95_latency_ms == 0)
            (if (cand_rep.p95_latency_ms > 0) BPS_SCALE as i32 else 0)
        else
            ((((cand_rep.p95_latency_ms as f64) - (base_rep.p95_latency_ms as f64)) / (base_rep.p95_latency_ms as f64)) * (BPS_SCALE as f64)) as i32;

        const cost_increase_bps: i32 = if (base_rep.avg_tokens <= 0.0)
            (if (cand_rep.avg_tokens > 0.0) BPS_SCALE as i32 else 0)
        else
            (((cand_rep.avg_tokens - base_rep.avg_tokens) / base_rep.avg_tokens) * (BPS_SCALE as f64)) as i32;

        let verdict = RegressionVerdict.Pass;

        if (pass_drop_bps > policy.max_pass_drop_bps ||
            (lat_increase_bps > 0 && (lat_increase_bps as u32) > policy.max_latency_increase_bps) ||
            (cost_increase_bps > 0 && (cost_increase_bps as u32) > policy.max_cost_increase_bps))
        {
            verdict = RegressionVerdict.BlockRelease;
        } else if (pass_drop_bps > policy.warn_pass_drop_bps ||
            (lat_increase_bps > 0 && (lat_increase_bps as u32) > policy.warn_latency_increase_bps) ||
            (cost_increase_bps > 0 && (cost_increase_bps as u32) > policy.warn_cost_increase_bps))
        {
            verdict = RegressionVerdict.Warn;
        }

        // Collect per-case regressions
        let regressed: std.ArrayListUnmanaged(RegressedCase) = .empty;
        errdefer {
            let ri: usize = 0;
            while (ri < regressed.items.len) {
                regressed.items[ri].deinit(out_alloc);
                ri += 1;
            }
            regressed.deinit(out_alloc);
        }

        let i: usize = 0;
        while (i < base_rep.case_summaries.len && i < cand_rep.case_summaries.len) {
            const b = &base_rep.case_summaries[i];
            const c = &cand_rep.case_summaries[i];
            const c_pass_drop: u32 = if (b.pass_at_k_bps > c.pass_at_k_bps) b.pass_at_k_bps - c.pass_at_k_bps else 0;
            const c_score_drop: u32 = if (b.avg_score_bps > c.avg_score_bps) b.avg_score_bps - c.avg_score_bps else 0;
            if (c_pass_drop > 0 || c_score_drop > 0) {
                const cid_copy = dupSlice(out_alloc, b.case_id)?;
                regressed.append(out_alloc, RegressedCase {
                    case_id: cid_copy,
                    baseline_pass_at_k_bps: b.pass_at_k_bps,
                    candidate_pass_at_k_bps: c.pass_at_k_bps,
                    pass_drop_bps: c_pass_drop,
                    baseline_score_bps: b.avg_score_bps,
                    candidate_score_bps: c.avg_score_bps,
                    score_drop_bps: c_score_drop,
                }) catch {
                    if (cid_copy.len > 0) out_alloc.free(cid_copy);
                    return EvalError.OutOfMemory;
                };
            }
            i += 1;
        }

        const base_id_out = dupSlice(out_alloc, baseline_run_id)?;
        errdefer if (base_id_out.len > 0) out_alloc.free(base_id_out);
        const cand_id_out = dupSlice(out_alloc, candidate_run_id)?;
        errdefer if (cand_id_out.len > 0) out_alloc.free(cand_id_out);

        const regressed_slice = regressed.toOwnedSlice(out_alloc) catch return EvalError.OutOfMemory;

        return RegressionReport {
            baseline_run_id: base_id_out,
            candidate_run_id: cand_id_out,
            verdict: verdict,
            k: policy.k,
            baseline_pass_at_k_bps: base_rep.pass_at_k_bps,
            candidate_pass_at_k_bps: cand_rep.pass_at_k_bps,
            pass_delta_bps: pass_delta_bps,
            baseline_p95_latency_ms: base_rep.p95_latency_ms,
            candidate_p95_latency_ms: cand_rep.p95_latency_ms,
            latency_increase_bps: lat_increase_bps,
            baseline_avg_tokens: base_rep.avg_tokens,
            candidate_avg_tokens: cand_rep.avg_tokens,
            cost_increase_bps: cost_increase_bps,
            regressed_cases: regressed_slice,
        };
    }

    // ------------------------------------------------------------------------
    // 6.5 RFC 8878 Zstd ("EVL1") Tenant Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    fn serializeSuite(out: *std.ArrayListUnmanaged(u8), suite: *const StoredEvalSuite): void! {
        appendStr(out, _.alloc, suite.suite_id)?;
        appendStr(out, _.alloc, suite.owner_tenant_id)?;
        appendStr(out, _.alloc, suite.title)?;
        appendStr(out, _.alloc, suite.description)?;
        appendU32LE(out, _.alloc, suite.cases.items.len as u32)?;

        let c: usize = 0;
        while (c < suite.cases.items.len) {
            const ec = &suite.cases.items[c];
            appendStr(out, _.alloc, ec.case_id)?;
            appendStr(out, _.alloc, ec.input_prompt)?;
            appendStr(out, _.alloc, ec.category)?;
            appendU32LE(out, _.alloc, ec.pass_threshold_bps)?;
            appendU32LE(out, _.alloc, ec.assertions.items.len as u32)?;

            let a: usize = 0;
            while (a < ec.assertions.items.len) {
                const rule = &ec.assertions.items[a];
                appendU8(out, _.alloc, @intFromEnum(rule.kind))?;
                appendU32LE(out, _.alloc, rule.weight_bps)?;
                appendStr(out, _.alloc, rule.expected_text)?;
                appendU64LE(out, _.alloc, rule.max_value)?;
                appendU8(out, _.alloc, if (rule.required) 1 else 0)?;
                appendU32LE(out, _.alloc, rule.expected_tools.items.len as u32)?;
                let ti: usize = 0;
                while (ti < rule.expected_tools.items.len) {
                    appendStr(out, _.alloc, rule.expected_tools.items[ti])?;
                    ti += 1;
                }
                a += 1;
            }
            c += 1;
        }
    }

    /// Exports all suites owned by `tenant_id`, any global benchmark suites
    /// referenced by `tenant_id`'s runs, and all runs + trials of `tenant_id`
    /// into a self-verifying RFC 8878 Zstd ("EVL1") archive.
    pub fn exportTenantArchive(
        tenant_id: []const u8,
        out_alloc: std.mem.Allocator,
    ): EvalArchive! {
        if (tenant_id.len == 0) return EvalError.EmptyTenantId;

        let suite_indices: std.ArrayListUnmanaged(usize) = .empty;
        defer suite_indices.deinit(_.alloc);

        // 1. Collect all private suites owned by tenant_id
        let si: usize = 0;
        while (si < _.suites.items.len) {
            if (std.mem.eql(u8, _.suites.items[si].owner_tenant_id, tenant_id)) {
                suite_indices.append(_.alloc, si) catch return EvalError.OutOfMemory;
            }
            si += 1;
        }

        // 2. Collect all runs belonging to tenant_id and any referenced global suites
        let run_indices: std.ArrayListUnmanaged(usize) = .empty;
        defer run_indices.deinit(_.alloc);
        let total_trials: usize = 0;

        let ri: usize = 0;
        while (ri < _.runs.items.len) {
            const r = &_.runs.items[ri];
            if (std.mem.eql(u8, r.tenant_id, tenant_id)) {
                run_indices.append(_.alloc, ri) catch return EvalError.OutOfMemory;
                total_trials += r.trials.items.len;
                if (ref_s_idx := _.suite_index.get(r.suite_key)) {
                    let exists = false;
                    let k: usize = 0;
                    while (k < suite_indices.items.len) {
                        if (suite_indices.items[k] == ref_s_idx) {
                            exists = true;
                            break;
                        }
                        k += 1;
                    }
                    if (!exists) {
                        suite_indices.append(_.alloc, ref_s_idx) catch return EvalError.OutOfMemory;
                    }
                }
            }
            ri += 1;
        }

        if (suite_indices.items.len == 0 && run_indices.items.len == 0) {
            return EvalError.TenantNotFound;
        }

        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(_.alloc);

        // Header of inner payload: tenant_id
        appendStr(&raw, _.alloc, tenant_id)?;

        // Suites section
        appendU32LE(&raw, _.alloc, suite_indices.items.len as u32)?;
        let s: usize = 0;
        while (s < suite_indices.items.len) {
            _.serializeSuite(&raw, &_.suites.items[suite_indices.items[s]])?;
            s += 1;
        }

        // Runs section
        appendU32LE(&raw, _.alloc, run_indices.items.len as u32)?;
        let r_i: usize = 0;
        while (r_i < run_indices.items.len) {
            const run = &_.runs.items[run_indices.items[r_i]];
            appendStr(&raw, _.alloc, run.run_id)?;
            appendStr(&raw, _.alloc, run.suite_id)?;
            appendStr(&raw, _.alloc, run.suite_key)?;
            appendStr(&raw, _.alloc, run.model_id)?;
            appendStr(&raw, _.alloc, run.prompt_version)?;
            appendI64LE(&raw, _.alloc, run.created_at_ms)?;
            appendU32LE(&raw, _.alloc, run.trials.items.len as u32)?;

            let t: usize = 0;
            while (t < run.trials.items.len) {
                const tr = &run.trials.items[t];
                appendStr(&raw, _.alloc, tr.case_id)?;
                appendU32LE(&raw, _.alloc, tr.trial_index)?;
                appendStr(&raw, _.alloc, tr.output_text)?;
                appendU64LE(&raw, _.alloc, tr.latency_ms)?;
                appendU64LE(&raw, _.alloc, tr.prompt_tokens)?;
                appendU64LE(&raw, _.alloc, tr.completion_tokens)?;
                appendU8(&raw, _.alloc, if (tr.passed) 1 else 0)?;
                appendU32LE(&raw, _.alloc, tr.score_bps)?;
                appendU32LE(&raw, _.alloc, tr.passed_assertions)?;
                appendU32LE(&raw, _.alloc, tr.total_assertions)?;
                appendU32LE(&raw, _.alloc, tr.tool_calls.items.len as u32)?;
                let tc: usize = 0;
                while (tc < tr.tool_calls.items.len) {
                    appendStr(&raw, _.alloc, tr.tool_calls.items[tc])?;
                    tc += 1;
                }
                t += 1;
            }
            r_i += 1;
        }

        if (raw.items.len > _.max_archive_bytes || raw.items.len > 0xFFFF_FFFF) {
            return EvalError.InvalidArchive;
        }

        const raw_checksum = fnv1a64(raw.items);
        const compressed = zstdCompressWithLevel(_.alloc, raw.items, _.zstd_level, true) catch return EvalError.CompressionFailed;
        defer _.alloc.free(compressed);

        if (compressed.len > 0xFFFF_FFFF) {
            return EvalError.CompressionFailed;
        }

        const frame_len = EVL_HEADER_SIZE + compressed.len;
        let frame = out_alloc.alloc(u8, frame_len) catch return EvalError.OutOfMemory;
        errdefer out_alloc.free(frame);

        @memcpy(frame[0..4], EVL_MAGIC);
        frame[4] = EVL_VERSION;
        frame[5] = EVL_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        writeU32LE(frame, 8, raw.items.len as u32);
        writeU32LE(frame, 12, compressed.len as u32);
        writeU64LE(frame, 16, raw_checksum);
        writeU64LE(frame, 24, 0);
        writeI32LE(frame, 32, _.zstd_level);
        @memcpy(frame[EVL_HEADER_SIZE..frame_len], compressed);

        let frame_checksum = fnv1a64Update(FNV_OFFSET_BASIS, frame[0..24]);
        frame_checksum = fnv1a64Update(frame_checksum, frame[32..EVL_HEADER_SIZE]);
        frame_checksum = fnv1a64Update(frame_checksum, frame[EVL_HEADER_SIZE..frame_len]);
        writeU64LE(frame, 24, frame_checksum);

        const ratio = if (raw.items.len == 0) 1.0 else (compressed.len as f64) / (raw.items.len as f64);

        return EvalArchive {
            bytes: frame,
            raw_size: raw.items.len,
            compressed_size: compressed.len,
            compression_ratio: ratio,
            raw_checksum: raw_checksum,
            frame_checksum: frame_checksum,
            suite_count: suite_indices.items.len,
            run_count: run_indices.items.len,
            trial_count: total_trials,
        };
    }

    fn decodeSuite(*_, reader: *BinReader): StoredEvalSuite! {
        const suite_id = reader.readSlice()?;
        const owner_tenant_id = reader.readSlice()?;
        const title = reader.readSlice()?;
        const description = reader.readSlice()?;
        if (suite_id.len == 0) return EvalError.InvalidArchive;

        let suite = StoredEvalSuite {
            suite_id: dupSlice(_.alloc, suite_id)?,
            owner_tenant_id: dupSlice(_.alloc, owner_tenant_id)?,
            title: dupSlice(_.alloc, title)?,
            description: dupSlice(_.alloc, description)?,
            cases: .empty,
            case_index: .empty,
        };
        errdefer suite.deinit(_.alloc);

        const case_count = (reader.readU32()?) as usize;
        let c: usize = 0;
        while (c < case_count) {
            const case_id = reader.readSlice()?;
            const input_prompt = reader.readSlice()?;
            const category = reader.readSlice()?;
            const pass_threshold_bps = reader.readU32()?;
            const assertion_count = (reader.readU32()?) as usize;

            if (case_id.len == 0 || pass_threshold_bps > BPS_SCALE || suite.case_index.contains(case_id)) {
                return EvalError.InvalidArchive;
            }

            let eval_case = StoredEvalCase {
                case_id: dupSlice(_.alloc, case_id)?,
                input_prompt: dupSlice(_.alloc, input_prompt)?,
                category: dupSlice(_.alloc, category)?,
                pass_threshold_bps: pass_threshold_bps,
                assertions: .empty,
            };
            errdefer eval_case.deinit(_.alloc);

            let a: usize = 0;
            while (a < assertion_count) {
                const kind = assertionKindFromU8(reader.readU8()?)?;
                const weight_bps = reader.readU32()?;
                const expected_text = reader.readSlice()?;
                const max_value = reader.readU64()?;
                const required_u8 = reader.readU8()?;
                const tool_count = (reader.readU32()?) as usize;

                let tools: std.ArrayListUnmanaged([]u8) = .empty;
                errdefer freeStringList(_.alloc, &tools);
                let ti: usize = 0;
                while (ti < tool_count) {
                    const tool_name = reader.readSlice()?;
                    const t_copy = dupSlice(_.alloc, tool_name)?;
                    tools.append(_.alloc, t_copy) catch {
                        if (t_copy.len > 0) _.alloc.free(t_copy);
                        return EvalError.OutOfMemory;
                    };
                    ti += 1;
                }

                const exp_copy = dupSlice(_.alloc, expected_text)?;
                eval_case.assertions.append(_.alloc, StoredAssertion {
                    kind: kind,
                    weight_bps: weight_bps,
                    expected_text: exp_copy,
                    expected_tools: tools,
                    max_value: max_value,
                    required: required_u8 != 0,
                }) catch {
                    if (exp_copy.len > 0) _.alloc.free(exp_copy);
                    return EvalError.OutOfMemory;
                };
                a += 1;
            }

            const key_copy = dupSlice(_.alloc, case_id)?;
            errdefer if (key_copy.len > 0) _.alloc.free(key_copy);
            const new_c_idx = suite.cases.items.len;
            suite.cases.append(_.alloc, eval_case) catch return EvalError.OutOfMemory;
            suite.case_index.put(_.alloc, key_copy, new_c_idx) catch {
                let popped = suite.cases.pop().?;
                popped.deinit(_.alloc);
                return EvalError.OutOfMemory;
            };
            c += 1;
        }

        return suite;
    }

    /// Atomically verifies and restores a tenant's `"EVL1"` Zstd archive into this hub.
    pub fn importTenantArchive(
        *_,
        expected_tenant_id: []const u8,
        archive_bytes: []const u8,
    ): RestoreReport! {
        if (expected_tenant_id.len == 0) return EvalError.EmptyTenantId;

        const hdr = inspectArchiveHeader(archive_bytes)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) {
            return EvalError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, hdr.compressed_payload, _.max_archive_bytes) catch return EvalError.DecompressionFailed;
        defer _.alloc.free(raw);

        if (raw.len != (hdr.raw_size as usize)) {
            return EvalError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_checksum) {
            return EvalError.ChecksumMismatch;
        }

        let reader = BinReader { data: raw, pos: 0 };
        const decoded_tenant_id = reader.readSlice()?;
        if (!std.mem.eql(u8, decoded_tenant_id, expected_tenant_id)) {
            return EvalError.TenantMismatch;
        }

        // Stage decoded suites & runs before committing so any error leaves hub untouched
        let staged_suites: std.ArrayListUnmanaged(StoredEvalSuite) = .empty;
        errdefer {
            let si: usize = 0;
            while (si < staged_suites.items.len) {
                staged_suites.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_suites.deinit(_.alloc);
        }

        const suite_count = (reader.readU32()?) as usize;
        let s: usize = 0;
        while (s < suite_count) {
            let decoded = _.decodeSuite(&reader)?;
            // Enforce tenant ownership: archive may only contain global suites ("") or this tenant's suites
            if (decoded.owner_tenant_id.len > 0 && !std.mem.eql(u8, decoded.owner_tenant_id, expected_tenant_id)) {
                decoded.deinit(_.alloc);
                return EvalError.TenantMismatch;
            }
            staged_suites.append(_.alloc, decoded) catch {
                decoded.deinit(_.alloc);
                return EvalError.OutOfMemory;
            };
            s += 1;
        }

        let staged_runs: std.ArrayListUnmanaged(StoredRun) = .empty;
        errdefer {
            let ri: usize = 0;
            while (ri < staged_runs.items.len) {
                staged_runs.items[ri].deinit(_.alloc);
                ri += 1;
            }
            staged_runs.deinit(_.alloc);
        }

        const run_count = (reader.readU32()?) as usize;
        let total_trials: usize = 0;
        let r: usize = 0;
        while (r < run_count) {
            const run_id = reader.readSlice()?;
            const suite_id = reader.readSlice()?;
            const suite_key = reader.readSlice()?;
            const model_id = reader.readSlice()?;
            const prompt_version = reader.readSlice()?;
            const created_at_ms = reader.readI64()?;
            const trial_count = (reader.readU32()?) as usize;

            if (run_id.len == 0 || suite_id.len == 0) return EvalError.InvalidArchive;

            let run = StoredRun {
                run_id: dupSlice(_.alloc, run_id)?,
                tenant_id: dupSlice(_.alloc, expected_tenant_id)?,
                suite_id: dupSlice(_.alloc, suite_id)?,
                suite_key: dupSlice(_.alloc, suite_key)?,
                model_id: dupSlice(_.alloc, model_id)?,
                prompt_version: dupSlice(_.alloc, prompt_version)?,
                created_at_ms: created_at_ms,
                trials: .empty,
            };
            errdefer run.deinit(_.alloc);

            let t: usize = 0;
            while (t < trial_count) {
                const case_id = reader.readSlice()?;
                const trial_index = reader.readU32()?;
                const output_text = reader.readSlice()?;
                const latency_ms = reader.readU64()?;
                const prompt_tokens = reader.readU64()?;
                const completion_tokens = reader.readU64()?;
                const passed_u8 = reader.readU8()?;
                const score_bps = reader.readU32()?;
                const passed_assertions = reader.readU32()?;
                const total_assertions = reader.readU32()?;
                const tool_count = (reader.readU32()?) as usize;

                let tools: std.ArrayListUnmanaged([]u8) = .empty;
                errdefer freeStringList(_.alloc, &tools);
                let tc: usize = 0;
                while (tc < tool_count) {
                    const tool_name = reader.readSlice()?;
                    const t_copy = dupSlice(_.alloc, tool_name)?;
                    tools.append(_.alloc, t_copy) catch {
                        if (t_copy.len > 0) _.alloc.free(t_copy);
                        return EvalError.OutOfMemory;
                    };
                    tc += 1;
                }

                const cid_copy = dupSlice(_.alloc, case_id)?;
                errdefer if (cid_copy.len > 0) _.alloc.free(cid_copy);
                const out_copy = dupSlice(_.alloc, output_text)?;
                errdefer if (out_copy.len > 0) _.alloc.free(out_copy);

                run.trials.append(_.alloc, StoredTrial {
                    case_id: cid_copy,
                    trial_index: trial_index,
                    output_text: out_copy,
                    tool_calls: tools,
                    latency_ms: latency_ms,
                    prompt_tokens: prompt_tokens,
                    completion_tokens: completion_tokens,
                    passed: passed_u8 != 0,
                    score_bps: score_bps,
                    passed_assertions: passed_assertions,
                    total_assertions: total_assertions,
                }) catch return EvalError.OutOfMemory;
                total_trials += 1;
                t += 1;
            }

            staged_runs.append(_.alloc, run) catch {
                run.deinit(_.alloc);
                return EvalError.OutOfMemory;
            };
            r += 1;
        }

        if (reader.pos != raw.len) {
            return EvalError.InvalidArchive;
        }

        // Commit suites (upsert by scoped key; preserve existing global suite if already present)
        let cs: usize = 0;
        while (cs < staged_suites.items.len) {
            let st_suite = staged_suites.items[cs];
            // Clear slot so errdefer won't double-free
            staged_suites.items[cs] = StoredEvalSuite {
                suite_id: &.{},
                owner_tenant_id: &.{},
                title: &.{},
                description: &.{},
                cases: .empty,
                case_index: .empty,
            };

            const s_key = makeScopedKey(_.alloc, st_suite.owner_tenant_id, st_suite.suite_id)?;
            if (existing_idx := _.suite_index.get(s_key)) {
                _.alloc.free(s_key);
                if (st_suite.isGlobal()) {
                    // Global benchmark already registered; keep existing immutable copy
                    st_suite.deinit(_.alloc);
                } else {
                    _.suites.items[existing_idx].deinit(_.alloc);
                    _.suites.items[existing_idx] = st_suite;
                }
            } else {
                const new_idx = _.suites.items.len;
                _.suites.append(_.alloc, st_suite) catch {
                    _.alloc.free(s_key);
                    st_suite.deinit(_.alloc);
                    return EvalError.OutOfMemory;
                };
                _.suite_index.put(_.alloc, s_key, new_idx) catch {
                    _.alloc.free(s_key);
                    let popped = _.suites.pop().?;
                    popped.deinit(_.alloc);
                    return EvalError.OutOfMemory;
                };
            }
            cs += 1;
        }
        staged_suites.deinit(_.alloc);

        // Commit runs (upsert by tenant+run_id)
        let cr: usize = 0;
        while (cr < staged_runs.items.len) {
            let st_run = staged_runs.items[cr];
            staged_runs.items[cr] = StoredRun {
                run_id: &.{},
                tenant_id: &.{},
                suite_id: &.{},
                suite_key: &.{},
                model_id: &.{},
                prompt_version: &.{},
                created_at_ms: 0,
                trials: .empty,
            };

            const r_key = makeScopedKey(_.alloc, st_run.tenant_id, st_run.run_id)?;
            if (existing_idx := _.run_index.get(r_key)) {
                _.alloc.free(r_key);
                _.runs.items[existing_idx].deinit(_.alloc);
                _.runs.items[existing_idx] = st_run;
            } else {
                const new_idx = _.runs.items.len;
                _.runs.append(_.alloc, st_run) catch {
                    _.alloc.free(r_key);
                    st_run.deinit(_.alloc);
                    return EvalError.OutOfMemory;
                };
                _.run_index.put(_.alloc, r_key, new_idx) catch {
                    _.alloc.free(r_key);
                    let popped = _.runs.pop().?;
                    popped.deinit(_.alloc);
                    return EvalError.OutOfMemory;
                };
            }
            cr += 1;
        }
        staged_runs.deinit(_.alloc);

        return RestoreReport {
            suites_restored: suite_count,
            runs_restored: run_count,
            trials_restored: total_trials,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
        };
    }

    // ------------------------------------------------------------------------
    // 6.6 Global Telemetry
    // ------------------------------------------------------------------------

    pub fn stats(): HubStats {
        let global_suites: usize = 0;
        let private_suites: usize = 0;
        let total_cases: usize = 0;
        let i: usize = 0;
        while (i < _.suites.items.len) {
            if (_.suites.items[i].isGlobal()) {
                global_suites += 1;
            } else {
                private_suites += 1;
            }
            total_cases += _.suites.items[i].cases.items.len;
            i += 1;
        }

        let total_trials: usize = 0;
        let r: usize = 0;
        while (r < _.runs.items.len) {
            total_trials += _.runs.items[r].trials.items.len;
            r += 1;
        }

        return HubStats {
            global_suite_count: global_suites,
            private_suite_count: private_suites,
            total_case_count: total_cases,
            total_run_count: _.runs.items.len,
            total_trial_count: total_trials,
        };
    }
}

// ============================================================================
// Re-exported Evaluation Submodules (Lossless Merge from lib/agent/*)
// ============================================================================

export {
    exactMatchNormalized,
    tokenOverlapF1,
    TextF1Result,
    scoreToolTrajectory,
    TrajectoryScore,
} from "./textMetrics.cp";

export {
    WilsonInterval,
    computeWilsonInterval95,
    AbVerdictKind,
    AbEvalGateConfig,
    AbArmStats,
    AbComparisonReport,
    AgentAbEvaluator,
} from "./abEval.cp";

export {
    EvalGateThresholds,
    EvalCaseResult,
    EvalGateInput,
    EvalGateVerdict,
    EvalGateReport,
    evaluateAgentGate,
    compareWithBaselineGate,
    renderEvalGateSummary,
} from "./evalGate.cp";

export {
    EVAL_JUDGE_MAX_RUBRIC_DIMS,
    EVAL_JUDGE_MAX_MODELS,
    EVAL_JUDGE_DEFAULT_ELO,
    EVAL_JUDGE_DEFAULT_K,
    RawJudgePick,
    PairwiseOutcome,
    InconsistentPolicy,
    PairwiseVerdict,
    PairwiseSummary,
    resolvePairwiseSwap,
    PairwiseJudgeAggregator,
    RubricDimSpec,
    RubricVerdictKind,
    RubricEvalResult,
    RubricScorer,
    EloModelEntry,
    EloMatchUpdate,
    EloRankEntry,
    ArenaEloTable,
} from "./evalJudge.cp";

export {
    TRACE_EVAL_MAX_EXPECTED,
    TRACE_EVAL_MAX_FORBIDDEN,
    TRACE_EVAL_MAX_STEPS,
    TRACE_EVAL_BPS_DENOM,
    traceToolHash,
    TraceMatchMode,
    TraceFailReason,
    TraceToolStep,
    TraceStep,
    TraceExpectedTool,
    TraceContract,
    TraceAssertionReport,
    TraceSuiteSummary,
    evaluateTraceContract,
    evaluateTraceBatch,
    TraceSuiteAccumulator,
} from "./traceEval.cp";
