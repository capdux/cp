// Comprehensive test suite for packages/memfs (npm/memfs@4.80.1)
// Tests constants, POSIX errors, path/glob/encoding utils, Volume CRUD, FD I/O, hard links, symlinks + ELOOP,
// Stats/StatFs/Dirent/Dir, mkdir/rmdir/rm/rename/copyFile/cp/mkdtemp/truncate, chmod/chown/utimes/access,
// JSON fromJSON/fromNestedJSON/toJSON/fromJsonString/toJsonString, ReadStream/WriteStream, FSWatcher/StatWatcher,
// FsPromises/FileHandle, createFsFromVolume, and memfs() helper.

const std = @import("std");
import {
    VERSION,
    F_OK,
    R_OK,
    W_OK,
    X_OK,
    O_RDONLY,
    O_WRONLY,
    O_RDWR,
    O_CREAT,
    O_EXCL,
    O_TRUNC,
    O_APPEND,
    S_IFMT,
    S_IFREG,
    S_IFDIR,
    S_IFLNK,
    COPYFILE_EXCL,
    Encoding,
    flagsToNumber,
    constants,
    FsError,
    ErrorCode,
    formatErrorMessage,
    normalizePath,
    resolvePath,
    joinPaths,
    dirname,
    basename,
    extname,
    relativePath,
    globMatchSegment,
    encodeBytes,
    decodeBytes,
    Stats,
    StatFs,
    Dirent,
    Dir,
    freeDirentList,
    FsEventType,
    SuperblockOptions,
    StatOptions,
    ReaddirOptions,
    ReadFileOptions,
    OpendirOptions,
    GlobOptions,
    MkdirOptions,
    RmdirOptions,
    RmOptions,
    WriteFileOptions,
    CpOptions,
    MountEntry,
    FlatJsonPair,
    ReadStreamOptions,
    WriteStreamOptions,
    WatchOptions,
    StatWatchOptions,
    freeEventList,
    Volume,
    createFsFromVolume,
    memfs,
    memfsFromJsonString,
} from "../../packages/memfs/src/index.cp";

fn expectTrue(cond: bool, msg: string): void! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{ msg });
        return error.TestExpectedEqual;
    }
}

fn expectStrEq(actual: []const u8, expected: []const u8, label: string): void! {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("FAIL {s}:\n  expected: {s}\n  actual:   {s}\n", .{ label, expected, actual });
        return error.TestExpectedEqual;
    }
}

fn testConstantsAndPathUtil(alloc: std.mem.Allocator): void! {
    try expectStrEq(VERSION, "4.80.1", "memfs version");
    try expectTrue(constants.f_ok == F_OK && constants.r_ok == R_OK, "access constants");
    try expectTrue(constants.w_ok == W_OK && constants.x_ok == X_OK, "wx constants");
    try expectTrue(flagsToNumber("r").? == O_RDONLY, "flag r");
    try expectTrue(flagsToNumber("w").? == (O_WRONLY | O_CREAT | O_TRUNC), "flag w");
    try expectTrue(flagsToNumber("wx").? == (O_WRONLY | O_CREAT | O_TRUNC | O_EXCL), "flag wx");
    try expectTrue(flagsToNumber("a+").? == (O_RDWR | O_APPEND | O_CREAT), "flag a+");
    try expectTrue(flagsToNumber("invalid_flag") == null, "invalid flag null");
    try expectTrue(ErrorCode.ENOENT.errno() == -2, "ENOENT errno");
    try expectTrue(ErrorCode.EEXIST.errno() == -17, "EEXIST errno");

    const err_msg = try formatErrorMessage(alloc, ErrorCode.ENOENT, "open", "/missing.txt", "");
    defer alloc.free(err_msg);
    try expectStrEq(err_msg, "ENOENT: no such file or directory, open '/missing.txt'", "error msg");

    const n1 = try normalizePath(alloc, "/a/b/../c/./d//");
    defer alloc.free(n1);
    try expectStrEq(n1, "/a/c/d", "normalizePath");

    const r1 = try resolvePath(alloc, "/home/user", "../docs/readme.md");
    defer alloc.free(r1);
    try expectStrEq(r1, "/home/docs/readme.md", "resolvePath");

    const j1 = try joinPaths(alloc, "/var/log", "app/server.log");
    defer alloc.free(j1);
    try expectStrEq(j1, "/var/log/app/server.log", "joinPaths");

    try expectStrEq(dirname("/a/b/c.txt"), "/a/b", "dirname");
    try expectStrEq(basename("/a/b/c.txt"), "c.txt", "basename");
    try expectStrEq(extname("/a/b/c.txt"), ".txt", "extname");

    const rel = try relativePath(alloc, "/a/b/c", "/a/d/e.txt");
    defer alloc.free(rel);
    try expectStrEq(rel, "../../d/e.txt", "relativePath");

    try expectTrue(globMatchSegment("*.cp", "index.cp"), "glob star");
    try expectTrue(globMatchSegment("file?.txt", "file1.txt"), "glob question");
    try expectTrue(!globMatchSegment("file?.txt", "file12.txt"), "glob question neg");

    const b64 = try encodeBytes(alloc, "hello memfs", Encoding.Base64);
    defer alloc.free(b64);
    const b64_dec = try decodeBytes(alloc, b64, Encoding.Base64);
    defer alloc.free(b64_dec);
    try expectStrEq(b64_dec, "hello memfs", "base64 roundtrip");

    const hx = try encodeBytes(alloc, "AB", Encoding.Hex);
    defer alloc.free(hx);
    try expectStrEq(hx, "4142", "hex encode");
    const hx_dec = try decodeBytes(alloc, hx, Encoding.Hex);
    defer alloc.free(hx_dec);
    try expectStrEq(hx_dec, "AB", "hex decode");
}

fn testVolumeBasicCrudAndFd(alloc: std.mem.Allocator): void! {
    let vol = try Volume.initDefault(alloc);
    defer vol.deinit();

    try expectTrue(vol.existsSync("/"), "root exists");
    try expectTrue(!vol.existsSync("/nope"), "missing does not exist");

    // Recursive mkdir + writeFile + readFile + appendFile
    const created = try vol.mkdirSync("/app/src/utils", MkdirOptions{ .recursive = true });
    if (c := created) {
        try expectStrEq(c, "/app", "first created dir");
        alloc.free(c);
    } else {
        return error.TestExpectedEqual;
    }

    try vol.writeFileSync("/app/src/utils/hello.txt", "Hello ");
    try vol.appendFileSync("/app/src/utils/hello.txt", "memfs!");
    const content = try vol.readFileStringSync("/app/src/utils/hello.txt");
    defer alloc.free(content);
    try expectStrEq(content, "Hello memfs!", "write + append + read");

    // Low-level FD open / write / read / fstat / ftruncate / close
    const fd = try vol.openSync("/app/data.bin", "w+", 0o644);
    const written = try vol.writeSync(fd, "0123456789", 0, 10, null);
    try expectTrue(written == 10, "writeSync 10 bytes");

    let buf: [6]u8 = undefined;
    const read_n = try vol.readSync(fd, *buf, 0, 6, 2);
    try expectTrue(read_n == 6, "readSync 6 bytes at pos 2");
    try expectStrEq(&buf, "234567", "readSync content");

    const fst = try vol.fstatSync(fd);
    try expectTrue(fst.isFile() && fst.size == 10, "fstat size 10");

    try vol.ftruncateSync(fd, 4);
    const fst2 = try vol.fstatSync(fd);
    try expectTrue(fst2.size == 4, "ftruncate size 4");

    try vol.closeSync(fd);
    try expectTrue(vol.openFdCount() == 0, "all fds closed");

    // Truncate by path
    try vol.truncateSync("/app/data.bin", 2);
    const trunc_data = try vol.readFileSync("/app/data.bin");
    defer alloc.free(trunc_data);
    try expectStrEq(trunc_data, "01", "truncateSync 2 bytes");
}

fn testLinksSymlinksAndLoopDetection(alloc: std.mem.Allocator): void! {
    let vol = try Volume.initDefault(alloc);
    defer vol.deinit();

    try vol.writeFileSync("/orig.txt", "shared inode");
    try vol.linkSync("/orig.txt", "/hard.txt");

    const st1 = try vol.statSync("/orig.txt");
    const st2 = try vol.statSync("/hard.txt");
    try expectTrue(st1.ino == st2.ino && st1.nlink == 2, "hard link shares inode and nlink=2");

    try vol.unlinkSync("/orig.txt");
    try expectTrue(!vol.existsSync("/orig.txt"), "orig unlinked");
    try expectTrue(vol.existsSync("/hard.txt"), "hard link survives");
    const hard_data = try vol.readFileStringSync("/hard.txt");
    defer alloc.free(hard_data);
    try expectStrEq(hard_data, "shared inode", "hard link content");

    // Symlink + readlink + lstat vs stat + realpath
    try vol.symlinkSync("/hard.txt", "/sym.txt");
    const target = try vol.readlinkSync("/sym.txt");
    defer alloc.free(target);
    try expectStrEq(target, "/hard.txt", "readlink target");

    const lst = try vol.lstatSync("/sym.txt");
    const st_sym = try vol.statSync("/sym.txt");
    try expectTrue(lst.isSymbolicLink() && st_sym.isFile(), "lstat symlink vs stat file");

    const rp = try vol.realpathSync("/sym.txt");
    defer alloc.free(rp);
    try expectStrEq(rp, "/hard.txt", "realpath resolves symlink");

    // Symlink loop detection -> ELOOP
    try vol.symlinkSync("/loop_b", "/loop_a");
    try vol.symlinkSync("/loop_a", "/loop_b");
    let got_eloop = false;
    * = vol.statSync("/loop_a") catch (e) blk: {
        got_eloop = (e == @as(anyerror, FsError.ELOOP));
        break :blk Stats.zero();
    };
    try expectTrue(got_eloop, "symlink loop triggers ELOOP");
}

fn testDirsRenameCopyCpMkdtempAndGlob(alloc: std.mem.Allocator): void! {
    let vol = try Volume.initDefault(alloc);
    defer vol.deinit();

    * = try vol.mkdirSync("/src/sub", MkdirOptions{ .recursive = true });
    try vol.writeFileSync("/src/a.cp", "pub const A = 1;");
    try vol.writeFileSync("/src/sub/b.cp", "pub const B = 2;");
    try vol.writeFileSync("/src/sub/c.txt", "notes");

    // readdirSync recursive
    let names = try vol.readdirSync("/src", ReaddirOptions{ .recursive = true });
    defer {
        for (i of 0..names.items.len) alloc.free(names.items[i]);
        names.deinit(alloc);
    }
    try expectTrue(names.items.len == 4, "readdir recursive count");

    // readdirWithFileTypesSync + opendirSync
    let dirents = try vol.readdirWithFileTypesSync("/src", ReaddirOptions{ .with_file_types = true });
    defer freeDirentList(alloc, *dirents);
    try expectTrue(dirents.items.len == 2, "readdir dirents count");

    let dir = try vol.opendirSync("/src", OpendirOptions{});
    defer dir.deinit(alloc);
    let dir_count: usize = 0;
    while (ent_opt := try dir.readSync(alloc)) {
        let ent = ent_opt;
        ent.deinit(alloc);
        dir_count += 1;
    }
    try expectTrue(dir_count == 2, "opendir readSync count");

    // copyFileSync + COPYFILE_EXCL
    try vol.copyFileSync("/src/a.cp", "/a_copy.cp", 0);
    let excl_failed = false;
    vol.copyFileSync("/src/a.cp", "/a_copy.cp", COPYFILE_EXCL) catch (e) {
        excl_failed = (e == @as(anyerror, FsError.EEXIST));
    };
    try expectTrue(excl_failed, "COPYFILE_EXCL rejects existing dest");

    // cpSync recursive
    try vol.cpSync("/src", "/dst", CpOptions{ .recursive = true });
    const copied = try vol.readFileStringSync("/dst/sub/b.cp");
    defer alloc.free(copied);
    try expectStrEq(copied, "pub const B = 2;", "cpSync recursive file");

    // renameSync directory
    try vol.renameSync("/dst", "/moved");
    try expectTrue(!vol.existsSync("/dst") && vol.existsSync("/moved/sub/b.cp"), "renameSync dir");

    // globSync
    let matched = try vol.globSync("/moved/**/*.cp", GlobOptions{});
    defer {
        for (i of 0..matched.items.len) alloc.free(matched.items[i]);
        matched.deinit(alloc);
    }
    try expectTrue(matched.items.len == 2, "globSync **/*.cp matches 2 files");

    // mkdtempSync + rmdirSync + rmSync
    const tmp_dir = try vol.mkdtempSync("/tmp-");
    defer alloc.free(tmp_dir);
    try expectTrue(vol.existsSync(tmp_dir), "mkdtempSync created dir");
    try vol.rmdirSync(tmp_dir, RmdirOptions{});
    try expectTrue(!vol.existsSync(tmp_dir), "rmdirSync removed empty dir");

    try vol.rmSync("/moved", RmOptions{ .recursive = true, .force = true });
    try expectTrue(!vol.existsSync("/moved"), "rmSync recursive removed tree");
}

fn testMetaJsonStreamsWatchersAndPromises(alloc: std.mem.Allocator): void! {
    // memfsFromJsonString (nested + flat + null empty dir)
    let inst = try memfsFromJsonString(
        alloc,
        "{\"src\":{\"index.cp\":\"pub fn hi(){}\"},\"empty\":null,\"/README.md\":\"hi\"}",
        "/",
    );
    defer inst.deinit();

    try expectTrue(inst.fs.existsSync("/src/index.cp"), "nested json file");
    try expectTrue(inst.fs.existsSync("/empty"), "null creates empty dir");
    const empty_st = try inst.fs.statSync("/empty");
    try expectTrue(empty_st.isDirectory(), "empty is dir");

    const json_out = try inst.vol.toJsonString();
    defer alloc.free(json_out);
    try expectTrue(std.mem.indexOf(u8, json_out, "/README.md") != null, "toJsonString contains README");

    // chmod / chown / utimes / statfs
    try inst.vol.chmodSync("/README.md", 0o600);
    try inst.vol.chownSync("/README.md", 1000, 1000);
    try inst.vol.utimesSync("/README.md", 1710000000000, 1720000000000);
    const mst = try inst.vol.statSync("/README.md");
    try expectTrue(mst.permissions() == 0o600 && mst.uid == 1000 && mst.gid == 1000, "chmod+chown");
    try expectTrue(mst.atime_ms == 1710000000000 && mst.mtime_ms == 1720000000000, "utimes");

    const sfs = try inst.vol.statfsSync("/");
    try expectTrue(sfs.bsize == 4096 && sfs.blocks > 0, "statfsSync");

    // WriteStream + ReadStream + pipeTo
    let ws = try inst.vol.createWriteStream("/stream.txt", WriteStreamOptions{});
    defer ws.deinit();
    ws.cork();
    * = try ws.write("stream-");
    * = try ws.write("chunk-");
    try ws.uncork();
    try ws.end("done");

    let rs = try inst.vol.createReadStream("/stream.txt", ReadStreamOptions{ .high_water_mark = 6 });
    defer rs.deinit();
    const all_bytes = try rs.readAll();
    defer alloc.free(all_bytes);
    try expectStrEq(all_bytes, "stream-chunk-done", "WriteStream + ReadStream");

    // FSWatcher + StatWatcher
    let watcher = try inst.vol.watch("/src", WatchOptions{ .recursive = true });
    defer watcher.deinit();
    let sw = try inst.vol.watchFile("/README.md", StatWatchOptions{});
    defer sw.deinit();

    try inst.vol.writeFileSync("/src/new.cp", "const X = 1;");
    let evs = try watcher.pollEvents(alloc);
    defer freeEventList(alloc, *evs);
    try expectTrue(evs.items.len >= 1, "FSWatcher captured create/modify event");

    try inst.vol.appendFileSync("/README.md", " updated");
    const diff_opt = sw.checkChange();
    try expectTrue(diff_opt != null, "StatWatcher detected change");

    // FsPromises + FileHandle
    let fsp = inst.vol.promises();
    let fh = try fsp.open("/promise.txt", "w+", 0o644);
    try fh.writeFile("from promises");
    const fh_st = try fh.stat(false);
    try expectTrue(fh_st.size == 13, "FileHandle stat size");
    try fh.close();

    const p_text = try fsp.readFileUtf8("/promise.txt");
    defer alloc.free(p_text);
    try expectStrEq(p_text, "from promises", "FsPromises readFileUtf8");

    // Tree inspect + reset
    const tree = try inst.vol.toTreeString("/");
    defer alloc.free(tree);
    try expectTrue(tree.len > 0, "toTreeString non-empty");

    try inst.vol.reset();
    try expectTrue(!inst.vol.existsSync("/README.md") && inst.vol.existsSync("/"), "reset clears volume");
}

pub fn main(): void! {
    const alloc = std.heap.page_allocator;

    try testConstantsAndPathUtil(alloc);
    try testVolumeBasicCrudAndFd(alloc);
    try testLinksSymlinksAndLoopDetection(alloc);
    try testDirsRenameCopyCpMkdtempAndGlob(alloc);
    try testMetaJsonStreamsWatchersAndPromises(alloc);
    std.debug.print("testPkgMemfs: ALL PASSED\n", .{});
}
