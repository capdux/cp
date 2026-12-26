// End-to-end zero-leak regression tests for Orca P0/P1 hostd assets:
// 1. @agent/acp/hookInstaller.cp (Claude/OpenCode/Antigravity non-destructive hook merge/uninstall)
// 2. @cap/host-io/processHost.cp (BoundedOutputBuffer, POSIX/Win32 quoting, ProcessTreeGuard kill gate)
// 3. @cap/machine-link/vtSnapshot.cp (Headless VT100/ANSI/UTF-8, ?1049h alt-screen, replay round-trip)
// 4. @cap/host-io/fsWatch.cp (Zero-stat filter, ShallowGit mode, 50ms coalescer, overflow, DeliveryCanary)
// 5. @agent/acp/vaultHandoff.cp (Claude/Antigravity/OpenCode transcript scanners, index, handoff snapshot)

const std = @import("std");
import { test, expect, expectError } from "cap:test";
import {
    HookInstallError,
    HookEventType,
    HookInstallOptions,
    isCorruptedNulConfig,
    buildPosixHookCommand,
    isManagedHookCommand,
    mergeClaudeSettingsJson,
    uninstallManagedHooksJson,
    buildOpenCodeHookConfig,
    buildAntigravityHookConfig,
    VaultAgentKind,
    VaultSessionIndex,
    SessionHandoffSnapshot,
    scanClaudeTranscriptJsonl,
    scanAntigravityTranscriptJsonl,
    scanOpenCodeSessionJson,
} from "../../packages/@agent/acp/src/index.cp";
import {
    ProcessHostError,
    TruncationMode,
    BoundedOutputBuffer,
    TerminationPhase,
    ProcessTreeGuard,
    ProcessSpec,
    quotePosixShellArg,
    quoteWindowsArg,
    isSafeExecutableName,
    validateKillTarget,
    computeTerminationPhase,
    validateProcessSpec,
    FsWatchMode,
    FsEventKind,
    DeliveryHealth,
    FsWatchFilter,
    FsEventCoalescer,
    WatchDeliveryCanary,
    encodeFsBatchNdjson,
    encodeDeliveryHealthNdjson,
} from "../../packages/@cap/host-io/src/index.cp";
import {
    VtScreenModel,
} from "../../packages/@cap/machine-link/src/index.cp";

test("1. hookInstaller: non-destructive Claude merge, idempotency, selective uninstall & NUL guard", () => {
    const alloc = std.testing.allocator;
    const opts = HookInstallOptions{
        endpoint_url: "http://127.0.0.1:9841/hooks",
        token_env_var: "CAP_HOSTD_HOOK_TOKEN",
        host_id: "office-mac",
        session_env_var: "CAP_HOSTD_SESSION_ID",
    };

    const cmd = buildPosixHookCommand(alloc, opts, HookEventType.Notification)?;
    expect(isManagedHookCommand(cmd.asSlice())).toBe(true);
    expect(std.mem.indexOf(u8, cmd.asSlice(), "CAP_HOSTD_HOOK_TOKEN") != null).toBe(true);

    // NUL corruption guard
    expect(isCorruptedNulConfig("{\"a\":1}\x00\x00")).toBe(true);
    expectError(mergeClaudeSettingsJson(alloc, "{}\x00", opts), HookInstallError.CorruptedNulConfig);

    // Merge preserving existing user keys & user hooks
    const existing = "{\"theme\":\"dark\",\"hooks\":{\"Stop\":[{\"hooks\":[{\"type\":\"command\",\"command\":\"echo user-stop\"}]}]}}";
    const m1 = mergeClaudeSettingsJson(alloc, existing, opts)?;
    expect(m1.added_count >= 4).toBe(true);
    expect(std.mem.indexOf(u8, m1.output_json.asSlice(), "\"theme\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, m1.output_json.asSlice(), "echo user-stop") != null).toBe(true);

    // Idempotent second merge adds 0 duplicates
    const m2 = mergeClaudeSettingsJson(alloc, m1.output_json.asSlice(), opts)?;
    expect(m2.added_count).toBe(0);
    expect(m2.already_installed).toBe(true);

    // Uninstall removes ONLY managed hooks, preserving user hook & theme
    const u1 = uninstallManagedHooksJson(alloc, m2.output_json.asSlice())?;
    expect(std.mem.indexOf(u8, u1.output_json.asSlice(), "cap-hostd-managed-hook") == null).toBe(true);
    expect(std.mem.indexOf(u8, u1.output_json.asSlice(), "echo user-stop") != null).toBe(true);
    expect(std.mem.indexOf(u8, u1.output_json.asSlice(), "\"theme\"") != null).toBe(true);

    // OpenCode & Antigravity managed hook configs
    const oc_cfg = buildOpenCodeHookConfig(alloc, opts)?;
    expect(std.mem.indexOf(u8, oc_cfg.asSlice(), "cap-hostd-managed-hook") != null).toBe(true);
    const agy_cfg = buildAntigravityHookConfig(alloc, opts)?;
    expect(std.mem.indexOf(u8, agy_cfg.asSlice(), "cap-hostd-managed-hook") != null).toBe(true);
});

test("2. processHost: bounded KeepHead/KeepTail buffers, safe quoting & PID/PGID kill gate", () => {
    const alloc = std.testing.allocator;

    let head = BoundedOutputBuffer.init(alloc, 8, TruncationMode.KeepHead);
    head.append("hello")?;
    head.append("world123")?;
    expect(head.asSlice()).toEqual("hellowor");
    expect(head.isTruncated()).toBe(true);
    expect(head.droppedBytes()).toBe(5);

    let tail = BoundedOutputBuffer.init(alloc, 6, TruncationMode.KeepTail);
    tail.append("abcdef")?;
    tail.append("ghij")?;
    expect(tail.asSlice()).toEqual("efghij");
    expect(tail.isTruncated()).toBe(true);

    const pq = quotePosixShellArg(alloc, "it's ok")?;
    expect(pq.asSlice()).toEqual("'it'\\''s ok'");

    const wq = quoteWindowsArg(alloc, "a \"b\" c\\")?;
    expect(wq.asSlice()).toEqual("\"a \\\"b\\\" c\\\\\"");

    expect(isSafeExecutableName("claude")).toBe(true);
    expect(isSafeExecutableName("bad\ncmd")).toBe(false);

    // Kill gate refuses PID <= 1 or self
    expectError(validateKillTarget(1, 100, 500), ProcessHostError.UnsafePidTarget);
    expectError(validateKillTarget(500, 500, 500), ProcessHostError.UnsafePidTarget);
    expectError(validateKillTarget(200, -1, 500), ProcessHostError.UnsafePidTarget);
    validateKillTarget(200, 200, 500)?;

    expect(computeTerminationPhase(true, 100, 300, 200, 200, 500) == TerminationPhase.GracefulSigTerm).toBe(true);
    expect(computeTerminationPhase(true, 350, 300, 200, 200, 500) == TerminationPhase.EscalateSigKill).toBe(true);
    expect(computeTerminationPhase(false, 0, 300, 200, 200, 500) == TerminationPhase.AlreadyExited).toBe(true);

    const spec = ProcessSpec{ program: "agy", cwd: "/repo" };
    validateProcessSpec(spec)?;

    let guard = ProcessTreeGuard.init(alloc, 500);
    guard.registerChild(1001, 1001, "/repo/a", "claude", 100, 300, true)?;
    guard.registerChild(1002, 1002, "/repo/a", "agy", 200, 300, true)?;
    expect(guard.activeChildCount()).toBe(2);
    const plan = guard.buildShutdownOrder(alloc)?;
    expect(plan.length()).toBe(2);
    expect(guard.markExited(1002, 0)).toBe(true);
    expect(guard.activeChildCount()).toBe(1);
});

test("3. vtSnapshot: headless VT100/UTF-8 CJK, alt-screen ?1049h & replay round-trip", () => {
    const alloc = std.testing.allocator;
    let vt = VtScreenModel.init(alloc, 20, 4, 8)?;
    vt.feed("\x1b]0;CapHostd\x07\x1b[32mHello 世界\x1b[0m\r\nLine2\r\nLine3\r\nLine4\r\nLine5")?;
    expect(vt.windowTitle()).toEqual("CapHostd");
    expect(vt.scrollbackCount() >= 1).toBe(true);

    const plain = vt.snapshotPlainText(alloc)?;
    expect(std.mem.indexOf(u8, plain.asSlice(), "Line5") != null).toBe(true);

    // Replay snapshot round-trip into fresh VT produces identical screen
    const replay = vt.serializeReplaySnapshot(alloc, 4)?;
    let vt2 = VtScreenModel.init(alloc, 20, 4, 8)?;
    vt2.feed(replay.asSlice())?;
    expect(vt.screenEquals(vt2)).toBe(true);

    // Alternate screen (?1049h / ?1049l) preserves primary screen
    vt.feed("\x1b[?1049h\x1b[2J\x1b[HClaude TUI")?;
    expect(vt.isAltScreen()).toBe(true);
    const alt_plain = vt.snapshotPlainText(alloc)?;
    expect(std.mem.indexOf(u8, alt_plain.asSlice(), "Claude TUI") != null).toBe(true);
    vt.feed("\x1b[?1049l")?;
    expect(vt.isAltScreen()).toBe(false);
    const restored_plain = vt.snapshotPlainText(alloc)?;
    expect(std.mem.indexOf(u8, restored_plain.asSlice(), "Line5") != null).toBe(true);
});

test("4. fsWatch: zero-stat filter, ShallowGit mode, 50ms coalescer, overflow & DeliveryCanary", () => {
    const alloc = std.testing.allocator;

    const rec = FsWatchFilter.initRecursive(alloc);
    expect(rec.shouldWatchPath("src/main.cp")).toBe(true);
    expect(rec.shouldWatchPath("node_modules/pkg/index.js")).toBe(false);
    expect(rec.shouldWatchPath(".cap/test-mod/a.zig")).toBe(false);

    const sg = FsWatchFilter.initShallowGit(alloc);
    expect(sg.shouldWatchPath(".git/HEAD")).toBe(true);
    expect(sg.shouldWatchPath(".git/refs/heads/main")).toBe(true);
    expect(sg.shouldWatchPath(".git/objects/ab/cdef")).toBe(false);
    expect(sg.shouldWatchPath(".git/index.lock")).toBe(false);

    // Coalescing: Created + Modified -> Created; Created + Removed -> cancelled
    let coal = FsEventCoalescer.initWithConfig(alloc, 50, 250, 8);
    coal.pushRawEvent(FsEventKind.Created, "a.cp", 100)?;
    coal.pushRawEvent(FsEventKind.Modified, "a.cp", 110)?;
    coal.pushRawEvent(FsEventKind.Created, "tmp.cp", 115)?;
    coal.pushRawEvent(FsEventKind.Removed, "tmp.cp", 120)?;
    expect(coal.shouldFlush(140)).toBe(false);
    expect(coal.shouldFlush(180)).toBe(true);

    const batch = coal.flushBatch(alloc, 180)?;
    expect(batch.eventCount()).toBe(1);
    expect(batch.eventPathAt(0) orelse "").toEqual("a.cp");
    expect((batch.eventKindAt(0) orelse FsEventKind.Overflow) == FsEventKind.Created).toBe(true);

    const ndjson = encodeFsBatchNdjson(alloc, 1, batch)?;
    expect(std.mem.indexOf(u8, ndjson.asSlice(), "\"a.cp\"") != null).toBe(true);

    // Delivery canary: Unknown -> Healthy -> Stalled -> Healthy
    let canary = WatchDeliveryCanary.init(5000);
    canary.startProbe(1, 1000);
    canary.recordProbeDelivered(1, 1200);
    expect(canary.evaluateHealth(1200) == DeliveryHealth.Healthy).toBe(true);
    canary.startProbe(2, 2000);
    expect(canary.evaluateHealth(8000) == DeliveryHealth.Stalled).toBe(true);
    expect(canary.shouldRestartWatcher()).toBe(true);
    const hjson = encodeDeliveryHealthNdjson(alloc, 1, DeliveryHealth.Stalled, 8000)?;
    expect(std.mem.indexOf(u8, hjson.asSlice(), "\"stalled\"") != null).toBe(true);
});

test("5. vaultHandoff: multi-agent transcript scanners, VaultSessionIndex & HandoffSnapshot", () => {
    const alloc = std.testing.allocator;

    const claude_jsonl =
        "{\"type\":\"user\",\"gitBranch\":\"feat/relay\",\"message\":{\"content\":\"Fix X25519 relay splice\"}}\n" ++
        "{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"tool_use\",\"name\":\"Edit\",\"input\":{\"file_path\":\"src/relay.cp\"}}]}}\n";
    const r1 = scanClaudeTranscriptJsonl(alloc, "cc-1", "office-mac", "/repo/cp", claude_jsonl, 2000)?;
    expect(r1.turn_count >= 1).toBe(true);
    expect(std.mem.indexOf(u8, r1.title.asSlice(), "Fix X25519") != null).toBe(true);

    const agy_jsonl = "{\"role\":\"user\",\"content\":\"<USER_REQUEST>Build cap-hostd daemon</USER_REQUEST>\"}\n";
    const r2 = scanAntigravityTranscriptJsonl(alloc, "agy-1", "sydney-srv", "/repo/cp", agy_jsonl, 3000)?;
    expect(r2.turn_count >= 1).toBe(true);

    const oc_json = "{\"id\":\"oc-1\",\"directory\":\"/repo/cp\",\"title\":\"OpenCode refactor\",\"time\":{\"updated\":1500}}";
    const r3 = scanOpenCodeSessionJson(alloc, "home-pc", oc_json)?;
    expect(r3.title.asSlice()).toEqual("OpenCode refactor");

    let idx = VaultSessionIndex.init(alloc);
    idx.upsert(move r1)?;
    idx.upsert(move r2)?;
    idx.upsert(move r3)?;
    expect(idx.count()).toBe(3);

    const page = idx.queryPage(alloc, "/repo/cp", "", 0, 2)?;
    expect(std.mem.indexOf(u8, page.asSlice(), "\"total\":3") != null).toBe(true);
    expect(std.mem.indexOf(u8, page.asSlice(), "\"has_more\":true") != null).toBe(true);

    // Cross-agent handoff snapshot: Antigravity -> CapCode
    let snap = SessionHandoffSnapshot.init(
        alloc,
        VaultAgentKind.Antigravity,
        VaultAgentKind.CapCode,
        "agy-1",
        "sydney-srv",
        "/repo/cp",
        "main",
        4000,
        4096,
    )?;
    snap.setGoal("Ship cap-hostd standalone binary")?;
    snap.setSummary("All 5 P0/P1 Orca assets passed 0-leak Strict-RAII checks.")?;
    snap.addModifiedFile("packages/@cap/machine-link/src/vtSnapshot.cp")?;
    snap.addDecision("Use 4MiB causal barrier for live daemon handover")?;
    snap.addPendingStep("Wire cap-hostd CLI & outbound WSS client")?;

    const md = snap.renderHandoffPrompt(alloc)?;
    expect(std.mem.indexOf(u8, md.asSlice(), "Ship cap-hostd standalone binary") != null).toBe(true);
    expect(std.mem.indexOf(u8, md.asSlice(), "vtSnapshot.cp") != null).toBe(true);

    const js = snap.serializeSnapshotJson(alloc)?;
    expect(std.mem.indexOf(u8, js.asSlice(), "\"antigravity\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, js.asSlice(), "\"capcode\"") != null).toBe(true);
});
