// Full-Stack End-to-End Integration Test for the 7 Pure-CP Coding-Agent Pillars:
// 1. @cap/repomap        — Multi-language symbol extraction & token-budgeted RepoMap
// 2. cap:harness         — initCodingLoop + HarnessRunner + HITL + Zstd checkpointing
// 3. @cap/sandbox-policy — Workspace path guard + shell command classification & approval matrix
// 4. @cap/patch          — Codex V4A in-memory transactional patching
// 5. @cap/lsp-client     — LSP 3.17 framing (LspFrameCodec + LspFrameScanner) & LspDiagnosticStore
// 6. @cap/session-tree   — Branching message DAG, token-budgeted compaction & Zstd 0B hibernation
// 7. @cap/mcp-client + cap:agent — McpToolCatalog flat tools export + OpenAI Responses API (/v1/responses)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    SourceLang,
    RepoMap,
    extractSymbols,
} from "@cap/repomap";

import {
    HarnessPhase,
    StepStatus,
    initCodingLoop,
    StepExecOutcome,
    RunStopReason,
    HarnessRunner,
} from "cap:harness";

import {
    ApprovalMode,
    SandboxMode,
    CommandRisk,
    PolicyAction,
    SandboxPolicy,
    checkPathAccess,
    classifyCommand,
    evaluateCommand,
} from "@cap/sandbox-policy";

import {
    VfsFile,
    parseV4aPatch,
    applyPatchInMemory,
} from "@cap/patch";

import {
    LspFrameCodec,
    LspFrameScanner,
    LspSeverity,
    LspDiagnosticStore,
} from "@cap/lsp-client";

import {
    MessageRole,
    SessionTree,
} from "@cap/session-tree";

import {
    McpToolCatalog,
    McpStdioScanner,
    encodeStdioFrame,
    parseToolsCallResult,
} from "@cap/mcp-client";

import {
    OpenAIResponsesRequest,
    OpenAIResponsesDeltaKind,
    OpenAIResponsesDelta,
    buildOpenAIResponsesRequestBody,
    parseOpenAIResponsesSseEvent,
} from "cap:agent";

// ============================================================================
// Helpers & CodingLoop Step Handler
// ============================================================================

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

struct CodingLoopCtx {
    tree: *SessionTree,
    steps_executed: u32 = 0,
    patch_step_ran: bool = false,
}

fn codingLoopHandler(
    ctx: usize,
    step_id: []const u8,
    tool_or_agent: []const u8,
    alloc: std.mem.Allocator,
): StepExecOutcome {
    const state: *CodingLoopCtx = unsafe { @ptrFromInt(ctx) };
    state.steps_executed += 1;

    if (std.mem.eql(u8, tool_or_agent, "editor")) {
        state.patch_step_ran = true;
    }

    const tool_msg = std.fmt.allocPrint(
        alloc,
        "step={s} agent={s} status=ok",
        .{ step_id, tool_or_agent },
    ) catch return StepExecOutcome.FatalErr("fmt_oom");

    * = state.tree.appendTool(
        tool_or_agent,
        step_id,
        tool_msg,
        (10000 + state.steps_executed * 500) as i64,
    ) catch return StepExecOutcome.FatalErr("session_tree_append_failed");

    return StepExecOutcome.Ok(tool_msg);
}

fn simpleOkHandler(
    _ctx: usize,
    _step_id: []const u8,
    _tool_or_agent: []const u8,
    _alloc: std.mem.Allocator,
): StepExecOutcome {
    return StepExecOutcome.Ok("ok");
}

// ============================================================================
// Test 1 — Full Coding Agent Repair Loop
// RepoMap -> MCP Catalog -> Responses API -> SandboxPolicy -> Patch -> LSP Diagnostics
// ============================================================================

test("1. CapCode Full Stack E2E — RepoMap -> MCP + Responses API -> SandboxPolicy -> Patch -> LSP Diagnostics", () => {
    const alloc = std.heap.page_allocator;

    // --- Step 1: Index synthetic multi-file CP workspace with @cap/repomap ---
    const math_src_buggy =
        "pub struct BillingEngine {\n" ++
        "    pub fn applyDiscount(*_, price: i32, discount: i32): i32 {\n" ++
        "        return price + discount;\n" ++
        "    }\n" ++
        "}\n" ++
        "pub fn calcTotal(subtotal: i32, tax: i32): i32 {\n" ++
        "    return subtotal - tax;\n" ++
        "}\n";

    const api_src =
        "import { calcTotal } from \"./billing.cp\";\n" ++
        "pub fn handleCheckout(subtotal: i32, tax: i32): i32 {\n" ++
        "    return calcTotal(subtotal, tax);\n" ++
        "}\n";

    const util_src =
        "pub fn formatCents(cents: i32): i32 {\n" ++
        "    return cents;\n" ++
        "}\n";

    let rm = RepoMap.init(alloc);
    defer rm.deinit();

    rm.addFile("src/billing.cp", math_src_buggy)?;
    rm.addFile("src/api.cp", api_src)?;
    rm.addFile("src/util.cp", util_src)?;
    expect_eq(rm.fileCount(), 3 as usize);

    const query_terms: [2][]const u8 = ["calcTotal", "BillingEngine"];
    rm.scoreByQuery(query_terms[0..]);
    const order = rm.rankFiles();
    expect_eq(order[0], 0 as usize); // src/billing.cp ranked #1

    const repo_map_text = rm.renderRepoMap(alloc, 1024)?;
    defer alloc.free(repo_map_text);
    expect(repo_map_text.len > 0 && repo_map_text.len <= 1024).toBe(true);
    expect(containsSubstr(repo_map_text, "src/billing.cp:\n")).toBe(true);
    expect(containsSubstr(repo_map_text, "BillingEngine")).toBe(true);
    expect(containsSubstr(repo_map_text, "calcTotal")).toBe(true);

    // --- Step 2: Register MCP tools & export flat tools JSON for OpenAI Responses API ---
    let catalog = McpToolCatalog.init(alloc);
    defer catalog.deinit();

    const mcp_tools_resp =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"tools\":[" ++
        "{\"name\":\"apply_patch\",\"description\":\"Apply a Codex V4A patch to workspace files\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"patch\":{\"type\":\"string\"}},\"required\":[\"patch\"]}}," ++
        "{\"name\":\"run_shell\",\"description\":\"Execute a sandboxed workspace command\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"cmd\":{\"type\":\"string\"}},\"required\":[\"cmd\"]}}" ++
        "]}}";
    const ingested = catalog.ingestToolsListJson("workspace", mcp_tools_resp)?;
    expect_eq(ingested, 2 as usize);
    expect(catalog.lookup("apply_patch") != null).toBe(true);

    const flat_tools_json = catalog.toOpenAiFlatToolsJson(alloc)?;
    defer alloc.free(flat_tools_json);
    expect(containsSubstr(flat_tools_json, "\"type\":\"function\",\"name\":\"apply_patch\"")).toBe(true);
    expect(containsSubstr(flat_tools_json, "\"type\":\"function\",\"name\":\"run_shell\"")).toBe(true);

    // Build /v1/responses request combining RepoMap instructions + MCP flat tools
    const instructions = std.fmt.allocPrint(
        alloc,
        "You are CapCode. Workspace RepoMap:\n{s}",
        .{repo_map_text},
    )?;
    defer alloc.free(instructions);

    const req_body = buildOpenAIResponsesRequestBody(alloc, OpenAIResponsesRequest {
        model: "gpt-5.4",
        instructions: instructions,
        input_json: "[{\"role\":\"user\",\"content\":\"Fix calcTotal and applyDiscount in src/billing.cp\"}]",
        tools_json: flat_tools_json,
        max_output_tokens: 4096,
        stream: true,
        reasoning_effort: "high",
        previous_response_id: "",
    })?;
    defer alloc.free(req_body);

    expect(containsSubstr(req_body, "\"model\":\"gpt-5.4\"")).toBe(true);
    expect(containsSubstr(req_body, "src/billing.cp:")).toBe(true);
    expect(containsSubstr(req_body, "\"name\":\"apply_patch\"")).toBe(true);
    expect(containsSubstr(req_body, "\"reasoning\":{\"effort\":\"high\"}")).toBe(true);

    // Parse simulated streaming Responses API SSE turn returning a patch tool call
    let delta = OpenAIResponsesDelta {};
    expect(parseOpenAIResponsesSseEvent(
        "response.created",
        "{\"type\":\"response.created\",\"response\":{\"id\":\"resp_capcode_01\",\"status\":\"in_progress\"}}",
        *delta,
    )).toBe(true);
    expect(delta.kind == OpenAIResponsesDeltaKind.Created).toBe(true);
    expect(std.mem.eql(u8, delta.response_id, "resp_capcode_01")).toBe(true);

    expect(parseOpenAIResponsesSseEvent(
        "response.output_item.added",
        "{\"type\":\"response.output_item.added\",\"item\":{\"id\":\"fc_patch_1\",\"type\":\"function_call\",\"call_id\":\"call_patch_01\",\"name\":\"apply_patch\",\"arguments\":\"\"}}",
        *delta,
    )).toBe(true);
    expect(delta.kind == OpenAIResponsesDeltaKind.ToolCallStart).toBe(true);
    expect(std.mem.eql(u8, delta.tool_name, "apply_patch")).toBe(true);
    expect(std.mem.eql(u8, delta.tool_call_id, "call_patch_01")).toBe(true);

    expect(parseOpenAIResponsesSseEvent(
        "response.function_call_arguments.delta",
        "{\"type\":\"response.function_call_arguments.delta\",\"item_id\":\"fc_patch_1\",\"delta\":\"{\\\"target\\\":\\\"src/billing.cp\\\"}\"}",
        *delta,
    )).toBe(true);
    expect(delta.kind == OpenAIResponsesDeltaKind.ToolCallArgsDelta).toBe(true);
    expect(std.mem.eql(u8, delta.text, "{\"target\":\"src/billing.cp\"}")).toBe(true);

    expect(parseOpenAIResponsesSseEvent(
        "response.completed",
        "{\"type\":\"response.completed\",\"response\":{\"id\":\"resp_capcode_01\",\"status\":\"completed\",\"usage\":{\"input_tokens\":420,\"output_tokens\":128}}}",
        *delta,
    )).toBe(true);
    expect(delta.kind == OpenAIResponsesDeltaKind.Completed).toBe(true);
    expect_eq(delta.input_tokens, 420 as u64);
    expect_eq(delta.output_tokens, 128 as u64);

    // --- Step 3: Enforce @cap/sandbox-policy (WorkspaceWrite + OnRequest) ---
    let policy = SandboxPolicy.init(alloc, "/workspace/capcode-demo", SandboxMode.WorkspaceWrite, ApprovalMode.OnRequest)?;
    defer policy.deinit();

    // Safe read-only command -> Allow
    expect(classifyCommand("git status") == CommandRisk.ReadOnlySafe).toBe(true);
    expect(evaluateCommand(&policy, "git status").action == PolicyAction.Allow).toBe(true);

    // Destructive command -> Deny
    expect(classifyCommand("rm -rf /") == CommandRisk.PrivilegedOrDestructive).toBe(true);
    expect(evaluateCommand(&policy, "rm -rf /").action == PolicyAction.Deny).toBe(true);

    // Workspace file write -> Allow; path escape -> Deny
    expect(checkPathAccess(&policy, "src/billing.cp", true).action == PolicyAction.Allow).toBe(true);
    expect(checkPathAccess(&policy, "../../etc/passwd", true).action == PolicyAction.Deny).toBe(true);

    // --- Step 4: Apply Codex V4A patch via @cap/patch ---
    const v4a_patch =
        "*** Begin Patch\n" ++
        "*** Update File: src/billing.cp\n" ++
        "@@ pub struct BillingEngine\n" ++
        "     pub fn applyDiscount(*_, price: i32, discount: i32): i32 {\n" ++
        "-        return price + discount;\n" ++
        "+        return price - discount;\n" ++
        "     }\n" ++
        " }\n" ++
        " pub fn calcTotal(subtotal: i32, tax: i32): i32 {\n" ++
        "-    return subtotal - tax;\n" ++
        "+    return subtotal + tax;\n" ++
        " }\n" ++
        "*** End Patch\n";

    let parsed_patch = parseV4aPatch(alloc, v4a_patch)?;
    defer parsed_patch.deinit();
    expect_eq(parsed_patch.opCount(), 1 as usize);

    const vfs: [VfsFile; 2] = [
        VfsFile { path: "src/billing.cp", content: math_src_buggy },
        VfsFile { path: "src/api.cp", content: api_src },
    ];
    let plan = applyPatchInMemory(alloc, vfs[0..], &parsed_patch)?;
    defer plan.deinit();

    expect_eq(plan.stats.files_updated, 1 as usize);
    expect_eq(plan.stats.lines_added, 2 as usize);
    expect_eq(plan.stats.lines_removed, 2 as usize);

    const patched_billing = plan.getFile("src/billing.cp").?;
    expect(containsSubstr(patched_billing, "return price - discount;")).toBe(true);
    expect(containsSubstr(patched_billing, "return subtotal + tax;")).toBe(true);
    expect(containsSubstr(patched_billing, "return price + discount;")).toBe(false);

    // --- Step 5: LSP diagnostics framing + LspDiagnosticStore + token-budgeted repair prompt ---
    const diag_notif =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
        "\"uri\":\"file://src/billing.cp\"," ++
        "\"diagnostics\":[" ++
        "{\"range\":{\"start\":{\"line\":6,\"character\":11},\"end\":{\"line\":6,\"character\":25}},\"severity\":1,\"code\":\"E0204\",\"source\":\"cpc\",\"message\":\"possible integer overflow in subtotal + tax\"}," ++
        "{\"range\":{\"start\":{\"line\":1,\"character\":25},\"end\":{\"line\":1,\"character\":30}},\"severity\":2,\"code\":\"W0102\",\"source\":\"cpc\",\"message\":\"consider checked subtraction for discount\"}" ++
        "]}}";

    const wire_frame = LspFrameCodec.encode(alloc, diag_notif)?;
    defer alloc.free(wire_frame);

    let scanner = LspFrameScanner.init(alloc);
    defer scanner.deinit();
    // Feed in two split chunks to exercise streaming frame reassembly
    const split_idx = wire_frame.len / 2;
    scanner.feed(wire_frame[0..split_idx])?;
    expect((scanner.nextFrame(alloc)?) == null).toBe(true);
    scanner.feed(wire_frame[split_idx..])?;
    const decoded_notif = (scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(decoded_notif);
    expect(std.mem.eql(u8, decoded_notif, diag_notif)).toBe(true);

    let diag_store = LspDiagnosticStore.init(alloc);
    defer diag_store.deinit();
    const diag_count = diag_store.ingestPublishDiagnostics(alloc, decoded_notif)?;
    expect_eq(diag_count, 2 as usize);
    expect_eq(diag_store.errorCount(), 1 as usize);
    expect_eq(diag_store.warningCount(), 1 as usize);

    const repair_prompt = diag_store.formatDiagnosticsForLlm(alloc, "src/billing.cp", 10, 512)?;
    defer alloc.free(repair_prompt);
    expect(repair_prompt.len > 0 && repair_prompt.len <= 512).toBe(true);
    expect(containsSubstr(repair_prompt, "src/billing.cp:7:12 [ERROR] (cpc E0204) possible integer overflow in subtotal + tax")).toBe(true);
    expect(containsSubstr(repair_prompt, "[WARN] (cpc W0102)")).toBe(true);
});

// ============================================================================
// Test 2 — cap:harness initCodingLoop + HarnessRunner + @cap/session-tree
// Branching, Token-Budgeted Compaction & Zstd 0B Hibernation
// ============================================================================

test("2. CapCode Full Stack E2E — cap:harness initCodingLoop HITL/Zstd + @cap/session-tree Branching, Compaction & Zstd", () => {
    const alloc = std.heap.page_allocator;

    // --- Part A: SessionTree conversation tracking alongside HarnessRunner ---
    let tree = SessionTree.init(alloc);
    defer tree.deinit();

    const sys_id = tree.append(
        MessageRole.System,
        "SYSTEM: You are CapCode operating under WorkspaceWrite sandbox policy.",
        true,
        1000,
    )?;
    const u1_id = tree.append(
        MessageRole.User,
        "Run the CodingLoop workflow to inspect src/billing.cp, propose a patch, pause for human approval, and verify.",
        false,
        2000,
    )?;
    const a1_id = tree.append(
        MessageRole.Assistant,
        "Starting initCodingLoop (Read -> Plan -> Patch -> Test/LSP -> Verify) with HITL approval gate on Patch.",
        false,
        3000,
    )?;

    // --- Part B: cap:harness initCodingLoop + HITL pause -> Zstd hibernate -> wake -> approve -> Completed ---
    let coding_graph = initCodingLoop(alloc, "capcode-e2e-02", "Fix billing arithmetic and verify via LSP")?;
    let runner = HarnessRunner.fromGraph(alloc, *coding_graph, "");
    defer runner.deinit();

    // Require human approval on step index 2 ("Patch" / "editor")
    expect_eq(runner.graph.steps.items.len, 5 as usize);
    runner.graph.steps.items[2].requires_approval = true;

    let loop_ctx = CodingLoopCtx { tree: *tree };

    // Phase 1: Run Read & Plan, pause before Patch for HITL approval
    const stop1 = runner.runUntilPause(codingLoopHandler, unsafe { @intFromPtr(&loop_ctx) }, alloc)?;
    expect(stop1 == RunStopReason.PausedForApproval).toBe(true);
    expect(runner.graph.phase == HarnessPhase.WaitingApproval).toBe(true);
    expect_eq(loop_ctx.steps_executed, 2 as u32);
    expect(loop_ctx.patch_step_ran).toBe(false);

    // Phase 2: Hibernate runner state to ZstdWarmPool
    const harness_ckpt = runner.hibernateToCheckpoint(alloc, "coding-loop-hitl-ckpt")?;
    expect(harness_ckpt.raw_bytes > 0).toBe(true);
    expect(harness_ckpt.compressed_bytes > 0).toBe(true);
    expect(harness_ckpt.compressed_bytes < harness_ckpt.raw_bytes).toBe(true);
    std.debug.print(
        "\n[CapCode E2E] Harness Zstd checkpoint: raw={d}B -> zstd={d}B ({d}% of raw)\n",
        .{ harness_ckpt.raw_bytes, harness_ckpt.compressed_bytes, harness_ckpt.ratioPct() },
    );

    // Phase 3: Wake from Zstd checkpoint, approve, and complete Patch -> Test/LSP -> Verify
    runner.wakeFromCheckpoint(alloc, "coding-loop-hitl-ckpt")?;
    expect(runner.graph.phase == HarnessPhase.WaitingApproval).toBe(true);

    runner.resumeApproval(true)?;
    expect(runner.graph.phase == HarnessPhase.Execute).toBe(true);

    const stop2 = runner.runUntilPause(codingLoopHandler, unsafe { @intFromPtr(&loop_ctx) }, alloc)?;
    expect(stop2 == RunStopReason.Completed).toBe(true);
    expect(runner.graph.phase == HarnessPhase.Completed).toBe(true);
    expect(runner.graph.allStepsResolved()).toBe(true);
    expect_eq(loop_ctx.steps_executed, 5 as u32);
    expect(loop_ctx.patch_step_ran).toBe(true);

    const main_head_before_fork = tree.active_head_id;

    // --- Part C: Fork an exploratory fix branch, add verbose turns, compact, and Zstd round-trip ---
    tree.forkFrom(a1_id)?;
    const exp_u = tree.append(
        MessageRole.User,
        "Exploratory branch: what if we use saturating arithmetic instead of checked arithmetic in BillingEngine?",
        false,
        20000,
    )?;
    const exp_a = tree.append(
        MessageRole.Assistant,
        "Exploratory analysis: saturating sub prevents underflow on discounts exceeding price.",
        false,
        21000,
    )?;

    // Switch back to the completed main CodingLoop branch and add verbose audit turns to trigger compaction
    tree.checkout(main_head_before_fork)?;
    * = tree.append(
        MessageRole.User,
        "Audit turn 1: verify all five CodingLoop steps recorded deterministic outputs and zero sandbox violations.",
        false,
        22000,
    )?;
    * = tree.append(
        MessageRole.Assistant,
        "Audit reply 1: Read, Plan, Patch (approved post-Zstd wake), Test/LSP, and Verify all succeeded cleanly.",
        false,
        23000,
    )?;
    * = tree.append(
        MessageRole.User,
        "Final check: summarize readiness for release.",
        false,
        24000,
    )?;
    * = tree.append(
        MessageRole.Assistant,
        "Ready for release: all checks green.",
        false,
        25000,
    )?;

    const compact_res = tree.compactActivePath(
        alloc,
        95,
        2,
        "Completed 5-step CodingLoop with HITL Zstd checkpoint wake and verified billing patch.",
    )?;
    expect(compact_res.compacted).toBe(true);
    expect(compact_res.compacted_tokens <= 95).toBe(true);
    expect(compact_res.summary_node_id > 0).toBe(true);

    // Compacted active path retains pinned system prompt + summary + 2 recent turns
    const compacted_path = tree.linearizeActivePath(alloc)?;
    defer alloc.free(compacted_path);
    expect_eq(compacted_path.len, 4 as usize);
    expect_eq(compacted_path[0].id, sys_id);
    expect(compacted_path[0].pinned).toBe(true);
    expect(compacted_path[1].role == MessageRole.Summary).toBe(true);

    // Exploratory sibling branch must remain completely intact
    const exp_path = tree.linearizePath(alloc, exp_a)?;
    defer alloc.free(exp_path);
    expect_eq(exp_path.len, 5 as usize);
    expect_eq(exp_path[0].id, sys_id);
    expect_eq(exp_path[1].id, u1_id);
    expect_eq(exp_path[2].id, a1_id);
    expect_eq(exp_path[3].id, exp_u);
    expect_eq(exp_path[4].id, exp_a);

    // Zstd 0B hibernation snapshot round-trip on the multi-branch SessionTree
    const raw_tree_json = tree.exportJson(alloc)?;
    defer alloc.free(raw_tree_json);
    const tree_zstd = tree.exportZstdSnapshot(alloc, 3)?;
    defer alloc.free(tree_zstd);
    expect(tree_zstd.len > 0 && tree_zstd.len < raw_tree_json.len).toBe(true);
    std.debug.print(
        "[CapCode E2E] SessionTree Zstd snapshot: raw={d}B -> zstd={d}B (ratio={d:.2}x)\n",
        .{ raw_tree_json.len, tree_zstd.len, (raw_tree_json.len as f64) / (tree_zstd.len as f64) },
    );

    let restored_tree = SessionTree.importZstdSnapshot(alloc, tree_zstd)?;
    defer restored_tree.deinit();
    expect_eq(restored_tree.nodeCount(), tree.nodeCount());
    expect_eq(restored_tree.active_head_id, tree.active_head_id);

    const restored_leaves = restored_tree.listLeaves(alloc)?;
    defer alloc.free(restored_leaves);
    // Leaves: original uncompacted main leaf, exploratory branch leaf, compacted active leaf
    expect_eq(restored_leaves.len, 3 as usize);
});

// ============================================================================
// Test 3 — Full-Stack Zero-Leak std.heap.DebugAllocator RAII Audit
// Exercises ALL 7 pillars + cap:agent Responses API under one DebugAllocator
// ============================================================================

test("3. CapCode Full Stack E2E — Zero-Leak std.heap.DebugAllocator RAII Audit across all 7 pillars", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 1. @cap/repomap
        let outline = extractSymbols(alloc, "src/app.cp", "pub fn runApp(): i32 { return 0; }\n")?;
        expect(outline.lang == SourceLang.Cp).toBe(true);
        let rm = RepoMap.init(alloc);
        defer rm.deinit();
        rm.addFile("src/app.cp", "pub fn runApp(): i32 { return 0; }\n")?;
        rm.addFile("src/main.cp", "pub fn main(): i32 { return runApp(); }\n")?;
        const map_out = rm.renderRepoMap(alloc, 256)?;
        alloc.free(map_out);

        // 2. @cap/mcp-client + cap:agent Responses API
        let mcp_scanner = McpStdioScanner.init(alloc);
        const mcp_wire = encodeStdioFrame(alloc, "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"isError\":false,\"content\":[{\"type\":\"text\",\"text\":\"ok\"}]}}")?;
        mcp_scanner.feed(mcp_wire)?;
        alloc.free(mcp_wire);
        const mcp_frame = (mcp_scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
        let mcp_res = parseToolsCallResult(alloc, mcp_frame)?;
        alloc.free(mcp_frame);
        expect(mcp_res.is_error).toBe(false);

        let catalog = McpToolCatalog.init(alloc);
        defer catalog.deinit();
        catalog.addTool("fs", "apply_patch", "Apply patch", "{\"type\":\"object\"}")?;
        const tools_json = catalog.toOpenAiFlatToolsJson(alloc)?;
        defer alloc.free(tools_json);

        const resp_req = buildOpenAIResponsesRequestBody(alloc, OpenAIResponsesRequest {
            model: "gpt-5.4",
            instructions: "CapCode RAII audit",
            input_json: "[{\"role\":\"user\",\"content\":\"audit\"}]",
            tools_json: tools_json,
            max_output_tokens: 1024,
            stream: true,
            reasoning_effort: "medium",
            previous_response_id: "",
        })?;
        alloc.free(resp_req);

        let sse_delta = OpenAIResponsesDelta {};
        expect(parseOpenAIResponsesSseEvent(
            "response.output_text.delta",
            "{\"type\":\"response.output_text.delta\",\"delta\":\"zero-leak\"}",
            *sse_delta,
        )).toBe(true);

        // 3. @cap/sandbox-policy
        let policy = SandboxPolicy.init(alloc, "/workspace/raii", SandboxMode.WorkspaceWrite, ApprovalMode.OnRequest)?;
        defer policy.deinit();
        policy.addWritableRoot("/tmp/capcode-raii")?;
        expect(checkPathAccess(&policy, "src/app.cp", true).action == PolicyAction.Allow).toBe(true);
        expect(evaluateCommand(&policy, "git status").action == PolicyAction.Allow).toBe(true);
        expect(evaluateCommand(&policy, "rm -rf /").action == PolicyAction.Deny).toBe(true);

        // 4. @cap/patch
        const patch_txt =
            "*** Begin Patch\n" ++
            "*** Update File: src/app.cp\n" ++
            "@@\n" ++
            "-pub fn runApp(): i32 { return 0; }\n" ++
            "+pub fn runApp(): i32 { return 42; }\n" ++
            "*** End Patch\n";
        let parsed = parseV4aPatch(alloc, patch_txt)?;
        defer parsed.deinit();
        const vfs: [VfsFile; 1] = [
            VfsFile { path: "src/app.cp", content: "pub fn runApp(): i32 { return 0; }\n" },
        ];
        let plan = applyPatchInMemory(alloc, vfs[0..], &parsed)?;
        defer plan.deinit();
        expect(std.mem.eql(u8, plan.getFile("src/app.cp").?, "pub fn runApp(): i32 { return 42; }\n")).toBe(true);

        // 5. @cap/lsp-client
        let lsp_scanner = LspFrameScanner.init(alloc);
        const lsp_json =
            "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
            "\"uri\":\"file://src/app.cp\",\"diagnostics\":[" ++
            "{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":{\"line\":0,\"character\":3}},\"severity\":1,\"source\":\"cpc\",\"message\":\"audit diag\"}" ++
            "]}}";
        const lsp_wire = LspFrameCodec.encode(alloc, lsp_json)?;
        lsp_scanner.feed(lsp_wire)?;
        alloc.free(lsp_wire);
        const lsp_frame = (lsp_scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
        let lsp_store = LspDiagnosticStore.init(alloc);
        let _dc = lsp_store.ingestPublishDiagnostics(alloc, lsp_frame)?;
        alloc.free(lsp_frame);
        const llm_diag = lsp_store.formatDiagnosticsForLlm(alloc, "src/app.cp", 5, 256)?;
        alloc.free(llm_diag);

        // 6. cap:harness
        let g = initCodingLoop(alloc, "raii-coding-loop", "Zero-leak coding loop")?;
        let runner = HarnessRunner.fromGraph(alloc, *g, "");
        defer runner.deinit();
        runner.graph.steps.items[2].requires_approval = true;
        expect((runner.runUntilPause(simpleOkHandler, 0, alloc)?) == RunStopReason.PausedForApproval).toBe(true);
        const ckpt = runner.hibernateToCheckpoint(alloc, "raii-ckpt-1")?;
        expect(ckpt.compressed_bytes > 0).toBe(true);
        runner.wakeFromCheckpoint(alloc, "raii-ckpt-1")?;
        runner.resumeApproval(true)?;
        expect((runner.runUntilPause(simpleOkHandler, 0, alloc)?) == RunStopReason.Completed).toBe(true);

        // 7. @cap/session-tree
        let st = SessionTree.init(alloc);
        const s0 = st.append(MessageRole.System, "Pinned RAII prompt", true, 1)?;
        * = st.append(MessageRole.User, "First turn with enough text to allow compaction cleanly.", false, 2)?;
        * = st.append(MessageRole.Assistant, "Second turn with enough text to allow compaction cleanly.", false, 3)?;
        st.forkFrom(s0)?;
        * = st.append(MessageRole.User, "Speculative fork turn", false, 4)?;
        const blob = st.exportZstdSnapshot(alloc, 3)?;
        let st_restored = SessionTree.importZstdSnapshot(alloc, blob)?;
        alloc.free(blob);
        expect_eq(st_restored.nodeCount(), 4 as usize);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
