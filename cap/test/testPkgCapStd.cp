// Tests for cap-std (crates.io/cap-std@4.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ambientAuthority,
    CapabilityRights,
    Dir,
    File,
    Utf8Dir,
    CapPool,
    SocketAddr,
    Ipv4Addr,
    Ipv4Net,
    IpNet,
    TcpBinder,
    TcpConnecter,
    UdpSocket,
    UnixStream,
    UnixDatagram,
    UnixFramedChannel,
    Stopwatch,
    newMonotonicClock,
    createTempSubdir,
    atomicWriteFile,
    dirDiskUsage,
    copyDirTree,
    CopyOptions,
    planDirSync,
    executeDirSync,
    SyncOptions,
    DirKvStore,
    RollingLogWriter,
    RollingLogConfig,
    DirManifest,
    DirLockFile,
    CapConfigDoc,
    NetPolicyRouter,
    SandboxEnv,
    SystemTime,
    NetProtocol,
} from "cap-std";

test("cap-std: Dir, Utf8Dir, File, atomic write, disk usage, and escape prevention", () => {
    const allocator = std.testing.allocator;
    const auth = ambientAuthority();

    let tmp_dir = try Dir.openAmbientDir(allocator, "/tmp", auth);
    defer tmp_dir.close();

    let sub_tmp = try createTempSubdir(allocator, tmp_dir, "cp_cap_std_");
    defer sub_tmp.deinit();

    const dir = Dir.fromHandle(allocator, sub_tmp.handle());
    try dir.createDirAll("docs/sub");
    try dir.write("docs/hello.txt", "hello cap-std");
    try atomicWriteFile(allocator, dir, "docs/sub/atomic.txt", "atomic payload");

    const read_back = try dir.readToString("docs/hello.txt");
    defer allocator.free(read_back);
    expect(std.mem.eql(u8, read_back, "hello cap-std"));

    // Escape rejected
    expect(std.meta.isError(dir.read("../etc/passwd")));
    expect(std.meta.isError(dir.open("/etc/passwd")));

    // Utf8Dir wrapper
    const udir = Utf8Dir.fromDir(dir);
    expect(udir.isFile("docs/hello.txt"));
    expect(udir.isDir("docs/sub"));

    // Disk usage
    const usage = try dirDiskUsage(allocator, dir, ".");
    expect(usage.file_count == 2);
    expect(usage.total_bytes == 13 + 14);

    // DirManifest build + serialize + parse + verify
    let manifest = try DirManifest.buildFromDir(allocator, dir, ".");
    defer manifest.deinit();
    expect(manifest.len() == 2);
    const serialized = try manifest.serializeAlloc(allocator);
    defer allocator.free(serialized);
    let parsed = try DirManifest.parse(allocator, serialized);
    defer parsed.deinit();
    const report = try parsed.verifyAgainst(allocator, dir);
    expect(report.isClean());
    expect(report.verified_ok == 2);
});

test("cap-std: CapPool TCP & UDP loopback + NetPolicyRouter + UnixStream pair", () => {
    const allocator = std.testing.allocator;
    const auth = ambientAuthority();

    let pool = CapPool.init(allocator);
    defer pool.deinit();
    try pool.insertIpNetPortAny(.{ .v4 = try Ipv4Net.init(Ipv4Addr.localhost(), 8) }, auth);

    // Unauthorized external address rejected
    expect(std.meta.isError(pool.connectTcpStream(SocketAddr.initV4(8, 8, 8, 8, 53))));

    // Authorized loopback UDP bind + sendTo + recvFrom
    let server_udp = try pool.bindUdpSocket(SocketAddr.initV4(127, 0, 0, 1, 0));
    defer server_udp.close();
    const server_addr = try server_udp.localAddr();

    let client_udp = try pool.bindUdpSocket(SocketAddr.initV4(127, 0, 0, 1, 0));
    defer client_udp.close();

    const sent = try pool.sendToUdpSocket(&client_udp, "ping-cap-std", server_addr);
    expect(sent == 12);

    let rbuf: [64]u8 = undefined;
    const recvd = try server_udp.recvFrom(&rbuf);
    expect(recvd.bytes_read == 12);
    expect(std.mem.eql(u8, rbuf[0..recvd.bytes_read], "ping-cap-std"));

    // Authorized loopback TCP listener + client via TcpBinder/TcpConnecter
    const binder = try TcpBinder.fromPool(&pool, SocketAddr.initV4(127, 0, 0, 1, 0), 16);
    let listener = try binder.bind();
    defer listener.close();
    const listen_addr = try listener.localAddr();

    const connecter = try TcpConnecter.fromPool(&pool, listen_addr);
    let client_tcp = try connecter.connect();
    defer client_tcp.close();
    let accepted = try listener.accept();
    defer accepted.stream.close();

    try client_tcp.writeAll("hello-tcp");
    let tbuf: [16]u8 = undefined;
    try accepted.stream.readExact(tbuf[0..9]);
    expect(std.mem.eql(u8, tbuf[0..9], "hello-tcp"));

    // UnixStream pair + UnixFramedChannel
    let upair = try UnixStream.pair();
    let ch_a = UnixFramedChannel.init(upair.a, 1024);
    defer ch_a.close();
    let ch_b = UnixFramedChannel.init(upair.b, 1024);
    defer ch_b.close();

    try ch_a.sendFrame("unix-frame-payload");
    const frame = try ch_b.recvFrameAlloc(allocator);
    defer allocator.free(frame);
    expect(std.mem.eql(u8, frame, "unix-frame-payload"));

    // NetPolicyRouter
    let router = NetPolicyRouter.init(allocator);
    defer router.deinit();
    try router.allowCidrV4(10, "10.0.0.0/8", 80, 443, .tcp);
    try router.denyCidrV4(5, "10.1.0.0/16", 80, 443, .tcp);
    expect(router.evaluate(SocketAddr.initV4(10, 2, 0, 1, 443), .tcp).allowed);
    expect(!router.evaluate(SocketAddr.initV4(10, 1, 0, 1, 443), .tcp).allowed);
});

test("cap-std: DirKvStore, RollingLogWriter, DirLockFile, CapConfigDoc, DirSync, and SandboxEnv", () => {
    const allocator = std.testing.allocator;
    const auth = ambientAuthority();

    let tmp_dir = try Dir.openAmbientDir(allocator, "/tmp", auth);
    defer tmp_dir.close();

    let sub_tmp = try createTempSubdir(allocator, tmp_dir, "cp_cap_std_ext_");
    defer sub_tmp.deinit();

    const root = Dir.fromHandle(allocator, sub_tmp.handle());
    try root.createDir("kv");
    try root.createDir("logs");
    try root.createDir("src_tree");
    try root.createDir("dst_tree");

    // KV Store
    let kv_dir = try root.openDir("kv");
    defer kv_dir.close();
    let kv = DirKvStore.init(allocator, kv_dir);
    try kv.put("session_1", "active");
    expect(std.meta.isError(kv.put("../escape", "bad")));
    const v = (try kv.getAlloc(allocator, "session_1")).?;
    defer allocator.free(v);
    expect(std.mem.eql(u8, v, "active"));

    // RollingLogWriter
    let log_dir = try root.openDir("logs");
    defer log_dir.close();
    let logger = try RollingLogWriter.init(allocator, log_dir, RollingLogConfig.init("svc.log", 20, 2));
    try logger.writeLine("0123456789012345");
    try logger.writeLine("second-line-rotates");
    expect(logger.rotationCount() == 1);
    expect(log_dir.isFile("svc.log.1"));

    // DirLockFile
    let lock = try DirLockFile.tryAcquire(allocator, root, "app.lock", "worker-1", SystemTime.unixEpoch());
    defer lock.deinit();
    expect(std.meta.isError(DirLockFile.tryAcquire(allocator, root, "app.lock", "worker-2", SystemTime.unixEpoch())));
    try lock.release();

    // CapConfigDoc
    let cfg = CapConfigDoc.init(allocator);
    defer cfg.deinit();
    try cfg.set("server", "port", "8080");
    try cfg.set("server", "tls", "true");
    try cfg.saveToDir(allocator, root, "app.ini");
    let loaded = try CapConfigDoc.loadFromDir(allocator, root, "app.ini");
    defer loaded.deinit();
    expect(loaded.getIntOrDefault("server", "port", 0) == 8080);
    expect(loaded.getBoolOrDefault("server", "tls", false));

    // DirSync
    let sdir = try root.openDir("src_tree");
    defer sdir.close();
    let ddir = try root.openDir("dst_tree");
    defer ddir.close();
    try sdir.write("a.txt", "alpha");
    let plan = try planDirSync(allocator, sdir, ddir, SyncOptions.mirror());
    defer plan.deinit();
    const srep = try executeDirSync(allocator, sdir, ddir, &plan, SyncOptions.mirror());
    expect(srep.files_copied == 1);
    expect(ddir.isFile("a.txt"));

    // SandboxEnv & Stopwatch
    let env = SandboxEnv.init(allocator);
    defer env.deinit();
    try env.setEnv("APP_MODE", "sandbox");
    expect(std.mem.eql(u8, env.getEnv("APP_MODE").?, "sandbox"));
    env.grantClocks(auth);
    let sw = Stopwatch.start(try env.monotonicClock());
    expect(sw.elapsed().asNanos() >= 0);
});
