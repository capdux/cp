import { FileList, basedir, escapeRegExpChars, isDefaultIgnored } from "filelist";
import { mkdir, writeFileSync, remove, rmdir, exists } from "cap:fs";
const std = @import("std");

fn excludeTmp(name: []const u8): bool {
    return std.mem.endsWith(u8, name, ".tmp");
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const esc = try escapeRegExpChars(allocator, "a.b*c?");
    defer allocator.free(esc);
    if (!std.mem.eql(u8, esc, "a\\.b\\*c\\?")) return error.BadEscape;

    const bd1 = try basedir(allocator, "/test/**");
    defer allocator.free(bd1);
    if (!std.mem.eql(u8, bd1, "/test")) return error.BadBasedir1;

    const bd2 = try basedir(allocator, "*.js");
    defer allocator.free(bd2);
    if (!std.mem.eql(u8, bd2, ".")) return error.BadBasedir2;

    if (!isDefaultIgnored("src/foo.bak")) return error.ExpectedBakIgnored;
    if (!isDefaultIgnored(".git/HEAD")) return error.ExpectedGitIgnored;
    if (isDefaultIgnored("src/index.cp")) return error.ExpectedCpNotIgnored;

    const dir = "/tmp/cp_test_filelist_dir";
    if (!exists(dir)) mkdir(dir);
    writeFileSync("/tmp/cp_test_filelist_dir/a.txt", "a");
    writeFileSync("/tmp/cp_test_filelist_dir/b.txt", "b");
    writeFileSync("/tmp/cp_test_filelist_dir/c.bak", "c");
    writeFileSync("/tmp/cp_test_filelist_dir/d.tmp", "d");
    defer {
        if (exists("/tmp/cp_test_filelist_dir/a.txt")) remove("/tmp/cp_test_filelist_dir/a.txt");
        if (exists("/tmp/cp_test_filelist_dir/b.txt")) remove("/tmp/cp_test_filelist_dir/b.txt");
        if (exists("/tmp/cp_test_filelist_dir/c.bak")) remove("/tmp/cp_test_filelist_dir/c.bak");
        if (exists("/tmp/cp_test_filelist_dir/d.tmp")) remove("/tmp/cp_test_filelist_dir/d.tmp");
        if (exists(dir)) rmdir(dir);
    }

    let fl = FileList.init(allocator);
    defer fl.deinit();
    try fl.include("/tmp/cp_test_filelist_dir/*");
    try fl.exclude("b.txt");
    try fl.excludeFunc(excludeTmp);

    const arr = try fl.toArray();
    if (arr.len != 1) return error.ExpectedOneFile;
    if (!std.mem.eql(u8, arr[0], "/tmp/cp_test_filelist_dir/a.txt")) return error.ExpectedATxt;

    let cloned = try fl.clone(allocator);
    defer cloned.deinit();
    if ((try cloned.length()) != 1) return error.ExpectedClonedOne;
}
