// Comprehensive tests for packages/net2 (crates.io/net2@0.2.39)
const std = @import("std");
import {
    Duration,
    ShutdownHow,
    SocketAddr,
    SocketAddrV4,
    TcpBuilder,
    TcpStream,
    TcpListener,
    TcpStreamExt,
    TcpListenerExt,
    UdpBuilder,
    UdpSocket,
    UdpSocketExt,
    UnixTcpBuilderExt,
    UnixTcpStreamExt,
    POLLIN,
    POLLOUT,
    PlatformKind,
    pollSocketReady,
    SocketPair,
    SocketOptionSnapshot,
    TcpKeepaliveConfig,
    SocketProfile,
    resolveSocketAddrs,
    bindReusableTcpListener,
    bindReusableUdpSocket,
} from "../../packages/net2/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testAddressAndDuration(alloc: std.mem.Allocator): !void {
    const a4 = try SocketAddr.parse("127.0.0.1:8080");
    try assertTrue(a4.isIpv4());
    try assertTrue(a4.port() == 8080);
    const s4 = try a4.formatAlloc(alloc);
    defer alloc.free(s4);
    try assertEqStr(s4, "127.0.0.1:8080");

    const a6 = try SocketAddr.parse("[::1]:9090");
    try assertTrue(a6.isIpv6());
    try assertTrue(a6.port() == 9090);

    const addrs = try resolveSocketAddrs(alloc, "localhost:443");
    defer alloc.free(addrs);
    try assertTrue(addrs.len == 2);
    try assertTrue(addrs[0].isIpv4() && addrs[1].isIpv6());

    const d = Duration.fromMillis(2500);
    try assertTrue(d.asSecs() == 2);
    try assertTrue(d.asMillis() == 2500);
    try assertTrue(PlatformKind.current().supportsReusePort());
}

fn testTcpBuilderAndExt(alloc: std.mem.Allocator): !void {
    let builder = try TcpBuilder.newV4();
    * = try builder.reuseAddress(true);
    try assertTrue(try builder.getReuseAddress());
    * = try UnixTcpBuilderExt.reusePort(&builder, true);
    try assertTrue(try UnixTcpBuilderExt.getReusePort(builder));
    * = try builder.ttl(48);
    * = try builder.bind(SocketAddr.localhostV4(0));

    let listener = try builder.listen(64);
    defer listener.close();
    const listen_addr = try listener.localAddr();
    try assertTrue(listen_addr.port() > 0);
    try assertTrue((try TcpListenerExt.ttl(listener)) == 48);

    let client = try TcpStream.connect(listen_addr);
    defer client.close();
    let accepted = try listener.accept();
    defer accepted.stream.close();

    // Test TcpStreamExt options
    try TcpStreamExt.setNodelay(client, true);
    try assertTrue(try TcpStreamExt.nodelay(client));

    try TcpStreamExt.setKeepalive(client, Duration.fromSecs(60));
    const ka = try TcpStreamExt.keepalive(client);
    try assertTrue(ka != null && ka.?.asSecs() == 60);

    try UnixTcpStreamExt.setKeepaliveInterval(client, 10);
    try assertTrue((try UnixTcpStreamExt.keepaliveInterval(client)) == 10);
    try UnixTcpStreamExt.setKeepaliveRetries(client, 5);
    try assertTrue((try UnixTcpStreamExt.keepaliveRetries(client)) == 5);

    try TcpStreamExt.setLinger(client, Duration.fromSecs(2));
    const lg = try TcpStreamExt.linger(client);
    try assertTrue(lg != null && lg.?.asSecs() == 2);

    try TcpStreamExt.setReadTimeout(client, Duration.fromMillis(500));
    const rt = try TcpStreamExt.readTimeout(client);
    try assertTrue(rt != null && rt.?.asMillis() >= 500);

    // Send, peek, and read across loopback TCP
    try client.writeAll("hello-net2");
    let peek_buf: [32]u8 = undefined;
    const pn = try TcpStreamExt.peek(accepted.stream, &peek_buf);
    try assertEqStr(peek_buf[0..pn], "hello-net2");
    let read_buf: [32]u8 = undefined;
    const rn = try accepted.stream.read(&read_buf);
    try assertEqStr(read_buf[0..rn], "hello-net2");

    // Snapshot inspection + KeepaliveConfig + Profile
    const ka_cfg = TcpKeepaliveConfig.withIdle(30).withInterval(5).withRetries(3);
    try ka_cfg.applyTo(accepted.stream);
    const prof = SocketProfile.lowLatency();
    try prof.applyToTcpStream(accepted.stream);

    const snap = try SocketOptionSnapshot.inspect(client.asRawFd());
    const snap_str = try snap.formatAlloc(alloc);
    defer alloc.free(snap_str);
    try assertTrue(std.mem.indexOf(u8, snap_str, "nodelay=true") != null);
    try assertTrue((try TcpStreamExt.takeError(client)) == null);
}

fn testUdpBuilderAndSocketPair(): !void {
    let b1 = try UdpBuilder.newV4();
    * = try b1.reuseAddress(true);
    let udp1 = try b1.bind(SocketAddr.localhostV4(0));
    defer udp1.close();
    const addr1 = try udp1.localAddr();

    let udp2 = try bindReusableUdpSocket(SocketAddr.localhostV4(0));
    defer udp2.close();

    try UdpSocketExt.setBroadcast(udp1, true);
    try assertTrue(try UdpSocketExt.broadcast(udp1));
    try UdpSocketExt.setMulticastLoopV4(udp1, true);
    try assertTrue(try UdpSocketExt.multicastLoopV4(udp1));
    try UdpSocketExt.setMulticastTtlV4(udp1, 4);
    try assertTrue((try UdpSocketExt.multicastTtlV4(udp1)) == 4);

    * = try udp2.sendTo("udp-ping", addr1);
    let buf: [64]u8 = undefined;
    const peeked = try udp1.peekFrom(&buf);
    try assertEqStr(buf[0..peeked.bytes_read], "udp-ping");
    const recvd = try udp1.recvFrom(&buf);
    try assertEqStr(buf[0..recvd.bytes_read], "udp-ping");

    // SocketPair + pollSocketReady
    let pair = try SocketPair.createStream();
    defer pair.close();
    const w_ready = try pollSocketReady(pair.left.asRawFd(), POLLOUT, 50);
    try assertTrue(w_ready.writable);
    try pair.left.writeAll("pair-msg");
    const r_ready = try pollSocketReady(pair.right.asRawFd(), POLLIN, 50);
    try assertTrue(r_ready.readable);
    const n = try pair.right.read(&buf);
    try assertEqStr(buf[0..n], "pair-msg");

    // bindReusableTcpListener helper
    let l2 = try bindReusableTcpListener(SocketAddr.localhostV4(0), 16);
    defer l2.close();
    const l2_addr = try l2.localAddr();
    try assertTrue(l2_addr.port() > 0);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testAddressAndDuration(alloc);
    try testTcpBuilderAndExt(alloc);
    try testUdpBuilderAndSocketPair();
    std.debug.print("PASS testPkgNet2\n", .{});
}
