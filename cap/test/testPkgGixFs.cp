// cap/test/testPkgGixFs.cp — Tests for gix-fs package
import { test, expect } from "cap:test";
import { exists, isDirectory, writeFileSync, remove } from "cap:fs";
import {
    FsErrorKind,
    ioErrIsNotFound,
    SharedPermissions,
    adjustSharedRepositoryPermissions,
    isExecutableMode,
    Capabilities,
    clearReadonlyAttribute,
    openReadOnlyNoFollow,
    symlinkCreate,
    symlinkRemove,
    isSymlink,
    readLink,
    validateRelativePath,
    Retries,
    dirCreateAll,
    emptyUpwardUntilBoundary,
    emptyDepthFirst,
    FileSnapshot,
    SharedFileSnapshotMut,
    toNormalPathComponents,
    Stack,
    StackDelegate,
    gitCompareDirEntry,
    readDir,
    WalkDir,
    currentDir,
} from "gix-fs";

const std = @import("std");

struct Recorder {
    dirs_pushed: usize = 0;
    pushes: usize = 0;
    dirs_popped: usize = 0;
}

fn recPushDir(ctx: *anyopaque, _stack: *const Stack): FsErrorKind {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    r.dirs_pushed += 1;
    return FsErrorKind.None;
}

fn recPush(ctx: *anyopaque, _is_last: bool, _stack: *const Stack): FsErrorKind {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    r.pushes += 1;
    return FsErrorKind.None;
}

fn recPopDir(ctx: *anyopaque) {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    r.dirs_popped += 1;
}

fn snapLoader(ctx: i32): i32? {
    return ctx * 10;
}

test("gix-fs: permissions, capabilities, dir create/remove, and currentDir", () => {
    const alloc = std.heap.page_allocator;
    expect(ioErrIsNotFound(FsErrorKind.NotFound)).toBe(true);
    expect(ioErrIsNotFound(FsErrorKind.NotADirectory)).toBe(true);
    expect(ioErrIsNotFound(FsErrorKind.PermissionDenied)).toBe(false);
    expect(isExecutableMode(0o755)).toBe(true);
    expect(isExecutableMode(0o644)).toBe(false);

    // Git sharedRepository permission calculation
    const adj_file = adjustSharedRepositoryPermissions(0o100600, SharedPermissions.group());
    expect((adj_file & 0o777) == 0o660).toBe(true);
    const adj_dir = adjustSharedRepositoryPermissions(0o040700, SharedPermissions.group());
    expect((adj_dir & 0o2770) == 0o2770).toBe(true);

    // Create nested dirs and remove upward until boundary
    const boundary = "/tmp/cp_test_gix_fs_pkg";
    const nested = "/tmp/cp_test_gix_fs_pkg/a/b/c";
    expect(dirCreateAll(alloc, nested, Retries.default(), SharedPermissions.umask()) == FsErrorKind.None).toBe(true);
    expect(isDirectory(nested)).toBe(true);

    // Probe capabilities in boundary
    const caps = Capabilities.probeDir(alloc, boundary);
    expect(caps.symlink).toBe(true);
    expect(caps.executable_bit).toBe(true);

    // Remove upward until boundary
    expect(emptyUpwardUntilBoundary(alloc, nested, boundary) == FsErrorKind.None).toBe(true);
    expect(isDirectory(boundary)).toBe(true);
    expect(exists("/tmp/cp_test_gix_fs_pkg/a")).toBe(false);

    // Depth-first empty removal
    expect(dirCreateAll(alloc, "/tmp/cp_test_gix_fs_pkg/x/y", Retries.default(), SharedPermissions.umask()) == FsErrorKind.None).toBe(true);
    expect(emptyDepthFirst(alloc, boundary) == FsErrorKind.None).toBe(true);
    expect(exists(boundary)).toBe(false);

    const cwd = currentDir(alloc, false);
    expect(cwd != null and cwd.?.len > 0).toBe(true);
    if (c := cwd) alloc.free(c);
    expect(clearReadonlyAttribute("/tmp") == FsErrorKind.None).toBe(true);
});

test("gix-fs: symlink, openReadOnlyNoFollow, validateRelativePath, stack, snapshot, and walkdir", () => {
    const alloc = std.heap.page_allocator;
    const root = "/tmp/cp_test_gix_fs_sym";
    const sub = "/tmp/cp_test_gix_fs_sym/sub";
    expect(dirCreateAll(alloc, sub, Retries.default(), SharedPermissions.umask()) == FsErrorKind.None).toBe(true);

    const file_path = "/tmp/cp_test_gix_fs_sym/sub/hello.txt";
    const link_path = "/tmp/cp_test_gix_fs_sym/sub/link.txt";
    writeFileSync(file_path, "hello-gix-fs");
    if (exists(link_path) or isSymlink(alloc, link_path)) * = symlinkRemove(alloc, link_path);
    expect(symlinkCreate(alloc, "hello.txt", link_path) == FsErrorKind.None).toBe(true);
    expect(isSymlink(alloc, link_path)).toBe(true);

    const target = readLink(alloc, link_path);
    expect(target != null and std.mem.eql(u8, target.?, "hello.txt")).toBe(true);
    if (t := target) alloc.free(t);

    // openReadOnlyNoFollow distinguishes file vs symlink
    let f_res = openReadOnlyNoFollow(alloc, file_path);
    defer f_res.close();
    expect(f_res.isFile()).toBe(true);
    let s_res = openReadOnlyNoFollow(alloc, link_path);
    defer s_res.close();
    expect(s_res.isSymlinkResult()).toBe(true);

    // validateRelativePath allows normal path, rejects symlink & escaping '..'
    let ok_v = validateRelativePath(alloc, root, "sub/hello.txt");
    defer ok_v.deinit();
    expect(ok_v.isOk()).toBe(true);
    let sym_v = validateRelativePath(alloc, root, "sub/link.txt");
    defer sym_v.deinit();
    expect(!sym_v.isOk()).toBe(true);
    let esc_v = validateRelativePath(alloc, root, "../outside");
    defer esc_v.deinit();
    expect(!esc_v.isOk()).toBe(true);

    // Stack delegate with shared leading directory caching
    let comps = toNormalPathComponents("src/lib.rs");
    defer comps.deinit();
    expect(comps.isOk() and comps.components.len == 2).toBe(true);

    let stack = Stack.new(alloc, root);
    defer stack.deinit();
    let rec = Recorder {};
    const del = StackDelegate {
        ctx: &rec,
        on_push_directory: recPushDir,
        on_push: recPush,
        on_pop_directory: recPopDir,
    };
    expect(stack.makeRelativePathCurrent("src/lib.rs", del) == FsErrorKind.None).toBe(true);
    expect(std.mem.eql(u8, stack.currentRelative(), "src/lib.rs")).toBe(true);
    expect(rec.dirs_pushed == 2 and rec.pushes == 2).toBe(true);
    expect(stack.makeRelativePathCurrent("src/main.rs", del) == FsErrorKind.None).toBe(true);
    expect(std.mem.eql(u8, stack.currentRelative(), "src/main.rs")).toBe(true);
    expect(rec.dirs_pushed == 2 and rec.pushes == 3).toBe(true); // 'src' cached!

    // FileSnapshot & SharedFileSnapshotMut
    let snap = SharedFileSnapshotMut<i32>.new();
    const s1 = snap.recentSnapshot(100, @as(i32, 3), snapLoader);
    expect(s1 != null and s1.?.value == 30).toBe(true);
    const s2 = snap.recentSnapshot(100, @as(i32, 5), snapLoader);
    expect(s2 != null and s2.?.value == 30).toBe(true); // cached (mtime unchanged)
    const s3 = snap.recentSnapshot(200, @as(i32, 5), snapLoader);
    expect(s3 != null and s3.?.value == 50).toBe(true); // reloaded!

    // Git dir-entry ordering: "common." < "common/" < "common0"
    expect(gitCompareDirEntry("common.", false, "common", true) < 0).toBe(true);
    expect(gitCompareDirEntry("common", true, "common0", false) < 0).toBe(true);

    // readDir and WalkDir
    let rd = readDir(alloc, sub, false);
    defer rd.deinit();
    expect(rd.isOk() and rd.len() == 2).toBe(true);

    let wd = WalkDir.sortedNew(alloc, root, 4, false);
    let walked = wd.collect();
    defer walked.deinit();
    expect(walked.isOk() and walked.len() >= 4).toBe(true);

    // Cleanup
    * = symlinkRemove(alloc, link_path);
    if (exists(file_path)) remove(file_path);
    * = emptyDepthFirst(alloc, root);
});
