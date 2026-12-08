// Comprehensive tests for packages/async-fs (crates.io/async-fs@2.3.0)
const std = @import("std");
import {
    AsyncFsError,
    FileType,
    Permissions,
    Metadata,
    SeekFrom,
    OpenOptions,
    File,
    DirBuilder,
    ReadDir,
    readDir,
    canonicalize,
    copy,
    createDir,
    createDirAll,
    hardLink,
    metadata,
    symlinkMetadata,
    read,
    readToString,
    readLink,
    removeDir,
    removeDirAll,
    removeFile,
    rename,
    setPermissions,
    write,
    unixSymlink,
    exists,
    copyDirAll,
    walkDir,
    BufReader,
    BufWriter,
    symlink,
    lockExclusive,
    unlockFile,
    PermissionsExt,
    MetadataExt,
    writeAtomic,
    TempDir,
    TempFile,
} from "../../packages/async-fs/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testFileReadWriteSeekAndOptions(alloc: std.mem.Allocator, tmp: *TempDir): !void {
    const p1 = try tmp.childPath(alloc, "hello.txt");
    defer alloc.free(p1);

    try write(p1, "hello async-fs\nline2\n");
    try assertTrue(exists(p1));

    const content = try readToString(alloc, p1);
    defer alloc.free(content);
    try assertEqStr(content, "hello async-fs\nline2\n");

    // OpenOptions append + read + seek + setLen + sync
    let opts = OpenOptions.new();
    * = opts.read(true).write(true).append(true);
    let f = try File.openWithOptions(p1, opts);
    defer f.close();
    try f.writeAll("line3\n");
    try f.syncData();
    try f.syncAll();
    try f.rewind();

    const all = try f.readToString(alloc);
    defer alloc.free(all);
    try assertEqStr(all, "hello async-fs\nline2\nline3\n");

    // Positional pread / pwrite + advisory flock
    try lockExclusive(f);
    let pbuf: [5]u8 = undefined;
    const pn = try f.readAt(&pbuf, 6);
    try assertEqStr(pbuf[0..pn], "async");
    try unlockFile(f);

    // Truncate via setLen
    try f.setLen(5);
    const meta = try f.metadata();
    try assertTrue(meta.isFile());
    try assertTrue(meta.len() == 5);
    try assertTrue(MetadataExt.size(meta) == 5);
}

fn testBufferedIoAndAtomic(alloc: std.mem.Allocator, tmp: *TempDir): !void {
    const p = try tmp.childPath(alloc, "buffered.txt");
    defer alloc.free(p);

    let f_out = try File.create(p);
    let bw = try BufWriter.withCapacity(alloc, 64, f_out);
    defer bw.deinit(alloc);
    try bw.writeAll("alpha\nbeta\ngamma\n");
    try bw.flush();

    let f_in = try File.open(p);
    let br = try BufReader.withCapacity(alloc, 16, f_in);
    defer br.deinit(alloc);

    const l1 = (try br.readLineAlloc(alloc)).?;
    defer alloc.free(l1);
    try assertEqStr(l1, "alpha\n");

    const l2 = (try br.readLineAlloc(alloc)).?;
    defer alloc.free(l2);
    try assertEqStr(l2, "beta\n");

    const l3 = (try br.readLineAlloc(alloc)).?;
    defer alloc.free(l3);
    try assertEqStr(l3, "gamma\n");

    try assertTrue((try br.readLineAlloc(alloc)) == null);

    // Atomic write + TempFile persist
    const atomic_p = try tmp.childPath(alloc, "atomic.txt");
    defer alloc.free(atomic_p);
    try writeAtomic(alloc, atomic_p, "atomic-v1");
    const a_txt = try readToString(alloc, atomic_p);
    defer alloc.free(a_txt);
    try assertEqStr(a_txt, "atomic-v1");

    let tf = try TempFile.createIn(alloc, tmp.path(), "tf");
    defer tf.cleanup(alloc);
    try tf.file.writeAll("persisted-payload");
    const dst_p = try tmp.childPath(alloc, "persisted.txt");
    defer alloc.free(dst_p);
    try tf.persist(dst_p);
    const p_txt = try readToString(alloc, dst_p);
    defer alloc.free(p_txt);
    try assertEqStr(p_txt, "persisted-payload");
}

fn testDirsLinksCopyAndCanonicalize(alloc: std.mem.Allocator, tmp: *TempDir): !void {
    const sub = try tmp.childPath(alloc, "a/b/c");
    defer alloc.free(sub);
    let db = DirBuilder.new();
    * = db.recursive(true).mode(0o755);
    try db.create(sub);
    const sub_meta = try metadata(sub);
    try assertTrue(sub_meta.isDir());

    const f1 = try tmp.childPath(alloc, "a/b/c/data.bin");
    defer alloc.free(f1);
    try write(f1, "0123456789");

    const f2 = try tmp.childPath(alloc, "a/b/c/copy.bin");
    defer alloc.free(f2);
    const copied_bytes = try copy(f1, f2);
    try assertTrue(copied_bytes == 10);

    const hl = try tmp.childPath(alloc, "a/b/c/hard.bin");
    defer alloc.free(hl);
    try hardLink(f1, hl);
    const hl_meta = try metadata(hl);
    const f1_meta = try metadata(f1);
    try assertTrue(hl_meta.ino() == f1_meta.ino());

    const sl = try tmp.childPath(alloc, "a/b/sym.bin");
    defer alloc.free(sl);
    try symlink(f1, sl);
    const sl_meta = try symlinkMetadata(sl);
    try assertTrue(sl_meta.isSymlink());
    const link_target = try readLink(alloc, sl);
    defer alloc.free(link_target);
    try assertEqStr(link_target, f1);

    const canon = try canonicalize(alloc, sl);
    defer alloc.free(canon);
    try assertEqStr(canon, f1);

    // Permissions roundtrip
    let perm = PermissionsExt.fromMode(0o640);
    try assertTrue(!perm.readonly());
    try setPermissions(f2, perm);
    const f2_meta = try metadata(f2);
    try assertTrue((f2_meta.permissions().mode() & 0o777) == 0o640);

    // ReadDir + copyDirAll + walkDir
    let rd = try readDir(alloc, sub);
    defer rd.close(alloc);
    const entries = try rd.collectAll(alloc);
    defer {
        let i: usize = 0;
        while (i < entries.len) {
            entries[i].deinit(alloc);
            i += 1;
        }
        alloc.free(entries);
    }
    try assertTrue(entries.len == 3);

    const src_tree = try tmp.childPath(alloc, "a");
    defer alloc.free(src_tree);
    const dst_tree = try tmp.childPath(alloc, "a_copy");
    defer alloc.free(dst_tree);
    const n_copied = try copyDirAll(alloc, src_tree, dst_tree);
    try assertTrue(n_copied == 4);

    const walked = try walkDir(alloc, dst_tree);
    defer {
        for (p of walked) alloc.free(p);
        alloc.free(walked);
    }
    try assertTrue(walked.len >= 6);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let tmp = try TempDir.create(alloc, "cp_async_fs_test");
    defer tmp.cleanup(alloc);

    try testFileReadWriteSeekAndOptions(alloc, &tmp);
    try testBufferedIoAndAtomic(alloc, &tmp);
    try testDirsLinksCopyAndCanonicalize(alloc, &tmp);
    std.debug.print("PASS testPkgAsyncFs\n", .{});
}
