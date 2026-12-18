# `@cap/agent-session-replay`

Pure-CP, zero-FFI, deterministic `~init()`/`deinit()` RAII **AI Agent Flight Recorder, Time-Travel Replay Cursor, Offline Deterministic Tool Stub, Fork-Replay Branching Engine, Trajectory Diff & Markdown Diagnostics, and RFC 8878 Zstd (`"SRP1"`) Tamper-Evident Archive**.

Built for production post-mortems and zero-network offline regressions in Capdux, CapClaw, and CapCode, complementing `@cap/agent-eval-suite`, `@cap/agent-telemetry-hub`, `@cap/agent-audit-trail`, and `@cap/code-session`.

## Key Capabilities

1. **Multi-Tenant Flight Recorder (`FlightRecorder` / `ReplayHub`)**
   - Strict `(tenant_id, session_id)` composite key isolation (different tenants can safely reuse identical session IDs with zero cross-leakage).
   - Records 9 typed event kinds: `UserInput`, `LlmRequest`, `LlmResponse`, `ToolCall`, `ToolResult`, `GuardrailDecision`, `MemoryCheckpoint`, `ErrorEvent`, and `SessionEnd`.
   - Every event carries monotonic `seq`, logical timestamp, model name, token & micro-dollar cost accounting, latency, parent step reference, and a tamper-evident chained FNV-1a64 integrity hash (`verifySessionChain`).

2. **Time-Travel Replay Cursor (`ReplayCursor` & `ReplayStateSnapshot`)**
   - Decoupled, RAII-managed timeline snapshot supporting `stepForward()`, `stepBackward()`, random-access `seekTo(seq)`, and `rewind()`.
   - Reconstructs and rolls back exact cumulative state at any historical step: input/output tokens, micro-dollar cost, cumulative latency, LLM turn count, per-tool call summary table, guardrail block count, errors, and latest `MemoryCheckpoint` hash.

3. **Offline Deterministic Tool Stub (`DeterministicStub`)**
   - Extracts `(tool_name, args_hash) -> recorded ToolResult` bindings from any recorded session for zero-network offline replay.
   - Supports `StubMatchMode.Strict` (rejects parameter drift with `ReplayError.StubArgsDrift`) and `StubMatchMode.RelaxedByName` (returns recorded response while flagging `args_drifted = true` and incrementing `drift_warnings`).
   - Tracks `exact_hits`, `relaxed_hits`, `drift_warnings`, `misses`, and supports `reset()`.

4. **Fork-Replay Branching (`forkFromStep`)**
   - Clones prefix `[1..fork_seq]` into a new active branch session while preserving lineage (`parent_session_id`, `forked_from_seq`), enabling counterfactual prompt/tool/guardrail evolution without mutating the source trajectory.

5. **Structured Trajectory Diff & Markdown Diagnostics (`diffTrajectories`, `renderDiffMarkdown`)**
   - Pinpoints `first_divergence_step` and root-cause `divergence_reason`.
   - Aligns baseline vs. candidate tool call sequences via DP LCS to classify `Added`, `Removed`, and `Modified` tool invocations.
   - Tracks guardrail decision shifts and computes exact token, cost (micro-USD), and latency deltas.
   - Renders clean, paste-ready Markdown troubleshooting reports.

6. **RFC 8878 Zstd (`"SRP1"`) Tamper-Evident Flight Archive**
   - 36-byte dual FNV-1a64 self-verifying `"SRP1"` header compressed via `cap:pack`.
   - Supports full-hub export (`exportArchive`), single-tenant export (`exportTenantArchive`), zero-allocation header inspection (`inspectArchiveHeader`), tamper rejection (`ReplayError.ChecksumMismatch`), and atomic cross-instance restore (`importArchive`).

## Quick Start

```cp
const std = @import("std");
import {
    FlightRecorder,
    StubMatchMode,
    GuardrailAction,
    diffTrajectories,
    renderDiffMarkdown,
    inspectArchiveHeader,
} from "@cap/agent-session-replay";

pub fn runReplayDemo(alloc: std.mem.Allocator): void! {
    let hub = FlightRecorder.init(alloc);
    defer hub.deinit();

    // 1. Record a multi-step agent trajectory
    hub.startSession("tenant-acme", "sess-base", 1000)?;
    const u1 = hub.recordUserInput("tenant-acme", "sess-base", 1010, "Audit invoice #42")?;
    const l1 = hub.recordLlmResponse("tenant-acme", "sess-base", 1120, u1, "claude-sonnet-4", "Query DB", 600, 90, 1800, 110)?;
    const tc = hub.recordToolCall("tenant-acme", "sess-base", 1130, l1, "sql_query", "{\"id\":42}")?;
    * = hub.recordToolResult("tenant-acme", "sess-base", 1180, tc, "sql_query", "{\"amount\":9200}", 50, false, 0)?;
    * = hub.endSession("tenant-acme", "sess-base", 1200, false, "ok")?;

    // 2. Time-travel replay cursor
    let cursor = hub.openCursor(alloc, "tenant-acme", "sess-base")?;
    defer cursor.deinit();
    * = cursor.seekTo(4)?;
    let snap = cursor.snapshotState(alloc)?;
    defer snap.deinit();

    // 3. Offline deterministic tool stub (zero network)
    let stub = hub.buildDeterministicStub(alloc, "tenant-acme", "sess-base", .Strict)?;
    defer stub.deinit();
    const res = stub.invoke("sql_query", "{\"id\":42}")?;
    _ = res;

    // 4. Fork from step 2 and compare Baseline vs Candidate
    * = hub.forkFromStep("tenant-acme", "sess-base", "sess-cand", 2, 2000)?;
    const tc2 = hub.recordToolCall("tenant-acme", "sess-cand", 2010, 2, "sql_query", "{\"id\":42,\"strict\":true}")?;
    * = hub.recordToolResult("tenant-acme", "sess-cand", 2050, tc2, "sql_query", "{\"amount\":9200}", 40, false, 0)?;
    * = hub.recordGuardrail("tenant-acme", "sess-cand", 2060, 4, .Block, "dlp.iban", "Blocked IBAN")?;
    * = hub.endSession("tenant-acme", "sess-cand", 2070, true, "blocked")?;

    let diff = diffTrajectories(alloc, hub, "tenant-acme", "sess-base", "sess-cand")?;
    defer diff.deinit();
    const md = renderDiffMarkdown(alloc, diff)?;
    defer alloc.free(md);

    // 5. Export RFC 8878 Zstd ("SRP1") archive and restore into a new hub
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
    const hdr = inspectArchiveHeader(archive)?;
    _ = hdr;

    let restored = FlightRecorder.init(alloc);
    defer restored.deinit();
    * = restored.importArchive(archive)?;
}
```

## License

MIT
