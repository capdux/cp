// End-to-end test suite for @cap/deep-research — Pure-CP DeepResearch /
// Long-Horizon Synthesis & Citation Verifier bridging cap:harness
// (initDeepResearch, FanOutBatch, HarnessRunner).

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    HarnessPreset,
    HarnessPhase,
    JoinPolicy,
    SubTaskStatus,
    SubTaskResult,
    FanOutStatus,
    StepExecOutcome,
    RunStopReason,
    initDeepResearch,
} from "cap:harness";
import {
    DEEP_RESEARCH_VERSION,
    DeepResearchError,
    QueryAngle,
    queryAngleName,
    queryAngleWorkerName,
    SubQuery,
    ResearchPlan,
    decomposeTopic,
    initDeepResearchRunner,
    normalizeUrl,
    extractDomain,
    contentFnv1a64,
    EvidenceItem,
    EvidenceStore,
    CitationAudit,
    verifyCitations,
    appendBibliography,
} from "@cap/deep-research";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn indexOfSubstr(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn expectEmptyTopicError(alloc: std.mem.Allocator): bool {
    let plan = decomposeTopic(alloc, "   \t\n  ") catch |e| {
        return e == DeepResearchError.EmptyTopic;
    };
    plan.deinit();
    return false;
}

struct PipelineCtx {
    plan: *ResearchPlan,
    store: *EvidenceStore,
    report_buf: []u8 = "",
    verified_score: u8 = 0,
    steps_executed: u32 = 0,
}

fn deepResearchStepHandler(
    ctx: usize,
    _step_id: []const u8,
    tool_or_agent: []const u8,
    alloc: std.mem.Allocator,
): StepExecOutcome {
    const p: *PipelineCtx = unsafe { @ptrFromInt(ctx) };
    p.steps_executed += 1;

    if (std.mem.eql(u8, tool_or_agent, "planner")) {
        return StepExecOutcome.Ok("planned_5_angles");
    }
    if (std.mem.eql(u8, tool_or_agent, "research_workers")) {
        const _c1 = p.store.addEvidenceWithRelevance(
            "https://ziglang.org/documentation/master/?utm_source=bench#memory",
            "Zig Language Reference",
            "Deterministic manual memory management with explicit Allocator interface.",
            95,
            90,
            1,
        ) catch return StepExecOutcome.FatalErr("evidence_add_failed");
        const _c2 = p.store.addEvidenceWithRelevance(
            "https://erlang.org/doc/efficiency_guide/processes.html/",
            "BEAM Process Efficiency Guide",
            "Preemptive reduction-based scheduling isolates millions of lightweight actors.",
            92,
            88,
            2,
        ) catch return StepExecOutcome.FatalErr("evidence_add_failed");
        p.plan.markCompleted(1) catch return StepExecOutcome.FatalErr("mark_failed");
        p.plan.markCompleted(2) catch return StepExecOutcome.FatalErr("mark_failed");
        return StepExecOutcome.Ok("collected_2_sources");
    }
    if (std.mem.eql(u8, tool_or_agent, "synthesizer")) {
        const brief = p.store.formatEvidenceForLlm(alloc, 1024) catch {
            return StepExecOutcome.FatalErr("brief_failed");
        };
        defer alloc.free(brief);
        if (brief.len == 0) {
            return StepExecOutcome.FatalErr("empty_brief");
        }
        return StepExecOutcome.Ok("CP combines deterministic allocators [1] with preemptive actor scheduling [2].");
    }
    if (std.mem.eql(u8, tool_or_agent, "critic")) {
        return StepExecOutcome.Ok("critique_passed_grounded");
    }
    if (std.mem.eql(u8, tool_or_agent, "verifier")) {
        const draft = "CP combines deterministic allocators [1] with preemptive actor scheduling [2].";
        let audit = verifyCitations(alloc, draft, p.store) catch {
            return StepExecOutcome.FatalErr("verify_failed");
        };
        defer audit.deinit();
        p.verified_score = audit.grounding_score_pct;
        if (!audit.isFullyGrounded()) {
            return StepExecOutcome.RetryableErr("ungrounded_citations");
        }
        return StepExecOutcome.Ok("verified_100pct_grounded");
    }
    return StepExecOutcome.FatalErr("unknown_agent");
}

test("1. @cap/deep-research — ResearchPlan decomposition, deduplication & cap:harness FanOutBatch bridge", () => {
    const alloc = std.heap.page_allocator;
    expect(std.mem.eql(u8, DEEP_RESEARCH_VERSION, "1.0.0")).toBe(true);
    expect(expectEmptyTopicError(alloc)).toBe(true);

    expect(std.mem.eql(u8, queryAngleName(QueryAngle.CounterArgument), "CounterArgument")).toBe(true);
    expect(std.mem.eql(u8, queryAngleWorkerName(QueryAngle.Benchmark), "research_benchmark")).toBe(true);

    let plan = decomposeTopic(alloc, "  Zero-GC Agent Runtimes  ")?;
    defer plan.deinit();

    expect(std.mem.eql(u8, plan.topic, "Zero-GC Agent Runtimes")).toBe(true);
    expect_eq(plan.queryCount(), 5 as usize);
    expect_eq(plan.completedCount(), 0 as usize);

    // Verify all 5 angles are represented
    const q1 = plan.getQuery(1) orelse unreachable;
    const q2 = plan.getQuery(2) orelse unreachable;
    const q3 = plan.getQuery(3) orelse unreachable;
    const q4 = plan.getQuery(4) orelse unreachable;
    const q5 = plan.getQuery(5) orelse unreachable;
    expect(q1.angle == QueryAngle.Overview).toBe(true);
    expect(q2.angle == QueryAngle.PrimarySource).toBe(true);
    expect(q3.angle == QueryAngle.Benchmark).toBe(true);
    expect(q4.angle == QueryAngle.CounterArgument).toBe(true);
    expect(q5.angle == QueryAngle.Implementation).toBe(true);

    // Case/whitespace-insensitive deduplication returns existing ID and upgrades priority
    const dup_id = plan.addQuery(
        "  ZERO-GC   agent runtimes overview architecture and core concepts ",
        QueryAngle.Overview,
        120,
    )?;
    expect_eq(dup_id, 1 as u32);
    expect_eq(plan.queryCount(), 5 as usize);
    expect_eq(plan.deduplicatedCount(), 1 as u32);
    const q1_updated = plan.getQuery(1) orelse unreachable;
    expect_eq(q1_updated.priority, 120 as u8);

    // Adding a genuinely new query appends ID 6
    const custom_id = plan.addQuery("Zero-GC Agent Runtimes security sandboxing", QueryAngle.Implementation, 85)?;
    expect_eq(custom_id, 6 as u32);
    expect_eq(plan.queryCount(), 6 as usize);

    // Mark query 6 completed so toFanOutBatch only dispatches the 5 pending queries
    plan.markCompleted(6)?;
    expect_eq(plan.completedCount(), 1 as usize);

    // Bridge into cap:harness FanOutBatch with Quorum = 3
    let batch = plan.toFanOutBatch(alloc, JoinPolicy.Quorum, 3)?;
    defer batch.deinit();

    expect_eq(batch.taskCount(), 5 as usize);
    expect(batch.evaluate() == FanOutStatus.InProgress).toBe(true);

    const st1 = batch.recordResult(SubTaskResult {
        task_id: 1,
        status: SubTaskStatus.Succeeded,
        output: "Overview findings ready",
        tokens_used: 420,
        elapsed_ms: 85,
    })?;
    expect(st1 == FanOutStatus.InProgress).toBe(true);

    const st2 = batch.recordResult(SubTaskResult {
        task_id: 2,
        status: SubTaskStatus.Succeeded,
        output: "Primary spec findings ready",
        tokens_used: 510,
        elapsed_ms: 110,
    })?;
    expect(st2 == FanOutStatus.InProgress).toBe(true);

    const st3 = batch.recordResult(SubTaskResult {
        task_id: 3,
        status: SubTaskStatus.Succeeded,
        output: "Benchmark findings ready",
        tokens_used: 600,
        elapsed_ms: 140,
    })?;
    expect(st3 == FanOutStatus.Succeeded).toBe(true);
    expect(batch.isComplete()).toBe(true);
    expect_eq(batch.totalTokens(), 1530 as u64);

    const agg = batch.aggregateOutputs(alloc)?;
    defer alloc.free(agg);
    expect(containsSubstr(agg, "[research_overview] Overview findings ready")).toBe(true);
    expect(containsSubstr(agg, "[research_benchmark] Benchmark findings ready")).toBe(true);
});

test("2. @cap/deep-research — EvidenceStore URL normalization, deduplication, ranking & max_chars brief", () => {
    const alloc = std.heap.page_allocator;

    // 2a. URL normalization checks
    const n1 = normalizeUrl(
        alloc,
        "  HTTPS://Docs.Example.COM:443/guide/intro/?utm_source=twitter&id=42&utm_medium=social&fbclid=abc#section-2  ",
    )?;
    defer alloc.free(n1);
    expect(std.mem.eql(u8, n1, "https://docs.example.com/guide/intro?id=42")).toBe(true);
    expect(std.mem.eql(u8, extractDomain(n1), "docs.example.com")).toBe(true);

    const n2 = normalizeUrl(alloc, "http://EXAMPLE.org:80/?utm_campaign=launch")?;
    defer alloc.free(n2);
    expect(std.mem.eql(u8, n2, "http://example.org")).toBe(true);

    // 2b. Content FNV-1a whitespace/case normalization
    expect_eq(
        contentFnv1a64("  BEAM   Scheduler uses Reductions! "),
        contentFnv1a64("beam scheduler uses reductions!"),
    );

    // 2c. EvidenceStore deduplication (URL + content hash) and ranking
    let store = EvidenceStore.init(alloc);
    defer store.deinit();

    const id1 = store.addEvidenceWithRelevance(
        "https://blog.example.com/post-1/?utm_source=hn",
        "Community Blog Post",
        "Informal notes on actor memory usage.",
        55,
        60,
        1,
    )?;
    expect_eq(id1, 1 as u32);

    // Duplicate by normalized URL (different utm_*, trailing slash, uppercase host)
    const id1_dup = store.addEvidenceWithRelevance(
        "HTTPS://BLOG.EXAMPLE.COM/post-1/",
        "Community Blog Post Mirror",
        "Slightly different snippet text.",
        65,
        60,
        1,
    )?;
    expect_eq(id1_dup, 1 as u32);
    expect_eq(store.count(), 1 as usize);
    expect_eq(store.deduplicatedCount(), 1 as u32);
    // Credibility should upgrade from 55 -> 65 on duplicate merge
    const item1 = store.getByCitationId(1) orelse unreachable;
    expect_eq(item1.credibility_score, 65 as u8);

    const id2 = store.addEvidenceWithRelevance(
        "https://arxiv.org/abs/2501.00001/",
        "Peer-Reviewed Runtime Paper",
        "Zero-GC CPS state machines cut tail latency by 4.2x under 100k actors.",
        96,
        95,
        2,
    )?;
    expect_eq(id2, 2 as u32);

    // Duplicate by content FNV-1a hash (different URL, same snippet with different case/spacing)
    const id2_dup = store.addEvidenceWithRelevance(
        "https://mirror.university.edu/papers/runtime-mirror",
        "University Mirror",
        "  zero-gc   cps state machines cut tail latency by 4.2x under 100k actors.  ",
        80,
        70,
        2,
    )?;
    expect_eq(id2_dup, 2 as u32);
    expect_eq(store.count(), 2 as usize);
    expect_eq(store.deduplicatedCount(), 2 as u32);

    const id3 = store.addEvidenceWithRelevance(
        "https://docs.ziglang.org/std/mem/?ref_src=docs",
        "Zig Stdlib Mem Docs",
        "ArenaAllocator and DebugAllocator provide deterministic leak detection.",
        88,
        85,
        3,
    )?;
    expect_eq(id3, 3 as u32);
    expect_eq(store.count(), 3 as usize);

    // Verify ranking order: [2] (96/95) > [3] (88/85) > [1] (65/60)
    const brief = store.formatEvidenceForLlm(alloc, 4096)?;
    defer alloc.free(brief);
    const pos2 = indexOfSubstr(brief, "[2] Peer-Reviewed Runtime Paper") orelse unreachable;
    const pos3 = indexOfSubstr(brief, "[3] Zig Stdlib Mem Docs") orelse unreachable;
    const pos1 = indexOfSubstr(brief, "[1] Community Blog Post") orelse unreachable;
    expect(pos2 < pos3).toBe(true);
    expect(pos3 < pos1).toBe(true);

    // Strict max_chars budget enforcement
    const cap_0 = store.formatEvidenceForLlm(alloc, 0)?;
    defer if (cap_0.len > 0) alloc.free(cap_0);
    expect_eq(cap_0.len, 0 as usize);

    const cap_2 = store.formatEvidenceForLlm(alloc, 2)?;
    defer alloc.free(cap_2);
    expect(cap_2.len <= 2).toBe(true);

    const cap_64 = store.formatEvidenceForLlm(alloc, 64)?;
    defer alloc.free(cap_64);
    expect_eq(cap_64.len, 64 as usize);
    expect(std.mem.endsWith(u8, cap_64, "...")).toBe(true);
});

test("3. @cap/deep-research — verifyCitations catches hallucinated IDs & appendBibliography formats References", () => {
    const alloc = std.heap.page_allocator;

    let store = EvidenceStore.init(alloc);
    defer store.deinit();

    const _c1 = store.addEvidence("https://spec.example.org/v1?utm_source=test", "Core Spec", "Spec details.", 95, 1)?;
    const _c2 = store.addEvidence("https://bench.example.org/2026/", "2026 Benchmarks", "Latency metrics.", 90, 2)?;
    const _c3 = store.addEvidence("https://critique.example.org/limits", "Known Limitations", "Edge cases.", 85, 3)?;
    const _c4 = store.addEvidence("https://unused.example.org/extra", "Uncited Extra Source", "Not cited.", 70, 4)?;

    // 3a. Report with valid citations [1], [2, 3], [1][3] AND hallucinated [99] & [0],
    // plus non-citation brackets [TODO] and Markdown link [42](https://not-a-citation.test)
    const report_with_hallucination =
        "# Synthesis Report\n\n" ++
        "The architecture is formally specified [1] and validated in benchmarks [2, 3]. " ++
        "Repeated claims [1][3] remain consistent, while an unverified claim cites [99] and [0].\n" ++
        "Note: [TODO] check [42](https://not-a-citation.test) later.\n";

    let audit = verifyCitations(alloc, report_with_hallucination, &store)?;
    defer audit.deinit();

    // Unique cited IDs: valid = {1, 2, 3} (3), invalid = {0, 99} (2) -> cited_count = 5
    expect_eq(audit.cited_count, 5 as u32);
    expect_eq(audit.validCount(), 3 as usize);
    expect_eq(audit.invalidCount(), 2 as usize);
    expect_eq(audit.uncitedCount(), 1 as usize);
    expect(audit.hasHallucinations()).toBe(true);
    expect(audit.isFullyGrounded()).toBe(false);
    // 3 / 5 = 60%
    expect_eq(audit.grounding_score_pct, 60 as u8);
    expect_eq(audit.valid_citations.items[0], 1 as u32);
    expect_eq(audit.valid_citations.items[1], 2 as u32);
    expect_eq(audit.valid_citations.items[2], 3 as u32);
    expect_eq(audit.invalid_citations.items[0], 0 as u32);
    expect_eq(audit.invalid_citations.items[1], 99 as u32);
    expect_eq(audit.uncited_sources.items[0], 4 as u32);

    // 3b. Clean grounded report -> 100% grounding score + clean ## References bibliography
    const clean_report =
        "# Final Report\n\n" ++
        "Deterministic memory safety [1] pairs with high throughput [2, 3].\n";

    let clean_audit = verifyCitations(alloc, clean_report, &store)?;
    defer clean_audit.deinit();

    expect(clean_audit.isFullyGrounded()).toBe(true);
    expect(clean_audit.hasHallucinations()).toBe(false);
    expect_eq(clean_audit.grounding_score_pct, 100 as u8);
    expect_eq(clean_audit.uncitedCount(), 1 as usize);

    const with_bib = appendBibliography(alloc, clean_report, &store)?;
    defer alloc.free(with_bib);

    expect(containsSubstr(with_bib, "\n\n## References\n")).toBe(true);
    expect(containsSubstr(with_bib, "- [1] Core Spec — https://spec.example.org/v1 (spec.example.org)")).toBe(true);
    expect(containsSubstr(with_bib, "- [2] 2026 Benchmarks — https://bench.example.org/2026 (bench.example.org)")).toBe(true);
    expect(containsSubstr(with_bib, "- [3] Known Limitations — https://critique.example.org/limits (critique.example.org)")).toBe(true);
    // Uncited source [4] should not clutter the cited bibliography
    expect(containsSubstr(with_bib, "Uncited Extra Source")).toBe(false);
});

test("4. @cap/deep-research — Full DeepResearch pipeline with cap:harness initDeepResearch & HarnessRunner", () => {
    const alloc = std.heap.page_allocator;

    // 4a. Verify direct cap:harness initDeepResearch preset integration
    let direct_graph = initDeepResearch(alloc, "dr-direct-1", "CP Actor Scheduler Architecture")?;
    defer direct_graph.deinit();
    expect(direct_graph.preset == HarnessPreset.DeepResearch).toBe(true);
    expect_eq(direct_graph.stepCount(), 5 as usize);

    // 4b. Drive full Plan -> FanOut -> Synthesize -> Critique -> Verify via initDeepResearchRunner
    let plan = decomposeTopic(alloc, "CP Actor Scheduler Architecture")?;
    defer plan.deinit();

    let store = EvidenceStore.init(alloc);
    defer store.deinit();

    let runner = initDeepResearchRunner(alloc, "dr-pipeline-1", "CP Actor Scheduler Architecture")?;
    defer runner.deinit();
    runner.auto_checkpoint = false;

    expect(runner.graph.preset == HarnessPreset.DeepResearch).toBe(true);
    expect_eq(runner.graph.stepCount(), 5 as usize);

    let pipe_ctx = PipelineCtx {
        plan: *plan,
        store: *store,
        report_buf: "",
        verified_score: 0,
        steps_executed: 0,
    };

    const stop = runner.runUntilPause(deepResearchStepHandler, unsafe { @intFromPtr(*pipe_ctx) }, alloc)?;
    expect(stop == RunStopReason.Completed).toBe(true);
    expect(runner.graph.phase == HarnessPhase.Completed).toBe(true);
    expect_eq(pipe_ctx.steps_executed, 5 as u32);
    expect_eq(pipe_ctx.verified_score, 100 as u8);
    expect_eq(store.count(), 2 as usize);
    expect_eq(plan.completedCount(), 2 as usize);

    // Append bibliography to synthesized output from step 3
    const synth_step = runner.graph.getStep(3) orelse unreachable;
    const final_doc = appendBibliography(alloc, synth_step.output, &store)?;
    defer alloc.free(final_doc);
    expect(containsSubstr(final_doc, "## References")).toBe(true);
    expect(containsSubstr(final_doc, "Zig Language Reference")).toBe(true);
    expect(containsSubstr(final_doc, "BEAM Process Efficiency Guide")).toBe(true);
});

test("5. @cap/deep-research — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` on ResearchPlan (no explicit deinit)
        let auto_plan = decomposeTopic(alloc, "Deterministic Memory Safety")?;
        const _dup = auto_plan.addQuery("deterministic memory safety overview architecture and core concepts", QueryAngle.Overview, 99)?;
        expect_eq(auto_plan.queryCount(), 5 as usize);

        // 5b. Explicit `deinit()` + automatic `~init()` idempotency on ResearchPlan & FanOutBatch
        let explicit_plan = decomposeTopic(alloc, "Citation Verification")?;
        defer explicit_plan.deinit();
        let batch = explicit_plan.toFanOutBatch(alloc, JoinPolicy.All, 1)?;
        defer batch.deinit();
        expect_eq(batch.taskCount(), 5 as usize);

        // 5c. Automatic scope-exit `~init()` on EvidenceStore & CitationAudit
        let auto_store = EvidenceStore.init(alloc);
        const _e1 = auto_store.addEvidence("https://raii.example.com/a/?utm_source=x", "RAII Doc", "Deterministic cleanup.", 90, 1)?;
        const _e2 = auto_store.addEvidence("https://raii.example.com/b/", "Second Doc", "Zero leaks.", 85, 2)?;
        const brief = auto_store.formatEvidenceForLlm(alloc, 256)?;
        defer alloc.free(brief);
        expect(brief.len > 0 && brief.len <= 256).toBe(true);

        let auto_audit = verifyCitations(alloc, "See [1] and [99].", &auto_store)?;
        expect_eq(auto_audit.validCount(), 1 as usize);
        expect_eq(auto_audit.invalidCount(), 1 as usize);
        expect_eq(auto_audit.uncitedCount(), 1 as usize);

        // 5d. Explicit `deinit()` on EvidenceStore, CitationAudit & HarnessRunner
        let explicit_store = EvidenceStore.init(alloc);
        defer explicit_store.deinit();
        const _e3 = explicit_store.addEvidence("https://raii.example.com/c/", "Third Doc", "Verified.", 92, 1)?;

        let explicit_audit = verifyCitations(alloc, "Grounded [1].", &explicit_store)?;
        defer explicit_audit.deinit();
        expect(explicit_audit.isFullyGrounded()).toBe(true);

        const bib = appendBibliography(alloc, "Grounded [1].", &explicit_store)?;
        defer alloc.free(bib);
        expect(containsSubstr(bib, "## References")).toBe(true);

        let runner = initDeepResearchRunner(alloc, "raii-dr", "Zero-leak runner")?;
        defer runner.deinit();
        expect_eq(runner.graph.stepCount(), 5 as usize);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
