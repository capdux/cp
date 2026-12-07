// Tests for mkdirp-classic (npm/mkdirp-classic@0.5.3)
const std = @import("std");
import { isDirectory, exists, writeFileSync, remove, rmdir } from "cap:fs";
import { sync, mkdirP, mkdirp, Options, MkdirpError } from "mkdirp-classic";

let cb_called: bool = false;
let cb_had_err: bool = false;
let cb_had_made: bool = false;

fn testCallback(err: MkdirpError?, made: ([]u8)?) {
    cb_called = true;
    cb_had_err = err != null;
    cb_had_made = made != null;
    if (m := made) {
        std.heap.page_allocator.free(m);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_test_mkdirp_classic";
    const nested = "/tmp/cp_test_mkdirp_classic/a/b/c";
    const file_blocker = "/tmp/cp_test_mkdirp_classic/blocker.txt";

    // Clean any leftovers
    if (exists(file_blocker)) remove(file_blocker);
    if (exists(nested)) rmdir(nested);
    if (exists("/tmp/cp_test_mkdirp_classic/a/b")) rmdir("/tmp/cp_test_mkdirp_classic/a/b");
    if (exists("/tmp/cp_test_mkdirp_classic/a")) rmdir("/tmp/cp_test_mkdirp_classic/a");
    if (exists(base)) rmdir(base);

    // 1. Recursive creation returns first created directory
    const made1 = sync(alloc, nested, Options{}) catch |e| return e;
    try std.testing.expect(made1 != null);
    defer alloc.free(made1.?);
    try std.testing.expectEqualStrings(base, made1.?);
    try std.testing.expect(isDirectory(nested));

    // 2. Calling again on existing directory returns null
    const made2 = sync(alloc, nested, Options{}) catch |e| return e;
    try std.testing.expect(made2 == null);

    // 3. Existing regular file at path returns error
    writeFileSync(file_blocker, "hello");
    const err_res = sync(alloc, file_blocker, Options{});
    try std.testing.expectError(MkdirpError.NotDir, err_res);

    // 4. Callback wrapper works
    const cb_dir = "/tmp/cp_test_mkdirp_classic/cb_sub/leaf";
    cb_called = false;
    cb_had_err = false;
    cb_had_made = false;
    mkdirP(alloc, cb_dir, Options{ mode: 0o755 }, &testCallback);
    try std.testing.expect(cb_called);
    try std.testing.expect(!cb_had_err);
    try std.testing.expect(cb_had_made);
    try std.testing.expect(isDirectory(cb_dir));

    // 5. Alias mkdirp works with null callback
    mkdirp(alloc, cb_dir, Options{}, null);

    // Cleanup
    remove(file_blocker);
    rmdir(cb_dir);
    rmdir("/tmp/cp_test_mkdirp_classic/cb_sub");
    rmdir(nested);
    rmdir("/tmp/cp_test_mkdirp_classic/a/b");
    rmdir("/tmp/cp_test_mkdirp_classic/a");
    rmdir(base);
}
