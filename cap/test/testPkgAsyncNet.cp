// cap/test/testPkgAsyncNet.cp — Tests for async-net package
import {
    SocketAddr,
    SocketAddrV4,
    SocketAddrV6,
    Shutdown,
    resolve,
    resolveHostPort,
    AddrSpec,
    TcpListener,
    TcpStream,
    UdpSocket,
    UnixListener,
    UnixStream,
    UnixDatagram,
    splitTcpStream,
    splitUnixStream,
    tcpReadLine,
    setKeepalive,
    getKeepalive,
    unlinkUnixPath,
} from "async-net";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. SocketAddr parsing & formatting (IPv4 + IPv6)
    {
        const a4 = SocketAddr.parse("127.0.0.1:8080").?;
        assertTrue(a4.isIpv4() and a4.port() == 8080);
        const s4 = try a4.formatAlloc(alloc);
        defer alloc.free(s4);
        assertTrue(std.mem.eql(u8, s4, "127.0.0.1:8080"));

        const a6 = SocketAddr.parse("[::1]:9090").?;
        assertTrue(a6.isIpv6() and a6.port() == 9090);
        assertTrue(a6.v6.octets[15] == 1);

        let r1 = try resolve(alloc, "localhost:443");
        defer r1.deinit();
        assertTrue(r1.len() >= 1 and r1.items[0].port() == 443);

        const spec = AddrSpec.fromHostPort("127.0.0.1", 1234);
        let r2 = try spec.toSocketAddrs(alloc);
        defer r2.deinit();
        assertTrue(r2.len() == 1 and r2.items[0].port() == 1234);
    }

    // 2. TCP loopback: bind ephemeral port, connect, accept, peek, nodelay, ttl, split, readLine, shutdown
    {
        let listener = try TcpListener.bind(alloc, "127.0.0.1:0");
        defer listener.deinit();
        const bound = try listener.localAddr();
        assertTrue(bound.port() > 0);
        try listener.setTtl(64);
        assertTrue((try listener.ttl()) == 64);

        let client = try TcpStream.connectAddr(bound);
        defer client.deinit();
        try client.setNodelay(true);
        assertTrue(try client.nodelay());
        try setKeepalive(client.asRawFd(), true);
        assertTrue(try getKeepalive(client.asRawFd()));

        let accepted = try listener.accept();
        defer accepted.stream.deinit();
        assertTrue(accepted.peer_addr.isIpv4());

        const halves = splitTcpStream(&client);
        let writer = halves.writer;
        try writer.writeAll("hello async-net\r\n");

        let peek_buf: [5]u8 = [0, 0, 0, 0, 0];
        const pn = try accepted.stream.peek(peek_buf[0..]);
        assertTrue(pn == 5 and std.mem.eql(u8, peek_buf[0..], "hello"));

        const line = try tcpReadLine(alloc, &accepted.stream, 1024);
        defer alloc.free(line);
        assertTrue(std.mem.eql(u8, line, "hello async-net"));

        try client.shutdown(Shutdown.Write);
        let eof_buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        const eof_n = try accepted.stream.read(eof_buf[0..]);
        assertTrue(eof_n == 0);
    }

    // 3. UDP loopback: bind two ephemeral sockets, sendTo, peekFrom, recvFrom, connect, broadcast, ttl
    {
        let s1 = try UdpSocket.bind(alloc, "127.0.0.1:0");
        defer s1.deinit();
        let s2 = try UdpSocket.bind(alloc, "127.0.0.1:0");
        defer s2.deinit();

        const addr1 = try s1.localAddr();
        const addr2 = try s2.localAddr();
        assertTrue(addr1.port() > 0 and addr2.port() > 0);

        try s1.setBroadcast(true);
        assertTrue(try s1.broadcast());
        try s1.setTtl(48);
        assertTrue((try s1.ttl()) == 48);

        const sent = try s1.sendTo("udp ping", addr2);
        assertTrue(sent == 8);

        let pbuf: [16]u8 = undefined;
        const pk = try s2.peekFrom(pbuf[0..]);
        assertTrue(pk.bytes == 8 and std.mem.eql(u8, pbuf[0..pk.bytes], "udp ping"));

        let rbuf: [16]u8 = undefined;
        const rv = try s2.recvFrom(rbuf[0..]);
        assertTrue(rv.bytes == 8 and std.mem.eql(u8, rbuf[0..rv.bytes], "udp ping"));
        assertTrue(rv.peer_addr.port() == addr1.port());

        try s2.connectAddr(addr1);
        * = try s2.send("udp pong");
        const rn = try s1.recv(rbuf[0..]);
        assertTrue(rn == 8 and std.mem.eql(u8, rbuf[0..rn], "udp pong"));
    }

    // 4. UnixStream.pair() and UnixDatagram.pair()
    {
        let sp = try UnixStream.pair();
        defer sp.a.deinit();
        defer sp.b.deinit();

        const halves = splitUnixStream(&sp.a);
        let w = halves.writer;
        try w.writeAll("unix-pair");
        let buf: [9]u8 = undefined;
        try sp.b.readExact(buf[0..]);
        assertTrue(std.mem.eql(u8, buf[0..], "unix-pair"));

        let dp = try UnixDatagram.pair();
        defer dp.a.deinit();
        defer dp.b.deinit();
        * = try dp.a.send("dgram");
        let dbuf: [16]u8 = undefined;
        const dn = try dp.b.recv(dbuf[0..]);
        assertTrue(dn == 5 and std.mem.eql(u8, dbuf[0..dn], "dgram"));
    }

    // 5. UnixListener + UnixStream pathname connect/accept
    {
        const sock_path = "/tmp/cp_async_net_test.sock";
        unlinkUnixPath(alloc, sock_path);
        defer unlinkUnixPath(alloc, sock_path);

        let ul = try UnixListener.bind(sock_path);
        defer ul.deinit();
        const laddr = try ul.localAddr();
        assertTrue(laddr.asPathname() != null and std.mem.eql(u8, laddr.asPathname().?, sock_path));

        let uc = try UnixStream.connect(sock_path);
        defer uc.deinit();
        let ua = try ul.accept();
        defer ua.stream.deinit();

        try uc.writeAll("hi-unix");
        let ubuf: [7]u8 = undefined;
        try ua.stream.readExact(ubuf[0..]);
        assertTrue(std.mem.eql(u8, ubuf[0..], "hi-unix"));
    }
}
