// cap/test/testPkgGix.cp — Comprehensive tests for the pure-CP `gix@0.91.0` package
import { test, expect } from "cap:test";
import {
    GIX_VERSION,
    version,
    DEFAULT_BRANCH_NAME,
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    RepositoryKind,
    Progress,
    ProgressUnit,
    InterruptFlag,
    ConfigKV,
    eqBytes,
    freeBytes,
    gixJoinPath,
    // Config
    ConfigSourceKind,
    parseGitConfigBytes,
    lookupLastEntry,
    parseConfigBool,
    parseConfigInt,
    ConfiguredProtocolVersion,
    PushDefaultMode,
    repoProtocolVersion,
    repoPushDefaultMode,
    repoCoreConfig,
    isHostBypassedByNoProxy,
    // Init, Open, Discover
    CreateKind,
    CreateOptions,
    OpenOptions,
    initRepository,
    initBareRepository,
    openRepositoryWithOptions,
    discoverRepository,
    repoLocationInfo,
    ThreadSafeRepository,
    // Objects, Trees, Commits, Refs, HEAD
    writeObjectToRepo,
    repoFindBlob,
    repoFindTree,
    repoFindCommit,
    encodeTreeBytes,
    encodeCommitBytes,
    TreeEntryRef,
    TreeEntryMode,
    ActorSignature,
    ReferenceEdit,
    PreviousValue,
    applyReferenceEdit,
    findRefExact,
    repoHeadId,
    // Revisions & Revision Spec Parser
    RevRangeOp,
    RevBaseKind,
    RevNavOpKind,
    parseRevSpecAst,
    parseAndResolveRevSpec,
    // Remotes & RefSpecs
    UrlScheme,
    parseGitUrl,
    RefSpecOp,
    parseRefSpec,
    parseV2RefLine,
    // Clone
    CloneKind,
    CloneRefLayout,
    validateCloneRevision,
    validateCloneRemoteName,
    computeCloneRefSpecPlan,
    parseCloneConfigOverride,
    prepareClone,
    // Dirwalk & Status
    EmissionMode,
    DirWalkOptions,
    UntrackedFiles,
    StatusSummary,
    computeBlobSimilarityPercent,
    repoStatus,
    repoIsDirty,
    summarizeStatusItems,
    formatStatusPorcelainV1,
    // Worktree
    Worktree,
    WorktreeAddOptions,
    WorktreePruneOptions,
    WorktreeRemoveOptions,
    validateWorktreeId,
    repoAddWorktree,
    repoWorktrees,
    repoPruneWorktrees,
    repoRemoveWorktree,
    // Submodule
    SubmoduleUpdate,
    SubmoduleIgnore,
    validateSubmoduleName,
    validateSubmodulePath,
    resolveRelativeSubmoduleUrl,
    ModulesFile,
    // Notify & Classifier
    NotifyLayout,
    WatchedDependency,
    MetadataScope,
    LockfileKind,
    WorktreeScope,
    WorktreeEventTarget,
    classifyDependencies,
    classifyMetadata,
    classifyWorktreePath,
    classifyLockfile,
    routeAndClassifyPath,
    formatChangesSummary,
    WatchInventory,
    WatchMode,
    MonitorOptions,
    DebounceWindow,
    RepositoryMonitor,
    RawFsEvent,
    FsEventKind,
    AsyncNotifyStream,
    // Mailmap, Freelist, Branch validation
    Mailmap,
    ByteBufferFreelist,
    validateBranchShortName,
} from "gix";

const std = @import("std");

fn deleteTestTree(alloc: std.mem.Allocator, path: []const u8) {
    const zpath = alloc.dupeSentinel(u8, path, 0) catch return;
    defer alloc.free(zpath);
    const dir = std.c.opendir(zpath.ptr);
    if (dir == null) {
        * = std.c.unlink(zpath.ptr);
        return;
    }
    while (entry := std.c.readdir(dir.?)) {
        let name_len: usize = 0;
        while (name_len < 256 && entry.name[name_len] != 0) name_len += 1;
        if (name_len == 0) continue;
        const name = entry.name[0..name_len];
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        const child = std.fmt.allocPrint(alloc, "{s}/{s}", .{ path, name }) catch continue;
        defer alloc.free(child);
        if (entry.type == 4) {
            deleteTestTree(alloc, child);
        } else {
            if (zc := alloc.dupeSentinel(u8, child, 0) catch null) {
                * = std.c.unlink(zc.ptr);
                alloc.free(zc);
            }
        }
    }
    * = std.c.closedir(dir.?);
    * = std.c.rmdir(zpath.ptr);
}

test("gix: version, core types, Progress, and InterruptFlag", () => {
    expect(eqBytes(version(), "0.91.0")).toBe(true);
    expect(eqBytes(GIX_VERSION, "0.91.0")).toBe(true);
    expect(eqBytes(DEFAULT_BRANCH_NAME, "main")).toBe(true);

    let prog = Progress.init("test-task");
    prog.initTask(10, ProgressUnit.Objects);
    prog.inc();
    prog.incBy(4);
    expect(prog.count.step() == 5).toBe(true);
    prog.done("finished");
    expect(prog.is_done).toBe(true);
    expect(prog.is_failed).toBe(false);

    let flag = InterruptFlag.init(false);
    expect(flag.isTriggered()).toBe(false);
    flag.trigger();
    expect(flag.isTriggered()).toBe(true);
});

test("gix: config parsing, typed getters, and no_proxy matching", () => {
    const alloc = std.testing.allocator;
    const cfg_raw = "[core]\n\tbare = false\n\tfilemode = true\n[protocol]\n\tversion = 2\n[push]\n\tdefault = upstream\n[user]\n\tname = Alice\n\temail = alice@example.com\n";
    let entries = GixList<ConfigKV>.empty();
    defer {
        let i: usize = 0;
        while (i < entries.len()) {
            entries.ptr[i].deinit(alloc);
            i += 1;
        }
        entries.deinit(alloc);
    }

    const perr = parseGitConfigBytes(alloc, cfg_raw, ConfigSourceKind.Local, &entries);
    expect(perr.isOk()).toBe(true);
    expect(entries.len() >= 5).toBe(true);

    const user_name = lookupLastEntry(entries.slice(), "user", null, "name");
    expect(user_name != null).toBe(true);
    expect(eqBytes(user_name.?, "Alice")).toBe(true);

    expect(parseConfigBool("true").? == true).toBe(true);
    expect(parseConfigBool("no").? == false).toBe(true);
    expect(parseConfigInt("42").? == 42).toBe(true);

    expect(isHostBypassedByNoProxy("api.internal.local", ".internal.local,localhost")).toBe(true);
    expect(isHostBypassedByNoProxy("github.com", ".internal.local,localhost")).toBe(false);
    expect(isHostBypassedByNoProxy("anything.dev", "*")).toBe(true);
});

test("gix: repository init, open, discover, objects, commits, refs, and rev-parse", () => {
    const alloc = std.testing.allocator;
    const repo_dir = "/tmp/gix_cp_test_repo_core";
    deleteTestTree(alloc, repo_dir);
    defer deleteTestTree(alloc, repo_dir);

    const init_res = initRepository(alloc, repo_dir);
    expect(init_res.isOk()).toBe(true);
    let repo = init_res.repo.?;
    defer repo.deinit();

    const loc = repoLocationInfo(&repo);
    expect(loc.is_bare).toBe(false);
    expect(loc.is_linked_worktree).toBe(false);
    expect(repoProtocolVersion(&repo) == ConfiguredProtocolVersion.V2).toBe(true);
    expect(repoPushDefaultMode(&repo) == PushDefaultMode.Simple).toBe(true);
    const core = repoCoreConfig(&repo);
    expect(core.bare).toBe(false);

    // Discover from nested subdirectory
    const sub_dir = "/tmp/gix_cp_test_repo_core/nested";
    if (z := alloc.dupeSentinel(u8, sub_dir, 0) catch null) {
        * = std.c.mkdir(z.ptr, @as(std.c.mode_t, 0o755));
        alloc.free(z);
    }
    const disc_res = discoverRepository(alloc, sub_dir);
    expect(disc_res.isOk()).toBe(true);
    let disc_repo = disc_res.repo.?;
    disc_repo.deinit();

    // Write blob, tree, commit, and update refs/heads/main
    const blob_res = writeObjectToRepo(&repo, ObjectKind.Blob, "hello gix\n");
    expect(blob_res.err.isOk()).toBe(true);
    const blob_id = blob_res.id.?;

    const found_blob = repoFindBlob(&repo, blob_id);
    expect(found_blob.isOk()).toBe(true);
    let fb = found_blob.blob.?;
    expect(eqBytes(fb.data, "hello gix\n")).toBe(true);
    fb.deinit();

    const tree_entries: [1]TreeEntryRef = [
        TreeEntryRef{
            mode: TreeEntryMode.Blob,
            filename: "hello.txt",
            oid: blob_id,
        },
    ];
    const tree_bytes = encodeTreeBytes(alloc, &tree_entries);
    expect(tree_bytes != null).toBe(true);
    defer freeBytes(alloc, tree_bytes.?);

    const tree_res = writeObjectToRepo(&repo, ObjectKind.Tree, tree_bytes.?);
    expect(tree_res.err.isOk()).toBe(true);
    const tree_id = tree_res.id.?;

    const sig = ActorSignature{
        name: "Test User",
        email: "test@example.com",
        time_seconds: 1700000000,
        offset_seconds: 0,
    };
    const empty_parents = GixList<@TypeOf(tree_id)>.empty();
    const commit_bytes = encodeCommitBytes(alloc, tree_id, empty_parents.slice(), sig, sig, "Initial commit\n", null);
    expect(commit_bytes != null).toBe(true);
    defer freeBytes(alloc, commit_bytes.?);

    const commit_res = writeObjectToRepo(&repo, ObjectKind.Commit, commit_bytes.?);
    expect(commit_res.err.isOk()).toBe(true);
    const commit_id = commit_res.id.?;

    const edit = ReferenceEdit.updateDirect("refs/heads/main", commit_id, PreviousValue.any(), "initial commit");
    const ref_err = applyReferenceEdit(&repo, edit);
    expect(ref_err.isOk()).toBe(true);

    const head_res = repoHeadId(&repo);
    expect(head_res.err.isOk()).toBe(true);
    expect(head_res.id != null).toBe(true);
    expect(head_res.id.?.inner.eql(commit_id)).toBe(true);

    // Revision spec parser & resolution
    const rp = parseAndResolveRevSpec(&repo, "HEAD^{tree}");
    expect(rp.err.isOk()).toBe(true);
    expect(rp.first != null).toBe(true);
    expect(rp.first.?.eql(tree_id)).toBe(true);

    const rp_path = parseAndResolveRevSpec(&repo, "HEAD:hello.txt");
    expect(rp_path.err.isOk()).toBe(true);
    expect(rp_path.first != null).toBe(true);
    expect(rp_path.first.?.eql(blob_id)).toBe(true);
});

test("gix: revision spec AST parsing (ranges, navigation, peel, search)", () => {
    const alloc = std.testing.allocator;

    const r1 = parseRevSpecAst(alloc, "main..feature~2^1");
    expect(r1.err == null).toBe(true);
    let a1 = r1.ast.?;
    expect(a1.op == RevRangeOp.RangeBetween).toBe(true);
    expect(a1.first.base_kind == RevBaseKind.NameOrOid).toBe(true);
    expect(a1.second != null).toBe(true);
    expect(a1.second.?.steps.len() == 2).toBe(true);
    expect(a1.second.?.steps.ptr[0].kind == RevNavOpKind.Ancestor).toBe(true);
    expect(a1.second.?.steps.ptr[0].count == 2).toBe(true);
    expect(a1.second.?.steps.ptr[1].kind == RevNavOpKind.Parent).toBe(true);
    expect(a1.second.?.steps.ptr[1].count == 1).toBe(true);
    a1.deinit(alloc);

    const r2 = parseRevSpecAst(alloc, "A...B");
    expect(r2.err == null).toBe(true);
    let a2 = r2.ast.?;
    expect(a2.op == RevRangeOp.Merge).toBe(true);
    a2.deinit(alloc);

    const r3 = parseRevSpecAst(alloc, "^v1.0");
    expect(r3.err == null).toBe(true);
    let a3 = r3.ast.?;
    expect(a3.op == RevRangeOp.Exclude).toBe(true);
    a3.deinit(alloc);

    const r4 = parseRevSpecAst(alloc, ":/fix crash");
    expect(r4.err == null).toBe(true);
    let a4 = r4.ast.?;
    expect(a4.first.base_kind == RevBaseKind.GlobalMessageSearch).toBe(true);
    a4.deinit(alloc);
});

test("gix: remotes, refspecs, URL parsing, and clone planning", () => {
    const alloc = std.testing.allocator;

    const u = parseGitUrl("https://github.com/GitoxideLabs/gitoxide.git");
    expect(u.scheme == UrlScheme.Https).toBe(true);

    const sp = parseRefSpec(alloc, "+refs/heads/*:refs/remotes/origin/*", RefSpecOp.Fetch);
    expect(sp.err.isOk()).toBe(true);
    let spec = sp.spec.?;
    expect(spec.isForce()).toBe(true);
    spec.deinit(alloc);

    expect(validateCloneRevision("HEAD").isOk()).toBe(true);
    expect(validateCloneRevision("refs/heads/main").isOk()).toBe(true);
    expect(validateCloneRevision("main").isErr()).toBe(true);
    expect(validateCloneRemoteName("origin").isOk()).toBe(true);
    expect(validateCloneRemoteName("bad..name").isOk()).toBe(true);
    expect(validateCloneRemoteName("bad:name").isErr()).toBe(true);

    const ov = parseCloneConfigOverride("core.autocrlf=false");
    expect(ov != null).toBe(true);
    expect(eqBytes(ov.?.key, "core.autocrlf")).toBe(true);
    expect(eqBytes(ov.?.value, "false")).toBe(true);

    let plan = computeCloneRefSpecPlan(alloc, CloneKind.WithWorktree, "origin", null, null);
    expect(plan.layout == CloneRefLayout.WorktreeTracking).toBe(true);
    expect(plan.fetch_specs.len() == 1).toBe(true);
    plan.deinit(alloc);

    let bare_plan = computeCloneRefSpecPlan(alloc, CloneKind.Bare, "origin", null, null);
    expect(bare_plan.layout == CloneRefLayout.BareMirror).toBe(true);
    expect(bare_plan.fetch_specs.len() == 2).toBe(true);
    bare_plan.deinit(alloc);
});

test("gix: submodule URL resolution and .gitmodules parsing", () => {
    const alloc = std.testing.allocator;

    expect(validateSubmoduleName("libs/foo").isOk()).toBe(true);
    expect(validateSubmoduleName("../escape").isErr()).toBe(true);
    expect(validateSubmodulePath("vendor/sub").isOk()).toBe(true);
    expect(validateSubmodulePath("/abs/path").isErr()).toBe(true);

    const rel1 = resolveRelativeSubmoduleUrl(alloc, "ssh://host/org/super.git", "../sub");
    expect(rel1.err.isOk()).toBe(true);
    expect(eqBytes(rel1.path.?, "ssh://host/org/sub")).toBe(true);
    freeBytes(alloc, rel1.path.?);

    const rel2 = resolveRelativeSubmoduleUrl(alloc, "git@host:org/super.git", "../../sub");
    expect(rel2.err.isOk()).toBe(true);
    expect(eqBytes(rel2.path.?, "git@host:sub")).toBe(true);
    freeBytes(alloc, rel2.path.?);

    const gm_bytes = "[submodule \"demo\"]\n\tpath = vendor/demo\n\turl = ../demo.git\n\tupdate = rebase\n\tignore = dirty\n";
    let mf = ModulesFile.parse(alloc, gm_bytes);
    defer mf.deinit();
    expect(mf.names.len() == 1).toBe(true);
    expect(eqBytes(mf.lookupValue("demo", "path").?, "vendor/demo")).toBe(true);
    expect(SubmoduleUpdate.parse("rebase").? == SubmoduleUpdate.Rebase).toBe(true);
    expect(SubmoduleIgnore.parse("dirty").? == SubmoduleIgnore.Dirty).toBe(true);
});

test("gix: dirwalk options, status similarity, worktree validation, mailmap, and freelist", () => {
    const alloc = std.testing.allocator;

    const dw = DirWalkOptions.defaults()
        .emitTracked(true)
        .emitUntracked(EmissionMode.CollapseDirectory)
        .emitEmptyDirectories(true);
    expect(dw.emit_tracked).toBe(true);
    expect(dw.emit_empty_directories).toBe(true);

    expect(computeBlobSimilarityPercent("hello world", "hello world") == 100).toBe(true);
    expect(computeBlobSimilarityPercent("abcdef", "uvwxyz") == 0).toBe(true);

    expect(validateWorktreeId("feature-wt").isOk()).toBe(true);
    expect(validateWorktreeId("bad/id").isErr()).toBe(true);
    expect(validateBranchShortName("feat/new-api").isOk()).toBe(true);
    expect(validateBranchShortName("bad..branch").isErr()).toBe(true);

    let mm = Mailmap.empty(alloc);
    defer mm.deinit();
    mm.parseBytes("Jane Doe <jane@canonical.org> <jdoe@old.local>\n");
    expect(mm.len() == 1).toBe(true);
    const id = mm.resolve("jdoe", "JDOE@old.local");
    expect(eqBytes(id.name, "Jane Doe")).toBe(true);
    expect(eqBytes(id.email, "jane@canonical.org")).toBe(true);

    let pool = ByteBufferFreelist.init(alloc, 4, 4096);
    defer pool.deinit();
    const b1 = pool.acquire(64).?;
    expect(pool.misses == 1).toBe(true);
    pool.release(b1);
    expect(pool.pooledCount() == 1).toBe(true);
    const b2 = pool.acquire(32).?;
    expect(pool.hits == 1).toBe(true);
    pool.release(b2);
});

test("gix: notify classification, watch inventory, debounce, and RepositoryMonitor", () => {
    const alloc = std.testing.allocator;

    const repo_dir = "/tmp/gix_cp_test_notify_repo";
    deleteTestTree(alloc, repo_dir);
    defer deleteTestTree(alloc, repo_dir);

    const init_res = initRepository(alloc, repo_dir);
    expect(init_res.isOk()).toBe(true);
    let repo = init_res.repo.?;
    defer repo.deinit();

    const mres = RepositoryMonitor.init(&repo, MonitorOptions.defaults());
    expect(mres.isOk()).toBe(true);
    let mon = mres.monitor.?;
    defer mon.deinit();

    expect(mon.inventory.len() > 0).toBe(true);

    const cfg_path = gixJoinPath(alloc, mon.layout.git_dir, "config").?;
    defer freeBytes(alloc, cfg_path);
    const lock_path = gixJoinPath(alloc, mon.layout.git_dir, "index.lock").?;
    defer freeBytes(alloc, lock_path);
    const src_path = gixJoinPath(alloc, repo_dir, "src/main.cp").?;
    defer freeBytes(alloc, src_path);

    expect(classifyLockfile(lock_path, &mon.layout, false) == LockfileKind.IndexLock).toBe(true);

    const routed = routeAndClassifyPath(src_path, &mon.layout, false, MetadataScope.SelectedOnly);
    expect(routed.target == WorktreeEventTarget.PrimaryWorktree).toBe(true);

    mon.ingestEvent(RawFsEvent.single(FsEventKind.Modify, cfg_path));
    mon.ingestEvent(RawFsEvent.single(FsEventKind.Modify, src_path));

    let batch = mon.drainBatch();
    defer batch.deinit(alloc);
    expect(batch.changes.configuration).toBe(true);
    expect(batch.needs_inventory_refresh).toBe(true);
    expect(batch.event_count == 2).toBe(true);

    const summary = formatChangesSummary(alloc, &batch.changes).?;
    defer freeBytes(alloc, summary);
    expect(summary.len > 0).toBe(true);

    let win = DebounceWindow.init(50, 500);
    win.recordEvent(100);
    expect(win.isReady(120)).toBe(false);
    expect(win.isReady(160)).toBe(true);

    let stream = AsyncNotifyStream.init(alloc);
    defer stream.deinit();
    expect(stream.pendingCount() == 0).toBe(true);
});
