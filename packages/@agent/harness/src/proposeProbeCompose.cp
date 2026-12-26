// @agent/harness — Task-Level Propose-Probe-Compose (PPC) Contrastive Optimization
// Inspired by Google Harness2 task-level recursion (Propose -> Probe -> Compose),
// deeply reusing `SubagentTeamHub` & `SubagentBudgetCap` from `subagentTeam.cp`.
// 100% Pure-CP Zero-FFI Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import {
    SubagentTeamHub,
    SubagentBudgetCap,
    SubagentStatus,
    SubagentTask,
} from "./subagentTeam.cp";

pub err PpcError {
    OutOfMemory,
    Disabled,
    EmptyTaskId,
    EmptyCandidateId,
    EmptyLabel,
    EmptyTargetComponent,
    DuplicateCandidate,
    MaxCandidatesExceeded,
    CandidateNotFound,
    InvalidCandidateState,
    InvalidScore,
    InvalidChecks,
    ProbeBudgetExceeded,
    NoScoredCandidates,
    NoEligibleWinner,
    TeamDispatchFailed,
}

// ============================================================================
// 1. Internal OwnedBytes Helpers
// ============================================================================

fn dupBytes(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    return OwnedBytes.fromSlice(alloc, src) catch return PpcError.OutOfMemory;
}

fn replaceBytes(dst: *OwnedBytes, src: []const u8): void! {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return PpcError.OutOfMemory;
    }
}

fn deinitBytesVec(vec: *ManagedVec<OwnedBytes>) {
    let i: usize = 0;
    while (i < vec.items.len) : (i += 1) {
        vec.items[i].deinit();
    }
    vec.deinit();
}

// ============================================================================
// 2. Configuration & Status Enums
// ============================================================================

/// Opt-in configuration for task-level Propose-Probe-Compose contrastive search.
/// Disabled by default (`enabled = false`) to avoid extra compute on routine tasks.
pub struct PpcConfig {
    pub enabled: bool = false,
    pub max_candidates: u32 = 4,
    pub probe_token_budget: u64 = 16000,
    pub probe_step_budget: u32 = 16,
    pub min_pass_rate_bps: u16 = 5000,
    pub probe_cost_budget_micros: u64 = 0,
    pub probe_depth: u32 = 1,
    pub probe_max_depth: u32 = 3,

    pub fn isValid(): bool {
        if (_.max_candidates == 0) return false;
        if (_.min_pass_rate_bps > 10000) return false;
        if (_.probe_depth == 0 || _.probe_max_depth == 0 || _.probe_depth > _.probe_max_depth) return false;
        return true;
    }

    pub fn toProbeBudgetCap(): SubagentBudgetCap {
        return SubagentBudgetCap {
            max_steps: _.probe_step_budget as u64,
            max_tokens: _.probe_token_budget,
            max_cost_micros: _.probe_cost_budget_micros,
            max_depth: _.probe_max_depth,
        };
    }
}

pub enum CandidateStatus: u8 {
    Proposed = 0,
    Probing = 1,
    Scored = 2,
    Selected = 3,
    Discarded = 4,

    pub static fn fromU8(v: u8): CandidateStatus? {
        return switch (v) {
            0 => .Proposed,
            1 => .Probing,
            2 => .Scored,
            3 => .Selected,
            4 => .Discarded,
            else => null,
        };
    }

    pub fn isTerminal(): bool {
        return switch (_) {
            .Selected, .Discarded => true,
            else => false,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Proposed => "proposed",
            .Probing => "probing",
            .Scored => "scored",
            .Selected => "selected",
            .Discarded => "discarded",
        };
    }
}

// ============================================================================
// 3. Propose / Probe / Compose Data Structures
// ============================================================================

/// Read-only view of a proposed harness edit candidate.
pub struct CandidateProposal {
    pub candidate_id: []const u8 = "",
    pub label: []const u8 = "",
    pub target_component: []const u8 = "",
    pub patch_summary: []const u8 = "",
    pub rationale: []const u8 = "",
    pub status: CandidateStatus = .Proposed,
    pub worker_id: []const u8 = "",
    pub dispatched_at_ms: i64 = 0,
    pub effective_score_bps: u16 = 0,
}

struct StoredCandidateProposal {
    candidate_id: OwnedBytes,
    label: OwnedBytes,
    target_component: OwnedBytes,
    patch_summary: OwnedBytes,
    rationale: OwnedBytes,
    status: CandidateStatus,
    worker_id: OwnedBytes,
    dispatched_at_ms: i64,
    effective_score_bps: u16,

    fn deinit(*_) {
        _.candidate_id.deinit();
        _.label.deinit();
        _.target_component.deinit();
        _.patch_summary.deinit();
        _.rationale.deinit();
        _.worker_id.deinit();
    }

    fn toView(): CandidateProposal {
        return CandidateProposal {
            candidate_id: _.candidate_id.asSlice(),
            label: _.label.asSlice(),
            target_component: _.target_component.asSlice(),
            patch_summary: _.patch_summary.asSlice(),
            rationale: _.rationale.asSlice(),
            status: _.status,
            worker_id: _.worker_id.asSlice(),
            dispatched_at_ms: _.dispatched_at_ms,
            effective_score_bps: _.effective_score_bps,
        };
    }
}

/// Behavioral observation recorded from probing a candidate harness on the target task.
pub struct ProbeObservation {
    pub candidate_id: []const u8 = "",
    pub worker_id: []const u8 = "",
    pub quality_score_bps: u16 = 0,
    pub checks_passed: u32 = 0,
    pub checks_total: u32 = 0,
    pub tokens_used: u64 = 0,
    pub latency_ms: u64 = 0,
    pub strengths: []const u8 = "",
    pub weaknesses: []const u8 = "",
    pub evidence: []const u8 = "",

    /// Computes check pass rate in basis points (0..10000).
    /// When `checks_total == 0`, returns 10000 (vacuously passing; ranked by quality score).
    pub fn passRateBps(): u16 {
        if (_.checks_total == 0) return 10000;
        const passed: u64 = if (_.checks_passed > _.checks_total) _.checks_total as u64 else _.checks_passed as u64;
        const rate: u64 = (passed * 10000) / (_.checks_total as u64);
        return if (rate > 10000) 10000 else rate as u16;
    }

    /// Computes composite effective score in basis points (0..10000):
    /// 60% quality score + 40% check pass rate (or 100% quality score when `checks_total == 0`).
    pub fn effectiveScoreBps(): u16 {
        const q: u64 = if (_.quality_score_bps > 10000) 10000 else _.quality_score_bps as u64;
        if (_.checks_total == 0) return q as u16;
        const p: u64 = _.passRateBps() as u64;
        const blended: u64 = (q * 60 + p * 40) / 100;
        return if (blended > 10000) 10000 else blended as u16;
    }
}

struct StoredProbeObservation {
    candidate_id: OwnedBytes,
    worker_id: OwnedBytes,
    quality_score_bps: u16,
    checks_passed: u32,
    checks_total: u32,
    tokens_used: u64,
    latency_ms: u64,
    strengths: OwnedBytes,
    weaknesses: OwnedBytes,
    evidence: OwnedBytes,
    pass_rate_bps: u16,
    effective_score_bps: u16,

    fn deinit(*_) {
        _.candidate_id.deinit();
        _.worker_id.deinit();
        _.strengths.deinit();
        _.weaknesses.deinit();
        _.evidence.deinit();
    }

    fn toView(): ProbeObservation {
        return ProbeObservation {
            candidate_id: _.candidate_id.asSlice(),
            worker_id: _.worker_id.asSlice(),
            quality_score_bps: _.quality_score_bps,
            checks_passed: _.checks_passed,
            checks_total: _.checks_total,
            tokens_used: _.tokens_used,
            latency_ms: _.latency_ms,
            strengths: _.strengths.asSlice(),
            weaknesses: _.weaknesses.asSlice(),
            evidence: _.evidence.asSlice(),
        };
    }
}

/// Owned output of the Compose phase, including `(cue, lesson, evidence)` reflection
/// triples ready to feed directly into `ExperienceLedger`.
pub struct CompositionDecision {
    pub winner_id: OwnedBytes,
    pub runner_up_id: OwnedBytes,
    pub combined_score_bps: u16 = 0,
    pub adopted_patches: ManagedVec<OwnedBytes>,
    pub merged_strengths: OwnedBytes,
    pub reflection_cue: OwnedBytes,
    pub reflection_lesson: OwnedBytes,
    pub reflection_evidence: OwnedBytes,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.winner_id.deinit();
            _.runner_up_id.deinit();
            deinitBytesVec(&_.adopted_patches);
            _.merged_strengths.deinit();
            _.reflection_cue.deinit();
            _.reflection_lesson.deinit();
            _.reflection_evidence.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn winnerId(): []const u8 {
        return _.winner_id.asSlice();
    }

    pub fn runnerUpId(): []const u8 {
        return _.runner_up_id.asSlice();
    }

    pub fn mergedStrengths(): []const u8 {
        return _.merged_strengths.asSlice();
    }

    pub fn reflectionCue(): []const u8 {
        return _.reflection_cue.asSlice();
    }

    pub fn reflectionLesson(): []const u8 {
        return _.reflection_lesson.asSlice();
    }

    pub fn reflectionEvidence(): []const u8 {
        return _.reflection_evidence.asSlice();
    }

    pub fn adoptedPatchCount(): usize {
        return _.adopted_patches.items.len;
    }

    pub fn adoptedPatchAt(idx: usize): ([]const u8)? {
        if (idx >= _.adopted_patches.items.len) return null;
        return _.adopted_patches.items[idx].asSlice();
    }
}

/// Aggregated statistics for a Propose-Probe-Compose optimization session.
pub struct PpcStats {
    pub total_candidates: usize = 0,
    pub proposed_candidates: usize = 0,
    pub probing_candidates: usize = 0,
    pub scored_candidates: usize = 0,
    pub selected_candidates: usize = 0,
    pub discarded_candidates: usize = 0,
    pub total_probes: usize = 0,
    pub total_tokens_used: u64 = 0,
    pub total_latency_ms: u64 = 0,
    pub winning_score_bps: u16 = 0,
}

// ============================================================================
// 4. ProposeProbeComposeEngine
// ============================================================================

/// Task-level Propose-Probe-Compose engine that orchestrates candidate harness edits,
/// dispatches budget-capped probe workers through `SubagentTeamHub`, scores behavioral
/// observations, and composes a winning refinement with reflection triples.
pub struct ProposeProbeComposeEngine {
    alloc: std.mem.Allocator,
    task_id: OwnedBytes,
    config: PpcConfig,
    candidates: ManagedVec<StoredCandidateProposal>,
    candidate_index: ManagedStringMap<usize>,
    observations: ManagedVec<StoredProbeObservation>,
    obs_index: ManagedStringMap<usize>,
    winning_score_bps: u16 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, task_id: []const u8, config: PpcConfig): ProposeProbeComposeEngine! {
        if (task_id.len == 0) return PpcError.EmptyTaskId;
        let owned_task = dupBytes(alloc, task_id)?;
        errdefer owned_task.deinit();

        return ProposeProbeComposeEngine {
            alloc: alloc,
            task_id: owned_task,
            config: config,
            candidates: ManagedVec<StoredCandidateProposal>.init(alloc),
            candidate_index: ManagedStringMap<usize>.init(alloc),
            observations: ManagedVec<StoredProbeObservation>.init(alloc),
            obs_index: ManagedStringMap<usize>.init(alloc),
            winning_score_bps: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.obs_index.deinit();
            let oi: usize = 0;
            while (oi < _.observations.items.len) : (oi += 1) {
                _.observations.items[oi].deinit();
            }
            _.observations.deinit();

            _.candidate_index.deinit();
            let ci: usize = 0;
            while (ci < _.candidates.items.len) : (ci += 1) {
                _.candidates.items[ci].deinit();
            }
            _.candidates.deinit();

            _.task_id.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isEnabled(): bool {
        return _.config.enabled;
    }

    pub fn taskId(): []const u8 {
        return _.task_id.asSlice();
    }

    pub fn configView(): PpcConfig {
        return _.config;
    }

    pub fn getCandidate(candidate_id: []const u8): CandidateProposal? {
        if (idx := _.candidate_index.get(candidate_id)) {
            return _.candidates.items[idx].toView();
        }
        return null;
    }

    pub fn getObservation(candidate_id: []const u8): ProbeObservation? {
        if (idx := _.obs_index.get(candidate_id)) {
            return _.observations.items[idx].toView();
        }
        return null;
    }

    /// Stage 1 (Propose): registers a candidate harness edit proposal.
    /// Enforces `config.enabled`, non-empty identifiers, duplicate prevention, and `max_candidates`.
    pub fn proposeCandidate(
        *_,
        candidate_id: []const u8,
        label: []const u8,
        target_component: []const u8,
        patch_summary: []const u8,
        rationale: []const u8,
    ): CandidateProposal! {
        if (!_.config.enabled) return PpcError.Disabled;
        if (candidate_id.len == 0) return PpcError.EmptyCandidateId;
        if (label.len == 0) return PpcError.EmptyLabel;
        if (target_component.len == 0) return PpcError.EmptyTargetComponent;
        if (_.candidate_index.contains(candidate_id)) return PpcError.DuplicateCandidate;
        if (_.candidates.items.len >= (_.config.max_candidates as usize)) return PpcError.MaxCandidatesExceeded;

        let owned_id = dupBytes(_.alloc, candidate_id)?;
        errdefer owned_id.deinit();
        let owned_label = dupBytes(_.alloc, label)?;
        errdefer owned_label.deinit();
        let owned_comp = dupBytes(_.alloc, target_component)?;
        errdefer owned_comp.deinit();
        let owned_patch = dupBytes(_.alloc, patch_summary)?;
        errdefer owned_patch.deinit();
        let owned_rationale = dupBytes(_.alloc, rationale)?;
        errdefer owned_rationale.deinit();
        let owned_worker = OwnedBytes.init(_.alloc);
        errdefer owned_worker.deinit();

        const idx = _.candidates.items.len;
        _.candidates.push(StoredCandidateProposal {
            candidate_id: owned_id,
            label: owned_label,
            target_component: owned_comp,
            patch_summary: owned_patch,
            rationale: owned_rationale,
            status: .Proposed,
            worker_id: owned_worker,
            dispatched_at_ms: 0,
            effective_score_bps: 0,
        }) catch return PpcError.OutOfMemory;

        _.candidate_index.put(candidate_id, idx) catch {
            if (popped := _.candidates.pop()) {
                let p = popped;
                p.deinit();
            }
            return PpcError.OutOfMemory;
        };

        return _.candidates.items[idx].toView();
    }

    /// Stage 2a (Probe Dispatch): fans out budget-capped probe workers via `SubagentTeamHub`
    /// for every `Proposed` candidate and transitions them to `Probing`.
    pub fn dispatchProbesToTeam(*_, team: *SubagentTeamHub, now_ms: i64): usize! {
        if (!_.config.enabled) return PpcError.Disabled;

        const probe_cap = _.config.toProbeBudgetCap();
        const max_cands: u64 = if (_.config.max_candidates == 0) 1 else _.config.max_candidates as u64;
        const total_step_budget: u64 = probe_cap.max_steps *| max_cands;
        const total_token_budget: u64 = probe_cap.max_tokens *| max_cands;
        const total_cost_budget: u64 = probe_cap.max_cost_micros *| max_cands;

        let dispatched: usize = 0;
        let i: usize = 0;
        while (i < _.candidates.items.len) : (i += 1) {
            let cand = &_.candidates.items[i];
            if (cand.status != .Proposed) continue;

            const rollup = team.rollupUsageForParent(_.task_id.asSlice());
            const rem_steps: u64 = if (total_step_budget == 0) 0 else total_step_budget -| rollup.steps_used;
            const rem_tokens: u64 = if (total_token_budget == 0) 0 else total_token_budget -| rollup.tokens_used;
            const rem_cost: u64 = if (total_cost_budget == 0) 0 else total_cost_budget -| rollup.cost_micros;

            const parent_remaining = SubagentBudgetCap {
                max_steps: rem_steps,
                max_tokens: rem_tokens,
                max_cost_micros: rem_cost,
                max_depth: _.config.probe_max_depth,
            };

            let worker_buf = OwnedBytes.init(_.alloc);
            defer worker_buf.deinit();
            worker_buf.appendFmt("ppc:{s}:{s}", .{ _.task_id.asSlice(), cand.candidate_id.asSlice() }) catch return PpcError.OutOfMemory;

            let role_buf = OwnedBytes.init(_.alloc);
            defer role_buf.deinit();
            role_buf.appendFmt("ppc-probe:{s}", .{ cand.target_component.asSlice() }) catch return PpcError.OutOfMemory;

            const spawned: SubagentTask = team.spawnChild(
                worker_buf.asSlice(),
                _.task_id.asSlice(),
                role_buf.asSlice(),
                _.config.probe_depth,
                probe_cap,
                parent_remaining,
            ) catch return PpcError.TeamDispatchFailed;

            * = team.markRunning(spawned.agent_id) catch return PpcError.TeamDispatchFailed;

            replaceBytes(&cand.worker_id, spawned.agent_id)?;
            cand.dispatched_at_ms = now_ms;
            cand.status = .Probing;
            dispatched += 1;
        }
        return dispatched;
    }

    /// Stage 2b (Probe Observation): records behavioral evidence for a `Probing` or `Proposed`
    /// candidate, enforces token budget, computes `effectiveScoreBps`, and marks it `Scored`.
    pub fn recordProbeObservation(*_, obs: ProbeObservation): u16! {
        if (!_.config.enabled) return PpcError.Disabled;
        if (obs.candidate_id.len == 0) return PpcError.EmptyCandidateId;
        if (obs.quality_score_bps > 10000) return PpcError.InvalidScore;
        if (obs.checks_passed > obs.checks_total) return PpcError.InvalidChecks;
        if (_.config.probe_token_budget > 0 && obs.tokens_used > _.config.probe_token_budget) {
            return PpcError.ProbeBudgetExceeded;
        }

        const cand_idx = _.candidate_index.get(obs.candidate_id) orelse return PpcError.CandidateNotFound;
        let cand = &_.candidates.items[cand_idx];
        if (cand.status != .Probing && cand.status != .Proposed) {
            return PpcError.InvalidCandidateState;
        }

        const eff_score = obs.effectiveScoreBps();
        const pass_rate = obs.passRateBps();
        const resolved_worker = if (obs.worker_id.len > 0) obs.worker_id else cand.worker_id.asSlice();

        let owned_cid = dupBytes(_.alloc, obs.candidate_id)?;
        errdefer owned_cid.deinit();
        let owned_wid = dupBytes(_.alloc, resolved_worker)?;
        errdefer owned_wid.deinit();
        let owned_str = dupBytes(_.alloc, obs.strengths)?;
        errdefer owned_str.deinit();
        let owned_weak = dupBytes(_.alloc, obs.weaknesses)?;
        errdefer owned_weak.deinit();
        let owned_evid = dupBytes(_.alloc, obs.evidence)?;
        errdefer owned_evid.deinit();

        const obs_idx = _.observations.items.len;
        _.observations.push(StoredProbeObservation {
            candidate_id: owned_cid,
            worker_id: owned_wid,
            quality_score_bps: obs.quality_score_bps,
            checks_passed: obs.checks_passed,
            checks_total: obs.checks_total,
            tokens_used: obs.tokens_used,
            latency_ms: obs.latency_ms,
            strengths: owned_str,
            weaknesses: owned_weak,
            evidence: owned_evid,
            pass_rate_bps: pass_rate,
            effective_score_bps: eff_score,
        }) catch return PpcError.OutOfMemory;

        _.obs_index.put(obs.candidate_id, obs_idx) catch {
            if (popped := _.observations.pop()) {
                let p = popped;
                p.deinit();
            }
            return PpcError.OutOfMemory;
        };

        if (obs.worker_id.len > 0 && cand.worker_id.isEmpty()) {
            replaceBytes(&cand.worker_id, obs.worker_id)?;
        }
        cand.effective_score_bps = eff_score;
        cand.status = .Scored;
        return eff_score;
    }

    /// Convenience helper that records a probe observation and syncs usage & completion
    /// back into `SubagentTeamHub` when a worker was dispatched.
    pub fn recordProbeObservationWithTeam(
        *_,
        team: *SubagentTeamHub,
        obs: ProbeObservation,
        steps_used: u64,
    ): u16! {
        const score = _.recordProbeObservation(obs)?;
        if (cand_idx := _.candidate_index.get(obs.candidate_id)) {
            const wid = _.candidates.items[cand_idx].worker_id.asSlice();
            if (wid.len > 0) {
                if (child := team.getChild(wid)) {
                    if (child.status.isActive()) {
                        const updated = team.reportUsage(wid, steps_used, obs.tokens_used, 0) catch child;
                        if (updated.status.isActive()) {
                            const summary = if (obs.evidence.len > 0) obs.evidence else "probe scored";
                            * = team.completeChild(wid, summary) catch SubagentTask {};
                        }
                    }
                }
            }
        }
        return score;
    }

    fn isBetterCandidate(a_cand_idx: usize, a_obs_idx: usize, b_cand_idx: usize, b_obs_idx: usize): bool {
        const a_obs = &_.observations.items[a_obs_idx];
        const b_obs = &_.observations.items[b_obs_idx];

        if (a_obs.effective_score_bps != b_obs.effective_score_bps) {
            return a_obs.effective_score_bps > b_obs.effective_score_bps;
        }
        if (a_obs.pass_rate_bps != b_obs.pass_rate_bps) {
            return a_obs.pass_rate_bps > b_obs.pass_rate_bps;
        }
        if (a_obs.tokens_used != b_obs.tokens_used) {
            return a_obs.tokens_used < b_obs.tokens_used;
        }
        if (a_obs.latency_ms != b_obs.latency_ms) {
            return a_obs.latency_ms < b_obs.latency_ms;
        }
        const a_id = _.candidates.items[a_cand_idx].candidate_id.asSlice();
        const b_id = _.candidates.items[b_cand_idx].candidate_id.asSlice();
        return std.mem.order(u8, a_id, b_id) == .lt;
    }

    /// Stage 3 (Compose): selects the highest-scoring pass-rate-eligible candidate
    /// (breaking ties by lower token usage and lower latency), fuses complementary
    /// runner-up strengths, discards non-winning candidates, and emits a
    /// `(cue, lesson, evidence)` reflection triple for `ExperienceLedger`.
    pub fn composeWinner(*_, alloc: std.mem.Allocator): CompositionDecision! {
        if (!_.config.enabled) return PpcError.Disabled;

        let scored_count: usize = 0;
        let has_winner = false;
        let winner_cand_idx: usize = 0;
        let winner_obs_idx: usize = 0;

        let has_runner_up = false;
        let runner_cand_idx: usize = 0;
        let runner_obs_idx: usize = 0;

        let i: usize = 0;
        while (i < _.candidates.items.len) : (i += 1) {
            const cand = &_.candidates.items[i];
            if (cand.status != .Scored) continue;
            const obs_idx = _.obs_index.get(cand.candidate_id.asSlice()) orelse continue;
            scored_count += 1;

            const obs = &_.observations.items[obs_idx];
            if (obs.pass_rate_bps < _.config.min_pass_rate_bps) continue;

            if (!has_winner) {
                has_winner = true;
                winner_cand_idx = i;
                winner_obs_idx = obs_idx;
            } else if (_.isBetterCandidate(i, obs_idx, winner_cand_idx, winner_obs_idx)) {
                has_runner_up = true;
                runner_cand_idx = winner_cand_idx;
                runner_obs_idx = winner_obs_idx;
                winner_cand_idx = i;
                winner_obs_idx = obs_idx;
            } else if (!has_runner_up || _.isBetterCandidate(i, obs_idx, runner_cand_idx, runner_obs_idx)) {
                has_runner_up = true;
                runner_cand_idx = i;
                runner_obs_idx = obs_idx;
            }
        }

        if (scored_count == 0) return PpcError.NoScoredCandidates;
        if (!has_winner) return PpcError.NoEligibleWinner;

        const w_cand = &_.candidates.items[winner_cand_idx];
        const w_obs = &_.observations.items[winner_obs_idx];

        let winner_id = dupBytes(alloc, w_cand.candidate_id.asSlice())?;
        errdefer winner_id.deinit();

        let runner_up_id = if (has_runner_up)
            dupBytes(alloc, _.candidates.items[runner_cand_idx].candidate_id.asSlice())?
        else
            OwnedBytes.init(alloc);
        errdefer runner_up_id.deinit();

        let adopted_patches = ManagedVec<OwnedBytes>.init(alloc);
        errdefer deinitBytesVec(&adopted_patches);

        if (!w_cand.patch_summary.isEmpty()) {
            let wp = dupBytes(alloc, w_cand.patch_summary.asSlice())?;
            errdefer wp.deinit();
            adopted_patches.push(wp) catch return PpcError.OutOfMemory;
        }

        let merged_strengths = dupBytes(alloc, w_obs.strengths.asSlice())?;
        errdefer merged_strengths.deinit();

        let has_complementary = false;
        if (has_runner_up) {
            const r_cand = &_.candidates.items[runner_cand_idx];
            const r_obs = &_.observations.items[runner_obs_idx];
            const r_str = r_obs.strengths.asSlice();
            if (r_str.len > 0 && !std.mem.eql(u8, r_str, w_obs.strengths.asSlice())) {
                has_complementary = true;
                if (!merged_strengths.isEmpty()) {
                    merged_strengths.appendSlice(" | ") catch return PpcError.OutOfMemory;
                }
                merged_strengths.appendFmt("complementary({s}): {s}", .{
                    r_cand.candidate_id.asSlice(),
                    r_str,
                }) catch return PpcError.OutOfMemory;

                if (!r_cand.patch_summary.isEmpty()) {
                    let rp = OwnedBytes.init(alloc);
                    errdefer rp.deinit();
                    rp.appendFmt("[complementary:{s}] {s}", .{
                        r_cand.target_component.asSlice(),
                        r_cand.patch_summary.asSlice(),
                    }) catch return PpcError.OutOfMemory;
                    adopted_patches.push(rp) catch return PpcError.OutOfMemory;
                }
            }
        }

        let combined_score: u16 = w_obs.effective_score_bps;
        if (has_complementary && combined_score < 10000) {
            const headroom: u16 = 10000 - combined_score;
            const bonus_raw: u16 = headroom / 10;
            const bonus: u16 = if (bonus_raw > 300) 300 else if (bonus_raw == 0) 1 else bonus_raw;
            combined_score = if (combined_score + bonus > 10000) 10000 else combined_score + bonus;
        }

        let reflection_cue = OwnedBytes.init(alloc);
        errdefer reflection_cue.deinit();
        reflection_cue.appendFmt("task={s};component={s};label={s}", .{
            _.task_id.asSlice(),
            w_cand.target_component.asSlice(),
            w_cand.label.asSlice(),
        }) catch return PpcError.OutOfMemory;

        let reflection_lesson = OwnedBytes.init(alloc);
        errdefer reflection_lesson.deinit();
        reflection_lesson.appendFmt("Adopt {s} ({s})", .{
            w_cand.label.asSlice(),
            w_cand.patch_summary.asSlice(),
        }) catch return PpcError.OutOfMemory;
        if (!w_cand.rationale.isEmpty()) {
            reflection_lesson.appendFmt(" because {s}", .{ w_cand.rationale.asSlice() }) catch return PpcError.OutOfMemory;
        }
        if (has_complementary) {
            const r_cand = &_.candidates.items[runner_cand_idx];
            reflection_lesson.appendFmt("; fuse strengths from {s}", .{
                r_cand.label.asSlice(),
            }) catch return PpcError.OutOfMemory;
        }

        let reflection_evidence = OwnedBytes.init(alloc);
        errdefer reflection_evidence.deinit();
        reflection_evidence.appendFmt(
            "winner={s} effective_bps={d} combined_bps={d} checks={d}/{d} tokens={d} latency_ms={d}",
            .{
                w_cand.candidate_id.asSlice(),
                w_obs.effective_score_bps,
                combined_score,
                w_obs.checks_passed,
                w_obs.checks_total,
                w_obs.tokens_used,
                w_obs.latency_ms,
            },
        ) catch return PpcError.OutOfMemory;
        if (!w_obs.evidence.isEmpty()) {
            reflection_evidence.appendFmt(" | {s}", .{ w_obs.evidence.asSlice() }) catch return PpcError.OutOfMemory;
        }
        if (has_runner_up) {
            const r_cand = &_.candidates.items[runner_cand_idx];
            const r_obs = &_.observations.items[runner_obs_idx];
            reflection_evidence.appendFmt(" | runner_up={s}({d}bps)", .{
                r_cand.candidate_id.asSlice(),
                r_obs.effective_score_bps,
            }) catch return PpcError.OutOfMemory;
        }

        // Commit state transitions only after all allocations succeed.
        let k: usize = 0;
        while (k < _.candidates.items.len) : (k += 1) {
            if (k == winner_cand_idx) {
                _.candidates.items[k].status = .Selected;
            } else {
                _.candidates.items[k].status = .Discarded;
            }
        }
        _.winning_score_bps = combined_score;

        return CompositionDecision {
            winner_id: winner_id,
            runner_up_id: runner_up_id,
            combined_score_bps: combined_score,
            adopted_patches: adopted_patches,
            merged_strengths: merged_strengths,
            reflection_cue: reflection_cue,
            reflection_lesson: reflection_lesson,
            reflection_evidence: reflection_evidence,
            active: true,
        };
    }

    /// Returns cumulative statistics across all candidates and probe observations.
    pub fn stats(): PpcStats {
        let s = PpcStats {
            total_candidates: _.candidates.items.len,
            total_probes: _.observations.items.len,
            winning_score_bps: _.winning_score_bps,
        };

        let i: usize = 0;
        while (i < _.candidates.items.len) : (i += 1) {
            switch (_.candidates.items[i].status) {
                .Proposed => { s.proposed_candidates += 1; },
                .Probing => { s.probing_candidates += 1; },
                .Scored => { s.scored_candidates += 1; },
                .Selected => { s.selected_candidates += 1; },
                .Discarded => { s.discarded_candidates += 1; },
            }
        }

        let j: usize = 0;
        while (j < _.observations.items.len) : (j += 1) {
            const obs = &_.observations.items[j];
            s.total_tokens_used = s.total_tokens_used +| obs.tokens_used;
            s.total_latency_ms = s.total_latency_ms +| obs.latency_ms;
        }
        return s;
    }
}
