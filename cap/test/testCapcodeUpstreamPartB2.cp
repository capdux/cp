// Origin: /data/dev/capcode/test/{testOcCoreVcs,testOcCoreMachineLink,testStage4CapPageTools}.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// Comprehensive Strict-RAII 0-leak test suite for Part B2:
//   1. @cap/vcs-snapshot    (VcsWorktreeManager, GitIgnoreMatcher, diff/patch, FileStatusTracker, WorkspaceSnapshotEngine)
//   2. @cap/machine-link    (MachineLinkManager, MachineFileTicketService, BrowserTunnelRouter, SSRF guard)
//   3. @cap/cappage-builder (CapPageWorkspace, scaffoldCard/Page, checkCapPageArtifact, composeApp, buildPreviewBundle, publishPwa)

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { OwnedBytes, ManagedStringMap } from "cap:col";
import {
    VcsCoreError,
    WorktreeKind,
    WorktreeStrategyKind,
    FileChangeStatus,
    VcsWorktreeManager,
    GitIgnoreMatcher,
    FileStatusTracker,
    WorkspaceSnapshotEngine,
    SNAPSHOT_DEFAULT_RETENTION_MS,
    SNAPSHOT_DEFAULT_GRACE_MS,
    isSafeRunId,
    canonicalizePath,
    countPatchLines,
    generateUnifiedDiff,
    generateGitDiff,
    extractFileFromPatchChunk,
    splitGitPatch,
    extractSnapshotPayload,
} from "../../packages/@cap/vcs-snapshot/src/index.cp";
import {
    MachineLinkError,
    MachineTransport,
    MachinePairingState,
    FileTicketScope,
    MachineLinkManager,
    MachineFileTicketService,
    BrowserTunnelRouter,
    isValidMachineName,
    hasPathTraversal,
    isPathWithinRoot,
    parseMachinePath,
    relayPolicyForTransport,
    isLoopbackHost,
} from "../../packages/@cap/machine-link/src/index.cp";
import {
    CapPageError,
    ArtifactKind,
    CardLevel,
    CardSpec,
    PageSpec,
    AppComposeSpec,
    CapPageWorkspace,
    isValidArtifactId,
    isSafeRelativePath,
    scaffoldCard,
    scaffoldPage,
    checkCapPageArtifact,
    checkCapPageSource,
    composeApp,
    buildPreviewBundle,
    publishPwa,
} from "../../packages/@cap/cappage-builder/src/index.cp";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn freeFileMap(map: *ManagedStringMap<OwnedBytes>) {
    const slots = map.slotCount();
    let s: usize = 0;
    while (s < slots) : (s += 1) {
        if (map.isOccupied(s)) {
            map.valuePtrAt(s).deinit();
        }
    }
    map.deinit();
}

fn putFile(alloc: std.mem.Allocator, map: *ManagedStringMap<OwnedBytes>, path: []const u8, body: []const u8) {
    let owned = OwnedBytes.fromSlice(alloc, body) catch unreachable;
    if (prev := map.getPtr(path)) {
        prev.deinit();
    }
    map.put(path, move owned) catch unreachable;
}

// ============================================================================
// Part 1: @cap/vcs-snapshot
// ============================================================================

test("1. vcs-snapshot: path canonicalization, branch & worktree strategy lifecycle", () => {
    const alloc = std.testing.allocator;

    let p1 = canonicalizePath(alloc, "/data/dev//capdux/./") catch unreachable;
    defer p1.deinit();
    expect_eq(p1.asSlice(), "/data/dev/capdux");

    const bad_res = canonicalizePath(alloc, "/data/dev/../etc/passwd") catch null;
    expect_eq(bad_res == null, true);

    let mgr = VcsWorktreeManager.init(alloc, "/repo/app/", "main", 1000) catch unreachable;
    defer mgr.deinit();

    expect_eq(mgr.repoRoot(), "/repo/app");
    expect_eq(mgr.currentBranch(), "main");
    expect_eq(mgr.branchCount(), 1);
    expect_eq(mgr.worktreeCount(), 1);

    mgr.registerStrategy("copy", WorktreeStrategyKind.Copy) catch unreachable;
    expect_eq(mgr.selectedStrategy() == WorktreeStrategyKind.Copy, true);
    mgr.selectStrategy("git") catch unreachable;
    expect_eq(mgr.selectedStrategy() == WorktreeStrategyKind.Git, true);
    mgr.configureWorktreeDir("/tmp/capdux-wt/") catch unreachable;
    expect_eq(mgr.worktreeBaseDir(), "/tmp/capdux-wt");

    * = mgr.createBranch("feat/snapshot", 0xABCD, "origin/feat/snapshot", 1010) catch unreachable;
    expect_eq(mgr.branchCount(), 2);
    mgr.switchBranch("feat/snapshot") catch unreachable;
    expect_eq(mgr.currentBranch(), "feat/snapshot");
    mgr.setBranchHead("feat/snapshot", 0xDEAD_BEEF) catch unreachable;
    const b_info = mgr.getBranch("feat/snapshot").?;
    expect_eq(b_info.head_hash, 0xDEAD_BEEF);
    expect_eq(b_info.is_current, true);

    const wt = mgr.createWorktree("/tmp/capdux-wt/wt1/", "fix/diff", 1020) catch unreachable;
    expect_eq(wt.directorySlice(), "/tmp/capdux-wt/wt1");
    expect_eq(wt.branchSlice(), "fix/diff");
    expect_eq(mgr.worktreeCount(), 2);

    let protected_branch = false;
    mgr.deleteBranch("fix/diff") catch |e| {
        protected_branch = (e == VcsCoreError.BranchProtected);
    };
    expect_eq(protected_branch, true);

    mgr.markWorktreeDirty("/tmp/capdux-wt/wt1", true) catch unreachable;
    let dirty_blocked = false;
    mgr.removeWorktree("/tmp/capdux-wt/wt1", false) catch |e| {
        dirty_blocked = (e == VcsCoreError.WorktreeDirtyOrLocked);
    };
    expect_eq(dirty_blocked, true);

    mgr.removeWorktree("/tmp/capdux-wt/wt1", true) catch unreachable;
    expect_eq(mgr.worktreeCount(), 1);
    mgr.deleteBranch("fix/diff") catch unreachable;
    expect_eq(mgr.branchCount(), 2);

    let listed = mgr.listWorktrees(alloc) catch unreachable;
    defer listed.deinit();
    expect_eq(listed.length(), 1);
    expect_eq(listed.asSlice()[0].kind == WorktreeKind.Root, true);
});

test("2. vcs-snapshot: gitignore matcher, unified diff, patch split & status tracker", () => {
    const alloc = std.testing.allocator;

    let matcher = GitIgnoreMatcher.init(alloc);
    defer matcher.deinit();
    matcher.addDefaultVcsIgnores() catch unreachable;
    matcher.loadRules(
        "# Ignore logs except important.log\n" ++
        "*.log\n" ++
        "!important.log\n" ++
        "/build/\n" ++
        "src/**/*.gen.cp\n" ++
        "temp_?.txt\n",
    ) catch unreachable;

    expect_eq(matcher.isIgnored(".git/config", false), true);
    expect_eq(matcher.isIgnored("debug.log", false), true);
    expect_eq(matcher.isIgnored("important.log", false), false);
    expect_eq(matcher.isIgnored("build/out.bin", false), true);
    expect_eq(matcher.isIgnored("packages/build/out.bin", false), false);
    expect_eq(matcher.isIgnored("src/a/b/schema.gen.cp", false), true);
    expect_eq(matcher.isIgnored("temp_1.txt", false), true);
    expect_eq(matcher.isIgnored("temp_12.txt", false), false);

    // Unified diff + multi-file git patch split
    let d1 = generateGitDiff(alloc, "src/a.cp", "line1\nline2\n", "line1\nline2_mod\nline3\n", 1) catch unreachable;
    defer d1.deinit();
    const c1 = countPatchLines(d1.asSlice());
    expect_eq(c1.additions, 2);
    expect_eq(c1.deletions, 1);
    expect_eq(extractFileFromPatchChunk(d1.asSlice()) orelse "", "src/a.cp");

    let d2 = generateGitDiff(alloc, "src/b.cp", "old\n", "new\n", 1) catch unreachable;
    defer d2.deinit();

    let combined = OwnedBytes.init(alloc);
    defer combined.deinit();
    combined.appendSlice(d1.asSlice()) catch unreachable;
    combined.appendSlice(d2.asSlice()) catch unreachable;

    let chunks = splitGitPatch(alloc, combined.asSlice(), false) catch unreachable;
    defer {
        let i: usize = 0;
        while (i < chunks.length()) : (i += 1) {
            if (item := chunks.atMut(i)) item.deinit();
        }
        chunks.deinit();
    }
    expect_eq(chunks.length(), 2);

    let trunc_chunks = splitGitPatch(alloc, combined.asSlice(), true) catch unreachable;
    defer {
        let i: usize = 0;
        while (i < trunc_chunks.length()) : (i += 1) {
            if (item := trunc_chunks.atMut(i)) item.deinit();
        }
        trunc_chunks.deinit();
    }
    expect_eq(trunc_chunks.length(), 1);

    // FileStatusTracker
    let tracker = FileStatusTracker.init(alloc);
    defer tracker.deinit();
    tracker.setBaselineFile("src/main.cp", "a\nb\n") catch unreachable;
    tracker.setBaselineFile("src/old.cp", "obsolete\n") catch unreachable;
    tracker.resetWorkingToBaseline() catch unreachable;
    tracker.setWorkingFile("src/main.cp", "a\nb_v2\n") catch unreachable;
    * = tracker.removeWorkingFile("src/old.cp");
    tracker.setWorkingFile("src/new.cp", "hello\n") catch unreachable;
    tracker.setWorkingFile("debug.log", "ignored\n") catch unreachable;

    expect_eq(tracker.statusOf("src/main.cp") == FileChangeStatus.Modified, true);
    expect_eq(tracker.statusOf("src/old.cp") == FileChangeStatus.Deleted, true);
    expect_eq(tracker.statusOf("src/new.cp") == FileChangeStatus.Added, true);

    const sum = tracker.summaryCounts(*matcher) catch unreachable;
    expect_eq(sum.added, 1);
    expect_eq(sum.modified, 1);
    expect_eq(sum.deleted, 1);
});

test("3. vcs-snapshot: Zstd WorkspaceSnapshotEngine create, restore rollback, diff & sweep", () => {
    const alloc = std.testing.allocator;

    expect_eq(isSafeRunId("run-001"), true);
    expect_eq(isSafeRunId("../escape"), false);
    expect_eq(isSafeRunId("a/b"), false);

    let engine = WorkspaceSnapshotEngine.init(alloc);
    defer engine.deinit();

    let files = ManagedStringMap<OwnedBytes>.init(alloc);
    defer freeFileMap(*files);

    putFile(alloc, *files, "src/app.cp", "pub fn version(): u32 { return 1; }\n");
    putFile(alloc, *files, "README.md", "# Capdux Workspace v1\n");

    const t0: i64 = 10_000_000;
    const h1 = engine.createSnapshot("run-1", "sess-1", "fp-v1", "{\"step\":1}", true, *files, t0) catch unreachable;
    expect_eq(h1.file_count, 2);
    expect_eq(h1.compressed_bytes > 0, true);
    expect_eq(engine.snapshotCount(), 1);

    // Mutate workspace and take second snapshot
    putFile(alloc, *files, "src/app.cp", "pub fn version(): u32 { return 2; }\npub fn ok(): bool { return true; }\n");
    putFile(alloc, *files, "src/extra.cp", "pub const X: i32 = 42;\n");
    const h2 = engine.createSnapshot("run-2", "sess-1", "fp-v2", "{\"step\":2}", false, *files, t0 + 5_000) catch unreachable;
    expect_eq(h2.file_count, 3);

    // Diff run-1 -> run-2
    let diff = engine.diffSnapshots(alloc, "run-1", "run-2", 1) catch unreachable;
    defer diff.deinit();
    expect_eq(diff.added, 1);
    expect_eq(diff.modified, 1);
    expect_eq(diff.deleted, 0);
    expect_eq(containsSubstr(diff.patchSlice(), "src/extra.cp"), true);

    // Point-in-time rollback to run-1
    let restored = ManagedStringMap<OwnedBytes>.init(alloc);
    defer freeFileMap(*restored);
    const rr = engine.restoreSnapshot("run-1", *restored) catch unreachable;
    expect_eq(rr.file_count, 2);
    expect_eq(restored.getPtr("src/app.cp").?.asSlice(), "pub fn version(): u32 { return 1; }\n");
    expect_eq(restored.contains("src/extra.cp"), false);

    // Sweep: keep run-2, expire unreferenced run-1 past grace window
    const keep_ids: [1][]const u8 = ["run-2"];
    const sw = engine.sweep(keep_ids[0..], t0 + SNAPSHOT_DEFAULT_GRACE_MS + 100, SNAPSHOT_DEFAULT_RETENTION_MS, SNAPSHOT_DEFAULT_GRACE_MS) catch unreachable;
    expect_eq(sw.swept_count, 1);
    expect_eq(sw.kept_count, 1);
    expect_eq(engine.hasSnapshot("run-1"), false);
    expect_eq(engine.hasSnapshot("run-2"), true);

    // Corrupt wire frame rejected
    let corrupt_err = false;
    * = extractSnapshotPayload("BAD_MAGIC") catch |e| {
        corrupt_err = (e == VcsCoreError.CorruptSnapshot);
    };
    expect_eq(corrupt_err, true);
});

// ============================================================================
// Part 2: @cap/machine-link
// ============================================================================

test("4. machine-link: name validation, path containment, pairing handshake, heartbeat & mounts", () => {
    const alloc = std.testing.allocator;

    expect_eq(isValidMachineName("dux-node-1"), true);
    expect_eq(isValidMachineName("local"), false);
    expect_eq(isValidMachineName("Bad-Upper"), false);
    expect_eq(hasPathTraversal("/workspace/src/main.cp"), false);
    expect_eq(hasPathTraversal("/workspace/../etc/passwd"), true);
    expect_eq(hasPathTraversal("/workspace/%2e%2e/secret"), true);
    expect_eq(isPathWithinRoot("/workspace/app/index.cp", "/workspace/app"), true);
    expect_eq(isPathWithinRoot("/workspace/app2/index.cp", "/workspace/app"), false);

    const parsed = parseMachinePath("build-01:/workspace/app/index.cp") catch unreachable;
    expect_eq(parsed.machineSlice(), "build-01");
    expect_eq(parsed.pathSlice(), "/workspace/app/index.cp");

    expect_eq(relayPolicyForTransport(MachineTransport.Direct).chunk_bytes, 4 * 1024 * 1024);
    expect_eq(relayPolicyForTransport(MachineTransport.Relay).relayed, true);
    expect_eq(relayPolicyForTransport(MachineTransport.Dux).max_bulk_permits, 2);
    expect_eq(MachineTransport.Dux.asString(), "dux");

    let mgr = MachineLinkManager.init(alloc, "super-secret-dux-key") catch unreachable;
    defer mgr.deinit();

    mgr.registerMachine("gpu-node-1", "wss://gpu1.internal:8443", MachineTransport.Direct, 1000) catch unreachable;
    mgr.registerMachine("dux-edge-1", "https://edge.capdux.app", MachineTransport.Dux, 1000) catch unreachable;
    expect_eq(mgr.machineCount(), 2);

    const ch = mgr.beginPairing("gpu-node-1", 2000, 30_000, false) catch unreachable;
    let wrong_tok = false;
    mgr.completePairing("gpu-node-1", "0000000000000000000000000000000000000000000000000000000000000000", "pk_gpu1", 2500) catch |e| {
        wrong_tok = (e == MachineLinkError.InvalidToken);
    };
    expect_eq(wrong_tok, true);

    mgr.completePairing("gpu-node-1", ch.tokenSlice(), "pk_gpu1", 2500) catch unreachable;
    mgr.recordHeartbeat("gpu-node-1", 10_000) catch unreachable;
    expect_eq(mgr.onlineMachineCount(), 1);

    // Mount RO + RW workspaces
    mgr.mountWorkspace("mnt_ro", "gpu-node-1", "/Users/alice/repo", true, 10_500) catch unreachable;
    mgr.mountWorkspace("mnt_rw", "gpu-node-1", "/Users/alice/scratch", false, 10_500) catch unreachable;
    mgr.authorizeMountPath("mnt_ro", "/Users/alice/repo/src/main.cp", false) catch unreachable;
    mgr.authorizeMountPath("mnt_rw", "/Users/alice/scratch/out.txt", true) catch unreachable;

    let ro_blocked = false;
    mgr.authorizeMountPath("mnt_ro", "/Users/alice/repo/src/main.cp", true) catch |e| {
        ro_blocked = (e == MachineLinkError.ReadOnlyMount);
    };
    expect_eq(ro_blocked, true);

    let escape_blocked = false;
    mgr.authorizeMountPath("mnt_ro", "/Users/alice/repo2/secret.txt", false) catch |e| {
        escape_blocked = (e == MachineLinkError.PathTraversal);
    };
    expect_eq(escape_blocked, true);

    // Stale heartbeat sweep transitions machine offline
    expect_eq(mgr.sweepStaleMachines(80_000, 60_000), 1);
    expect_eq(mgr.onlineMachineCount(), 0);
    expect_eq((mgr.getMachine("gpu-node-1") orelse unreachable).state == MachinePairingState.Offline, true);

    // Cascade unmount on machine removal
    expect_eq(mgr.removeMachine("gpu-node-1"), true);
    expect_eq(mgr.mountCount(), 0);
});

test("5. machine-link: HMAC-SHA256 one-time file tickets & SSRF-guarded BrowserTunnelRouter", () => {
    const alloc = std.testing.allocator;

    let svc = MachineFileTicketService.init(alloc, "ticket-secret-v1", 60_000) catch unreachable;
    defer svc.deinit();

    let t1 = svc.issueTicket("dux-node-1", "/workspace/report.md", FileTicketScope.Read, 10_000, 5_000) catch unreachable;
    defer t1.deinit();
    expect_eq(containsSubstr(t1.urlSlice(), "/api/experimental/machine/file/read?path=dux-node-1:/workspace/report.md"), true);

    // Scope mismatch fails without consuming
    let scope_err = false;
    * = svc.verifyTicket(t1.ticketSlice(), "dux-node-1", "/workspace/report.md", FileTicketScope.List, 11_000) catch |e| {
        scope_err = (e == MachineLinkError.TicketScopeMismatch);
    };
    expect_eq(scope_err, true);

    // Valid one-time verification succeeds; replay is blocked
    const v1 = svc.verifyMachinePathTicket(t1.ticketSlice(), "dux-node-1:/workspace/report.md", FileTicketScope.Read, 11_000) catch unreachable;
    expect_eq(v1.scope == FileTicketScope.Read, true);
    expect_eq(svc.consumedCount(), 1);

    let replay_err = false;
    * = svc.verifyTicket(t1.ticketSlice(), "dux-node-1", "/workspace/report.md", FileTicketScope.Read, 11_001) catch |e| {
        replay_err = (e == MachineLinkError.ReplayDetected);
    };
    expect_eq(replay_err, true);

    // Prune expired consumed nonces + key rotation invalidates old tickets
    expect_eq(svc.pruneExpiredConsumed(20_000), 1);
    expect_eq(svc.consumedCount(), 0);

    let t2 = svc.issueTicket("dux-node-1", "/workspace/dir", FileTicketScope.List, 20_000, 10_000) catch unreachable;
    defer t2.deinit();
    svc.rotateSecret("ticket-secret-v2") catch unreachable;
    let rotated_invalid = false;
    * = svc.verifyTicket(t2.ticketSlice(), "dux-node-1", "/workspace/dir", FileTicketScope.List, 21_000) catch |e| {
        rotated_invalid = (e == MachineLinkError.TicketInvalid);
    };
    expect_eq(rotated_invalid, true);

    // SSRF guard: loopback accepted, metadata/RFC1918/octal/userinfo rejected
    expect_eq(isLoopbackHost("localhost"), true);
    expect_eq(isLoopbackHost("127.0.0.1"), true);
    expect_eq(isLoopbackHost("[::1]"), true);
    expect_eq(isLoopbackHost("169.254.169.254"), false);
    expect_eq(isLoopbackHost("10.0.0.1"), false);
    expect_eq(isLoopbackHost("0.0.0.0"), false);
    expect_eq(isLoopbackHost("0177.0.0.1"), false);
    expect_eq(isLoopbackHost("127.0.0.1@evil.com"), false);

    let router = BrowserTunnelRouter.init(alloc, 4);
    defer router.deinit();

    let ssrf_err = false;
    router.openTunnel("bad", "dux-node-1", "169.254.169.254", 80, 1000) catch |e| {
        ssrf_err = (e == MachineLinkError.SsrfBlocked);
    };
    expect_eq(ssrf_err, true);

    router.openTunnel("tun-1", "dux-node-1", "127.0.0.1", 5173, 1000) catch unreachable;
    router.addAllowedPath("tun-1", "/preview") catch unreachable;
    const port = router.routeRequest("tun-1", "/preview/index.html?rev=1", 2000) catch unreachable;
    expect_eq(port, 5173);

    let denied_path = false;
    * = router.routeRequest("tun-1", "/admin/secret", 2100) catch |e| {
        denied_path = (e == MachineLinkError.PathNotAllowed);
    };
    expect_eq(denied_path, true);

    expect_eq(router.sweepIdleTunnels(50_000, 10_000), 1);
    expect_eq(router.tunnelCount(), 0);
});

// ============================================================================
// Part 3: @cap/cappage-builder
// ============================================================================

test("6. cappage-builder: scaffold Card (L1/L2) & Page, contract audit & sandbox rejections", () => {
    const alloc = std.testing.allocator;

    expect_eq(isValidArtifactId("weather-card"), true);
    expect_eq(isValidArtifactId("Bad_Card"), false);
    expect_eq(isValidArtifactId("ab"), false);
    expect_eq(isSafeRelativePath("cards/weather-card/index.js"), true);
    expect_eq(isSafeRelativePath("../escape.js"), false);
    expect_eq(isSafeRelativePath("/abs/path.js"), false);

    let ws = CapPageWorkspace.init(alloc);
    defer ws.deinit();

    const t0: i64 = 1_766_660_000_000;

    let c_path = scaffoldCard(alloc, *ws, "tenant-a", CardSpec {
        id: "weather-card",
        title: "Weather Card",
        level: CardLevel.L2Code,
        expandable: true,
    }, t0) catch unreachable;
    defer c_path.deinit();
    expect_eq(c_path.asSlice(), "cards/weather-card/index.js");

    let j_path = scaffoldCard(alloc, *ws, "tenant-a", CardSpec {
        id: "approval-card",
        title: "Leave Approval",
        level: CardLevel.L1Json,
    }, t0 + 1) catch unreachable;
    defer j_path.deinit();
    expect_eq(j_path.asSlice(), "cards/approval-card/card.json");

    let p_path = scaffoldPage(alloc, *ws, "tenant-a", PageSpec {
        id: "dashboard-page",
        title: "Main Dashboard",
        route: "/dashboard",
        embedded_card_id: "weather-card",
    }, t0 + 2) catch unreachable;
    defer p_path.deinit();
    expect_eq(p_path.asSlice(), "pages/dashboard-page/index.js");

    // Tenant isolation check
    expect_eq(ws.tenantFileCount("tenant-a"), 5);
    expect_eq(ws.tenantFileCount("tenant-b"), 0);

    // Contract audits pass for all scaffolded artifacts
    let ck1 = checkCapPageArtifact(alloc, *ws, "tenant-a", ArtifactKind.Card, "weather-card");
    defer ck1.deinit();
    expect_eq(ck1.passed, true);
    expect_eq(ck1.error_count, 0);

    let ck2 = checkCapPageArtifact(alloc, *ws, "tenant-a", ArtifactKind.Card, "approval-card");
    defer ck2.deinit();
    expect_eq(ck2.passed, true);

    let ck3 = checkCapPageArtifact(alloc, *ws, "tenant-a", ArtifactKind.Page, "dashboard-page");
    defer ck3.deinit();
    expect_eq(ck3.passed, true);

    // Unsafe card with forbidden globals & unscoped CSS must be rejected
    ws.seedFile(
        "tenant-a",
        "cards/bad-card/index.js",
        "export default function() { const c = document.cookie; localStorage.setItem('x', window.name); eval('1'); }\n",
        t0 + 3,
    ) catch unreachable;
    ws.seedFile("tenant-a", "cards/bad-card/style.css", "body { color: red; }\n", t0 + 3) catch unreachable;

    let bad_rep = checkCapPageArtifact(alloc, *ws, "tenant-a", ArtifactKind.Card, "bad-card");
    defer bad_rep.deinit();
    expect_eq(bad_rep.passed, false);
    expect_eq(bad_rep.error_count >= 5, true);
    expect_eq(containsSubstr(bad_rep.summarySlice(), "defineCard"), true);
    expect_eq(containsSubstr(bad_rep.summarySlice(), "document.cookie"), true);
    expect_eq(containsSubstr(bad_rep.summarySlice(), "CSS isolation"), true);

    // Direct source audit helper
    let src_rep = checkCapPageSource(alloc, ArtifactKind.Page, "home-page", "export default definePage({});", null, false);
    defer src_rep.deinit();
    expect_eq(src_rep.passed, true);
    expect_eq(src_rep.warning_count, 1);
});

test("7. cappage-builder: composeApp, buildPreviewBundle & publishPwa (<user>.capdux.app)", () => {
    const alloc = std.testing.allocator;

    let ws = CapPageWorkspace.init(alloc);
    defer ws.deinit();

    const t0: i64 = 1_766_660_200_000;
    const pages: [1][]const u8 = ["dashboard-page"];
    const cards: [2][]const u8 = ["weather-card", "approval-card"];

    const app_spec = AppComposeSpec {
        app_id: "daily-hub",
        app_name: "Daily Hub",
        theme_color: "#0ea5e9",
        page_ids: pages[0..],
        card_ids: cards[0..],
    };

    let app_manifest = composeApp(alloc, *ws, "tenant-a", app_spec, t0) catch unreachable;
    defer app_manifest.deinit();
    expect_eq(containsSubstr(app_manifest.asSlice(), "\"zero_vdom\": true"), true);
    expect_eq(containsSubstr(app_manifest.asSlice(), "\"weather-card\""), true);
    expect_eq(ws.hasFile("tenant-a", "src/app.js"), true);

    const mods: [2][]const u8 = ["cards/weather-card/index.js", "cards/weather-card/style.css"];
    let preview = buildPreviewBundle(alloc, "sess_42", 7, mods[0..]) catch unreachable;
    defer preview.deinit();
    expect_eq(containsSubstr(preview.asSlice(), "\"preview_rev\":7"), true);
    expect_eq(containsSubstr(preview.asSlice(), "/v1/sessions/sess_42/preview/cards/weather-card/index.js?rev=7"), true);

    let pub_res = publishPwa(alloc, *ws, "tenant-a", "alice", app_spec, t0 + 10) catch unreachable;
    defer pub_res.deinit();
    expect_eq(pub_res.files_emitted, 4);
    expect_eq(pub_res.appUrlSlice(), "https://alice.capdux.app/daily-hub");
    expect_eq(pub_res.storePackageSlice(), "@alice/daily-hub");
    expect_eq(containsSubstr(pub_res.manifestJsonSlice(), "\"display\": \"standalone\""), true);

    const sw_src = ws.readFile("tenant-a", "public/sw.js") orelse "";
    expect_eq(containsSubstr(sw_src, "cappage-daily-hub-v1"), true);

    const html_src = ws.readFile("tenant-a", "public/index.html") orelse "";
    expect_eq(containsSubstr(html_src, "Daily Hub"), true);

    const store_src = ws.readFile("tenant-a", "capdux-store.json") orelse "";
    expect_eq(containsSubstr(store_src, "https://capdux.org"), true);

    let listed = ws.listTenantFiles(alloc, "tenant-a") catch unreachable;
    defer {
        let i: usize = 0;
        while (i < listed.length()) : (i += 1) {
            if (item := listed.atMut(i)) item.deinit();
        }
        listed.deinit();
    }
    expect_eq(listed.length(), 6);

    let bad_path = false;
    ws.seedFile("tenant-a", "../outside.txt", "nope", t0) catch |e| {
        bad_path = (e == CapPageError.UnsafePath);
    };
    expect_eq(bad_path, true);
});
