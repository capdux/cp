const std = @import("std");
import * as fr from "../../packages/futures-rustls/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Full async client <-> server handshake over MemoryTransport
    const connector = fr.TlsConnector.fromConfig(fr.ClientConfig.defaultConfig());
    const acceptor = fr.TlsAcceptor.fromConfig(.{ .alpn_protocol = "h2" });

    let connect_fut = try connector.connect(allocator, "example.com", fr.MemoryTransport.init());
    defer connect_fut.deinit(allocator);
    let accept_fut = acceptor.accept(fr.MemoryTransport.init());
    defer accept_fut.deinit(allocator);

    // Client sends CHLO, blocks waiting for SHLO
    const c1 = try connect_fut.poll(allocator);
    if (c1 != null) return error.ExpectedClientPending;

    // Pump client -> server
    const n1 = try fr.pumpWire(allocator, &connect_fut.stream.?.io, &accept_fut.stream.?.io);
    if (n1 == 0) return error.ExpectedClientHelloBytes;

    // Server reads CHLO, sends SHLO, completes handshake!
    let server_stream = (try accept_fut.poll(allocator)).?;
    defer server_stream.deinit(allocator);

    // Pump server -> client
    const n2 = try fr.pumpWire(allocator, &server_stream.io, &connect_fut.stream.?.io);
    if (n2 == 0) return error.ExpectedServerHelloBytes;

    // Client reads SHLO, completes handshake!
    const client_stream = (try connect_fut.poll(allocator)).?;

    // 2. Unified TlsStream application data exchange
    let unified_client = fr.TlsStream.fromClient(client_stream);
    defer unified_client.deinit(allocator);

    const w = try unified_client.pollWrite(allocator, "hello futures-rustls");
    if (!w.isReady() or w.count != 20) return error.WrongWriteCount;
    const fl = try unified_client.pollFlush(allocator);
    if (fl != .Ready) return error.ExpectedFlushReady;

    * = try fr.pumpWire(allocator, unified_client.ioMut(), &server_stream.io);
    let rbuf: [64]u8 = undefined;
    const r = try server_stream.pollRead(allocator, &rbuf);
    if (!r.isReady() or !std.mem.eql(u8, rbuf[0..r.count], "hello futures-rustls")) {
        return error.WrongReadPayload;
    }

    // 3. LazyConfigAcceptor SNI inspection
    let lazy_io = fr.MemoryTransport.init();
    try lazy_io.pushIncoming(allocator, "CHLO:api.capdux.org\n");
    let lazy = fr.LazyConfigAcceptor.init(lazy_io);
    defer lazy.deinit(allocator);
    let start = (try lazy.poll(allocator)).?;
    defer start.deinit(allocator);
    if (!std.mem.eql(u8, start.serverName(), "api.capdux.org")) return error.WrongSni;

    // 4. CloseNotify shutdown
    const cl = try unified_client.pollClose(allocator);
    if (cl != .Ready) return error.ExpectedCloseReady;

    std.debug.print("testPkgFuturesRustls: PASS\n", .{});
}
