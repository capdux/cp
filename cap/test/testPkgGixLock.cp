// cap/test/testPkgGixLock.cp — Tests for gix-lock package
import { test, expect } from "cap:test";
import { exists, readFileSync, writeFileSync, mkdir, remove } from "cap:fs";
import {
    DOT_LOCK_SUFFIX,
    LockError,
    Fail,
    FailKind,
    SeekFrom,
    File,
    Marker,
    SharedPermissions,
    DurationMs,
    resolveSymlink,
    addLockSuffix,
} from "gix-lock";
import { symlinkCreate, readDir } from "gix-fs";

const std = @import("std");

fn cleanTree(alloc: std.mem.Allocator, path: string) {
    if (!exists(path)) return;
    let entries = readDir(alloc, path, false);
    if (entries.isOk()) {
        for (i of 0..entries.entries.len) {
            if (e := entries.entries.get(i)) {
                if (e.isDir()) {
                    cleanTree(alloc, e.full_path);
                } else {
                    if (z := alloc.dupeSentinel(u8, e.full_path, 0) catch null) {
                        * = std.c.unlink(z.ptr);
                        alloc.free(z);
                    }
                }
            }
        }
    }
    entries.deinit();
    if (z := alloc.dupeSentinel(u8, path, 0) catch null) {
        * = std.c.rmdir(z.ptr);
        alloc.free(z);
    }
}

fn isLockErr(res: auto, expected: LockError): bool {
    * = res catch (e) {
        return e == expected;
    };
    return false;
}

test("gix-lock acquire, write, read, seek, commit", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_test_gix_lock_1";
    cleanTree(alloc, base);
    mkdir(base);
    defer { cleanTree(alloc, base); }

    const res_path = "/tmp/cp_test_gix_lock_1/config";
    writeFileSync(res_path, "old = value\n");

    let lock = try File.acquireToUpdateResource(
        alloc,
        res_path,
        Fail.immediately(),
        null,
        SharedPermissions.umask(),
    );
    expect(lock.isActive()).toBe(true);
    expect(std.mem.eql(u8, lock.lockPath(), "/tmp/cp_test_gix_lock_1/config.lock")).toBe(true);
    expect(exists(lock.lockPath())).toBe(true);

    // Second acquire on same resource must fail immediately with AlreadyLocked
    expect(isLockErr(
        File.acquireToUpdateResource(alloc, res_path, Fail.immediately(), null, SharedPermissions.umask()),
        LockError.AlreadyLocked,
    )).toBe(true);

    try lock.writeAll("new = value\n");
    try lock.flush();

    // Seek back to start and read back what we wrote
    try lock.seek(SeekFrom.Start, 0);
    let rbuf: [32]u8 = undefined;
    const n = try lock.read(&rbuf);
    expect(std.mem.eql(u8, rbuf[0..n], "new = value\n")).toBe(true);

    const committed_path = try lock.commit();
    defer alloc.free(committed_path);
    expect(std.mem.eql(u8, committed_path, res_path)).toBe(true);
    expect(lock.isActive()).toBe(false);
    expect(exists("/tmp/cp_test_gix_lock_1/config.lock")).toBe(false);

    const content = readFileSync(res_path);
    expect(std.mem.eql(u8, content, "new = value\n")).toBe(true);
});

test("gix-lock rollback leaves original resource unchanged and cleans boundary dirs", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_test_gix_lock_2";
    cleanTree(alloc, base);
    mkdir(base);
    defer { cleanTree(alloc, base); }

    const nested_res = "/tmp/cp_test_gix_lock_2/a/b/ref";
    let lock = try File.acquireToUpdateResource(
        alloc,
        nested_res,
        Fail.immediately(),
        base,
        SharedPermissions.umask(),
    );
    try lock.writeAll("draft-data");
    expect(exists("/tmp/cp_test_gix_lock_2/a/b/ref.lock")).toBe(true);

    lock.rollback();
    expect(lock.isActive()).toBe(false);
    expect(exists("/tmp/cp_test_gix_lock_2/a/b/ref.lock")).toBe(false);
    expect(exists(nested_res)).toBe(false);
    expect(exists("/tmp/cp_test_gix_lock_2/a")).toBe(false);
    expect(exists(base)).toBe(true);
});

test("gix-lock marker hold vs File.close -> Marker.commit", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_test_gix_lock_3";
    cleanTree(alloc, base);
    mkdir(base);
    defer { cleanTree(alloc, base); }

    const res_path = "/tmp/cp_test_gix_lock_3/head";
    // Direct marker cannot be committed
    let marker = try Marker.acquireToHoldResource(
        alloc,
        res_path,
        Fail.immediately(),
        null,
        SharedPermissions.umask(),
    );
    expect(marker.isActive()).toBe(true);
    expect(marker.isCreatedFromFile()).toBe(false);
    expect(isLockErr(marker.commit(), LockError.NotCreatedFromFile)).toBe(true);
    marker.rollback();
    expect(exists("/tmp/cp_test_gix_lock_3/head.lock")).toBe(false);

    // File -> write -> close -> Marker -> commit succeeds
    let lock = try File.acquireToUpdateResource(
        alloc,
        res_path,
        Fail.immediately(),
        null,
        SharedPermissions.umask(),
    );
    try lock.writeAll("ref: refs/heads/main\n");
    let m2 = try lock.close();
    expect(lock.isActive()).toBe(false);
    expect(m2.isActive()).toBe(true);
    expect(m2.isCreatedFromFile()).toBe(true);

    const out = try m2.commit();
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, res_path)).toBe(true);
    const body = readFileSync(res_path);
    expect(std.mem.eql(u8, body, "ref: refs/heads/main\n")).toBe(true);
});

test("gix-lock symlink resolution and backoff failure policy", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_test_gix_lock_4";
    cleanTree(alloc, base);
    mkdir(base);
    defer { cleanTree(alloc, base); }

    const target = "/tmp/cp_test_gix_lock_4/real_target";
    const link = "/tmp/cp_test_gix_lock_4/sym_link";
    writeFileSync(target, "orig");
    * = symlinkCreate(alloc, "real_target", link);

    const resolved = resolveSymlink(alloc, link);
    defer alloc.free(resolved);
    expect(std.mem.eql(u8, resolved, target)).toBe(true);

    let lock = try File.acquire(
        alloc,
        link,
        Fail.afterDurationWithBackoff(DurationMs.fromMillis(10)),
        null,
        SharedPermissions.umask(),
        resolveSymlink,
    );
    expect(std.mem.eql(u8, lock.resourcePath(), target)).toBe(true);
    try lock.writeAll("updated-via-symlink");

    // Contended lock with short backoff times out with AlreadyLocked
    expect(isLockErr(
        File.acquireToUpdateResource(
            alloc,
            target,
            Fail.afterDurationWithBackoff(DurationMs.fromMillis(5)),
            null,
            SharedPermissions.umask(),
        ),
        LockError.AlreadyLocked,
    )).toBe(true);

    const out = try lock.commit();
    defer alloc.free(out);
    const body = readFileSync(target);
    expect(std.mem.eql(u8, body, "updated-via-symlink")).toBe(true);
});
