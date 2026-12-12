// Tests for cap-primitives (crates.io/cap-primitives@4.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ambientAuthority,
    CapabilityRights,
    CapIoError,
    CapError,
    Duration,
    SystemTime,
    SystemClock,
    MonotonicClock,
    MockClock,
    UtcDateTime,
    Ipv4Addr,
    Ipv4Net,
    SocketAddr,
    Pool,
    PoolBuilder,
    PoolConnecter,
    resolveBeneathLexical,
    isWinReservedDeviceName,
    validateWinRelativePath,
    classifyWinSymlinkTarget,
    DirOptions,
    OpenOptions,
    Permissions,
    CapDirHandle,
    CapTempDir,
    writeAll,
    readToEnd,
    createDirAll,
    symlink,
    readLink,
    canonicalize,
    stat,
    copyWithOptions,
    CopyOptions,
    MemoryCapFs,
    CapFdTable,
    MountTable,
    ResolveFlags,
    evaluateOpenAt2,
    isProcMagicLink,
    Utf8PathBuf,
    diffPathsAlloc,
    FileLockTable,
    ByteRangeLock,
    DirSnapshot,
    computeDirDiff,
    XattrStore,
    XattrPolicy,
    formatModeString,
    applySymbolicMode,
    FileType,
    MemoryCursor,
    scanSparseRegions,
    classifyPosixSymlinkTarget,
} from "cap-primitives";

test("cap-primitives: path sandbox blocks escapes, absolute paths, and NUL bytes", () => {
    const allocator = std.testing.allocator;

    let ok = try resolveBeneathLexical(allocator, "a/b/../c/./file.txt");
    defer ok.deinit();
    expect(std.mem.eql(u8, ok.asSlice(), "a/c/file.txt"));
    expect(ok.depth == 3);

    expect(std.meta.isError(resolveBeneathLexical(allocator, "../outside")));
    expect(std.meta.isError(resolveBeneathLexical(allocator, "a/../../outside")));
    expect(std.meta.isError(resolveBeneathLexical(allocator, "/etc/passwd")));
    expect(std.meta.isError(resolveBeneathLexical(allocator, "bad\x00name")));

    expect(isWinReservedDeviceName("CON"));
    expect(isWinReservedDeviceName("nul.txt"));
    expect(isWinReservedDeviceName("COM1"));
    expect(!isWinReservedDeviceName("config.txt"));
    expect(std.meta.isError(validateWinRelativePath("sub/CON.txt")));
    expect(std.meta.isError(validateWinRelativePath("C:\\Windows\\System32")));
    expect(classifyWinSymlinkTarget("..\\..\\escape", 1) == .relative_escaping);
    expect(classifyPosixSymlinkTarget("../ok.txt", 1).isAllowed());
    expect(!classifyPosixSymlinkTarget("../../bad.txt", 1).isAllowed());
});

test("cap-primitives: Network Pool CIDR/port capability enforcement", () => {
    const allocator = std.testing.allocator;
    const auth = ambientAuthority();

    let builder = PoolBuilder.init(allocator, auth);
    try builder.allowCidrV4PortRange("10.0.0.0/24", 8000, 8100);
    try builder.allowSocketV4("127.0.0.1:443");
    let pool = builder.build();
    defer pool.deinit();

    expect(pool.allows(SocketAddr.initV4(10, 0, 0, 42, 8080)));
    expect(!pool.allows(SocketAddr.initV4(10, 0, 0, 42, 9000)));
    expect(!pool.allows(SocketAddr.initV4(10, 0, 1, 1, 8080)));
    expect(pool.allows(SocketAddr.initV4(127, 0, 0, 1, 443)));

    let conn = try PoolConnecter.fromPool(allocator, &pool, .tcp);
    defer conn.deinit();
    try conn.checkConnect(SocketAddr.initV4(10, 0, 0, 5, 8000), .tcp);
    expect(std.meta.isError(conn.checkConnect(SocketAddr.initV4(10, 0, 0, 5, 8000), .udp)));
});

test("cap-primitives: MemoryCapFs symlink expansion, loop detection, and rights attenuation", () => {
    const allocator = std.testing.allocator;
    let vfs = try MemoryCapFs.init(allocator);
    defer vfs.deinit();

    const root = vfs.rootCap();
    try vfs.createDirAll(root, "app/data", DirOptions.init());
    try vfs.writeFile(root, "app/data/hello.txt", "capability-safe");
    try vfs.createSymlink(root, "data/hello.txt", "app/link.txt");

    const content = try vfs.readFile(allocator, root, "app/link.txt");
    defer allocator.free(content);
    expect(std.mem.eql(u8, content, "capability-safe"));

    // Inject escaping symlink and verify rejection
    try vfs.injectRawSymlinkForTest(root, "/etc/passwd", "app/escape_abs");
    expect(std.meta.isError(vfs.readFile(allocator, root, "app/escape_abs")));

    // Inject symlink cycle and verify SymlinkLoop
    try vfs.createSymlink(root, "b", "app/a");
    try vfs.createSymlink(root, "a", "app/b");
    expect(std.meta.isError(vfs.readFile(allocator, root, "app/a")));

    // Attenuated read-only capability cannot write
    const ro = root.attenuate(CapabilityRights.readOnly());
    expect(std.meta.isError(vfs.writeFile(ro, "app/new.txt", "fail")));
});

test("cap-primitives: Real POSIX CapDirHandle + CapTempDir + openat2 + snapshot diff", () => {
    const allocator = std.testing.allocator;
    const auth = ambientAuthority();

    let tmp_root = try CapDirHandle.openAmbient("/tmp", auth);
    defer tmp_root.close();

    let sandbox = try CapTempDir.createIn(allocator, tmp_root, "cp_cap_prim_");
    defer sandbox.deinit();

    const dir = sandbox.handle();
    try createDirAll(allocator, dir, "sub/nested", DirOptions.init());
    try writeAll(allocator, dir, "sub/nested/msg.txt", "hello cap-primitives");
    try symlink(allocator, "nested/msg.txt", dir, "sub/sym.txt");

    const data = try readToEnd(allocator, dir, "sub/sym.txt", 4096);
    defer allocator.free(data);
    expect(std.mem.eql(u8, data, "hello cap-primitives"));

    const canon = try canonicalize(allocator, dir, "sub/./sym.txt");
    defer allocator.free(canon);
    expect(std.mem.eql(u8, canon, "sub/nested/msg.txt"));

    const link_target = try readLink(allocator, dir, "sub/sym.txt");
    defer allocator.free(link_target);
    expect(std.mem.eql(u8, link_target, "nested/msg.txt"));

    // Escape rejected on real directory
    expect(std.meta.isError(readToEnd(allocator, dir, "../../etc/passwd", 4096)));

    // Snapshot & diff
    let snap1 = try DirSnapshot.capture(allocator, dir, ".", true);
    defer snap1.deinit();

    const cp_stats = try copyWithOptions(allocator, dir, "sub/nested/msg.txt", dir, "sub/copied.txt", CopyOptions.defaultOptions());
    expect(cp_stats.bytes_copied == 20);

    let snap2 = try DirSnapshot.capture(allocator, dir, ".", true);
    defer snap2.deinit();

    let diff = try computeDirDiff(allocator, &snap1, &snap2);
    defer diff.deinit();
    expect(diff.len() == 1);

    // openat2 resolver + magiclink detection
    let mounts = MountTable.init(allocator);
    defer mounts.deinit();
    try mounts.addMount("/", "ext4", 1, false);
    try mounts.addMount("/proc", "proc", 2, false);
    expect(isProcMagicLink("/proc/self/fd/3"));

    let eval = try evaluateOpenAt2(allocator, "/srv", "a/b/../c", OpenOptions.readOnly(), ResolveFlags.beneathDefault(), &mounts);
    defer eval.deinit();
    expect(std.mem.eql(u8, eval.resolvedPath(), "a/c"));
});

test("cap-primitives: clocks, fd_table, locks, xattr, permissions, and sparse IO", () => {
    const allocator = std.testing.allocator;
    const auth = ambientAuthority();

    const sys_clk = SystemClock.init(auth);
    const mono_clk = MonotonicClock.init(auth);
    const t0 = mono_clk.now();
    const t1 = mono_clk.now();
    expect(t1.durationSince(t0).asNanos() >= 0);
    expect(sys_clk.now().toUnixNanos() > 0);

    let mock = MockClock.init(1700000000, 100);
    mock.advance(Duration.fromSecs(60));
    const utc = UtcDateTime.fromSystemTime(mock.systemNow());
    expect(utc.year == 2023);

    // FdTable attenuation
    let fds = CapFdTable.init(allocator, 32);
    defer fds.deinit();
    const pre = try fds.addPreopenDir("/", 1, CapabilityRights.readOnly(), CapabilityRights.readOnly());
    expect(std.meta.isError(fds.insertDerived(pre, 2, FileType.file(), OpenOptions.writeCreate())));
    const f1 = try fds.insertDerived(pre, 2, FileType.file(), OpenOptions.readOnly());
    try fds.close(f1);
    try fds.close(pre);
    expect(fds.activeLeaks() == 0);

    // Locks
    let locks = FileLockTable.init(allocator);
    defer locks.deinit();
    try locks.tryLock(.{ .inode = 10, .owner_id = 1, .kind = .exclusive, .start = 0, .len = 100 });
    expect(std.meta.isError(locks.tryLock(.{ .inode = 10, .owner_id = 2, .kind = .shared, .start = 50, .len = 10 })));
    * = locks.releaseAllForOwner(1);
    expect(locks.count() == 0);

    // Xattr
    let xattrs = XattrStore.init(allocator, XattrPolicy.unprivilegedDefault());
    defer xattrs.deinit();
    try xattrs.set(10, "user.tag", "v1", .create_only);
    expect(std.mem.eql(u8, try xattrs.get(10, "user.tag"), "v1"));
    expect(std.meta.isError(xattrs.set(10, "security.selinux", "x", .create_or_replace)));

    // Permissions & UTF-8 paths
    const perms = try applySymbolicMode(Permissions.fromMode(0o644), "u+x,o-r");
    const mode_str = formatModeString(FileType.file(), perms);
    expect(std.mem.eql(u8, &mode_str, "-rwxr-----"));

    let pb = try Utf8PathBuf.fromSlice(allocator, "dir/file.txt");
    defer pb.deinit();
    * = try pb.setExtension("md");
    expect(pb.eqlSlice("dir/file.md"));

    const rel = try diffPathsAlloc(allocator, "/a/b/c", "/a/d/e");
    defer allocator.free(rel);
    expect(std.mem.eql(u8, rel, "../../d/e"));

    // Cursor & sparse scan
    let cur = MemoryCursor.init(allocator);
    defer cur.deinit();
    * = try cur.write("HDR");
    * = try cur.pwrite("END", 200);
    let regions = try scanSparseRegions(allocator, cur.asSlice(), 64);
    defer regions.deinit(allocator);
    expect(regions.items.len == 3);
});
