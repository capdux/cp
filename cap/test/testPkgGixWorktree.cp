// Comprehensive tests for packages/gix-worktree (crates.io/gix-worktree@0.60.0)
const std = @import("std");
import { exists, isDirectory, readFileSync, writeFileSync } from "cap:fs";
import {
    mkdirAll,
    setLock,
    isLocked,
    lockReason,
    AddContext,
    AddOptions,
    prepareWorktree,
    computeRelativePath,
    RemoveOptions,
    RemoveStatus,
    removeWorktree,
    Case,
    FLAG_SKIP_WORKTREE,
    SparseIndexEntry,
    readSparsePatterns,
    applySparsePatterns,
    AttributesSource,
    IgnoreSource,
    AttributesState,
    IgnoreState,
    StackState,
    Stack,
} from "../../packages/gix-worktree/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testLockAndUnlock(alloc: std.mem.Allocator): !void {
    const gd = "/tmp/cp_test_gix_wt_lock";
    mkdirAll(gd);
    defer {
        let out = removeWorktree(alloc, "/tmp/cp_test_gix_wt_lock_nonexistent", gd, RemoveOptions.defaultOptions()) catch unreachable;
        out.deinit(alloc);
    }

    try assertTrue(!(try isLocked(alloc, gd)));
    try setLock(alloc, gd, "portable drive detached");
    try assertTrue(try isLocked(alloc, gd));
    const r = (try lockReason(alloc, gd)).?;
    defer alloc.free(r);
    try assertEqStr(r, "portable drive detached");

    try setLock(alloc, gd, null);
    try assertTrue(!(try isLocked(alloc, gd)));
}

fn testPreparePersistRollbackAndRemove(alloc: std.mem.Allocator): !void {
    const base = "/tmp/cp_test_gix_wt_add";
    const common = "/tmp/cp_test_gix_wt_add/.git";
    const src_gd = "/tmp/cp_test_gix_wt_add/.git";
    const dest1 = "/tmp/cp_test_gix_wt_add/wt1";
    const dest2 = "/tmp/cp_test_gix_wt_add/wt2";

    // Clean any previous run
    {
        let c = try removeWorktree(alloc, base, "/tmp/cp_test_gix_wt_add_none", RemoveOptions.defaultOptions());
        c.deinit(alloc);
    }
    mkdirAll("/tmp/cp_test_gix_wt_add/.git/info");
    writeFileSync("/tmp/cp_test_gix_wt_add/.git/info/sparse-checkout", "/*\n!/*/\n/src/\n");

    const rel = try computeRelativePath(alloc, "/a/b/c", "/a/d/e");
    defer alloc.free(rel);
    try assertEqStr(rel, "../../d/e");

    // Prepare with relative_paths=true and persist
    let opts = AddOptions.defaultOptions();
    opts.relative_paths = true;
    let pw = try prepareWorktree(alloc, AddContext.withSourceGitDir(common, src_gd), dest1, "ref: refs/heads/feat\n", opts);
    pw.persist();
    const gd1 = try alloc.dupe(u8, pw.gitDir());
    defer alloc.free(gd1);
    pw.deinit();

    try assertTrue(exists("/tmp/cp_test_gix_wt_add/wt1/.git"));
    const dot_git = readFileSync("/tmp/cp_test_gix_wt_add/wt1/.git");
    try assertTrue(std.mem.startsWith(u8, dot_git, "gitdir: ../.git/worktrees/wt1"));

    // Verify sparse-checkout inherited
    const sp = (try readSparsePatterns(alloc, gd1)).?;
    defer alloc.free(sp);
    try assertEqStr(sp, "/*\n!/*/\n/src/\n");

    // Prepare wt2 and rollback on deinit (without persist)
    {
        let pw2 = try prepareWorktree(alloc, AddContext.init(common), dest2, null, AddOptions.defaultOptions());
        try assertTrue(exists("/tmp/cp_test_gix_wt_add/wt2/.git"));
        pw2.deinit();
    }
    try assertTrue(!exists("/tmp/cp_test_gix_wt_add/wt2/.git"));

    // Relative path rejection in removeWorktree
    let bad_rm = try removeWorktree(alloc, "relative/wt", gd1, RemoveOptions.defaultOptions());
    defer bad_rm.deinit(alloc);
    try assertTrue(bad_rm.status == RemoveStatus.relative_path);

    // Full removal of wt1 + gd1 and cleanup of base
    let rm1 = try removeWorktree(alloc, dest1, gd1, RemoveOptions.defaultOptions());
    defer rm1.deinit(alloc);
    try assertTrue(rm1.isOk());
    try assertTrue(!exists(dest1));
    try assertTrue(!exists(gd1));

    let rm_all = try removeWorktree(alloc, base, "/tmp/cp_test_gix_wt_add_none", RemoveOptions.defaultOptions());
    rm_all.deinit(alloc);
}

fn testSparseCheckoutConeAndGeneral(alloc: std.mem.Allocator): !void {
    let entries = std.ArrayListUnmanaged(SparseIndexEntry).empty;
    defer entries.deinit(alloc);
    try entries.append(alloc, SparseIndexEntry { path: "README.md", is_dir_or_gitlink: false, flags: 0 });
    try entries.append(alloc, SparseIndexEntry { path: "src/main.cp", is_dir_or_gitlink: false, flags: 0 });
    try entries.append(alloc, SparseIndexEntry { path: "src/sub/util.cp", is_dir_or_gitlink: false, flags: 0 });
    try entries.append(alloc, SparseIndexEntry { path: "docs/guide.md", is_dir_or_gitlink: false, flags: 0 });

    const cone_pat = "/*\n!/*/\n/src/\n";
    try applySparsePatterns(alloc, &entries, cone_pat, true, Case.sensitive);

    try assertTrue(!entries.items[0].isSkipped()); // root file included
    try assertTrue(!entries.items[1].isSkipped()); // /src/ included
    try assertTrue(!entries.items[2].isSkipped()); // /src/sub/ included recursively
    try assertTrue(entries.items[3].isSkipped());  // /docs/ excluded
    try assertTrue((entries.items[3].flags & FLAG_SKIP_WORKTREE) != 0);
}

fn testWorktreeStackAttributesIgnoreAndCheckout(alloc: std.mem.Allocator): !void {
    const root = "/tmp/cp_test_gix_wt_stack";
    {
        let c = try removeWorktree(alloc, root, "/tmp/cp_test_gix_wt_stack_none", RemoveOptions.defaultOptions());
        c.deinit(alloc);
    }
    mkdirAll(root);
    defer {
        let c = removeWorktree(alloc, root, "/tmp/cp_test_gix_wt_stack_none", RemoveOptions.defaultOptions()) catch unreachable;
        c.deinit(alloc);
    }

    let attrs = try AttributesState.init(alloc, AttributesSource.id_mapping_then_worktree, null);
    let ign = try IgnoreState.init(alloc, IgnoreSource.worktree_then_id_mapping_if_not_skipped, null);
    try ign.addGlobalBuffer("*.log\n");

    let stack = try Stack.init(alloc, root, StackState.forAdd(attrs, ign), Case.sensitive);
    defer stack.deinit();

    try stack.addIdMapping(".gitattributes", "*.cp text eol=lf\n*.bin binary\n");
    try stack.addIdMapping(".gitignore", "build/\n!important.log\n");

    let p1 = try stack.atPath("src/app.cp", false);
    defer p1.deinit();
    try assertTrue(!(try p1.isExcluded()));
    let eol = (try p1.lookupAttribute("eol")).?;
    defer eol.deinit(alloc);
    switch (eol) {
        .value => |v| try assertEqStr(v, "lf"),
        else => return error.TestAssertionFailed,
    }

    let p2 = try stack.atPath("debug.log", false);
    defer p2.deinit();
    try assertTrue(try p2.isExcluded());

    let p3 = try stack.atPath("important.log", false);
    defer p3.deinit();
    try assertTrue(!(try p3.isExcluded()));

    // Checkout mode creates missing leading directories safely
    let attrs2 = try AttributesState.init(alloc, AttributesSource.id_mapping, null);
    let co_stack = try Stack.init(alloc, root, StackState.forCheckout(alloc, false, attrs2), Case.sensitive);
    defer co_stack.deinit();
    let p4 = try co_stack.atPath("nested/deep/file.txt", false);
    defer p4.deinit();
    try assertTrue(isDirectory("/tmp/cp_test_gix_wt_stack/nested/deep"));
    try assertTrue(co_stack.stats().delegate.num_mkdir_calls >= 2);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testLockAndUnlock(alloc);
    try testPreparePersistRollbackAndRemove(alloc);
    try testSparseCheckoutConeAndGeneral(alloc);
    try testWorktreeStackAttributesIgnoreAndCheckout(alloc);
    std.debug.print("PASS: testPkgGixWorktree\n", .{});
}
