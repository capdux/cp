// Unit tests for Phase 2B Batch 3 — Losslessly merged context engineering features in @agent/contextRouter
// Covers: validateToolPairIntegrity, markOrphanToolMessages, planContextCompaction,
//         ContextWindowAdvisor, planPromptCacheBreakpoints, computePrefixMatchTokens, allocateContextBudget.

import { test, expect, expect_eq } from "cap:test";
import {
    CompactMessageRole,
    CompactionAction,
    CompactionStatus,
    ToolPairIssueKind,
    CompactMessage,
    CompactionConfig,
    validateToolPairIntegrity,
    markOrphanToolMessages,
    planContextCompaction,
    ContextStatus,
    ContextWindowAdvisor,
    PromptBlockKind,
    PromptBlockDesc,
    CachePlanConfig,
    planPromptCacheBreakpoints,
    computePrefixMatchTokens,
    ContextSectionRequest,
    ContextSectionAlloc,
    allocateContextBudget,
} from "@agent/contextRouter";

fn testToolPairIntegrity(): !void {
    const valid_msgs: [4]CompactMessage = [
        CompactMessage{ msg_id: 1, role: CompactMessageRole.user, token_count: 100 },
        CompactMessage{ msg_id: 2, role: CompactMessageRole.tool_call, token_count: 80, group_id: 10 },
        CompactMessage{ msg_id: 3, role: CompactMessageRole.tool_result, token_count: 200, group_id: 10 },
        CompactMessage{ msg_id: 4, role: CompactMessageRole.assistant, token_count: 120 },
    ];
    const ok_rep = validateToolPairIntegrity(valid_msgs[0..]);
    expect(ok_rep.valid);
    expect_eq(usize(1), ok_rep.total_tool_calls);
    expect_eq(usize(1), ok_rep.total_tool_results);

    const broken_msgs: [3]CompactMessage = [
        CompactMessage{ msg_id: 1, role: CompactMessageRole.tool_result, token_count: 50, group_id: 77 },
        CompactMessage{ msg_id: 2, role: CompactMessageRole.tool_call, token_count: 50, group_id: 88 },
        CompactMessage{ msg_id: 3, role: CompactMessageRole.tool_call, token_count: 50, group_id: 0 },
    ];
    const bad_rep = validateToolPairIntegrity(broken_msgs[0..]);
    expect(!bad_rep.valid);
    expect(bad_rep.first_issue_kind == ToolPairIssueKind.orphan_tool_result);
    expect_eq(usize(1), bad_rep.orphan_tool_calls);
    expect_eq(usize(1), bad_rep.orphan_tool_results);
    expect_eq(usize(1), bad_rep.missing_group_id_count);

    let flags: [3]bool = [false; 3];
    const flagged = markOrphanToolMessages(broken_msgs[0..], flags[0..]);
    expect_eq(usize(3), flagged);
    expect(flags[0] && flags[1] && flags[2]);
}

fn testAtomicCompaction(): !void {
    const msgs: [6]CompactMessage = [
        CompactMessage{ msg_id: 1, role: CompactMessageRole.system, token_count: 300, pinned: true, importance_bps: 10000 },
        CompactMessage{ msg_id: 2, role: CompactMessageRole.user, token_count: 400, importance_bps: 2000 },
        CompactMessage{ msg_id: 3, role: CompactMessageRole.tool_call, token_count: 500, group_id: 42, importance_bps: 1000 },
        CompactMessage{ msg_id: 4, role: CompactMessageRole.tool_result, token_count: 900, group_id: 42, importance_bps: 1000 },
        CompactMessage{ msg_id: 5, role: CompactMessageRole.user, token_count: 300, importance_bps: 8000 },
        CompactMessage{ msg_id: 6, role: CompactMessageRole.assistant, token_count: 300, importance_bps: 8000 },
    ];
    const cfg = CompactionConfig{
        max_tokens: 1500,
        target_tokens: 1200,
        summary_reserve_tokens: 100,
        min_recent_turns: 1,
        drop_instead_of_summarize_below_bps: 1500,
    };
    const plan = planContextCompaction(msgs[0..], cfg);
    expect(plan.status == CompactionStatus.compacted);
    expect(plan.actionAt(0).? == CompactionAction.keep);
    expect(plan.actionAt(2).? == plan.actionAt(3).?);
    expect(plan.actionAt(2).? == CompactionAction.drop);
    expect(plan.actionAt(4).? == CompactionAction.keep);
    expect(plan.actionAt(5).? == CompactionAction.keep);
    expect(plan.kept_tokens <= 1500);
}

fn testContextWindowAdvisor(): !void {
    const advisor = ContextWindowAdvisor.init(10000, 2000, 70, 90).?;
    const r_ok = advisor.evaluate(4000);
    expect(r_ok.status == ContextStatus.Ok);
    expect_eq(u64(4000), r_ok.headroom_tokens);
    expect(advisor.canFitAdditional(4000, 4000));
    expect(!advisor.canFitAdditional(4000, 4001));

    expect(advisor.evaluate(6000).status == ContextStatus.CompactSoon);
    expect(advisor.evaluate(7500).status == ContextStatus.MustCompact);
    expect(advisor.evaluate(8001).status == ContextStatus.Overflow);
}

fn testPromptCacheBreakpoints(): !void {
    const blocks: [4]PromptBlockDesc = [
        PromptBlockDesc{ index: 0, kind: PromptBlockKind.SystemPrompt, tokens: 1200, content_hash: 111 },
        PromptBlockDesc{ index: 1, kind: PromptBlockKind.ToolDefs, tokens: 1500, content_hash: 222 },
        PromptBlockDesc{ index: 2, kind: PromptBlockKind.DocContext, tokens: 2000, content_hash: 333 },
        PromptBlockDesc{ index: 3, kind: PromptBlockKind.CurrentUser, tokens: 150, content_hash: 444 },
    ];
    let bps: [4]u16 = [0; 4];
    const res = planPromptCacheBreakpoints(blocks[0..], CachePlanConfig{}, bps[0..]).?;
    expect(res.worth_caching);
    expect_eq(u32(4700), res.cached_prefix_tokens);
    expect(res.breakpoint_count >= 2);
    expect_eq(u16(2), bps[res.breakpoint_count - 1]);

    let next_blocks = blocks;
    next_blocks[2].content_hash = 999;
    expect_eq(u32(2700), computePrefixMatchTokens(blocks[0..], next_blocks[0..]));
}

fn testContextSectionBudget(): !void {
    const reqs: [3]ContextSectionRequest = [
        ContextSectionRequest{ section_id: 1, priority: 100, min_tokens: 500, desired_tokens: 1000, weight: 1 },
        ContextSectionRequest{ section_id: 2, priority: 50, min_tokens: 200, desired_tokens: 2000, weight: 3 },
        ContextSectionRequest{ section_id: 3, priority: 50, min_tokens: 200, desired_tokens: 2000, weight: 1 },
    ];
    let allocs: [3]ContextSectionAlloc = [ContextSectionAlloc{}; 3];
    const sum = allocateContextBudget(3400, 400, reqs[0..], allocs[0..]).?;
    expect(sum.min_floors_met);
    expect_eq(u32(3000), sum.usable_input_budget);
    expect_eq(u32(3000), sum.total_allocated);
    expect_eq(u32(1000), allocs[0].allocated_tokens);
    expect(allocs[0].fully_satisfied);
    expect_eq(u32(1400), allocs[1].allocated_tokens);
    expect_eq(u32(600), allocs[2].allocated_tokens);
}

pub fn main() {
    test("1. @agent/contextRouter — Atomic tool-pair integrity & orphan flagging", testToolPairIntegrity);
    test("2. @agent/contextRouter — Atomic compaction preserving pinned, recent & tool pairs", testAtomicCompaction);
    test("3. @agent/contextRouter — ContextWindowAdvisor thresholds & headroom", testContextWindowAdvisor);
    test("4. @agent/contextRouter — Prompt-cache breakpoints & prefix match tokens", testPromptCacheBreakpoints);
    test("5. @agent/contextRouter — Multi-section weighted water-filling token budget", testContextSectionBudget);
}
