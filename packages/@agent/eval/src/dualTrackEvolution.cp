// Origin: Promoted from /data/dev/capchat/src/memory/scoped_memory.cp & CAPDUX_UNIVERSAL_AI_COPILOT_SPEC.md (MIT)
// @agent/eval/dualTrackEvolution — Dual-Track Anti-Leakage Self-Evolution Engine
//
// Promotes CapDux Hypercube v2 Dual-Track Evolution directly integrated with
// same-package `./harnessCompiler.cp`'s multi-objective Pareto promotion gate:
//   1. PrivTrack (Private Scoped Promotion, Zero Cross-Tenant / Cross-User Leakage):
//      - `Prj -> User`: personal habit/skill distillation (>= 3 distinct projects by default)
//      - `Prj -> Org`: team SOP promotion (>= 2 distinct users/projects in same tenant+org,
//        explicit RBAC Lead/Admin/OrgOwner approval & confidence threshold)
//   2. PubEvalTrack (Public Sanitized Eval & Benchmark Promotion -> `App` / `Dom`):
//      - Explicit `allow_pub_eval = true` opt-in & cross-org evidence threshold
//      - Deterministic PII & commercial price/quote redaction (`redactForPublicEval` +
//        `cap:security/redact`'s `EnvSecretRedactor` for custom customer names/secrets)
//      - Post-redaction verification gate (`scanSensitivePatterns`) blocking promotion
//        if ANY unredacted sensitive pattern remains
//      - Direct delegation to `./harnessCompiler.cp`'s `HarnessEvolutionCompiler` Pareto
//        gate on multi-objective metrics (pass_rate, quality score, latency, token cost).
//   3. Full `DualTrackEvolutionEngine` with audit trail (`EvolutionProposal`,
//      `EvolutionDecision`, `DualTrackReport`) and strict RAII `~init()` / `deinit()`.
//
// 100% Pure Safe CP, Zero-FFI, Strict-RAII (zero raw alloc, zero unmanaged Zig collections, zero `unsafe`).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { EnvSecretRedactor, MIN_SECRET_LENGTH } from "cap:security/redact";
import {
    HARNESS_COMPILER_BPS_SCALE,
    EvalCaseOutcome,
    SpecCandidatePatch,
    ParetoGateConfig,
    PromotionDecision,
    HarnessEvolutionCompiler,
} from "./harnessCompiler.cp";

pub const DUAL_TRACK_BPS_SCALE: u16 = HARNESS_COMPILER_BPS_SCALE;

pub err DualTrackError {
    OutOfMemory, InvalidConfig, EmptyTenantId, EmptyOrgId, EmptyUserId, EmptyProjectId,
    EmptyProposalId, EmptyRuleText, ProposalNotFound, InvalidTargetLayer, AlreadyPromoted,
    NoBaselineOutcomes, NoCandidateOutcomes, ParetoEvaluationFailed,
}

// ============================================================================
// 1. Public Enums, Contracts & Configuration
// ============================================================================

pub enum EvolutionTrack: u8 { PrivTrack = 0, PubEvalTrack = 1, Both = 2 }

pub fn evolutionTrackName(track: EvolutionTrack): []const u8 {
    return switch (track) { .PrivTrack => "PrivTrack", .PubEvalTrack => "PubEvalTrack", .Both => "Both" };
}

/// 8-layer CapDux Hypercube scope taxonomy (`0: topic .. 7: sys`).
pub enum EvolutionScopeLayer: u8 { Topic = 0, Scene = 1, Prj = 2, User = 3, Org = 4, App = 5, Dom = 6, Sys = 7 }

pub fn evolutionScopeLayerName(layer: EvolutionScopeLayer): []const u8 {
    return switch (layer) {
        .Topic => "topic", .Scene => "scene", .Prj => "prj", .User => "user",
        .Org => "org", .App => "app", .Dom => "dom", .Sys => "sys",
    };
}

pub fn parseEvolutionScopeLayer(raw: []const u8): EvolutionScopeLayer? {
    if (std.mem.eql(u8, raw, "top") || std.mem.eql(u8, raw, "topic") || std.mem.eql(u8, raw, "0")) return .Topic;
    if (std.mem.eql(u8, raw, "scn") || std.mem.eql(u8, raw, "scene") || std.mem.eql(u8, raw, "1")) return .Scene;
    if (std.mem.eql(u8, raw, "prj") || std.mem.eql(u8, raw, "project") || std.mem.eql(u8, raw, "2")) return .Prj;
    if (std.mem.eql(u8, raw, "usr") || std.mem.eql(u8, raw, "user") || std.mem.eql(u8, raw, "3")) return .User;
    if (std.mem.eql(u8, raw, "org") || std.mem.eql(u8, raw, "4")) return .Org;
    if (std.mem.eql(u8, raw, "app") || std.mem.eql(u8, raw, "5")) return .App;
    if (std.mem.eql(u8, raw, "dom") || std.mem.eql(u8, raw, "domain") || std.mem.eql(u8, raw, "industry") || std.mem.eql(u8, raw, "6")) return .Dom;
    if (std.mem.eql(u8, raw, "sys") || std.mem.eql(u8, raw, "system") || std.mem.eql(u8, raw, "7")) return .Sys;
    return null;
}

pub enum FeedbackKind: u8 { Applied = 0, Edited = 1, Rejected = 2 }
pub enum EvolutionRole: u8 { Member = 0, Lead = 1, Admin = 2, OrgOwner = 3, PlatformReviewer = 4 }

pub fn canRoleApproveOrg(role: EvolutionRole): bool {
    return switch (role) { .Lead, .Admin, .OrgOwner => true, .Member, .PlatformReviewer => false };
}

pub enum EvolutionDecisionStatus: u8 {
    Pending = 0, Approved = 1, RejectedAccessDenied = 2, RejectedThreshold = 3,
    RejectedSensitiveLeak = 4, RejectedParetoGate = 5, RejectedOptInMissing = 6,
}

pub fn decisionStatusName(status: EvolutionDecisionStatus): []const u8 {
    return switch (status) {
        .Pending => "PENDING", .Approved => "APPROVED",
        .RejectedAccessDenied => "REJECTED_ACCESS_DENIED", .RejectedThreshold => "REJECTED_THRESHOLD",
        .RejectedSensitiveLeak => "REJECTED_SENSITIVE_LEAK", .RejectedParetoGate => "REJECTED_PARETO_GATE",
        .RejectedOptInMissing => "REJECTED_OPT_IN_MISSING",
    };
}

pub struct DualTrackConfig {
    pub priv_user_min_projects: u32 = 3,
    pub priv_user_min_confidence_bps: u16 = 7000,
    pub priv_org_min_users_or_projects: u32 = 2,
    pub priv_org_min_confidence_bps: u16 = 8000,
    pub pub_min_distinct_orgs: u32 = 2,
    pub pub_min_hits: u32 = 2,
    pub pub_min_confidence_bps: u16 = 8000,
    pub pareto_gate: ParetoGateConfig = ParetoGateConfig.defaults(),
    pub static fn defaults(): DualTrackConfig { return DualTrackConfig{}; }
    pub fn isValid(): bool {
        return _.priv_user_min_projects >= 1 && _.priv_org_min_users_or_projects >= 1 &&
            _.pub_min_distinct_orgs >= 1 && _.pub_min_hits >= 1 &&
            _.priv_user_min_confidence_bps <= DUAL_TRACK_BPS_SCALE &&
            _.priv_org_min_confidence_bps <= DUAL_TRACK_BPS_SCALE &&
            _.pub_min_confidence_bps <= DUAL_TRACK_BPS_SCALE && _.pareto_gate.isValid();
    }
}

pub struct SensitiveScanReport {
    pub email_hits: u32 = 0,
    pub phone_hits: u32 = 0,
    pub id_hits: u32 = 0,
    pub api_key_hits: u32 = 0,
    pub ip_hits: u32 = 0,
    pub price_hits: u32 = 0,
    pub customer_hits: u32 = 0,
    pub fn totalHits(): u32 {
        return _.email_hits + _.phone_hits + _.id_hits + _.api_key_hits + _.ip_hits + _.price_hits + _.customer_hits;
    }
    pub fn isClean(): bool { return _.totalHits() == 0; }
}

pub struct RedactionResult {
    pub sanitized: OwnedBytes,
    pub redaction_count: u32 = 0,
    pub email_count: u32 = 0,
    pub phone_count: u32 = 0,
    pub id_count: u32 = 0,
    pub api_key_count: u32 = 0,
    pub ip_count: u32 = 0,
    pub price_count: u32 = 0,
    pub customer_count: u32 = 0,
    pub verified_clean: bool = false,
    active: bool = true,
    ~init() { if (_.active) { _.sanitized.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn text(): []const u8 { return _.sanitized.asSlice(); }
}

pub struct EvolutionFeedbackInput {
    pub tenant_id: []const u8, pub org_id: []const u8, pub user_id: []const u8, pub project_id: []const u8,
    pub app_id: []const u8 = "", pub dom_id: []const u8 = "", pub topic_id: []const u8 = "", pub entity_id: []const u8 = "",
    pub proposed_action: []const u8 = "", pub rule_candidate: []const u8,
    pub feedback: FeedbackKind = .Applied, pub confidence_bps: u16 = 8500,
    pub allow_pub_eval: bool = false, pub created_at_ms: i64 = 0,
}

pub struct FeedbackReceipt {
    pub priv_user_proposal_id: OwnedBytes,
    pub priv_org_proposal_id: OwnedBytes,
    pub pub_eval_proposal_id: OwnedBytes,
    pub sanitized_rule: OwnedBytes,
    pub redaction_count: u32 = 0,
    pub verified_clean: bool = true,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.priv_user_proposal_id.deinit(); _.priv_org_proposal_id.deinit();
            _.pub_eval_proposal_id.deinit(); _.sanitized_rule.deinit();
            _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn privUserProposalId(): []const u8 { return _.priv_user_proposal_id.asSlice(); }
    pub fn privOrgProposalId(): []const u8 { return _.priv_org_proposal_id.asSlice(); }
    pub fn pubEvalProposalId(): []const u8 { return _.pub_eval_proposal_id.asSlice(); }
    pub fn sanitizedRule(): []const u8 { return _.sanitized_rule.asSlice(); }
}

pub struct EvolutionProposal {
    pub proposal_id: OwnedBytes,
    pub track: EvolutionTrack,
    pub source_layer: EvolutionScopeLayer = .Prj,
    pub target_layer: EvolutionScopeLayer = .User,
    pub tenant_id: OwnedBytes,
    pub org_id: OwnedBytes,
    pub user_id: OwnedBytes,
    pub app_id: OwnedBytes,
    pub dom_id: OwnedBytes,
    pub rule_text: OwnedBytes,
    pub sanitized_rule: OwnedBytes,
    pub allow_pub_eval: bool = false,
    pub redaction_count: u32 = 0,
    pub verified_clean: bool = false,
    pub distinct_projects: u32 = 0,
    pub distinct_users: u32 = 0,
    pub distinct_orgs: u32 = 0,
    pub positive_hits: u32 = 0,
    pub rejected_hits: u32 = 0,
    pub avg_confidence_bps: u16 = 0,
    pub promoted: bool = false,
    pub promoted_layer: EvolutionScopeLayer? = null,
    pub pareto_passed: bool = false,
    pub created_at_ms: i64 = 0,
    pub updated_at_ms: i64 = 0,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.proposal_id.deinit(); _.tenant_id.deinit(); _.org_id.deinit(); _.user_id.deinit();
            _.app_id.deinit(); _.dom_id.deinit(); _.rule_text.deinit(); _.sanitized_rule.deinit();
            _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn proposalId(): []const u8 { return _.proposal_id.asSlice(); }
    pub fn ruleText(): []const u8 { return _.rule_text.asSlice(); }
    pub fn sanitizedRule(): []const u8 { return _.sanitized_rule.asSlice(); }
}

pub fn deinitProposalList(list: *ManagedVec<EvolutionProposal>) {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) { list.items[i].deinit(); }
    list.deinit();
}

pub struct PrivApprovalRequest {
    pub proposal_id: []const u8, pub target_layer: EvolutionScopeLayer,
    pub approver_tenant_id: []const u8, pub approver_org_id: []const u8,
    pub approver_user_id: []const u8, pub approver_role: EvolutionRole, pub decided_at_ms: i64 = 0,
}

pub struct PubEvalSubmission {
    pub proposal_id: []const u8, pub target_layer: EvolutionScopeLayer = .App,
    pub target_scope_key: []const u8 = "", pub target_component: []const u8 = "system_prompt",
    pub source_cluster_id: []const u8 = "", pub demo_count: u32 = 0, pub base_spec_version: u64 = 1,
    pub gate_override: ParetoGateConfig? = null,
    pub baseline_outcomes: []const EvalCaseOutcome, pub candidate_outcomes: []const EvalCaseOutcome,
    pub override_rule_text: []const u8 = "", pub auto_redact_override: bool = false, pub decided_at_ms: i64 = 0,
}

pub struct EvolutionDecision {
    pub approved: bool = false,
    pub status: EvolutionDecisionStatus = .Pending,
    pub track: EvolutionTrack = .PrivTrack,
    pub proposal_id: OwnedBytes,
    pub target_layer: EvolutionScopeLayer = .User,
    pub visibility: OwnedBytes,
    pub actor_id: OwnedBytes,
    pub reason: OwnedBytes,
    pub sanitized_rule: OwnedBytes,
    pub redaction_count: u32 = 0,
    pub pareto_passed: bool = false,
    pub baseline_score_bps: u16 = 0,
    pub candidate_score_bps: u16 = 0,
    pub score_gain_bps: i32 = 0,
    pub baseline_pass_rate_bps: u16 = 0,
    pub candidate_pass_rate_bps: u16 = 0,
    pub token_delta_bps: i32 = 0,
    pub latency_delta_bps: i32 = 0,
    pub rollback_to_version: u64 = 0,
    pub promoted_version: u64 = 0,
    pub ledger_cue: OwnedBytes,
    pub ledger_lesson: OwnedBytes,
    pub ledger_evidence: OwnedBytes,
    pub decided_at_ms: i64 = 0,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.proposal_id.deinit(); _.visibility.deinit(); _.actor_id.deinit(); _.reason.deinit();
            _.sanitized_rule.deinit(); _.ledger_cue.deinit(); _.ledger_lesson.deinit(); _.ledger_evidence.deinit();
            _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn proposalId(): []const u8 { return _.proposal_id.asSlice(); }
    pub fn visibilityLabel(): []const u8 { return _.visibility.asSlice(); }
    pub fn actorId(): []const u8 { return _.actor_id.asSlice(); }
    pub fn reasonText(): []const u8 { return _.reason.asSlice(); }
    pub fn sanitizedRule(): []const u8 { return _.sanitized_rule.asSlice(); }
    pub fn ledgerCue(): []const u8 { return _.ledger_cue.asSlice(); }
    pub fn ledgerLesson(): []const u8 { return _.ledger_lesson.asSlice(); }
    pub fn ledgerEvidence(): []const u8 { return _.ledger_evidence.asSlice(); }
}

pub struct DualTrackReport {
    pub total_feedback_events: u64 = 0, pub total_proposals: usize = 0,
    pub priv_user_ready_count: usize = 0, pub priv_org_ready_count: usize = 0, pub pub_eval_ready_count: usize = 0,
    pub approved_priv_user_count: usize = 0, pub approved_priv_org_count: usize = 0, pub approved_pub_eval_count: usize = 0,
    pub rejected_access_denied_count: usize = 0, pub rejected_threshold_count: usize = 0,
    pub rejected_sensitive_leak_count: usize = 0, pub rejected_pareto_count: usize = 0,
    pub rejected_opt_in_count: usize = 0, pub total_redactions_applied: u64 = 0, pub audit_decision_count: usize = 0,
}

// ============================================================================
// 2. Deterministic PII & Commercial Price/Quote Redaction Engine
// ============================================================================

fn dupStr(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    return OwnedBytes.fromSlice(alloc, src) catch return DualTrackError.OutOfMemory;
}

fn isAsciiDigit(c: u8): bool { return c >= '0' && c <= '9'; }
fn isAsciiAlpha(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
fn isAsciiAlnum(c: u8): bool { return isAsciiAlpha(c) || isAsciiDigit(c); }
fn toLowerAscii(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }
fn isTokenChar(c: u8): bool { return isAsciiAlnum(c) || c == '_' || c == '-' || c == '.' || c == '+' || c == '/' || c == '='; }
fn isEmailLocalChar(c: u8): bool { return isAsciiAlnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-'; }
fn isEmailDomainChar(c: u8): bool { return isAsciiAlnum(c) || c == '.' || c == '-'; }

fn startsWithIgnoreCase(text: []const u8, pos: usize, needle: []const u8): bool {
    if (needle.len == 0 || pos + needle.len > text.len) return false;
    let j: usize = 0;
    while (j < needle.len) : (j += 1) {
        if (toLowerAscii(text[pos + j]) != toLowerAscii(needle[j])) return false;
    }
    return true;
}

fn startsWithExact(text: []const u8, pos: usize, needle: []const u8): bool {
    if (needle.len == 0 || pos + needle.len > text.len) return false;
    return std.mem.eql(u8, text[pos .. pos + needle.len], needle);
}

fn isWordBoundaryBefore(text: []const u8, pos: usize): bool {
    if (pos == 0) return true;
    const prev = text[pos - 1];
    return !isAsciiAlnum(prev) && prev != '_';
}

fn isWordBoundaryAfter(text: []const u8, end_pos: usize): bool {
    if (end_pos >= text.len) return true;
    const next = text[end_pos];
    return !isAsciiAlnum(next) && next != '_';
}

fn matchRedactedPlaceholder(text: []const u8, pos: usize): usize {
    if (!startsWithExact(text, pos, "<REDACTED_")) return 0;
    let j = pos + 10;
    const limit = if (pos + 40 < text.len) pos + 40 else text.len;
    while (j < limit) : (j += 1) {
        if (text[j] == '>') return (j - pos) + 1;
        if (!(isAsciiAlpha(text[j]) || text[j] == '_')) return 0;
    }
    return 0;
}

enum SensitiveKind: u8 { Customer = 0, ApiKey = 1, Price = 2, Email = 3, Ip = 4, IdCard = 5, Phone = 6 }

struct SensitiveMatch {
    kind: SensitiveKind,
    keep_prefix_len: usize,
    total_len: usize,
}

fn placeholderForKind(kind: SensitiveKind): []const u8 {
    return switch (kind) {
        .Customer => "<REDACTED_CUSTOMER>",
        .ApiKey => "<REDACTED_API_KEY>",
        .Price => "<REDACTED_PRICE>",
        .Email => "<REDACTED_EMAIL>",
        .Ip => "<REDACTED_IP>",
        .IdCard => "<REDACTED_ID>",
        .Phone => "<REDACTED_PHONE>",
    };
}

fn matchKnownKeyPrefix(text: []const u8, pos: usize): usize {
    if (!isWordBoundaryBefore(text, pos)) return 0;
    if ((startsWithExact(text, pos, "AKIA") || startsWithExact(text, pos, "ASIA")) && pos + 20 <= text.len) {
        let k: usize = 4;
        let ok = true;
        while (k < 20) : (k += 1) {
            const ch = text[pos + k];
            if (!((ch >= 'A' && ch <= 'Z') || isAsciiDigit(ch))) { ok = false; break; }
        }
        if (ok && isWordBoundaryAfter(text, pos + 20)) return 20;
    }
    const prefixes: [22][]const u8 = [
        "github_pat_", "sk-proj-", "sk_live_", "sk_test_", "pk_live_", "pk_test_",
        "cap_live_", "cap_sk_", "cap_tok_", "ghp_", "gho_", "ghu_", "ghs_", "ghr_",
        "xoxb-", "xoxp-", "xoxa-", "xoxs-", "AIza", "sk-", "pk-", "rk-",
    ];
    let p: usize = 0;
    while (p < prefixes.len) : (p += 1) {
        const pref = prefixes[p];
        if (startsWithExact(text, pos, pref)) {
            let j = pos + pref.len;
            while (j < text.len && (isAsciiAlnum(text[j]) || text[j] == '_' || text[j] == '-')) : (j += 1) {}
            if (j - (pos + pref.len) >= 8) return j - pos;
        }
    }
    return 0;
}

fn matchApiKeyOrToken(text: []const u8, pos: usize): SensitiveMatch? {
    if (isWordBoundaryBefore(text, pos) && startsWithIgnoreCase(text, pos, "Bearer ")) {
        let j = pos + 7;
        while (j < text.len && text[j] == ' ') : (j += 1) {}
        if (matchRedactedPlaceholder(text, j) == 0) {
            const val_start = j;
            while (j < text.len && isTokenChar(text[j])) : (j += 1) {}
            if (j - val_start >= 10) {
                return SensitiveMatch { kind: .ApiKey, keep_prefix_len: 7, total_len: j - pos };
            }
        }
    }
    const known_len = matchKnownKeyPrefix(text, pos);
    if (known_len > 0) {
        return SensitiveMatch { kind: .ApiKey, keep_prefix_len: 0, total_len: known_len };
    }
    if (isWordBoundaryBefore(text, pos)) {
        const kv_keys: [9][]const u8 = [
            "api_key", "apikey", "access_token", "secret_key", "auth_token",
            "private_key", "client_secret", "password", "passwd",
        ];
        let k: usize = 0;
        while (k < kv_keys.len) : (k += 1) {
            const key = kv_keys[k];
            if (startsWithIgnoreCase(text, pos, key)) {
                let j = pos + key.len;
                while (j < text.len && text[j] == ' ') : (j += 1) {}
                if (j < text.len && (text[j] == '=' || text[j] == ':')) {
                    j += 1;
                    while (j < text.len && (text[j] == ' ' || text[j] == '"' || text[j] == '\'')) : (j += 1) {}
                    if (matchRedactedPlaceholder(text, j) > 0) return null;
                    const val_start = j;
                    while (j < text.len && isTokenChar(text[j])) : (j += 1) {}
                    if (j - val_start >= 6) {
                        return SensitiveMatch { kind: .ApiKey, keep_prefix_len: val_start - pos, total_len: j - pos };
                    }
                }
            }
        }
    }
    return null;
}

fn scanNumberMagnitude(text: []const u8, start: usize): usize {
    if (start >= text.len || !isAsciiDigit(text[start])) return 0;
    let j = start;
    let has_digit = false;
    while (j < text.len) {
        const ch = text[j];
        if (isAsciiDigit(ch)) {
            has_digit = true;
            j += 1;
        } else if ((ch == ',' || ch == '.') && j + 1 < text.len && isAsciiDigit(text[j + 1])) {
            j += 1;
        } else {
            break;
        }
    }
    return if (has_digit) j - start else 0;
}

fn scanOptionalScaleSuffix(text: []const u8, pos: usize): usize {
    if (pos >= text.len) return 0;
    if (startsWithExact(text, pos, "万元") || startsWithExact(text, pos, "亿元")) return 6;
    if (startsWithExact(text, pos, "万") || startsWithExact(text, pos, "亿") || startsWithExact(text, pos, "元")) return 3;
    const ch = text[pos];
    if ((ch == 'k' || ch == 'K' || ch == 'M' || ch == 'm' || ch == 'B' || ch == 'b') && isWordBoundaryAfter(text, pos + 1)) {
        return 1;
    }
    return 0;
}

fn matchCurrencySymbolPrefixLen(text: []const u8, pos: usize): usize {
    if (pos >= text.len) return 0;
    if (text[pos] == '$') return 1;
    if (pos + 1 < text.len && text[pos] == 0xC2 && (text[pos + 1] == 0xA5 || text[pos + 1] == 0xA3)) return 2;
    if (pos + 2 < text.len && text[pos] == 0xEF && text[pos + 1] == 0xBF && text[pos + 2] == 0xA5) return 3;
    if (pos + 2 < text.len && text[pos] == 0xE2 && text[pos + 1] == 0x82 && text[pos + 2] == 0xAC) return 3;
    return 0;
}

fn matchPriceOrQuote(text: []const u8, pos: usize): usize {
    const sym_len = matchCurrencySymbolPrefixLen(text, pos);
    if (sym_len > 0) {
        let j = pos + sym_len;
        if (j < text.len && text[j] == ' ') j += 1;
        const num_len = scanNumberMagnitude(text, j);
        if (num_len > 0) {
            j += num_len;
            j += scanOptionalScaleSuffix(text, j);
            return j - pos;
        }
    }
    const codes: [7][]const u8 = ["RMB", "CNY", "USD", "EUR", "GBP", "JPY", "HKD"];
    if (isWordBoundaryBefore(text, pos)) {
        let c: usize = 0;
        while (c < codes.len) : (c += 1) {
            const code = codes[c];
            if (startsWithIgnoreCase(text, pos, code)) {
                let j = pos + code.len;
                let had_sep = false;
                while (j < text.len && (text[j] == ' ' || text[j] == ':')) { had_sep = true; j += 1; }
                if (had_sep || (j < text.len && isAsciiDigit(text[j]))) {
                    const num_len = scanNumberMagnitude(text, j);
                    if (num_len > 0) {
                        j += num_len;
                        j += scanOptionalScaleSuffix(text, j);
                        return j - pos;
                    }
                }
            }
        }
    }
    if (isWordBoundaryBefore(text, pos) && isAsciiDigit(text[pos])) {
        const num_len = scanNumberMagnitude(text, pos);
        if (num_len > 0) {
            let j = pos + num_len;
            if (j < text.len && text[j] == ' ') j += 1;
            const utf8_suffixes: [7][]const u8 = ["万元", "亿元", "人民币", "美元", "欧元", "港元", "元"];
            let u: usize = 0;
            while (u < utf8_suffixes.len) : (u += 1) {
                if (startsWithExact(text, j, utf8_suffixes[u])) return (j + utf8_suffixes[u].len) - pos;
            }
            let a: usize = 0;
            while (a < codes.len) : (a += 1) {
                if (startsWithIgnoreCase(text, j, codes[a]) && isWordBoundaryAfter(text, j + codes[a].len)) {
                    return (j + codes[a].len) - pos;
                }
            }
        }
    }
    return 0;
}

fn matchEmail(text: []const u8, pos: usize): usize {
    if (pos > 0 && isEmailLocalChar(text[pos - 1])) return 0;
    if (!isAsciiAlnum(text[pos])) return 0;
    let j = pos;
    while (j < text.len && isEmailLocalChar(text[j])) : (j += 1) {}
    if (j == pos || j >= text.len || text[j] != '@') return 0;
    j += 1;
    const dom_start = j;
    let last_dot: usize = 0;
    while (j < text.len && isEmailDomainChar(text[j])) : (j += 1) {
        if (text[j] == '.') last_dot = j;
    }
    while (j > dom_start && text[j - 1] == '.') { j -= 1; }
    if (last_dot <= dom_start || last_dot >= j) return 0;
    const tld_len = j - last_dot - 1;
    if (tld_len < 2 || tld_len > 12) return 0;
    let k = last_dot + 1;
    while (k < j) : (k += 1) {
        if (!isAsciiAlpha(text[k])) return 0;
    }
    return j - pos;
}

fn matchIpv4(text: []const u8, pos: usize): usize {
    if (pos > 0 && (isAsciiAlnum(text[pos - 1]) || text[pos - 1] == '.')) return 0;
    if (!isAsciiDigit(text[pos])) return 0;
    let j = pos;
    let octets: u32 = 0;
    while (octets < 4) : (octets += 1) {
        if (octets > 0) {
            if (j >= text.len || text[j] != '.') return 0;
            j += 1;
        }
        let val: u32 = 0;
        let digits: u32 = 0;
        while (j < text.len && isAsciiDigit(text[j]) && digits < 4) : (j += 1) {
            val = val * 10 + ((text[j] - '0') as u32);
            digits += 1;
        }
        if (digits == 0 || digits > 3 || val > 255) return 0;
    }
    if (j < text.len && (isAsciiAlnum(text[j]) || text[j] == '.')) return 0;
    if (j + 1 < text.len && text[j] == ':' && isAsciiDigit(text[j + 1])) {
        let p = j + 1;
        let p_digits: u32 = 0;
        while (p < text.len && isAsciiDigit(text[p]) && p_digits < 6) : (p += 1) { p_digits += 1; }
        if (p_digits >= 1 && p_digits <= 5 && isWordBoundaryAfter(text, p)) j = p;
    }
    return j - pos;
}

fn isDigitSpan(text: []const u8, pos: usize, count: usize): bool {
    if (pos + count > text.len) return false;
    let k: usize = 0;
    while (k < count) : (k += 1) {
        if (!isAsciiDigit(text[pos + k])) return false;
    }
    return true;
}

fn matchStructuredIdCard(text: []const u8, pos: usize): usize {
    if (!isWordBoundaryBefore(text, pos)) return 0;
    // 18-char CN Resident ID (17 digits + [0-9Xx])
    if (pos + 18 <= text.len && isDigitSpan(text, pos, 17)) {
        const last = text[pos + 17];
        if ((isAsciiDigit(last) || last == 'X' || last == 'x') && isWordBoundaryAfter(text, pos + 18)) return 18;
    }
    // US SSN: ddd-dd-dddd
    if (pos + 11 <= text.len && isDigitSpan(text, pos, 3) && text[pos + 3] == '-' &&
        isDigitSpan(text, pos + 4, 2) && text[pos + 6] == '-' && isDigitSpan(text, pos + 7, 4) &&
        isWordBoundaryAfter(text, pos + 11))
    {
        return 11;
    }
    const id_prefixes: [6][]const u8 = ["CUST-", "ACCT-", "ORDER-", "PO-", "ID-", "ID#"];
    let p: usize = 0;
    while (p < id_prefixes.len) : (p += 1) {
        const pref = id_prefixes[p];
        if (startsWithIgnoreCase(text, pos, pref)) {
            let j = pos + pref.len;
            while (j < text.len && isAsciiDigit(text[j])) : (j += 1) {}
            if ((j - (pos + pref.len)) >= 5 && isWordBoundaryAfter(text, j)) return j - pos;
        }
    }
    return 0;
}

fn matchPhoneNumber(text: []const u8, pos: usize): usize {
    // E.164 international phone: +86-138-1234-5678 / +1 415-555-0199
    if (text[pos] == '+' && (pos == 0 || !isAsciiAlnum(text[pos - 1]))) {
        let j = pos + 1;
        let cc_digits: usize = 0;
        while (j < text.len && isAsciiDigit(text[j]) && cc_digits < 3) : (j += 1) { cc_digits += 1; }
        if (cc_digits >= 1 && j < text.len && (text[j] == '-' || text[j] == ' ')) {
            let total_digits = cc_digits;
            let last_digit_end = j;
            while (j < text.len && (isAsciiDigit(text[j]) || text[j] == '-' || text[j] == ' ')) : (j += 1) {
                if (isAsciiDigit(text[j])) { total_digits += 1; last_digit_end = j + 1; }
            }
            if (total_digits >= 10 && total_digits <= 15 && isWordBoundaryAfter(text, last_digit_end)) return last_digit_end - pos;
        }
    }
    if (!isWordBoundaryBefore(text, pos)) return 0;
    // CN 11-digit mobile: 1[3-9]xxxxxxxxx (plain or 3-4-4)
    if (text[pos] == '1' && pos + 1 < text.len && text[pos + 1] >= '3' && text[pos + 1] <= '9') {
        if (isDigitSpan(text, pos, 11) && isWordBoundaryAfter(text, pos + 11)) return 11;
        if (pos + 13 <= text.len) {
            const sep = text[pos + 3];
            if ((sep == '-' || sep == ' ') && text[pos + 8] == sep &&
                isDigitSpan(text, pos, 3) && isDigitSpan(text, pos + 4, 4) && isDigitSpan(text, pos + 9, 4) &&
                isWordBoundaryAfter(text, pos + 13)) return 13;
        }
    }
    // US/Intl hyphenated 3-3-4
    if (pos + 12 <= text.len && isDigitSpan(text, pos, 3) && text[pos + 3] == '-' &&
        isDigitSpan(text, pos + 4, 3) && text[pos + 7] == '-' && isDigitSpan(text, pos + 8, 4) &&
        isWordBoundaryAfter(text, pos + 12)) return 12;
    // CN landline: 0xx-xxxxxxxx / 0xxx-xxxxxxx
    if (text[pos] == '0' && pos + 11 <= text.len) {
        let j = pos + 1;
        let area: usize = 1;
        while (j < text.len && isAsciiDigit(text[j]) && area < 4) : (j += 1) { area += 1; }
        if ((area == 3 || area == 4) && j < text.len && text[j] == '-') {
            j += 1;
            const local_start = j;
            while (j < text.len && isAsciiDigit(text[j])) : (j += 1) {}
            const local = j - local_start;
            if ((local == 7 || local == 8) && isWordBoundaryAfter(text, j)) return j - pos;
        }
    }
    return 0;
}

fn matchLongNumericId(text: []const u8, pos: usize): usize {
    if (!isWordBoundaryBefore(text, pos) || !isAsciiDigit(text[pos])) return 0;
    let j = pos;
    while (j < text.len && isAsciiDigit(text[j])) : (j += 1) {}
    return if ((j - pos) >= 9 && isWordBoundaryAfter(text, j)) j - pos else 0;
}

fn matchCustomerNameAt(text: []const u8, pos: usize, customer_names: []const []const u8): usize {
    let best: usize = 0;
    let i: usize = 0;
    while (i < customer_names.len) : (i += 1) {
        const name = customer_names[i];
        if (name.len < 2 || name.len <= best) continue;
        if (startsWithIgnoreCase(text, pos, name)) {
            const ok_before = if (isAsciiAlnum(name[0])) isWordBoundaryBefore(text, pos) else true;
            const ok_after = if (isAsciiAlnum(name[name.len - 1])) isWordBoundaryAfter(text, pos + name.len) else true;
            if (ok_before && ok_after) best = name.len;
        }
    }
    return best;
}

fn matchSensitiveToken(text: []const u8, pos: usize, customer_names: []const []const u8): SensitiveMatch? {
    const cust_len = matchCustomerNameAt(text, pos, customer_names);
    if (cust_len > 0) return SensitiveMatch { kind: .Customer, keep_prefix_len: 0, total_len: cust_len };
    if (ak := matchApiKeyOrToken(text, pos)) return ak;
    const price_len = matchPriceOrQuote(text, pos);
    if (price_len > 0) return SensitiveMatch { kind: .Price, keep_prefix_len: 0, total_len: price_len };
    const email_len = matchEmail(text, pos);
    if (email_len > 0) return SensitiveMatch { kind: .Email, keep_prefix_len: 0, total_len: email_len };
    const ip_len = matchIpv4(text, pos);
    if (ip_len > 0) return SensitiveMatch { kind: .Ip, keep_prefix_len: 0, total_len: ip_len };
    const id_len = matchStructuredIdCard(text, pos);
    if (id_len > 0) return SensitiveMatch { kind: .IdCard, keep_prefix_len: 0, total_len: id_len };
    const phone_len = matchPhoneNumber(text, pos);
    if (phone_len > 0) return SensitiveMatch { kind: .Phone, keep_prefix_len: 0, total_len: phone_len };
    const long_id_len = matchLongNumericId(text, pos);
    if (long_id_len > 0) return SensitiveMatch { kind: .IdCard, keep_prefix_len: 0, total_len: long_id_len };
    return null;
}

/// Scans `text` for any unredacted PII, API keys, IPv4 addresses, commercial prices/quotes,
/// or registered customer names without heap allocation.
pub fn scanSensitivePatterns(text: []const u8, customer_names: []const []const u8): SensitiveScanReport {
    let rep = SensitiveScanReport{};
    let i: usize = 0;
    while (i < text.len) {
        const ph = matchRedactedPlaceholder(text, i);
        if (ph > 0) { i += ph; continue; }
        if (m := matchSensitiveToken(text, i, customer_names)) {
            switch (m.kind) {
                .Customer => rep.customer_hits += 1,
                .ApiKey => rep.api_key_hits += 1,
                .Price => rep.price_hits += 1,
                .Email => rep.email_hits += 1,
                .Ip => rep.ip_hits += 1,
                .IdCard => rep.id_hits += 1,
                .Phone => rep.phone_hits += 1,
            }
            i += m.total_len;
            continue;
        }
        i += 1;
    }
    return rep;
}

/// Deterministically redacts PII (emails, phones, IDs, IPv4), API keys/tokens, commercial
/// prices/quotes (`¥`/`$`/`RMB`/`USD` + amounts), and custom customer names (leveraging
/// `cap:security/redact`'s `EnvSecretRedactor` for longest-match exact scrubbing),
/// returning per-category counts and post-redaction verification status.
pub fn redactForPublicEval(alloc: std.mem.Allocator, raw: []const u8, customer_names: []const []const u8): RedactionResult! {
    let customer_count: u32 = 0;
    let stage1 = OwnedBytes.init(alloc);
    defer stage1.deinit();

    // Stage 1: Longest-match-first scrubbing of customer names >= MIN_SECRET_LENGTH via `cap:security/redact`.
    let redactor = EnvSecretRedactor.init(alloc);
    defer redactor.deinit();
    let ci: usize = 0;
    while (ci < customer_names.len) : (ci += 1) {
        if (customer_names[ci].len >= MIN_SECRET_LENGTH) {
            redactor.registerSecret("CUSTOMER", customer_names[ci]) catch return DualTrackError.OutOfMemory;
        }
    }
    if (redactor.isActive()) {
        let scrubbed = redactor.redactText(raw) catch return DualTrackError.OutOfMemory;
        defer scrubbed.deinit();
        const s = scrubbed.asSlice();
        const marker = "[REDACTED:CUSTOMER]";
        let p: usize = 0;
        while (p < s.len) {
            if (startsWithExact(s, p, marker)) {
                stage1.appendSlice("<REDACTED_CUSTOMER>") catch return DualTrackError.OutOfMemory;
                customer_count += 1;
                p += marker.len;
            } else {
                stage1.appendByte(s[p]) catch return DualTrackError.OutOfMemory;
                p += 1;
            }
        }
    } else {
        stage1.appendSlice(raw) catch return DualTrackError.OutOfMemory;
    }

    // Stage 2: Unified single-pass deterministic PII, API key, IPv4, price/quote & customer scrubbing.
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let counts = SensitiveScanReport { customer_hits: customer_count };
    const src = stage1.asSlice();
    let i: usize = 0;
    while (i < src.len) {
        const ph = matchRedactedPlaceholder(src, i);
        if (ph > 0) {
            out.appendSlice(src[i .. i + ph]) catch return DualTrackError.OutOfMemory;
            i += ph;
            continue;
        }
        if (m := matchSensitiveToken(src, i, customer_names)) {
            if (m.keep_prefix_len > 0) out.appendSlice(src[i .. i + m.keep_prefix_len]) catch return DualTrackError.OutOfMemory;
            out.appendSlice(placeholderForKind(m.kind)) catch return DualTrackError.OutOfMemory;
            switch (m.kind) {
                .Customer => counts.customer_hits += 1,
                .ApiKey => counts.api_key_hits += 1,
                .Price => counts.price_hits += 1,
                .Email => counts.email_hits += 1,
                .Ip => counts.ip_hits += 1,
                .IdCard => counts.id_hits += 1,
                .Phone => counts.phone_hits += 1,
            }
            i += m.total_len;
            continue;
        }
        out.appendByte(src[i]) catch return DualTrackError.OutOfMemory;
        i += 1;
    }

    const post_scan = scanSensitivePatterns(out.asSlice(), customer_names);
    return RedactionResult {
        sanitized: out, redaction_count: counts.totalHits(), email_count: counts.email_hits,
        phone_count: counts.phone_hits, id_count: counts.id_hits, api_key_count: counts.api_key_hits,
        ip_count: counts.ip_hits, price_count: counts.price_hits, customer_count: counts.customer_hits,
        verified_clean: post_scan.isClean(), active: true,
    };
}

// ============================================================================
// 3. Internal Owned Storage Types & Helpers
// ============================================================================

struct StoredProposal {
    proposal_id: OwnedBytes,
    track: EvolutionTrack,
    source_layer: EvolutionScopeLayer,
    target_layer: EvolutionScopeLayer,
    tenant_id: OwnedBytes,
    org_id: OwnedBytes,
    user_id: OwnedBytes,
    app_id: OwnedBytes,
    dom_id: OwnedBytes,
    rule_text: OwnedBytes,
    sanitized_rule: OwnedBytes,
    allow_pub_eval: bool,
    redaction_count: u32,
    verified_clean: bool,
    distinct_projects: ManagedStringMap<u8>,
    distinct_users: ManagedStringMap<u8>,
    distinct_orgs: ManagedStringMap<u8>,
    positive_hits: u32,
    rejected_hits: u32,
    confidence_sum: u64,
    promoted: bool,
    promoted_layer: EvolutionScopeLayer?,
    pareto_passed: bool,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_) {
        _.proposal_id.deinit(); _.tenant_id.deinit(); _.org_id.deinit(); _.user_id.deinit();
        _.app_id.deinit(); _.dom_id.deinit(); _.rule_text.deinit(); _.sanitized_rule.deinit();
        _.distinct_projects.deinit(); _.distinct_users.deinit(); _.distinct_orgs.deinit();
    }

    fn avgConfidenceBps(): u16 {
        if (_.positive_hits == 0) return 0;
        const cnt = _.positive_hits as u64;
        const avg = (_.confidence_sum + (cnt / 2)) / cnt;
        return if (avg > (DUAL_TRACK_BPS_SCALE as u64)) DUAL_TRACK_BPS_SCALE else (avg as u16);
    }

    fn toSnapshot(alloc: std.mem.Allocator): EvolutionProposal! {
        let pid = dupStr(alloc, _.proposal_id.asSlice())?; errdefer pid.deinit();
        let tid = dupStr(alloc, _.tenant_id.asSlice())?; errdefer tid.deinit();
        let oid = dupStr(alloc, _.org_id.asSlice())?; errdefer oid.deinit();
        let uid = dupStr(alloc, _.user_id.asSlice())?; errdefer uid.deinit();
        let aid = dupStr(alloc, _.app_id.asSlice())?; errdefer aid.deinit();
        let did = dupStr(alloc, _.dom_id.asSlice())?; errdefer did.deinit();
        let rtxt = dupStr(alloc, _.rule_text.asSlice())?; errdefer rtxt.deinit();
        let srule = dupStr(alloc, _.sanitized_rule.asSlice())?; errdefer srule.deinit();
        return EvolutionProposal {
            proposal_id: pid, track: _.track, source_layer: _.source_layer, target_layer: _.target_layer,
            tenant_id: tid, org_id: oid, user_id: uid, app_id: aid, dom_id: did,
            rule_text: rtxt, sanitized_rule: srule, allow_pub_eval: _.allow_pub_eval,
            redaction_count: _.redaction_count, verified_clean: _.verified_clean,
            distinct_projects: _.distinct_projects.count() as u32,
            distinct_users: _.distinct_users.count() as u32,
            distinct_orgs: _.distinct_orgs.count() as u32,
            positive_hits: _.positive_hits, rejected_hits: _.rejected_hits,
            avg_confidence_bps: _.avgConfidenceBps(), promoted: _.promoted,
            promoted_layer: _.promoted_layer, pareto_passed: _.pareto_passed,
            created_at_ms: _.created_at_ms, updated_at_ms: _.updated_at_ms, active: true,
        };
    }
}

struct UpsertSpec {
    key: []const u8, id_prefix: []const u8, track: EvolutionTrack, target_layer: EvolutionScopeLayer,
    tenant_id: []const u8, org_id: []const u8, user_id: []const u8, app_id: []const u8, dom_id: []const u8,
    rule_text: []const u8, sanitized_rule: []const u8, allow_pub_eval: bool, redaction_count: u32,
    verified_clean: bool, project_id: []const u8, feedback: FeedbackKind, confidence_bps: u16, now_ms: i64,
}

fn cloneDecision(alloc: std.mem.Allocator, src: *const EvolutionDecision): EvolutionDecision! {
    let pid = dupStr(alloc, src.proposal_id.asSlice())?; errdefer pid.deinit();
    let vis = dupStr(alloc, src.visibility.asSlice())?; errdefer vis.deinit();
    let actor = dupStr(alloc, src.actor_id.asSlice())?; errdefer actor.deinit();
    let reason = dupStr(alloc, src.reason.asSlice())?; errdefer reason.deinit();
    let srule = dupStr(alloc, src.sanitized_rule.asSlice())?; errdefer srule.deinit();
    let cue = dupStr(alloc, src.ledger_cue.asSlice())?; errdefer cue.deinit();
    let lesson = dupStr(alloc, src.ledger_lesson.asSlice())?; errdefer lesson.deinit();
    let evidence = dupStr(alloc, src.ledger_evidence.asSlice())?; errdefer evidence.deinit();
    return EvolutionDecision {
        approved: src.approved, status: src.status, track: src.track, proposal_id: pid,
        target_layer: src.target_layer, visibility: vis, actor_id: actor, reason: reason,
        sanitized_rule: srule, redaction_count: src.redaction_count, pareto_passed: src.pareto_passed,
        baseline_score_bps: src.baseline_score_bps, candidate_score_bps: src.candidate_score_bps,
        score_gain_bps: src.score_gain_bps, baseline_pass_rate_bps: src.baseline_pass_rate_bps,
        candidate_pass_rate_bps: src.candidate_pass_rate_bps, token_delta_bps: src.token_delta_bps,
        latency_delta_bps: src.latency_delta_bps, rollback_to_version: src.rollback_to_version,
        promoted_version: src.promoted_version, ledger_cue: cue, ledger_lesson: lesson,
        ledger_evidence: evidence, decided_at_ms: src.decided_at_ms, active: true,
    };
}

fn makeCompositeKey(alloc: std.mem.Allocator, parts: []const []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (i > 0) out.appendByte(0x1F) catch return DualTrackError.OutOfMemory;
        out.appendSlice(parts[i]) catch return DualTrackError.OutOfMemory;
    }
    return out;
}

// ============================================================================
// 4. DualTrackEvolutionEngine
// ============================================================================

/// Multi-tenant Dual-Track Evolution Engine enforcing strict PrivTrack isolation
/// (`Prj -> User`, `Prj -> Org`) and PubEvalTrack sanitized + Pareto-gated promotion
/// (`-> App` / `Dom`) via same-package `HarnessEvolutionCompiler`.
pub struct DualTrackEvolutionEngine {
    alloc: std.mem.Allocator,
    config: DualTrackConfig,
    customer_names: ManagedVec<OwnedBytes>,
    proposals: ManagedVec<StoredProposal>,
    proposal_id_index: ManagedStringMap<usize>,
    proposal_key_index: ManagedStringMap<usize>,
    audit_decisions: ManagedVec<EvolutionDecision>,
    next_seq: u64 = 1,
    total_feedback_events: u64 = 0,
    total_redactions_applied: u64 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, config: DualTrackConfig): DualTrackEvolutionEngine! {
        if (!config.isValid()) return DualTrackError.InvalidConfig;
        return DualTrackEvolutionEngine {
            alloc: alloc, config: config,
            customer_names: ManagedVec<OwnedBytes>.init(alloc),
            proposals: ManagedVec<StoredProposal>.init(alloc),
            proposal_id_index: ManagedStringMap<usize>.init(alloc),
            proposal_key_index: ManagedStringMap<usize>.init(alloc),
            audit_decisions: ManagedVec<EvolutionDecision>.init(alloc),
            next_seq: 1, total_feedback_events: 0, total_redactions_applied: 0, active: true,
        };
    }

    ~init() {
        if (_.active) {
            let c: usize = 0; while (c < _.customer_names.items.len) : (c += 1) { _.customer_names.items[c].deinit(); }
            _.customer_names.deinit();
            let p: usize = 0; while (p < _.proposals.items.len) : (p += 1) { _.proposals.items[p].deinit(); }
            _.proposals.deinit();
            _.proposal_id_index.deinit();
            _.proposal_key_index.deinit();
            let d: usize = 0; while (d < _.audit_decisions.items.len) : (d += 1) { _.audit_decisions.items[d].deinit(); }
            _.audit_decisions.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    /// Registers a sensitive customer / client name so `PubEvalTrack` automatically
    /// redacts it to `<REDACTED_CUSTOMER>` and blocks leaks.
    pub fn registerCustomerName(*_, name: []const u8): void! {
        if (name.len < 2) return;
        let i: usize = 0;
        while (i < _.customer_names.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.customer_names.items[i].asSlice(), name)) return;
        }
        let owned = dupStr(_.alloc, name)?;
        errdefer owned.deinit();
        _.customer_names.push(owned) catch return DualTrackError.OutOfMemory;
    }

    fn collectCustomerSlices(alloc: std.mem.Allocator): ManagedVec<[]const u8>! {
        let out = ManagedVec<[]const u8>.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.customer_names.items.len) : (i += 1) {
            out.push(_.customer_names.items[i].asSlice()) catch return DualTrackError.OutOfMemory;
        }
        return out;
    }

    fn upsertProposal(*_, spec: UpsertSpec): usize! {
        const clamped_conf: u16 = if (spec.confidence_bps > DUAL_TRACK_BPS_SCALE) DUAL_TRACK_BPS_SCALE else spec.confidence_bps;
        if (existing_idx := _.proposal_key_index.get(spec.key)) {
            let prop = &_.proposals.items[existing_idx];
            if (spec.feedback == .Rejected) {
                prop.rejected_hits += 1;
            } else {
                prop.positive_hits += 1;
                prop.confidence_sum += clamped_conf as u64;
                if (spec.project_id.len > 0) prop.distinct_projects.put(spec.project_id, 1) catch return DualTrackError.OutOfMemory;
                if (spec.user_id.len > 0) prop.distinct_users.put(spec.user_id, 1) catch return DualTrackError.OutOfMemory;
                if (spec.org_id.len > 0) prop.distinct_orgs.put(spec.org_id, 1) catch return DualTrackError.OutOfMemory;
            }
            if (spec.redaction_count > prop.redaction_count) prop.redaction_count = spec.redaction_count;
            if (!spec.verified_clean) prop.verified_clean = false;
            if (spec.now_ms > prop.updated_at_ms) prop.updated_at_ms = spec.now_ms;
            return existing_idx;
        }

        let pid = OwnedBytes.init(_.alloc); errdefer pid.deinit();
        pid.appendFmt("{s}_{d}", .{ spec.id_prefix, _.next_seq }) catch return DualTrackError.OutOfMemory;
        _.next_seq += 1;

        let tid = dupStr(_.alloc, spec.tenant_id)?; errdefer tid.deinit();
        let oid = dupStr(_.alloc, spec.org_id)?; errdefer oid.deinit();
        let uid = dupStr(_.alloc, spec.user_id)?; errdefer uid.deinit();
        let aid = dupStr(_.alloc, spec.app_id)?; errdefer aid.deinit();
        let did = dupStr(_.alloc, spec.dom_id)?; errdefer did.deinit();
        let rtxt = dupStr(_.alloc, spec.rule_text)?; errdefer rtxt.deinit();
        let srule = dupStr(_.alloc, spec.sanitized_rule)?; errdefer srule.deinit();
        let d_proj = ManagedStringMap<u8>.init(_.alloc); errdefer d_proj.deinit();
        let d_user = ManagedStringMap<u8>.init(_.alloc); errdefer d_user.deinit();
        let d_org = ManagedStringMap<u8>.init(_.alloc); errdefer d_org.deinit();

        let pos_hits: u32 = 0;
        let rej_hits: u32 = 0;
        let conf_sum: u64 = 0;
        if (spec.feedback == .Rejected) {
            rej_hits = 1;
        } else {
            pos_hits = 1;
            conf_sum = clamped_conf as u64;
            if (spec.project_id.len > 0) d_proj.put(spec.project_id, 1) catch return DualTrackError.OutOfMemory;
            if (spec.user_id.len > 0) d_user.put(spec.user_id, 1) catch return DualTrackError.OutOfMemory;
            if (spec.org_id.len > 0) d_org.put(spec.org_id, 1) catch return DualTrackError.OutOfMemory;
        }

        const idx = _.proposals.items.len;
        _.proposals.push(StoredProposal {
            proposal_id: pid, track: spec.track, source_layer: .Prj, target_layer: spec.target_layer,
            tenant_id: tid, org_id: oid, user_id: uid, app_id: aid, dom_id: did,
            rule_text: rtxt, sanitized_rule: srule, allow_pub_eval: spec.allow_pub_eval,
            redaction_count: spec.redaction_count, verified_clean: spec.verified_clean,
            distinct_projects: d_proj, distinct_users: d_user, distinct_orgs: d_org,
            positive_hits: pos_hits, rejected_hits: rej_hits, confidence_sum: conf_sum,
            promoted: false, promoted_layer: null, pareto_passed: false,
            created_at_ms: spec.now_ms, updated_at_ms: spec.now_ms,
        }) catch return DualTrackError.OutOfMemory;

        _.proposal_key_index.put(spec.key, idx) catch {
            _.proposals.items[idx].deinit();
            * = _.proposals.pop();
            return DualTrackError.OutOfMemory;
        };
        _.proposal_id_index.put(_.proposals.items[idx].proposal_id.asSlice(), idx) catch {
            _.proposals.items[idx].deinit();
            * = _.proposals.pop();
            return DualTrackError.OutOfMemory;
        };
        return idx;
    }

    /// Records a user/project feedback event into `PrivTrack` (`Prj -> User` and `Prj -> Org`)
    /// and — ONLY when `allow_pub_eval == true` — redacts & aggregates into `PubEvalTrack`.
    pub fn recordFeedback(*_, input: EvolutionFeedbackInput): FeedbackReceipt! {
        if (input.tenant_id.len == 0) return DualTrackError.EmptyTenantId;
        if (input.org_id.len == 0) return DualTrackError.EmptyOrgId;
        if (input.user_id.len == 0) return DualTrackError.EmptyUserId;
        if (input.project_id.len == 0) return DualTrackError.EmptyProjectId;
        if (input.rule_candidate.len == 0) return DualTrackError.EmptyRuleText;

        _.total_feedback_events += 1;

        const usr_parts: [5][]const u8 = ["priv_usr", input.tenant_id, input.org_id, input.user_id, input.rule_candidate];
        let usr_key = makeCompositeKey(_.alloc, &usr_parts)?;
        defer usr_key.deinit();
        const usr_idx = _.upsertProposal(UpsertSpec {
            key: usr_key.asSlice(), id_prefix: "priv_usr", track: .PrivTrack, target_layer: .User,
            tenant_id: input.tenant_id, org_id: input.org_id, user_id: input.user_id,
            app_id: input.app_id, dom_id: input.dom_id, rule_text: input.rule_candidate, sanitized_rule: "",
            allow_pub_eval: false, redaction_count: 0, verified_clean: false, project_id: input.project_id,
            feedback: input.feedback, confidence_bps: input.confidence_bps, now_ms: input.created_at_ms,
        })?;

        const org_parts: [4][]const u8 = ["priv_org", input.tenant_id, input.org_id, input.rule_candidate];
        let org_key = makeCompositeKey(_.alloc, &org_parts)?;
        defer org_key.deinit();
        const org_idx = _.upsertProposal(UpsertSpec {
            key: org_key.asSlice(), id_prefix: "priv_org", track: .PrivTrack, target_layer: .Org,
            tenant_id: input.tenant_id, org_id: input.org_id, user_id: input.user_id,
            app_id: input.app_id, dom_id: input.dom_id, rule_text: input.rule_candidate, sanitized_rule: "",
            allow_pub_eval: false, redaction_count: 0, verified_clean: false, project_id: input.project_id,
            feedback: input.feedback, confidence_bps: input.confidence_bps, now_ms: input.created_at_ms,
        })?;

        let pub_pid = OwnedBytes.init(_.alloc); errdefer pub_pid.deinit();
        let pub_sanitized = OwnedBytes.init(_.alloc); errdefer pub_sanitized.deinit();
        let red_count: u32 = 0;
        let is_clean = true;

        if (input.allow_pub_eval) {
            let cust_slices = _.collectCustomerSlices(_.alloc)?;
            defer cust_slices.deinit();
            let red = redactForPublicEval(_.alloc, input.rule_candidate, cust_slices.asSlice())?;
            defer red.deinit();

            red_count = red.redaction_count;
            is_clean = red.verified_clean;
            _.total_redactions_applied += red_count as u64;
            pub_sanitized.appendSlice(red.text()) catch return DualTrackError.OutOfMemory;

            const pub_parts: [4][]const u8 = ["pub_eval", input.app_id, input.dom_id, red.text()];
            let pub_key = makeCompositeKey(_.alloc, &pub_parts)?;
            defer pub_key.deinit();
            const target_pub_layer: EvolutionScopeLayer = if (input.app_id.len > 0) .App else .Dom;
            const pub_idx = _.upsertProposal(UpsertSpec {
                key: pub_key.asSlice(), id_prefix: "pub_eval", track: .PubEvalTrack, target_layer: target_pub_layer,
                tenant_id: "", org_id: input.org_id, user_id: "",
                app_id: input.app_id, dom_id: input.dom_id, rule_text: "", sanitized_rule: red.text(),
                allow_pub_eval: true, redaction_count: red_count, verified_clean: is_clean, project_id: input.project_id,
                feedback: input.feedback, confidence_bps: input.confidence_bps, now_ms: input.created_at_ms,
            })?;
            pub_pid.appendSlice(_.proposals.items[pub_idx].proposal_id.asSlice()) catch return DualTrackError.OutOfMemory;
        }

        let usr_pid = dupStr(_.alloc, _.proposals.items[usr_idx].proposal_id.asSlice())?; errdefer usr_pid.deinit();
        let org_pid = dupStr(_.alloc, _.proposals.items[org_idx].proposal_id.asSlice())?; errdefer org_pid.deinit();
        return FeedbackReceipt {
            priv_user_proposal_id: usr_pid, priv_org_proposal_id: org_pid,
            pub_eval_proposal_id: pub_pid, sanitized_rule: pub_sanitized,
            redaction_count: red_count, verified_clean: is_clean, active: true,
        };
    }

    fn isPrivUserReady(prop: *const StoredProposal): bool {
        if (prop.promoted || prop.track != .PrivTrack || prop.target_layer != .User) return false;
        return (prop.distinct_projects.count() as u32) >= _.config.priv_user_min_projects &&
            prop.avgConfidenceBps() >= _.config.priv_user_min_confidence_bps;
    }

    fn isPrivOrgReady(prop: *const StoredProposal): bool {
        if (prop.promoted || prop.track != .PrivTrack || prop.target_layer != .Org) return false;
        const users_ok = (prop.distinct_users.count() as u32) >= _.config.priv_org_min_users_or_projects;
        const prjs_ok = (prop.distinct_projects.count() as u32) >= _.config.priv_org_min_users_or_projects;
        return (users_ok || prjs_ok) && prop.avgConfidenceBps() >= _.config.priv_org_min_confidence_bps;
    }

    fn isPubEvalReady(prop: *const StoredProposal): bool {
        if (prop.promoted || prop.track != .PubEvalTrack || !prop.allow_pub_eval) return false;
        return prop.verified_clean &&
            (prop.distinct_orgs.count() as u32) >= _.config.pub_min_distinct_orgs &&
            prop.positive_hits >= _.config.pub_min_hits &&
            prop.avgConfidenceBps() >= _.config.pub_min_confidence_bps;
    }

    pub fn getProposal(alloc: std.mem.Allocator, proposal_id: []const u8): EvolutionProposal?! {
        const idx = _.proposal_id_index.get(proposal_id) orelse return null;
        return _.proposals.items[idx].toSnapshot(alloc)?;
    }

    static fn pushSnap(alloc: std.mem.Allocator, out: *ManagedVec<EvolutionProposal>, p: *const StoredProposal): void! {
        let snap = p.toSnapshot(alloc)?;
        out.push(snap) catch { snap.deinit(); return DualTrackError.OutOfMemory; };
    }

    pub fn listReadyPrivUserProposals(alloc: std.mem.Allocator, tenant_id: []const u8, org_id: []const u8, user_id: []const u8): ManagedVec<EvolutionProposal>! {
        let out = ManagedVec<EvolutionProposal>.init(alloc);
        errdefer deinitProposalList(*out);
        let i: usize = 0;
        while (i < _.proposals.items.len) : (i += 1) {
            const p = &_.proposals.items[i];
            if (_.isPrivUserReady(p) && std.mem.eql(u8, p.tenant_id.asSlice(), tenant_id) &&
                std.mem.eql(u8, p.org_id.asSlice(), org_id) && std.mem.eql(u8, p.user_id.asSlice(), user_id))
            {
                DualTrackEvolutionEngine.pushSnap(alloc, *out, p)?;
            }
        }
        return out;
    }

    pub fn listReadyPrivOrgProposals(alloc: std.mem.Allocator, tenant_id: []const u8, org_id: []const u8): ManagedVec<EvolutionProposal>! {
        let out = ManagedVec<EvolutionProposal>.init(alloc);
        errdefer deinitProposalList(*out);
        let i: usize = 0;
        while (i < _.proposals.items.len) : (i += 1) {
            const p = &_.proposals.items[i];
            if (_.isPrivOrgReady(p) && std.mem.eql(u8, p.tenant_id.asSlice(), tenant_id) &&
                std.mem.eql(u8, p.org_id.asSlice(), org_id))
            {
                DualTrackEvolutionEngine.pushSnap(alloc, *out, p)?;
            }
        }
        return out;
    }

    pub fn listReadyPubEvalProposals(alloc: std.mem.Allocator, app_id: []const u8, dom_id: []const u8): ManagedVec<EvolutionProposal>! {
        let out = ManagedVec<EvolutionProposal>.init(alloc);
        errdefer deinitProposalList(*out);
        let i: usize = 0;
        while (i < _.proposals.items.len) : (i += 1) {
            const p = &_.proposals.items[i];
            if (_.isPubEvalReady(p) &&
                (app_id.len == 0 || std.mem.eql(u8, p.app_id.asSlice(), app_id)) &&
                (dom_id.len == 0 || std.mem.eql(u8, p.dom_id.asSlice(), dom_id)))
            {
                DualTrackEvolutionEngine.pushSnap(alloc, *out, p)?;
            }
        }
        return out;
    }

    fn recordAudit(*_, src: *const EvolutionDecision): void! {
        let copy = cloneDecision(_.alloc, src)?;
        _.audit_decisions.push(copy) catch { copy.deinit(); return DualTrackError.OutOfMemory; };
    }

    fn emitSimpleDecision(
        *_, approved: bool, status: EvolutionDecisionStatus, track: EvolutionTrack,
        proposal_id: []const u8, target_layer: EvolutionScopeLayer, visibility: []const u8,
        actor_id: []const u8, reason: []const u8, sanitized_rule: []const u8,
        redaction_count: u32, decided_at_ms: i64,
    ): EvolutionDecision! {
        let pid = dupStr(_.alloc, proposal_id)?; errdefer pid.deinit();
        let vis = dupStr(_.alloc, visibility)?; errdefer vis.deinit();
        let actor = dupStr(_.alloc, actor_id)?; errdefer actor.deinit();
        let rsn = dupStr(_.alloc, reason)?; errdefer rsn.deinit();
        let srule = dupStr(_.alloc, sanitized_rule)?; errdefer srule.deinit();
        let cue = OwnedBytes.init(_.alloc); errdefer cue.deinit();
        let lesson = OwnedBytes.init(_.alloc); errdefer lesson.deinit();
        let evidence = OwnedBytes.init(_.alloc); errdefer evidence.deinit();

        let d = EvolutionDecision {
            approved: approved, status: status, track: track, proposal_id: pid,
            target_layer: target_layer, visibility: vis, actor_id: actor, reason: rsn,
            sanitized_rule: srule, redaction_count: redaction_count,
            ledger_cue: cue, ledger_lesson: lesson, ledger_evidence: evidence,
            decided_at_ms: decided_at_ms, active: true,
        };
        errdefer d.deinit();
        _.recordAudit(&d)?;
        return d;
    }

    /// Approves (or rejects with audit trail) a `PrivTrack` promotion (`Prj -> User` or `Prj -> Org`).
    /// Enforces strict tenant/org/user boundary, RBAC role authorization, and evidence/confidence thresholds.
    pub fn approvePrivPromotion(*_, req: PrivApprovalRequest): EvolutionDecision! {
        if (req.proposal_id.len == 0) return DualTrackError.EmptyProposalId;
        if (req.target_layer != .User && req.target_layer != .Org) return DualTrackError.InvalidTargetLayer;
        const idx = _.proposal_id_index.get(req.proposal_id) orelse return DualTrackError.ProposalNotFound;
        const prop = &_.proposals.items[idx];
        if (prop.track != .PrivTrack) return DualTrackError.InvalidTargetLayer;
        if (prop.promoted) return DualTrackError.AlreadyPromoted;

        const vis = if (req.target_layer == .Org) "org" else "priv";

        if (!std.mem.eql(u8, req.approver_tenant_id, prop.tenant_id.asSlice()) ||
            !std.mem.eql(u8, req.approver_org_id, prop.org_id.asSlice()))
        {
            return _.emitSimpleDecision(false, .RejectedAccessDenied, .PrivTrack, req.proposal_id, req.target_layer, vis,
                req.approver_user_id, "cross-tenant or cross-org boundary violation", "", 0, req.decided_at_ms);
        }

        if (req.target_layer == .User) {
            if (prop.target_layer != .User || !std.mem.eql(u8, req.approver_user_id, prop.user_id.asSlice())) {
                return _.emitSimpleDecision(false, .RejectedAccessDenied, .PrivTrack, req.proposal_id, .User, vis,
                    req.approver_user_id, "private user promotion requires matching owner user_id", "", 0, req.decided_at_ms);
            }
            if (!_.isPrivUserReady(prop)) {
                return _.emitSimpleDecision(false, .RejectedThreshold, .PrivTrack, req.proposal_id, .User, vis,
                    req.approver_user_id, "insufficient distinct projects or confidence for Prj->User promotion", "", 0, req.decided_at_ms);
            }
        } else {
            if (prop.target_layer != .Org || !canRoleApproveOrg(req.approver_role)) {
                return _.emitSimpleDecision(false, .RejectedAccessDenied, .PrivTrack, req.proposal_id, .Org, vis,
                    req.approver_user_id, "Prj->Org promotion requires Lead, Admin, or OrgOwner RBAC role", "", 0, req.decided_at_ms);
            }
            if (!_.isPrivOrgReady(prop)) {
                return _.emitSimpleDecision(false, .RejectedThreshold, .PrivTrack, req.proposal_id, .Org, vis,
                    req.approver_user_id, "insufficient cross-user/project evidence or confidence for Prj->Org promotion", "", 0, req.decided_at_ms);
            }
        }

        _.proposals.items[idx].promoted = true;
        _.proposals.items[idx].promoted_layer = req.target_layer;
        _.proposals.items[idx].updated_at_ms = req.decided_at_ms;
        const reason = if (req.target_layer == .Org)
            "approved PrivTrack Prj->Org team SOP promotion within org boundary"
        else
            "approved PrivTrack Prj->User personal habit promotion within user boundary";
        return _.emitSimpleDecision(true, .Approved, .PrivTrack, req.proposal_id, req.target_layer, vis,
            req.approver_user_id, reason, "", 0, req.decided_at_ms);
    }

    /// Evaluates and promotes a `PubEvalTrack` proposal to `App` or `Dom`:
    ///   1. Enforces explicit `allow_pub_eval == true` opt-in & cross-org evidence threshold
    ///   2. Verifies zero remaining PII / commercial pricing / customer leaks (`scanSensitivePatterns`)
    ///   3. Delegates multi-objective baseline-vs-candidate evaluation directly to same-package
    ///      `./harnessCompiler.cp`'s `HarnessEvolutionCompiler` Pareto gate.
    pub fn evaluateAndPromotePublic(*_, sub: PubEvalSubmission): EvolutionDecision! {
        if (sub.proposal_id.len == 0) return DualTrackError.EmptyProposalId;
        if (sub.target_layer != .App && sub.target_layer != .Dom) return DualTrackError.InvalidTargetLayer;
        const idx = _.proposal_id_index.get(sub.proposal_id) orelse return DualTrackError.ProposalNotFound;
        const prop = &_.proposals.items[idx];
        if (prop.promoted) return DualTrackError.AlreadyPromoted;

        if (!prop.allow_pub_eval || prop.track != .PubEvalTrack) {
            return _.emitSimpleDecision(false, .RejectedOptInMissing, .PubEvalTrack, sub.proposal_id, sub.target_layer, "pub",
                "pareto_gate", "PubEvalTrack requires explicit allow_pub_eval=true opt-in", "", 0, sub.decided_at_ms);
        }

        if ((prop.distinct_orgs.count() as u32) < _.config.pub_min_distinct_orgs ||
            prop.positive_hits < _.config.pub_min_hits ||
            prop.avgConfidenceBps() < _.config.pub_min_confidence_bps)
        {
            return _.emitSimpleDecision(false, .RejectedThreshold, .PubEvalTrack, sub.proposal_id, sub.target_layer, "pub",
                "pareto_gate", "insufficient cross-org evidence or confidence for PubEvalTrack promotion",
                prop.sanitized_rule.asSlice(), prop.redaction_count, sub.decided_at_ms);
        }

        let cust_slices = _.collectCustomerSlices(_.alloc)?;
        defer cust_slices.deinit();
        let eval_rule = OwnedBytes.init(_.alloc);
        defer eval_rule.deinit();
        let effective_redactions = prop.redaction_count;

        if (sub.override_rule_text.len > 0) {
            if (sub.auto_redact_override) {
                let red = redactForPublicEval(_.alloc, sub.override_rule_text, cust_slices.asSlice())?;
                defer red.deinit();
                eval_rule.appendSlice(red.text()) catch return DualTrackError.OutOfMemory;
                effective_redactions = red.redaction_count;
                _.total_redactions_applied += red.redaction_count as u64;
            } else {
                eval_rule.appendSlice(sub.override_rule_text) catch return DualTrackError.OutOfMemory;
            }
        } else {
            eval_rule.appendSlice(prop.sanitized_rule.asSlice()) catch return DualTrackError.OutOfMemory;
        }

        const leak_scan = scanSensitivePatterns(eval_rule.asSlice(), cust_slices.asSlice());
        if (!leak_scan.isClean() || eval_rule.len == 0) {
            let leak_reason = OwnedBytes.init(_.alloc);
            defer leak_reason.deinit();
            leak_reason.appendFmt(
                "blocked PubEvalTrack promotion: {d} unredacted sensitive pattern(s) (email={d}, phone={d}, id={d}, api_key={d}, ip={d}, price={d}, customer={d})",
                .{ leak_scan.totalHits(), leak_scan.email_hits, leak_scan.phone_hits, leak_scan.id_hits,
                   leak_scan.api_key_hits, leak_scan.ip_hits, leak_scan.price_hits, leak_scan.customer_hits },
            ) catch return DualTrackError.OutOfMemory;
            return _.emitSimpleDecision(false, .RejectedSensitiveLeak, .PubEvalTrack, sub.proposal_id, sub.target_layer, "pub",
                "redaction_gate", leak_reason.asSlice(), eval_rule.asSlice(), effective_redactions, sub.decided_at_ms);
        }

        if (sub.baseline_outcomes.len == 0) return DualTrackError.NoBaselineOutcomes;
        if (sub.candidate_outcomes.len == 0) return DualTrackError.NoCandidateOutcomes;

        // Direct delegation to same-package `./harnessCompiler.cp` Pareto Gate
        const gate_cfg = sub.gate_override ?? _.config.pareto_gate;
        let compiler = HarnessEvolutionCompiler.init(_.alloc, sub.base_spec_version, gate_cfg) catch {
            return DualTrackError.ParetoEvaluationFailed;
        };
        defer compiler.deinit();

        let bi: usize = 0;
        while (bi < sub.baseline_outcomes.len) : (bi += 1) {
            compiler.recordBaselineOutcome(sub.baseline_outcomes[bi]) catch return DualTrackError.ParetoEvaluationFailed;
        }
        const comp_name = if (sub.target_component.len > 0) sub.target_component else "system_prompt";
        compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: sub.proposal_id, base_version: sub.base_spec_version,
            target_component: comp_name, patch_summary: eval_rule.asSlice(),
            source_cluster_id: sub.source_cluster_id, demo_count: sub.demo_count,
        }) catch return DualTrackError.ParetoEvaluationFailed;

        let ci: usize = 0;
        while (ci < sub.candidate_outcomes.len) : (ci += 1) {
            compiler.recordCandidateOutcome(sub.proposal_id, sub.candidate_outcomes[ci]) catch return DualTrackError.ParetoEvaluationFailed;
        }

        let pareto: PromotionDecision = compiler.evaluateAndPromote(_.alloc) catch return DualTrackError.ParetoEvaluationFailed;
        defer pareto.deinit();

        let pid = dupStr(_.alloc, sub.proposal_id)?; errdefer pid.deinit();
        let vis = dupStr(_.alloc, "pub")?; errdefer vis.deinit();
        let actor = dupStr(_.alloc, "harness_pareto_gate")?; errdefer actor.deinit();
        let srule = dupStr(_.alloc, eval_rule.asSlice())?; errdefer srule.deinit();
        let cue = dupStr(_.alloc, pareto.ledgerCue())?; errdefer cue.deinit();
        let lesson = dupStr(_.alloc, pareto.ledgerLesson())?; errdefer lesson.deinit();
        let evidence = dupStr(_.alloc, pareto.ledgerEvidence())?; errdefer evidence.deinit();
        let reason = OwnedBytes.init(_.alloc); errdefer reason.deinit();

        if (pareto.promoted) {
            _.proposals.items[idx].promoted = true;
            _.proposals.items[idx].promoted_layer = sub.target_layer;
            _.proposals.items[idx].pareto_passed = true;
            _.proposals.items[idx].updated_at_ms = sub.decided_at_ms;
            reason.appendFmt(
                "approved PubEvalTrack promotion to {s} ({s}) via HarnessEvolutionCompiler Pareto gate (+{d} bps)",
                .{ evolutionScopeLayerName(sub.target_layer), sub.target_scope_key, pareto.score_gain_bps },
            ) catch return DualTrackError.OutOfMemory;
        } else {
            reason.appendSlice(pareto.rejectionReason()) catch return DualTrackError.OutOfMemory;
        }

        let decision = EvolutionDecision {
            approved: pareto.promoted,
            status: if (pareto.promoted) .Approved else .RejectedParetoGate,
            track: .PubEvalTrack, proposal_id: pid, target_layer: sub.target_layer,
            visibility: vis, actor_id: actor, reason: reason, sanitized_rule: srule,
            redaction_count: effective_redactions, pareto_passed: pareto.promoted,
            baseline_score_bps: pareto.baseline_score_bps, candidate_score_bps: pareto.winner_score_bps,
            score_gain_bps: pareto.score_gain_bps, baseline_pass_rate_bps: pareto.baseline_pass_rate_bps,
            candidate_pass_rate_bps: pareto.winner_pass_rate_bps, token_delta_bps: pareto.token_delta_bps,
            latency_delta_bps: pareto.latency_delta_bps, rollback_to_version: pareto.rollback_to_version,
            promoted_version: pareto.promoted_version, ledger_cue: cue, ledger_lesson: lesson,
            ledger_evidence: evidence, decided_at_ms: sub.decided_at_ms, active: true,
        };
        errdefer decision.deinit();
        _.recordAudit(&decision)?;
        return decision;
    }

    pub fn auditDecisionCount(): usize { return _.audit_decisions.items.len; }

    pub fn getAuditDecision(alloc: std.mem.Allocator, index: usize): EvolutionDecision?! {
        if (index >= _.audit_decisions.items.len) return null;
        return cloneDecision(alloc, &_.audit_decisions.items[index])?;
    }

    pub fn buildReport(): DualTrackReport {
        let rep = DualTrackReport {
            total_feedback_events: _.total_feedback_events, total_proposals: _.proposals.items.len,
            total_redactions_applied: _.total_redactions_applied, audit_decision_count: _.audit_decisions.items.len,
        };
        let i: usize = 0;
        while (i < _.proposals.items.len) : (i += 1) {
            const p = &_.proposals.items[i];
            if (_.isPrivUserReady(p)) rep.priv_user_ready_count += 1;
            if (_.isPrivOrgReady(p)) rep.priv_org_ready_count += 1;
            if (_.isPubEvalReady(p)) rep.pub_eval_ready_count += 1;
        }
        let d: usize = 0;
        while (d < _.audit_decisions.items.len) : (d += 1) {
            const item = &_.audit_decisions.items[d];
            switch (item.status) {
                .Approved => {
                    if (item.track == .PubEvalTrack) rep.approved_pub_eval_count += 1
                    else if (item.target_layer == .Org) rep.approved_priv_org_count += 1
                    else rep.approved_priv_user_count += 1;
                },
                .RejectedAccessDenied => rep.rejected_access_denied_count += 1,
                .RejectedThreshold => rep.rejected_threshold_count += 1,
                .RejectedSensitiveLeak => rep.rejected_sensitive_leak_count += 1,
                .RejectedParetoGate => rep.rejected_pareto_count += 1,
                .RejectedOptInMissing => rep.rejected_opt_in_count += 1,
                .Pending => {},
            }
        }
        return rep;
    }

    pub fn renderReportMarkdown(alloc: std.mem.Allocator): OwnedBytes! {
        const rep = _.buildReport();
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendFmt(
            "# Dual-Track Evolution Report\n" ++
            "- Feedback events: {d}\n" ++
            "- Total proposals: {d}\n" ++
            "- Ready queues: priv_user={d}, priv_org={d}, pub_eval={d}\n" ++
            "- Approved: priv_user={d}, priv_org={d}, pub_eval={d}\n" ++
            "- Rejected: access_denied={d}, threshold={d}, sensitive_leak={d}, pareto_gate={d}, opt_in={d}\n" ++
            "- Redactions applied: {d}\n" ++
            "- Audit decisions: {d}\n",
            .{
                rep.total_feedback_events, rep.total_proposals,
                rep.priv_user_ready_count, rep.priv_org_ready_count, rep.pub_eval_ready_count,
                rep.approved_priv_user_count, rep.approved_priv_org_count, rep.approved_pub_eval_count,
                rep.rejected_access_denied_count, rep.rejected_threshold_count,
                rep.rejected_sensitive_leak_count, rep.rejected_pareto_count, rep.rejected_opt_in_count,
                rep.total_redactions_applied, rep.audit_decision_count,
            },
        ) catch return DualTrackError.OutOfMemory;
        return out;
    }
}
