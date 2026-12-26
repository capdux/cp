// Comprehensive Integration Test for @agent/harness v0.3.0 (Google Harness2 Self-Evolution)
// Covers:
//   1. HarnessSpec 8-component editable manifest + rollback + GuardRule/PluginKernel deduplicated sync
//   2. ExperienceLedger / DomainLibrary mandatory (cue, lesson, evidence) triplet + supersede + compaction
//   3. Task-Level Propose-Probe-Compose comparative optimization reusing SubagentTeamHub + feeding ledger
// Uses std.testing.allocator for strict 0-byte memory leak verification.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    // Existing subsystems reused by Harness2
    PluginKernel,
    PluginSlotKind,
    SlotConflictPolicy,
    PluginDescriptor,
    HOOK_MASK_ALL,
    ToolGuardPipeline,
    ToolRiskLevel,
    GuardAction,
    GuardRule,
    SubagentTeamHub,
    SubagentBudgetCap,
    SubagentStatus,
    // 1. HarnessSpec (8-component editable manifest)
    HarnessSpec,
    HarnessComponentKind,
    // 2. ExperienceLedger & DomainLibrary
    ExperienceLedger,
    ExperienceLedgerError,
    ExperienceStatus,
    // 3. Task-Level Propose-Probe-Compose
    ProposeProbeComposeEngine,
    PpcConfig,
    PpcError,
    CandidateStatus,
    ProbeObservation,
} from "../../packages/@agent/harness/src/index.cp";

fn main() {
    test("1. @agent/harness v0.3.0 HarnessSpec — 8 components, rollback, GuardRule & PluginKernel sync", () => {
        const alloc = std.testing.allocator;
        let spec = HarnessSpec.init(alloc);
        defer spec.deinit();

        const rev1 = try spec.setComponent(HarnessComponentKind.SystemPrompt, "core", "You are a strict CP engineer.", true, 1000);
        expect_eq(rev1, 1);
        * = try spec.setComponent(HarnessComponentKind.ToolGuidance, "fs", "Prefer cap:fs over raw syscalls.", true, 1010);
        * = try spec.setComponent(HarnessComponentKind.Memory, "lessons", "Always verify with cap test -m.", true, 1020);
        * = try spec.setComponent(HarnessComponentKind.Skills, "refactor", "Keep modules under 1500 LOC.", true, 1030);
        * = try spec.setComponent(HarnessComponentKind.Scripts, "verify", "bash scripts/verify_module.sh", true, 1040);
        * = try spec.setComponent(HarnessComponentKind.Subagents, "coder", "isolated worker", true, 1050);

        const rev2 = try spec.setComponent(HarnessComponentKind.SystemPrompt, "core", "Updated prompt v2.", true, 1060);
        expect_eq(rev2, 2);
        expect_eq(spec.componentCount(), 6);

        // Rollback last edit restores prompt v1
        const rolled = try spec.rollbackLastEdit(1070);
        expect(rolled);
        if (entry := spec.getComponent(HarnessComponentKind.SystemPrompt, "core")) {
            expect(std.mem.eql(u8, entry.content, "You are a strict CP engineer."));
        } else {
            expect(false);
        }

        // Reuse GuardRule -> ToolGuardPipeline
        try spec.bindGuardRule(GuardRule {
            rule_id: "deny-rm-rf",
            tool_pattern: "shell.exec",
            min_risk: ToolRiskLevel.Critical,
            action: GuardAction.Deny,
            reason: "destructive shell blocked by HarnessSpec",
        }, 1080);
        let pipeline = ToolGuardPipeline.init(alloc);
        defer pipeline.deinit();
        const synced_guards = try spec.syncGuardrailsToPipeline(*pipeline);
        expect_eq(synced_guards, 1);

        // Reuse PluginDescriptor -> PluginKernel
        try spec.bindPlugin(PluginDescriptor {
            id: "plugin.browser",
            slot: PluginSlotKind.Tool,
            priority: 50,
            conflict_policy: SlotConflictPolicy.Exclusive,
            hook_mask: HOOK_MASK_ALL,
        }, 1090);
        let kernel = PluginKernel.init(alloc);
        defer kernel.deinit();
        const synced_plugins = try spec.syncPluginsToKernel(*kernel);
        expect_eq(synced_plugins, 1);

        // Render assembled prompt bundle
        let bundle = try spec.renderPromptBundle(alloc);
        defer bundle.deinit();
        expect(std.mem.indexOf(u8, bundle.asSlice(), "strict CP engineer") != null);
        expect(std.mem.indexOf(u8, bundle.asSlice(), "Prefer cap:fs") != null);
    });

    test("2. @agent/harness v0.3.0 ExperienceLedger — mandatory (cue, lesson, evidence) triplet, supersede & compaction", () => {
        const alloc = std.testing.allocator;
        let ledger = ExperienceLedger.init(alloc);
        defer ledger.deinit();

        // Reject empty evidence / cue / lesson
        let rejected_empty_ev = false;
        * = ledger.recordExperience(alloc, "browser", "timeout on SPA", "wait for idle", "", 8500, 1000) catch {
            rejected_empty_ev = true;
        };
        expect(rejected_empty_ev);

        let id1 = try ledger.recordExperience(
            alloc,
            "browser",
            "SPA hydration race on click",
            "Wait for DOM stability before clicking submit",
            "Reduced WPT click flake from 18% to 0% across 50 runs",
            8200,
            1100,
        );
        defer id1.deinit();

        let id_low = try ledger.recordExperience(
            alloc,
            "browser",
            "minor css flicker",
            "Retry screenshot once",
            "Observed 1/20 runs",
            3000,
            1150,
        );
        defer id_low.deinit();

        // Supersede id1 with stronger verified lesson
        let id2 = try ledger.supersedeEntry(
            alloc,
            id1.asSlice(),
            "SPA hydration race on click",
            "Wait for network-idle + aria-busy=false before clicking submit",
            "0/200 flakes in CapSurf headless suite",
            9600,
            1200,
        );
        defer id2.deinit();

        if (old_e := ledger.getEntry(id1.asSlice())) {
            expect(old_e.status == ExperienceStatus.Superseded);
            expect(std.mem.eql(u8, old_e.superseded_by, id2.asSlice()));
        } else {
            expect(false);
        }

        // Match cues ranks active high-confidence entry first
        let matches = try ledger.matchCues(alloc, "browser", "hydration click", 5);
        defer matches.deinit();
        expect_eq(matches.count(), 1);
        if (m0 := matches.at(0)) {
            expect(std.mem.eql(u8, m0.entry.id, id2.asSlice()));
        } else {
            expect(false);
        }

        // Compact domain prunes low-confidence & superseded entries
        const report = try ledger.compactDomain("browser", 5000, 10, 1300);
        expect(report.archived_superseded >= 1);
        expect(report.archived_low_confidence >= 1);
        expect_eq(report.total_after_active, 1);

        let rendered = try ledger.renderDomainLessons(alloc, "browser", 5);
        defer rendered.deinit();
        expect(std.mem.indexOf(u8, rendered.asSlice(), "aria-busy=false") != null);
    });

    test("3. @agent/harness v0.3.0 Propose-Probe-Compose — opt-in search via SubagentTeamHub feeding ExperienceLedger", () => {
        const alloc = std.testing.allocator;

        // Opt-in disabled check
        let disabled_eng = try ProposeProbeComposeEngine.init(alloc, "task-off", PpcConfig { enabled: false });
        defer disabled_eng.deinit();
        let blocked = false;
        * = disabled_eng.proposeCandidate("c0", "baseline", "system_prompt", "patch0", "test") catch {
            blocked = true;
        };
        expect(blocked);

        // Active PPC engine + SubagentTeamHub integration
        let ppc = try ProposeProbeComposeEngine.init(alloc, "task-opt-1", PpcConfig {
            enabled: true,
            max_candidates: 4,
            probe_token_budget: 50000,
            probe_step_budget: 20,
            min_pass_rate_bps: 8000,
        });
        defer ppc.deinit();

        * = try ppc.proposeCandidate("cand-a", "concise-prompt", "system_prompt", "tighten tool instructions", "lower token cost");
        * = try ppc.proposeCandidate("cand-b", "verify-first", "tool_guidance", "require schema check before edit", "higher pass rate");

        let team = SubagentTeamHub.init(alloc);
        defer team.deinit();

        const dispatched = try ppc.dispatchProbesToTeam(*team, 2000);
        expect_eq(dispatched, 2);

        * = try ppc.recordProbeObservationWithTeam(*team, ProbeObservation {
            candidate_id: "cand-a",
            worker_id: "",
            quality_score_bps: 8200,
            checks_passed: 9,
            checks_total: 10,
            tokens_used: 4000,
            latency_ms: 900,
            strengths: "fast low-token execution",
            weaknesses: "missed 1 edge check",
            evidence: "9/10 checks in 900ms",
        }, 4);

        * = try ppc.recordProbeObservationWithTeam(*team, ProbeObservation {
            candidate_id: "cand-b",
            worker_id: "",
            quality_score_bps: 9400,
            checks_passed: 10,
            checks_total: 10,
            tokens_used: 6000,
            latency_ms: 1200,
            strengths: "100% check accuracy via pre-edit schema validation",
            weaknesses: "slightly higher token usage",
            evidence: "10/10 checks in 1200ms",
        }, 5);

        let decision = try ppc.composeWinner(alloc);
        defer decision.deinit();
        expect(std.mem.eql(u8, decision.winnerId(), "cand-b"));
        expect(std.mem.eql(u8, decision.runnerUpId(), "cand-a"));
        expect(decision.reflectionCue().len > 0);
        expect(decision.reflectionLesson().len > 0);
        expect(decision.reflectionEvidence().len > 0);

        // Feed PPC reflection seed directly into ExperienceLedger -> HarnessSpec.Memory
        let ledger = ExperienceLedger.init(alloc);
        defer ledger.deinit();
        let exp_id = try ledger.recordExperience(
            alloc,
            "coding",
            decision.reflectionCue(),
            decision.reflectionLesson(),
            decision.reflectionEvidence(),
            decision.combined_score_bps,
            2500,
        );
        defer exp_id.deinit();
        expect_eq(ledger.activeCount(), 1);
    });
}
