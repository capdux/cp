// Comprehensive zero-leak regression suite for Orca Tier 1 (#1-#4) + Tier 2 (#5-#6) assets:
// 1. @cap/vcs-snapshot/cowClone.cp (FICLONE reflink + fallback copy + tree filter)
// 2. @cap/host-io/shellEnvDoctor.cp (env -0 parser, headless PATH aug, EnvironmentDoctor)
// 3. @cap/host-io/fileLock.cp (POSIX flock Shared/Exclusive/WouldBlock/Timeout + atomicWriteUnderLock)
// 4. @cap/machine-link/portDiscovery.cp (/proc/net/tcp{,6} parser + PortDiscoveryTracker)
// 5. @agent/acp/diffReview.cp (unified diff hunk excerpt + DiffAnnotationSet feedback prompt)
// 6. @agent/browser/elementGrab.cp (Design Mode GrabbedElementSpec + selector + HTML redaction)
// 7. @cap/machine-link/hangWatchdog.cp (zero-false-kill HangWatchdog + HITL/long-tool/OS-resume)
// 8. @cap/machine-link/sshDeploy.cp (zero-touch SSH deploy/SHA-256/swap/rollback + injection guard)

const std = @import("std");
import { test, expect, expectError } from "cap:test";
import {
    CowCloneStrategy,
    CowCloneStats,
    CowCloneFilter,
    cowCloneFile,
    formatCowCloneStatsJson,
} from "../../packages/@cap/vcs-snapshot/src/index.cp";
import {
    isSensitiveEnvKey,
    parseNullDelimitedEnv,
    buildAugmentedHeadlessPath,
    resolveExecutableInPath,
    runHostdEnvironmentDoctor,
    FileLockError,
    LockMode,
    AdvisoryFileLock,
    atomicWriteUnderLock,
    readFileUnderSharedLock,
} from "../../packages/@cap/host-io/src/index.cp";
import {
    parseProcNetTcpListening,
    parseProcNetTcp6Listening,
    PortDiscoveryTracker,
    PortDiffKind,
    HangSeverity,
    HangWatchConfig,
    HangWatchdog,
    deinitHangAlerts,
    SshDeployError,
    RemoteTargetArch,
    SshHostTarget,
    DeployReleaseSpec,
    parseRemoteArchFromUname,
    isUpgradeNeeded,
    buildDeployPlan,
} from "../../packages/@cap/machine-link/src/index.cp";
import {
    DiffSide,
    AnnotationSeverity,
    extractDiffHunkExcerpt,
    DiffAnnotationSet,
} from "../../packages/@agent/acp/src/index.cp";
import {
    ElementBoxRect,
    GrabbedElementSpec,
    buildMinimalSelector,
    sanitizeGrabbedHtml,
    formatElementGrabPrompt,
    serializeElementGrabJson,
} from "../../packages/@agent/browser/src/index.cp";

test("1. cowClone: FICLONE reflink/copy file clone, filter & JSON stats", () => {
    const alloc = std.testing.allocator;
    const filter = CowCloneFilter.init(alloc);
    expect(filter.shouldExclude(".git/HEAD")).toBe(true);
    expect(filter.shouldExclude("src/main.cp")).toBe(false);

    atomicWriteUnderLock(alloc, "/tmp/cp_tier1_cow_src.txt", "Hello CoW Reflink World!", 0o644, 500)?;
    let stats = CowCloneStats{};
    * = cowCloneFile("/tmp/cp_tier1_cow_src.txt", "/tmp/cp_tier1_cow_dst.txt", CowCloneStrategy.ReflinkWithFallback, *stats)?;
    expect(stats.files_reflinked + stats.files_copied).toBe(1);
    expect(stats.bytes_cloned).toBe(24);
    const cloned = readFileUnderSharedLock(alloc, "/tmp/cp_tier1_cow_dst.txt", 1024, 500)?;
    expect(cloned.asSlice()).toEqual("Hello CoW Reflink World!");
    const js = formatCowCloneStatsJson(alloc, stats)?;
    expect(std.mem.indexOf(u8, js.asSlice(), "\"bytes_cloned\":24") != null).toBe(true);

    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, "/tmp/cp_tier1_cow_src.txt", 0);
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, "/tmp/cp_tier1_cow_src.txt.lock", 0);
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, "/tmp/cp_tier1_cow_dst.txt", 0);
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, "/tmp/cp_tier1_cow_dst.txt.lock", 0);
});

test("2. shellEnvDoctor & fileLock: env -0, PATH aug, doctor report & flock concurrency", () => {
    const alloc = std.testing.allocator;

    const env_map = parseNullDelimitedEnv(alloc, "HOME=/root\x00API_KEY=secret123\x00PATH=/usr/bin\x00")?;
    expect(env_map.get("HOME") orelse "").toEqual("/root");
    expect(isSensitiveEnvKey("API_KEY")).toBe(true);
    expect(isSensitiveEnvKey("HOME")).toBe(false);

    const aug = buildAugmentedHeadlessPath(alloc, "/usr/bin:/usr/bin:.", "/root")?;
    expect(std.mem.indexOf(u8, aug.asSlice(), "/root/.cap/bin") != null).toBe(true);
    const sh_bin = resolveExecutableInPath(alloc, "sh", aug.asSlice());
    expect(sh_bin != null).toBe(true);
    if (s := sh_bin) {
        let owned_s = s;
        owned_s.deinit();
    }

    const report = runHostdEnvironmentDoctor(alloc, "http://127.0.0.1:9830", "/root", aug.asSlice())?;
    const rjson = report.formatJson(alloc)?;
    expect(std.mem.indexOf(u8, rjson.asSlice(), "\"checks\"") != null).toBe(true);

    // POSIX flock exclusive/shared contention & timeout
    let ex1 = AdvisoryFileLock.tryAcquire(alloc, "/tmp/cp_tier1_flock.lock", LockMode.Exclusive)?;
    expectError(AdvisoryFileLock.tryAcquire(alloc, "/tmp/cp_tier1_flock.lock", LockMode.Exclusive), FileLockError.WouldBlock);
    expectError(AdvisoryFileLock.acquireWithTimeoutMs(alloc, "/tmp/cp_tier1_flock.lock", LockMode.Exclusive, 20, 5), FileLockError.Timeout);
    ex1.unlock();

    let sh1 = AdvisoryFileLock.tryAcquire(alloc, "/tmp/cp_tier1_flock.lock", LockMode.Shared)?;
    let sh2 = AdvisoryFileLock.tryAcquire(alloc, "/tmp/cp_tier1_flock.lock", LockMode.Shared)?;
    expectError(AdvisoryFileLock.tryAcquire(alloc, "/tmp/cp_tier1_flock.lock", LockMode.Exclusive), FileLockError.WouldBlock);
    sh1.unlock();
    sh2.unlock();
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, "/tmp/cp_tier1_flock.lock", 0);
});

test("3. portDiscovery: /proc/net/tcp{,6} listening parser & preview URL diff tracker", () => {
    const alloc = std.testing.allocator;
    const tcp4 =
        "  sl  local_address rem_address   st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode\n" ++
        "   0: 0100007F:0BB8 00000000:0000 0A 00000000:00000000 00:00000000 00000000  1000        0 12345\n" ++
        "   1: 00000000:0016 00000000:0000 0A 00000000:00000000 00:00000000 00000000     0        0 22222\n" ++
        "   2: 0100007F:1435 00000000:0000 01 00000000:00000000 00:00000000 00000000  1000        0 33333\n";
    const tcp6 =
        "  sl  local_address                         remote_address                        st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode\n" ++
        "   0: 00000000000000000000000001000000:1F90 00000000000000000000000000000000:0000 0A 00000000:00000000 00:00000000 00000000  1000        0 44444\n";

    let v4 = parseProcNetTcpListening(alloc, tcp4)?;
    defer v4.deinit();
    expect(v4.length()).toBe(2); // 3000 + 22 (5173 is state 01, skipped)

    let v6 = parseProcNetTcp6Listening(alloc, tcp6)?;
    defer v6.deinit();
    expect(v6.length()).toBe(1); // 8080

    let tracker = PortDiscoveryTracker.init(alloc)?;
    let d1 = tracker.updateSnapshot(alloc, v4.asSlice())?;
    defer d1.deinit();
    expect(d1.length()).toBe(1); // port 22 ignored, port 3000 opened!
    expect(d1.asSlice()[0].kind == PortDiffKind.Opened).toBe(true);
    expect(d1.asSlice()[0].port).toBe(3000);
    expect(d1.asSlice()[0].previewUrlSlice()).toEqual("http://127.0.0.1:3000");

    let d2 = tracker.updateSnapshot(alloc, v6.asSlice())?;
    defer d2.deinit();
    expect(d2.length()).toBe(2); // 3000 Closed, 8080 Opened
});

test("4. diffReview & elementGrab: line-level Diff feedback & Design Mode element capture", () => {
    const alloc = std.testing.allocator;

    const udiff =
        "--- a/src/app.cp\n" ++
        "+++ b/src/app.cp\n" ++
        "@@ -10,3 +10,4 @@\n" ++
        " const x = 1;\n" ++
        "-const y = 2;\n" ++
        "+const y = 3;\n" ++
        "+const z = 4;\n" ++
        " return x + y;\n";
    const excerpt = extractDiffHunkExcerpt(alloc, udiff, DiffSide.New, 11, 12, 1)?;
    expect(std.mem.indexOf(u8, excerpt.asSlice(), "const y = 3;") != null).toBe(true);

    let set = DiffAnnotationSet.init(alloc);
    set.addAnnotation("ann-1", "src/app.cp", DiffSide.New, 11, 12, AnnotationSeverity.MustFix, "Validate overflow", excerpt.asSlice())?;
    expect(set.unresolvedCount()).toBe(1);
    const prompt = set.buildAgentFeedbackPrompt(alloc, "/repo/cp", 4096)?;
    expect(std.mem.indexOf(u8, prompt.asSlice(), "Validate overflow") != null).toBe(true);

    // Browser Design Mode element grab
    const sel = buildMinimalSelector(alloc, "button", "submit-btn", "pay-now", "btn primary", 1)?;
    expect(sel.asSlice()).toEqual("[data-testid=\"pay-now\"]");

    const clean_html = sanitizeGrabbedHtml(alloc, "<input type=\"password\" value=\"supersecret\" data-token=\"tok123\">", 256)?;
    expect(std.mem.indexOf(u8, clean_html.asSlice(), "supersecret") == null).toBe(true);
    expect(std.mem.indexOf(u8, clean_html.asSlice(), "tok123") == null).toBe(true);

    let spec = GrabbedElementSpec.init(alloc);
    spec.setPageUrl("http://127.0.0.1:3000/checkout")?;
    spec.setTagName("button")?;
    spec.setSelector(sel.asSlice())?;
    spec.setOuterHtml(clean_html.asSlice())?;
    spec.setRect(ElementBoxRect{ x: 10.0, y: 20.0, width: 120.0, height: 40.0 });
    spec.addStyle("background-color", "rgb(0, 122, 255)")?;
    const gprompt = formatElementGrabPrompt(alloc, spec)?;
    expect(std.mem.indexOf(u8, gprompt.asSlice(), "[data-testid=\"pay-now\"]") != null).toBe(true);
    const gjson = serializeElementGrabJson(alloc, spec)?;
    expect(std.mem.indexOf(u8, gjson.asSlice(), "\"checkout\"") != null || std.mem.indexOf(u8, gjson.asSlice(), "checkout") != null).toBe(true);
});

test("5. hangWatchdog & sshDeploy: zero-false-kill watchdog & SSH injection-safe upgrade plan", () => {
    const alloc = std.testing.allocator;

    // HangWatchdog: HITL suppression, 3x long-tool grace, recovery
    let wd = HangWatchdog.init(alloc, HangWatchConfig.defaultConfig())?;
    wd.registerSession("s1", "office-mac", 0)?;
    expect(wd.evaluateSession("s1", 70_000) == HangSeverity.Slow).toBe(true);
    expect(wd.evaluateSession("s1", 200_000) == HangSeverity.SuspectedHang).toBe(true);
    expect(wd.setWaitingForApproval("s1", true, 200_000)).toBe(true);
    expect(wd.evaluateSession("s1", 900_000) == HangSeverity.WaitingForHuman).toBe(true);
    expect(wd.setWaitingForApproval("s1", false, 900_000)).toBe(true);
    expect(wd.setLongRunningTool("s1", true, 900_000)).toBe(true);
    // 100s silent during 3x long-running build (< 180s slow threshold) -> Healthy!
    expect(wd.evaluateSession("s1", 1_000_000) == HangSeverity.Healthy).toBe(true);

    let alerts = wd.evaluateAll(alloc, 2_000_000)?;
    defer deinitHangAlerts(*alerts);
    expect(alerts.length()).toBe(1);
    const ajson = HangWatchdog.serializeAlertsJson(alloc, alerts.asSlice())?;
    expect(std.mem.indexOf(u8, ajson.asSlice(), "\"s1\"") != null).toBe(true);

    // SSH Deploy: arch parse, option-injection rejection, full atomic plan
    expect((parseRemoteArchFromUname("Darwin arm64") orelse RemoteTargetArch.LinuxX86_64) == RemoteTargetArch.MacosArm64).toBe(true);
    expect(isUpgradeNeeded("0.1.0", "0.2.0")).toBe(true);
    expect(isUpgradeNeeded("0.2.0", "0.2.0")).toBe(false);

    const good_sha = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const bad_target = SshHostTarget{ user: "root", host: "-oProxyCommand=evil" };
    const spec = DeployReleaseSpec{
        version: "0.2.0",
        arch: RemoteTargetArch.LinuxX86_64,
        sha256_hex: good_sha,
        local_bin_path: "/data/dev/caphostd/bin/cap-hostd",
        relay_url: "http://127.0.0.1:9830",
    };
    expectError(buildDeployPlan(alloc, bad_target, spec), SshDeployError.InvalidHost);

    const ok_target = SshHostTarget{
        user: "root",
        host: "127.0.0.1",
        port: 2222,
        jump_host: "top252",
    };
    const plan = buildDeployPlan(alloc, ok_target, spec)?;
    expect(std.mem.indexOf(u8, plan.preflightCmd(), "BatchMode=yes") != null).toBe(true);
    expect(std.mem.indexOf(u8, plan.verifySwapScript(), "sha256sum") != null).toBe(true);
    expect(std.mem.indexOf(u8, plan.verifySwapScript(), "mv -f") != null).toBe(true);
    const pjson = plan.serializePlanJson(alloc)?;
    expect(std.mem.indexOf(u8, pjson.asSlice(), "\"0.2.0\"") != null).toBe(true);
});
