// Regression test suite for CapCode v2.6.0 Upstream Part B1:
//   1. @cap/host-io (Standalone vs Capdux Container v1.1 dual-mode policy, allowlist & 6 Dux wire builders)
//   2. @agent/codeSession (sessionDeep: ContextUsageCalculator, SessionCompactor, SessionProjector + revert,
//      SessionAssetStore, SessionSearchIndex, SessionExecutionRestart, SubagentReportAggregator)
//   3. @cap/lsp-client (diagnosticsLoop: didOpen/didChange framing, chunked publishDiagnostics & SelfHealVerdict)
// Uses `std.testing.allocator` for strict 0-leak verification. 100% Pure Safe Strict-RAII CP.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    HostIoMode,
    DuxCapability,
    HostIoPolicy,
    SAFE_VIRTUAL_SHELL_WHITELIST,
    isAllowedVirtualShellCommand,
    resolveCapduxV11Endpoint,
    formatVfsOpJson,
    formatShellExecJson,
    formatEgressProxyJson,
    formatWasmExecJson,
    formatPtyOpJson,
    formatWsHibOpJson,
    formatHostIoCapabilitiesJson,
} from "@cap/host-io";
import {
    PRUNED_PLACEHOLDER,
    SessionDeepError,
    TurnRole,
    TokenBucket,
    ContextWindowBudget,
    ContextUsageCalculator,
    CompactionConfig,
    SessionCompactor,
    SessionEventKind,
    SessionEvent,
    ProjectedStatus,
    SessionProjector,
    SessionAssetStore,
    SessionSearchIndex,
    RestartTurnStatus,
    SessionExecutionRestart,
    SubagentOutcome,
    shouldHoldSubagentOutcome,
    SubagentReportAggregator,
} from "@agent/codeSession";
import {
    LspDiagnosticsLoop,
} from "@cap/lsp-client";

test("1. @cap/host-io — Dual-mode policy, virtual shell allowlist & 6 Dux v1.1 endpoints", () => {
    const alloc = std.testing.allocator;

    const standalone = HostIoPolicy.standalone();
    expect_eq(standalone.mode, HostIoMode.Standalone);
    expect(std.mem.eql(u8, standalone.mode.asStr(), "standalone")).toBe(true);
    expect(standalone.allow_raw_os_syscalls).toBe(true);
    expect(standalone.isCapabilityEnabled(DuxCapability.PtyDux)).toBe(true);

    const container = HostIoPolicy.capduxContainer(false);
    expect_eq(container.mode, HostIoMode.CapduxContainer);
    expect(std.mem.eql(u8, container.mode.asStr(), "capdux_container")).toBe(true);
    expect(container.allow_raw_os_syscalls).toBe(false);
    expect(container.isCapabilityEnabled(DuxCapability.VfsDux)).toBe(true);
    expect(container.isCapabilityEnabled(DuxCapability.PtyDux)).toBe(false);
    expect_eq(SAFE_VIRTUAL_SHELL_WHITELIST.len, 16);

    // Virtual shell allowlist checks
    expect(isAllowedVirtualShellCommand("echo hello")).toBe(true);
    expect(isAllowedVirtualShellCommand("  grep -n fn src/main.cp")).toBe(true);
    expect(isAllowedVirtualShellCommand("")).toBe(false);
    expect(isAllowedVirtualShellCommand("cat /etc/passwd")).toBe(false);
    expect(isAllowedVirtualShellCommand("ls /proc/1")).toBe(false);
    expect(isAllowedVirtualShellCommand("cat /sys/kernel/notes")).toBe(false);
    expect(isAllowedVirtualShellCommand("cat ../secret.env")).toBe(false);
    expect(isAllowedVirtualShellCommand("rm -rf /")).toBe(false);
    expect(isAllowedVirtualShellCommand("curl https://example.com")).toBe(false);

    // All 6 Dux endpoints
    const vfs_ep = resolveCapduxV11Endpoint(DuxCapability.VfsDux);
    expect(std.mem.eql(u8, vfs_ep.dll_module, "vfs")).toBe(true);
    expect(std.mem.eql(u8, vfs_ep.http_path, "/v1/vfs/op")).toBe(true);

    const sh_ep = resolveCapduxV11Endpoint(DuxCapability.ShellDux);
    expect(std.mem.eql(u8, sh_ep.dll_module, "shell")).toBe(true);
    expect(std.mem.eql(u8, sh_ep.http_path, "/v1/shell/exec")).toBe(true);

    const eg_ep = resolveCapduxV11Endpoint(DuxCapability.EgressDux);
    expect(std.mem.eql(u8, eg_ep.dll_module, "egress")).toBe(true);
    expect(std.mem.eql(u8, eg_ep.http_path, "/v1/egress/proxy")).toBe(true);

    const wasm_ep = resolveCapduxV11Endpoint(DuxCapability.WasmDux);
    expect(std.mem.eql(u8, wasm_ep.dll_module, "wasm")).toBe(true);
    expect(std.mem.eql(u8, wasm_ep.http_path, "/v1/wasm/exec")).toBe(true);

    const pty_ep = resolveCapduxV11Endpoint(DuxCapability.PtyDux);
    expect(std.mem.eql(u8, pty_ep.dll_module, "pty")).toBe(true);
    expect(std.mem.eql(u8, pty_ep.http_path, "/v1/pty/op")).toBe(true);

    const web_ep = resolveCapduxV11Endpoint(DuxCapability.EdgeWebDux);
    expect(std.mem.eql(u8, web_ep.dll_module, "ws_hib")).toBe(true);
    expect(std.mem.eql(u8, web_ep.http_path, "/v1/ws/hib/op")).toBe(true);
    expect(std.mem.eql(u8, DuxCapability.EdgeWebDux.name(), "EdgeWebDux")).toBe(true);

    // All 6 wire payload builders + manifest JSON
    let vfs_json = formatVfsOpJson(alloc, "write", "z1", "ws1", "src/a.cp", "say(\"hi\")\n");
    defer vfs_json.deinit();
    expect(std.mem.indexOf(u8, vfs_json.asSlice(), "\"op\":\"write\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, vfs_json.asSlice(), "say(\\\"hi\\\")\\n") != null).toBe(true);

    let sh_json = formatShellExecJson(alloc, "z1", "ws1", "ls -la");
    defer sh_json.deinit();
    expect(std.mem.indexOf(u8, sh_json.asSlice(), "\"cmd\":\"ls -la\"") != null).toBe(true);

    let eg_json = formatEgressProxyJson(alloc, "z1", "ws1", "POST", "https://api.example.com/v1", "{\"k\":1}");
    defer eg_json.deinit();
    expect(std.mem.indexOf(u8, eg_json.asSlice(), "\"method\":\"POST\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, eg_json.asSlice(), "\"url\":\"https://api.example.com/v1\"") != null).toBe(true);

    let wasm_json = formatWasmExecJson(alloc, "z1", "ws1", "tools/lint.wasm", "run", "[1,2]");
    defer wasm_json.deinit();
    expect(std.mem.indexOf(u8, wasm_json.asSlice(), "\"func\":\"run\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, wasm_json.asSlice(), "\"args\":[1,2]") != null).toBe(true);

    let pty_json = formatPtyOpJson(alloc, "resize", "z1", "ws1", 42, 120, 40);
    defer pty_json.deinit();
    expect(std.mem.indexOf(u8, pty_json.asSlice(), "\"session_id\":42") != null).toBe(true);
    expect(std.mem.indexOf(u8, pty_json.asSlice(), "\"cols\":120") != null).toBe(true);

    let ws_json = formatWsHibOpJson(alloc, "hibernate", "z1", "conn-9", 1000);
    defer ws_json.deinit();
    expect(std.mem.indexOf(u8, ws_json.asSlice(), "\"conn_id\":\"conn-9\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, ws_json.asSlice(), "\"close_code\":1000") != null).toBe(true);

    let cap_json = formatHostIoCapabilitiesJson(alloc, container);
    defer cap_json.deinit();
    expect(std.mem.indexOf(u8, cap_json.asSlice(), "\"mode\":\"capdux_container\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, cap_json.asSlice(), "\"rawOsSyscalls\":false") != null).toBe(true);
    expect(std.mem.indexOf(u8, cap_json.asSlice(), "\"PtyDux\":false") != null).toBe(true);
});

test("2. @agent/codeSession — ContextUsageCalculator & SessionCompactor", () => {
    const alloc = std.testing.allocator;

    // 6-bucket ContextUsageCalculator
    let calc = ContextUsageCalculator.init(ContextWindowBudget {
        context_window: 10_000,
        reserved_output: 2_000,
        compaction_threshold_bps: 8000,
        overflow_threshold_bps: 10000,
    });
    calc.addSystem(1_000);
    calc.addUser(1_500);
    calc.addAssistant(2_000);
    calc.addTool(1_500);
    calc.addReasoning(500);
    calc.addCached(1_200);
    calc.addTokens(TokenBucket.User, 100);

    const rep = calc.compute();
    expect_eq(rep.usable_limit, 8_000);
    expect_eq(rep.total_tokens, 6_600);
    expect_eq(rep.uncached_tokens, 5_400);
    expect_eq(rep.remaining_tokens, 1_400);
    expect_eq(rep.utilization_bps, 8250);
    expect(rep.needs_compaction).toBe(true);
    expect(rep.is_overflow).toBe(false);

    calc.addTool(2_000);
    expect(calc.isOverflow()).toBe(true);
    calc.reset();
    expect_eq(calc.compute().total_tokens, 0);

    // SessionCompactor: reverse-chronological tool pruning + summary synthesis
    let comp = SessionCompactor.init(alloc, CompactionConfig {
        context_window: 10_000,
        reserved_output: 1_000,
        protected_tool_tokens: 1_500,
        min_prune_savings: 100,
        summary_max_chars: 256,
    });
    defer comp.deinit();

    * = comp.appendTurn(TurnRole.User, "", "Fix build error in parser", 200, false)?;
    * = comp.appendTurn(TurnRole.Tool, "read_file", "very long old file content...", 3_000, false)?;
    * = comp.appendTurn(TurnRole.Assistant, "", "Checking symbol table", 300, false)?;
    * = comp.appendTurn(TurnRole.Tool, "rg", "recent protected output", 1_000, false)?;
    * = comp.appendTurn(TurnRole.User, "", "Apply patch now", 150, false)?;

    const pr = comp.pruneToolOutputs()?;
    expect_eq(pr.pruned_count, 1);
    expect(pr.saved_tokens > 2_900).toBe(true);
    expect_eq(pr.kept_protected_tokens, 1_000);

    const t1 = comp.turnAt(1) orelse unreachable;
    expect(t1.pruned).toBe(true);
    expect(std.mem.eql(u8, t1.contentSlice(), PRUNED_PLACEHOLDER)).toBe(true);

    let summary_node = comp.synthesizeSummary(2, "fix parser build")?;
    defer summary_node.deinit();
    expect_eq(summary_node.compacted_turn_count, 3);
    expect_eq(summary_node.pruned_tool_outputs, 1);
    expect_eq(comp.turnCount(), 3); // 1 summary + 2 kept recent turns
    expect(summary_node.after_tokens < summary_node.before_tokens).toBe(true);
    expect(std.mem.indexOf(u8, summary_node.summarySlice(), "fix parser build") != null).toBe(true);
});

test("3. @agent/codeSession — SessionProjector + revert, AssetStore, Search, Restart & SubagentReports", () => {
    const alloc = std.testing.allocator;

    // Event-sourced SessionProjector + revert
    let proj = SessionProjector.init(alloc);
    defer proj.deinit();

    const events: [6]SessionEvent = [
        SessionEvent { seq: 1, kind: SessionEventKind.SessionCreated, timestamp_ms: 100, session_id: "s-1", text: "Refactor LSP" },
        SessionEvent { seq: 2, kind: SessionEventKind.MessageUpdated, timestamp_ms: 110, message_id: "m-1", role: TurnRole.User, text: "Check diagnostics", tokens: 20 },
        SessionEvent { seq: 3, kind: SessionEventKind.PartDelta, timestamp_ms: 120, message_id: "m-2", part_id: "p-1", role: TurnRole.Assistant, text: "Scanning ", tokens: 10 },
        SessionEvent { seq: 4, kind: SessionEventKind.PartDelta, timestamp_ms: 130, message_id: "m-2", part_id: "p-1", role: TurnRole.Assistant, text: "workspace", tokens: 15 },
        SessionEvent { seq: 5, kind: SessionEventKind.ToolCompleted, timestamp_ms: 140, message_id: "m-3", part_id: "t-1", tool_name: "cpc", text: "0 errors", tokens: 30 },
        SessionEvent { seq: 6, kind: SessionEventKind.SessionReverted, timestamp_ms: 150, revert_to_seq: 3 },
    ];
    proj.applyAll(events[0..])?;

    const st = proj.state();
    expect(std.mem.eql(u8, st.sessionIdSlice(), "s-1")).toBe(true);
    expect_eq(st.status, ProjectedStatus.Reverted);
    expect_eq(st.revert_count, 1);
    expect_eq(st.messageCount(), 2); // m-1 (seq 2) and m-2 (seq 3); m-3 (seq 5) reverted
    expect_eq(st.total_tokens, 45);
    const m2 = proj.findMessage("m-2") orelse unreachable;
    expect(std.mem.eql(u8, m2.contentSlice(), "Scanning workspace")).toBe(true);
    expect(proj.findMessage("m-3") == null).toBe(true);

    // SessionAssetStore
    let assets = SessionAssetStore.init(alloc, 32, 64);
    defer assets.deinit();
    const h1 = assets.putAsset("s-1", "a-1", "text/plain", "note.txt", "hello world", 200)?;
    expect(assets.findByHash("s-1", h1) != null).toBe(true);
    expect_eq(assets.sessionBytes("s-1"), 11);
    let quota_hit = false;
    * = assets.putAsset("s-1", "a-2", "text/plain", "big.txt", "012345678901234567890123456789", 210) catch |e| {
        if (e == SessionDeepError.QuotaExceeded) quota_hit = true;
    };
    expect(quota_hit).toBe(true);
    expect_eq(assets.deleteSession("s-1")?, 1);
    expect_eq(assets.stats().total_bytes, 0);

    // SessionSearchIndex
    let search = SessionSearchIndex.init(alloc);
    defer search.deinit();
    search.indexMessage("s-1", "m-1", TurnRole.User, "Fix Strict-RAII violation in diagnosticsLoop", 300)?;
    let hits = search.search("strict-raii", "s-1", 10)?;
    defer {
        let hi: usize = 0;
        while (hi < hits.length()) : (hi += 1) {
            if (hm := hits.atMut(hi)) hm.deinit();
        }
        hits.deinit();
    }
    expect_eq(hits.length(), 1);

    // SessionExecutionRestart
    let restart = SessionExecutionRestart.init(alloc, 2);
    defer restart.deinit();
    restart.beginTurn("s-1", "turn-1", 42, 1000)?;
    expect_eq(restart.markServerRestart(1100, "rolling_upgrade")?, 1);
    const cand = restart.nextRecoveryCandidate() orelse unreachable;
    expect(std.mem.eql(u8, cand.turnIdSlice(), "turn-1")).toBe(true);
    expect_eq(restart.beginResume("s-1", "turn-1", 1200)?, 1);
    expect(restart.markRecovered("s-1", "turn-1", 1300)).toBe(true);
    expect_eq(restart.countByStatus(RestartTurnStatus.Recovered), 1);

    // SubagentReportAggregator
    let agg = SubagentReportAggregator.init(alloc);
    defer agg.deinit();
    expect(shouldHoldSubagentOutcome(SubagentOutcome.Succeeded)).toBe(true);
    expect(shouldHoldSubagentOutcome(SubagentOutcome.Failed)).toBe(false);
    agg.recordReport("parent-1", "child-a", "worker", SubagentOutcome.Succeeded, "host-io done", 500, 2000)?;
    agg.recordReport("parent-1", "child-b", "verifier", SubagentOutcome.Failed, "lint fail", 200, 2100)?;
    expect_eq(agg.pendingCount("parent-1"), 2);
    expect_eq(agg.heldCount("parent-1"), 1);
    expect_eq(agg.totalChildTokens("parent-1"), 700);
    let flushed = agg.flushParentContext("parent-1")?;
    defer flushed.deinit();
    expect(std.mem.indexOf(u8, flushed.asSlice(), "child=child-a") != null).toBe(true);
    expect(std.mem.indexOf(u8, flushed.asSlice(), "total_reports=2 total_tokens=700") != null).toBe(true);
    expect_eq(agg.pendingCount("parent-1"), 0);
    expect_eq(agg.clearParent("parent-1"), 2);
});

test("4. @cap/lsp-client — LspDiagnosticsLoop didOpen/didChange framing, chunked feed & SelfHealVerdict", () => {
    const alloc = std.testing.allocator;

    let loop = LspDiagnosticsLoop.init(alloc);
    defer loop.deinit();

    const uri = "file:///workspace/src/parser.cp";
    expect(loop.hasContentChanged(uri, "fn main() {}")).toBe(true);

    let open_frame = loop.encodeDidOpen(alloc, uri, "cp", "fn main() {}")?;
    defer open_frame.deinit();
    expect(std.mem.startsWith(u8, open_frame.asSlice(), "Content-Length: ")).toBe(true);
    expect(std.mem.indexOf(u8, open_frame.asSlice(), "\"method\":\"textDocument/didOpen\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, open_frame.asSlice(), "\"version\":1") != null).toBe(true);
    expect(loop.hasContentChanged(uri, "fn main() {}")).toBe(false);

    let change_frame = loop.encodeDidChange(alloc, uri, "fn main() { let x = 1; }")?;
    defer change_frame.deinit();
    expect(std.mem.indexOf(u8, change_frame.asSlice(), "\"method\":\"textDocument/didChange\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, change_frame.asSlice(), "\"version\":2") != null).toBe(true);
    expect_eq(loop.docVersion(), 3);

    // Feed split/chunked publishDiagnostics frame
    const notif = "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":\"file:///workspace/src/parser.cp\",\"diagnostics\":[{\"range\":{\"start\":{\"line\":10,\"character\":4},\"end\":{\"line\":10,\"character\":9}},\"severity\":2,\"code\":\"W001\",\"source\":\"cpc\",\"message\":\"unused var\"},{\"range\":{\"start\":{\"line\":3,\"character\":0},\"end\":{\"line\":3,\"character\":5}},\"severity\":1,\"code\":\"E0105\",\"source\":\"cpc\",\"message\":\"unexpected token\"}]}}";
    let wire = OwnedBytes.init(alloc);
    defer wire.deinit();
    wire.appendFmt("Content-Length: {d}\r\n\r\n{s}", .{ notif.len, notif }) catch unreachable;

    // Split across header + body boundary
    const split_at: usize = 12;
    const ing1 = loop.feedWireBytes(wire.asSlice()[0..split_at])?;
    expect_eq(ing1, 0);
    expect(loop.pendingWireBytes() > 0).toBe(true);

    const ing2 = loop.feedWireBytes(wire.asSlice()[split_at..])?;
    expect_eq(ing2, 2);
    expect_eq(loop.pendingWireBytes(), 0);
    expect_eq(loop.totalErrors(), 1);
    expect_eq(loop.totalWarnings(), 1);

    let verdict = loop.evaluateSelfHeal(alloc, uri, 2048)?;
    defer verdict.deinit();
    expect(verdict.needs_heal).toBe(true);
    expect_eq(verdict.error_count, 1);
    expect_eq(verdict.warning_count, 1);
    expect_eq(verdict.total_diagnostics, 2);
    // ERROR must appear before WARN in prioritized feedback
    const fb = verdict.feedbackSlice();
    const err_pos = std.mem.indexOf(u8, fb, "[ERROR]") orelse unreachable;
    const warn_pos = std.mem.indexOf(u8, fb, "[WARN]") orelse unreachable;
    expect(err_pos < warn_pos).toBe(true);
    expect(std.mem.indexOf(u8, fb, "/workspace/src/parser.cp:4:1 [ERROR] (cpc E0105) unexpected token") != null).toBe(true);

    // Tight max_chars truncation check
    let short_v = loop.evaluateSelfHeal(alloc, uri, 32)?;
    defer short_v.deinit();
    expect(short_v.feedbackSlice().len <= 32).toBe(true);

    // Post-heal clean publishDiagnostics clears errors
    const clean_notif = "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":\"file:///workspace/src/parser.cp\",\"diagnostics\":[]}}";
    let clean_wire = OwnedBytes.init(alloc);
    defer clean_wire.deinit();
    clean_wire.appendFmt("Content-Length: {d}\r\n\r\n{s}", .{ clean_notif.len, clean_notif }) catch unreachable;
    expect_eq(loop.feedWireBytes(clean_wire.asSlice())?, 0);
    expect_eq(loop.totalErrors(), 0);
    expect_eq(loop.totalWarnings(), 0);

    let clean_v = loop.evaluateSelfHeal(alloc, uri, 1024)?;
    defer clean_v.deinit();
    expect(clean_v.needs_heal).toBe(false);
    expect_eq(clean_v.total_diagnostics, 0);
});
