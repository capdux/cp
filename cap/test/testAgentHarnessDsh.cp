// Comprehensive Integration Test for @agent/harness v0.2.0
// Covers all 4 DeepSeek Harness migrated base subsystems + existing HarnessOrchestrator compatibility.
// Uses std.testing.allocator for strict 0-byte memory leak verification.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    // Existing core DAG + Critique + Budget + HRN1 Checkpoint
    HarnessOrchestrator,
    RunBudget,
    TaskNodeSpec,
    UsageDelta,
    RunStatus,
    // 1. Plugin Kernel
    PluginKernel,
    PluginSlotKind,
    SlotConflictPolicy,
    PluginDependency,
    PluginDescriptor,
    HookPhase,
    HookVerdict,
    HookContext,
    HOOK_MASK_ALL,
    // 2. Compaction & Spill Vault
    stripCotLeakageDetailed,
    ContextCompactor,
    CompactionPolicy,
    ContextEntry,
    MessageRole,
    ToolSpillVault,
    SpillPolicy,
    // 3. Zero-Trust Tool Guard & HITL Interaction Broker
    ToolGuardPipeline,
    ToolRiskLevel,
    GuardAction,
    GuardRule,
    InteractionBroker,
    InteractionKind,
    InteractionStatus,
    // 4. Dynamic Goal Re-planner, Deliverables & Subagent Team Hub
    GoalTracker,
    TodoStatus,
    DeliverableVault,
    SubagentTeamHub,
    SubagentBudgetCap,
    SubagentStatus,
} from "../../packages/@agent/harness/src/index.cp";

fn main() {
    test("1. @agent/harness PluginKernel — topological activation, cycle guard, hot toggle & disposal", () => {
        const alloc = std.testing.allocator;
        let kernel = PluginKernel.init(alloc);
        defer kernel.deinit();

        try kernel.registerPlugin(PluginDescriptor {
            id: "storage.sqlite",
            slot: PluginSlotKind.Storage,
            priority: 100,
            conflict_policy: SlotConflictPolicy.Exclusive,
            hook_mask: HOOK_MASK_ALL,
        });

        const deps_on_storage: [1]PluginDependency = .{
            PluginDependency { target_id: "storage.sqlite", optional: false },
        };
        try kernel.registerPlugin(PluginDescriptor {
            id: "memory.graph",
            slot: PluginSlotKind.Memory,
            priority: 80,
            conflict_policy: SlotConflictPolicy.AllowMultiple,
            deps: deps_on_storage[0..],
            hook_mask: HOOK_MASK_ALL,
        });

        try kernel.activateAll();
        expect_eq(kernel.pluginCount(), 2 as usize);
        expect_eq(kernel.activePluginCount(), 2 as usize);

        let order = try kernel.getActivationOrder();
        defer order.deinit();
        expect_eq(order.len(), 2 as usize);
        expect(std.mem.eql(u8, order.get(0) orelse "", "storage.sqlite")).toBe(true);
        expect(std.mem.eql(u8, order.get(1) orelse "", "memory.graph")).toBe(true);

        try kernel.setPluginEnabled("memory.graph", false);
        expect_eq(kernel.activePluginCount(), 1 as usize);

        try kernel.disposeAll();
        expect_eq(kernel.activePluginCount(), 0 as usize);
    });

    test("2. @agent/harness CompactionSpill — CoT strip, token compaction & spill vault pagination", () => {
        const alloc = std.testing.allocator;

        let stripped = try stripCotLeakageDetailed(alloc, "<think>internal chain</think>Final verified answer.");
        defer stripped.deinit();
        expect(std.mem.eql(u8, stripped.asSlice(), "Final verified answer.")).toBe(true);
        expect(stripped.bytes_stripped > 0).toBe(true);

        let compactor = try ContextCompactor.init(alloc, CompactionPolicy {
            max_tokens: 40,
            target_tokens: 20,
            keep_recent_turns: 1,
            strip_cot_tags: true,
            max_summary_excerpt_bytes: 32,
        });
        defer compactor.deinit();

        try compactor.appendEntry(ContextEntry {
            id: 1,
            role: MessageRole.System,
            content: "You are a strict CP engineer.",
            token_estimate: 0,
            pinned: true,
            timestamp_ms: 100,
        });
        try compactor.appendEntry(ContextEntry {
            id: 2,
            role: MessageRole.User,
            content: "First long message explaining requirements in detail so tokens exceed budget.",
            token_estimate: 0,
            pinned: false,
            timestamp_ms: 200,
        });
        try compactor.appendEntry(ContextEntry {
            id: 3,
            role: MessageRole.Assistant,
            content: "<think>hidden</think>First detailed assistant response with architecture notes and code.",
            token_estimate: 0,
            pinned: false,
            timestamp_ms: 300,
        });
        try compactor.appendEntry(ContextEntry {
            id: 4,
            role: MessageRole.User,
            content: "Latest turn kept verbatim.",
            token_estimate: 0,
            pinned: false,
            timestamp_ms: 400,
        });

        const report = try compactor.compact();
        expect(report.did_compact).toBe(true);
        expect(report.folded_count >= 2).toBe(true);
        expect(report.cot_bytes_stripped > 0).toBe(true);
        expect(report.after_tokens <= report.before_tokens).toBe(true);

        // Tool output spill vault
        let vault = try ToolSpillVault.init(alloc, SpillPolicy {
            max_inline_bytes: 32,
            max_inline_lines: 3,
            preview_head_bytes: 12,
            preview_tail_bytes: 10,
            max_vault_entries: 8,
        });
        defer vault.deinit();

        const big_payload = "LINE1-HEAD-DATA\nLINE2-MID-DATA\nLINE3-MID-DATA\nLINE4-TAIL-END";
        let rec = try vault.ingestOutput("shell.exec", big_payload);
        defer rec.deinit();
        expect(rec.spilled).toBe(true);
        expect_eq(rec.total_bytes, big_payload.len);
        expect_eq(vault.vaultCount(), 1 as usize);

        let slice = try vault.readSpillSlice(rec.spillId(), 0, 15);
        defer slice.deinit();
        expect(std.mem.eql(u8, slice.asSlice(), "LINE1-HEAD-DATA")).toBe(true);
    });

    test("3. @agent/harness GuardInteraction — zero-trust tool rules, session cache & HITL token broker", () => {
        const alloc = std.testing.allocator;

        let guard = ToolGuardPipeline.init(alloc);
        defer guard.deinit();

        try guard.addRule(GuardRule {
            rule_id: "deny-rm-rf",
            tool_pattern: "shell*",
            arg_substring: "rm -rf",
            min_risk: ToolRiskLevel.Low,
            action: GuardAction.Deny,
            priority: 100,
            reason: "destructive shell command blocked",
        });
        try guard.addRule(GuardRule {
            rule_id: "ask-shell",
            tool_pattern: "shell*",
            arg_substring: "",
            min_risk: ToolRiskLevel.Medium,
            action: GuardAction.AskHuman,
            priority: 50,
            reason: "shell execution requires approval",
        });

        const eval_deny = guard.evaluate("sess-1", "shell.exec", "rm -rf /tmp/x", ToolRiskLevel.High);
        expect(eval_deny.action == GuardAction.Deny).toBe(true);

        const eval_ask = guard.evaluate("sess-1", "shell.exec", "git status", ToolRiskLevel.Medium);
        expect(eval_ask.action == GuardAction.AskHuman).toBe(true);

        try guard.grantSessionApproval("sess-1", "shell.exec", "git status");
        const eval_cached = guard.evaluate("sess-1", "shell.exec", "git status", ToolRiskLevel.Medium);
        expect(eval_cached.action == GuardAction.Allow).toBe(true);
        expect(eval_cached.from_cache).toBe(true);

        // Explicit Deny must NEVER be bypassed by session cache
        try guard.grantSessionApproval("sess-1", "shell.exec", "rm -rf /tmp/x");
        const eval_still_deny = guard.evaluate("sess-1", "shell.exec", "rm -rf /tmp/x", ToolRiskLevel.High);
        expect(eval_still_deny.action == GuardAction.Deny).toBe(true);

        // HITL Interaction Broker with anti-replay continuation token
        let broker = InteractionBroker.initWithSalt(alloc, 0xCAFEBABE12345678);
        defer broker.deinit();

        const created = try broker.createTicket(
            "tenant-a",
            "run-9",
            InteractionKind.BrowserTakeover,
            "Please complete site login",
            1_000,
            60_000,
        );
        expect_eq(broker.pendingCountForRun("tenant-a", "run-9"), 1 as usize);

        // Wrong token rejected
        let bad_tok = false;
        broker.resolveTicket(created.ticket_id, "ctok-wrong", true, "ok", 2_000) catch {
            bad_tok = true;
        };
        expect(bad_tok).toBe(true);

        // Valid token resolves cleanly
        try broker.resolveTicket(created.ticket_id, created.continuation_token, true, "login done", 2_500);
        expect_eq(broker.pendingCountForRun("tenant-a", "run-9"), 0 as usize);
        const resolved = broker.getTicket(created.ticket_id) orelse unreachable;
        expect(resolved.status == InteractionStatus.Resolved).toBe(true);
    });

    test("4. @agent/harness SubagentTeam — dynamic replan, verified deliverables & budget-capped fan-out", () => {
        const alloc = std.testing.allocator;

        let tracker = GoalTracker.init(alloc);
        defer tracker.deinit();
        try tracker.setGoal("g-1", "Build CapPage weather app");
        try tracker.addTodo("t-1", "Inspect schema", "");
        try tracker.addTodo("t-2", "Build legacy widget", "");
        try tracker.insertTodoAfter("t-1", "t-1b", "Validate contract", "inserted mid-run");
        try tracker.replanSupersede("t-2", "t-2b", "Build Strict-RAII Card", "upgraded plan");
        try tracker.completeTodo("t-1", "done");
        try tracker.completeTodo("t-1b", "done");
        expect_eq(tracker.replanCount(), 1 as u32);
        expect(tracker.completionRatioPermille() > 600).toBe(true);

        // Verified Deliverables Registry
        let dv = DeliverableVault.init(alloc);
        defer dv.deinit();
        const artifact = "{\"page\":\"weather\",\"ok\":true}";
        try dv.registerDeliverable("deliv-1", "run-9", "dist/weather.json", "application/json", artifact, 5_000);
        const verified_item = try dv.verifyDeliverable("deliv-1", artifact);
        expect(verified_item.verified).toBe(true);
        expect_eq(dv.countVerifiedForRun("run-9"), 1 as usize);

        // Budget-capped Subagent / Team Hub
        let hub = SubagentTeamHub.init(alloc);
        defer hub.deinit();
        const parent_rem = SubagentBudgetCap {
            max_steps: 20,
            max_tokens: 100_000,
            max_cost_micros: 1_000_000,
            max_depth: 3,
        };
        const child_cap = SubagentBudgetCap {
            max_steps: 5,
            max_tokens: 10_000,
            max_cost_micros: 100_000,
            max_depth: 3,
        };
        try hub.spawnChild("sub-1", "run-9", "researcher", 1, child_cap, parent_rem);
        try hub.markRunning("sub-1");
        try hub.reportUsage("sub-1", 2, 3_500, 12_000);
        try hub.completeChild("sub-1", "found 4 sources");

        // Recursion depth limit enforced
        let depth_blocked = false;
        hub.spawnChild("sub-deep", "run-9", "nested", 4, child_cap, parent_rem) catch {
            depth_blocked = true;
        };
        expect(depth_blocked).toBe(true);

        // Budget-halted child when exceeding cap
        try hub.spawnChild("sub-2", "run-9", "coder", 1, child_cap, parent_rem);
        try hub.markRunning("sub-2");
        const c2 = try hub.reportUsage("sub-2", 6, 500, 500);
        expect(c2.status == SubagentStatus.BudgetHalted).toBe(true);
        // Subsequent usage after halt returns BudgetHalted error
        let blocked_after_halt = false;
        hub.reportUsage("sub-2", 1, 10, 10) catch {
            blocked_after_halt = true;
        };
        expect(blocked_after_halt).toBe(true);

        const rollup = hub.rollupUsageForParent("run-9");
        expect_eq(rollup.total_children, 2 as usize);
        expect_eq(rollup.halted_children, 1 as usize);
        expect_eq(rollup.tokens_used, 4_000 as u64);
    });

    test("5. @agent/harness Backwards Compatibility — HarnessOrchestrator DAG + HRN1 checkpoint", () => {
        const alloc = std.testing.allocator;
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        try orch.createRun("tenant-acme", "run-compat", "Compat test", RunBudget {
            max_steps: 10,
            max_tokens: 50_000,
            max_cost_micros: 500_000,
        }, 1_000);
        try orch.addNode("tenant-acme", "run-compat", TaskNodeSpec {
            node_id: "n1",
            role: "planner",
            prompt: "Plan",
        }, 1_001);
        let batch = try orch.claimReadyTasks(alloc, "tenant-acme", "run-compat", 2, 1_010);
        defer batch.deinit(alloc);
        expect_eq(batch.len(), 1 as usize);

        try orch.submitOutput("tenant-acme", "run-compat", "n1", "done", UsageDelta {
            steps: 1,
            tokens: 200,
            cost_micros: 400,
        }, 1_020);
        * = try orch.submitCritique("tenant-acme", "run-compat", "n1", .Approve, "lgtm", 9_500, UsageDelta {
            steps: 1,
            tokens: 100,
            cost_micros: 200,
        }, 1_030);

        let frame = try orch.checkpointRun(alloc, "tenant-acme", "run-compat");
        defer frame.deinit(alloc);

        let orch2 = HarnessOrchestrator.init(alloc);
        defer orch2.deinit();
        * = try orch2.resumeRun("tenant-acme", frame.bytes, 1_050);
        const prog = try orch2.getProgress("tenant-acme", "run-compat");
        expect(prog.status == RunStatus.Completed).toBe(true);
    });
}
