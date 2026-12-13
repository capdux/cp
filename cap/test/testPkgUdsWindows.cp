// Unit tests for packages/uds-windows (crates.io/uds_windows@1.2.1)
const std = @import("std");
import {
    AF_UNIX,
    AcceptAddrsBuf,
    AddressKind,
    Duration,
    LocalUdsRegistry,
    Overlapped,
    Shutdown,
    SocketAddr,
    UdsError,
    UnixListener,
    UnixStream,
    WSAID_ACCEPTEX,
    WSAID_CONNECTEX,
    WSAID_GETACCEPTEXSOCKADDRS,
    WsaExtensionTable,
    acceptOverlapped,
    connectOverlapped,
    dur2timeout,
    formatAsciiEscaped,
    pumpPair,
    readOverlapped,
    timeout2dur,
    writeOverlapped,
} from "../../packages/uds-windows/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. SocketAddr: unnamed, pathname, abstract, round-trip, debug formatting
    const unnamed = SocketAddr.unnamed();
    try std.testing.expect(unnamed.isUnnamed());
    try std.testing.expectEqual(AddressKind.Unnamed, unnamed.kind());
    const dbg_unnamed = try unnamed.formatDebug(allocator);
    defer allocator.free(dbg_unnamed);
    try std.testing.expectEqualStrings("(unnamed)", dbg_unnamed);

    let path_addr = try SocketAddr.fromPath("/tmp/cp_uds_win.sock");
    try std.testing.expect(!path_addr.isUnnamed());
    try std.testing.expectEqual(AddressKind.Pathname, path_addr.kind());
    try std.testing.expectEqualStrings("/tmp/cp_uds_win.sock", path_addr.asPathname().?);

    const roundtrip = try SocketAddr.fromSockaddrUn(path_addr.addr, path_addr.len);
    try std.testing.expect(path_addr.eql(roundtrip));

    let abs_addr = try SocketAddr.fromAbstract("cap_abstract_uds");
    try std.testing.expectEqual(AddressKind.Abstract, abs_addr.kind());
    try std.testing.expectEqualStrings("cap_abstract_uds", abs_addr.asAbstractNamespace().?);

    const esc = try formatAsciiEscaped(allocator, "a\nb\x01c");
    defer allocator.free(esc);
    try std.testing.expectEqualStrings("a\\nb\\x01c", esc);

    // 2. Duration <-> WinSock timeout conversion
    try std.testing.expectEqual(@as(u32, 0), dur2timeout(Duration.zero()));
    try std.testing.expectEqual(@as(u32, 1), dur2timeout(.{ .secs = 0, .nanos = 500 }));
    try std.testing.expectEqual(@as(u32, 2500), dur2timeout(Duration.fromMillis(2500)));
    try std.testing.expect(timeout2dur(0) == null);
    try std.testing.expectEqual(@as(u64, 2500), timeout2dur(2500).?.asMillis());

    // 3. UnixStream.pair + writeAll/pumpPair/peek/readExact/shutdown
    let endpoints = try UnixStream.pair();
    defer endpoints[0].close(allocator);
    defer endpoints[1].close(allocator);

    try endpoints[0].setReadTimeout(Duration.fromMillis(150));
    try std.testing.expectEqual(@as(u64, 150), (try endpoints[0].readTimeout()).?.asMillis());
    try endpoints[0].writeAll(allocator, "hello uds_windows!");
    const pumped = try pumpPair(allocator, &endpoints[0], &endpoints[1]);
    try std.testing.expectEqual(@as(usize, 18), pumped);

    let peek_buf: [5]u8 = std.mem.zeroes([5]u8);
    const pn = try endpoints[1].peek(&peek_buf);
    try std.testing.expectEqual(@as(usize, 5), pn);
    try std.testing.expectEqualStrings("hello", &peek_buf);

    let read_buf: [18]u8 = std.mem.zeroes([18]u8);
    try endpoints[1].readExact(&read_buf);
    try std.testing.expectEqualStrings("hello uds_windows!", &read_buf);

    try endpoints[0].shutdown(Shutdown.Write);
    try std.testing.expectError(UdsError.BrokenPipe, endpoints[0].write(allocator, "x"));

    // 4. UnixListener + Incoming + LocalUdsRegistry
    let reg = LocalUdsRegistry.init();
    defer reg.deinit(allocator);
    try reg.registerPath(allocator, "/tmp/cp_uds_win.sock");
    try std.testing.expectError(UdsError.AddressInUse, reg.registerPath(allocator, "/tmp/cp_uds_win.sock"));

    let listener = try UnixListener.bind("/tmp/cp_uds_win.sock");
    defer listener.close(allocator);
    try listener.enqueueClient(allocator, try SocketAddr.fromPath("/tmp/client1.sock"));
    try listener.enqueueClient(allocator, try SocketAddr.fromPath("/tmp/client2.sock"));
    try std.testing.expectEqual(@as(usize, 2), listener.pendingCount());

    let inc = listener.incoming();
    let accepted1 = (try inc.next()).?;
    defer accepted1.close(allocator);
    const loc1 = try accepted1.localAddr();
    try std.testing.expectEqual(AF_UNIX, loc1.addr.sun_family);

    // 5. Overlapped I/O & AcceptEx / ConnectEx extensions
    const ext_tbl = WsaExtensionTable.resolve();
    try std.testing.expect(ext_tbl.supportsGuid(WSAID_ACCEPTEX));
    try std.testing.expect(ext_tbl.supportsGuid(WSAID_CONNECTEX));
    try std.testing.expect(ext_tbl.supportsGuid(WSAID_GETACCEPTEXSOCKADDRS));

    let ov_accept = Overlapped.zeroed();
    let addrs_buf = AcceptAddrsBuf.new();
    let p_acc = try UnixStream.pair();
    defer p_acc[1].close(allocator);
    let accept_sock = p_acc[0];
    defer accept_sock.close(allocator);
    const imm = try acceptOverlapped(&listener, &accept_sock, &addrs_buf, &ov_accept);
    try std.testing.expect(imm);
    try std.testing.expect(ov_accept.completed);
    let parsed_addrs = try addrs_buf.parse();
    let loc = parsed_addrs.local();
    let rem = parsed_addrs.remote();
    try std.testing.expectEqualStrings("/tmp/cp_uds_win.sock", loc.asPathname().?);
    try std.testing.expectEqualStrings("/tmp/client2.sock", rem.asPathname().?);

    let ov_conn = Overlapped.zeroed();
    let p_cli = try UnixStream.pair();
    defer p_cli[1].close(allocator);
    let cli = p_cli[0];
    defer cli.close(allocator);
    cli.inner.is_connected = false;
    const cres = try connectOverlapped(&cli, path_addr, "ping", allocator, &ov_conn);
    try std.testing.expect(cres.isImmediate());
    try std.testing.expectEqual(@as(usize, 4), cres.immediate_bytes.?);

    let ov_rw = Overlapped.zeroed();
    const wres = try writeOverlapped(&cli, allocator, "!", &ov_rw);
    try std.testing.expect(wres.isImmediate());
    let dummy: [8]u8 = std.mem.zeroes([8]u8);
    const rres = try readOverlapped(&cli, &dummy, &ov_rw);
    try std.testing.expect(rres.isPending());

    std.debug.print("testPkgUdsWindows: PASS\n", .{});
}
