// Comprehensive tests for packages/gix-worktree-state (crates.io/gix-worktree-state@0.38.0)
const std = @import("std");
import { exists, readFileSync, remove as fsRemove, rmdir } from "cap:fs";
import {
    FLAG_SKIP_WORKTREE,
    EntryMode,
    IndexEntry,
    IndexState,
    ObjectStore,
    FilterPipeline,
    Options,
    ProgressCounter,
    validateEntryPath,
    ValidateOptions,
    adjustModeExecutableBits,
    readSymlinkTarget,
    isSymlinkPath,
    checkout,
} from "../../packages/gix-worktree-state/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqUsize(actual: usize, expected: usize): !void {
    if (actual != expected) {
        std.debug.print("ASSERT FAILED: actual={} expected={}\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertEqU32(actual: u32, expected: u32): !void {
    if (actual != expected) {
        std.debug.print("ASSERT FAILED: actual=0o{o} expected=0o{o}\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testExecutableBitsAndPathValidation(): !void {
    // Executable bit calculation mirrors gix-worktree-state unit tests
    try assertEqU32(adjustModeExecutableBits(0o100644, true), 0o755);
    try assertEqU32(adjustModeExecutableBits(0o100640, true), 0o750);
    try assertEqU32(adjustModeExecutableBits(0o100755, false), 0o644);
    try assertEqU32(adjustModeExecutableBits(0o104755, false), 0o644); // clears setuid
    try assertEqU32(adjustModeExecutableBits(0o102755, true), 0o755); // clears setgid

    const vopts = ValidateOptions.defaultOptions();
    try assertTrue(validateEntryPath("src/main.cp", vopts));
    try assertTrue(!validateEntryPath("", vopts));
    try assertTrue(!validateEntryPath("/abs/path", vopts));
    try assertTrue(!validateEntryPath("a/../b", vopts));
    try assertTrue(!validateEntryPath(".git/config", vopts));
    try assertTrue(!validateEntryPath("sub/.GIT/hooks", vopts));
}

fn safeRm(p: []const u8) {
    if (exists(p) || isSymlinkPath(p)) fsRemove(p);
}

fn safeRmdir(p: []const u8) {
    if (exists(p)) rmdir(p);
}

fn cleanupBasic() {
    safeRm("/tmp/cp_test_gix_wt_state_basic/link_readme");
    safeRm("/tmp/cp_test_gix_wt_state_basic/README.md");
    safeRm("/tmp/cp_test_gix_wt_state_basic/bin/run.sh");
    safeRmdir("/tmp/cp_test_gix_wt_state_basic/bin");
    safeRmdir("/tmp/cp_test_gix_wt_state_basic");
}

fn cleanupFilter() {
    safeRm("/tmp/cp_test_gix_wt_state_filter/text.txt");
    safeRm("/tmp/cp_test_gix_wt_state_filter/lfs/asset.bin");
    safeRmdir("/tmp/cp_test_gix_wt_state_filter/lfs");
    safeRmdir("/tmp/cp_test_gix_wt_state_filter");
}

fn testFullCheckoutAndSymlinks(alloc: std.mem.Allocator): !void {
    const dir = "/tmp/cp_test_gix_wt_state_basic";
    cleanupBasic();
    defer cleanupBasic();

    let index = IndexState.init();
    defer index.deinit(alloc);

    let objects = ObjectStore.init();
    defer objects.deinit(alloc);

    try objects.insertBlob(alloc, "oid_readme", "hello worktree\n");
    try objects.insertBlob(alloc, "oid_script", "#!/bin/sh\necho hi\n");
    try objects.insertBlob(alloc, "oid_link", "README.md");
    try objects.insertBlob(alloc, "oid_skip", "should not be written");

    try index.addEntry(alloc, IndexEntry.init("README.md", "oid_readme", EntryMode.File));
    try index.addEntry(alloc, IndexEntry.init("bin/run.sh", "oid_script", EntryMode.FileExecutable));
    try index.addEntry(alloc, IndexEntry.init("link_readme", "oid_link", EntryMode.Symlink));
    let skipped = IndexEntry.init("ignored/skip.txt", "oid_skip", EntryMode.File);
    skipped.flags = FLAG_SKIP_WORKTREE;
    try index.addEntry(alloc, skipped);

    let filters = FilterPipeline.init();
    defer filters.deinit(alloc);

    let files = ProgressCounter.init();
    let bytes = ProgressCounter.init();
    let interrupt = std.atomic.Value(bool).init(false);

    let opts = Options.defaultOptions();
    opts.destination_is_initially_empty = true;

    let out = try checkout(alloc, &index, dir, &objects, &filters, &files, &bytes, &interrupt, opts);
    defer out.deinit(alloc);

    try assertTrue(filters.shutdown_called);
    try assertEqUsize(out.files_updated, 4);
    try assertEqUsize(out.collisions.items.len, 0);
    try assertEqUsize(out.errors.items.len, 0);
    try assertTrue(exists("/tmp/cp_test_gix_wt_state_basic/README.md"));
    try assertTrue(exists("/tmp/cp_test_gix_wt_state_basic/bin/run.sh"));
    try assertTrue(!exists("/tmp/cp_test_gix_wt_state_basic/ignored/skip.txt"));

    const content = readFileSync("/tmp/cp_test_gix_wt_state_basic/README.md");
    try assertEqStr(content, "hello worktree\n");

    // Verify symlink target
    let link_buf: [256]u8 = undefined;
    const target = try readSymlinkTarget("/tmp/cp_test_gix_wt_state_basic/link_readme", &link_buf);
    try assertEqStr(target, "README.md");
}

fn testFilterCrlfDelayedAndCollision(alloc: std.mem.Allocator): !void {
    const dir = "/tmp/cp_test_gix_wt_state_filter";
    cleanupFilter();
    defer cleanupFilter();

    let index = IndexState.init();
    defer index.deinit(alloc);

    let objects = ObjectStore.init();
    defer objects.deinit(alloc);

    try objects.insertBlob(alloc, "oid_lf", "line1\nline2\n");
    try objects.insertBlob(alloc, "oid_delayed", "delayed payload");
    try index.addEntry(alloc, IndexEntry.init("text.txt", "oid_lf", EntryMode.File));
    try index.addEntry(alloc, IndexEntry.init("lfs/asset.bin", "oid_delayed", EntryMode.File));

    let filters = FilterPipeline.init();
    defer filters.deinit(alloc);
    filters.lf_to_crlf = true;
    filters.delay_prefix = "lfs/";

    let files = ProgressCounter.init();
    let bytes = ProgressCounter.init();
    let interrupt = std.atomic.Value(bool).init(false);

    let opts = Options.defaultOptions();
    opts.destination_is_initially_empty = true;

    let out = try checkout(alloc, &index, dir, &objects, &filters, &files, &bytes, &interrupt, opts);
    defer out.deinit(alloc);

    try assertEqUsize(out.files_updated, 2);
    const text_content = readFileSync("/tmp/cp_test_gix_wt_state_filter/text.txt");
    try assertEqStr(text_content, "line1\r\nline2\r\n");
    const lfs_content = readFileSync("/tmp/cp_test_gix_wt_state_filter/lfs/asset.bin");
    try assertEqStr(lfs_content, "delayed payload");

    // Second checkout with destination_is_initially_empty=true and overwrite_existing=false records collision
    let filters2 = FilterPipeline.init();
    defer filters2.deinit(alloc);
    let out2 = try checkout(alloc, &index, dir, &objects, &filters2, &files, &bytes, &interrupt, opts);
    defer out2.deinit(alloc);
    try assertTrue(out2.collisions.items.len >= 1);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    try testExecutableBitsAndPathValidation();
    try testFullCheckoutAndSymlinks(alloc);
    try testFilterCrlfDelayedAndCollision(alloc);
    std.debug.print("PASS: testPkgGixWorktreeState\n", .{});
}
