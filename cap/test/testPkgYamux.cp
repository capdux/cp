// cap/test/testPkgYamux.cp — Tests for yamux package

const std = @import("std");
import {
    HEADER_SIZE,
    DEFAULT_CREDIT,
    Tag,
    StreamId,
    SYN,
    ACK,
    FIN,
    RST,
    Header,
    Frame,
    FrameIo,
    Config,
    Mode,
    Connection,
    LoopbackPair,
    Closing,
    GoAwayCode,
    Cleanup,
    TaggedStream,
    ConnectionMetrics,
} from "yamux";

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Header encode/decode round-trip (12-byte big-endian Yamux spec)
    let hdr = Header.data(StreamId.init(7), 1024);
    hdr.setSyn();
    hdr.setFin();
    const raw = hdr.encode();
    assertTrue(raw.len == HEADER_SIZE);
    assertTrue(raw[0] == 0); // version 0
    assertTrue(raw[1] == 0); // Tag.Data
    switch (Header.decode(&raw)) {
        .ok => |decoded| {
            assertTrue(decoded.eql(hdr));
            assertTrue(decoded.flags.isSyn());
            assertTrue(decoded.flags.isFin());
            assertTrue(decoded.stream_id.isClient());
            assertTrue(decoded.length == 1024);
        },
        .err => @panic("header decode failed"),
    }

    // Reject unknown version
    let bad_ver = raw;
    bad_ver[0] = 1;
    switch (Header.decode(&bad_ver)) {
        .ok => @panic("expected version error"),
        .err => |e| switch (e) {
            .version => |v| assertTrue(v == 1),
            else => @panic("wrong error"),
        },
    }

    // 2. FrameIo incremental partial write & partial read
    let fio = FrameIo.initDefault();
    defer fio.deinit(alloc);
    let data_frame = try Frame.dataCopy(alloc, StreamId.init(3), "hello yamux!");
    defer data_frame.deinit(alloc);
    assertTrue(fio.startWrite(&data_frame));

    let wire: [64]u8 = undefined;
    const w1 = fio.pollWriteBytes(alloc, wire[0..5]);
    assertTrue(w1 == 5);
    const w2 = fio.pollWriteBytes(alloc, wire[5..]);
    assertTrue(w1 + w2 == HEADER_SIZE + 12);
    assertTrue(!fio.hasPendingWrite());

    // Feed byte-by-byte into FrameIo reader
    let got_frame = false;
    let idx: usize = 0;
    while (idx < w1 + w2) {
        const step = fio.pollReadBytes(alloc, wire[idx .. idx + 1]);
        idx += step.consumed;
        switch (step.result) {
            .need_more => {},
            .err => @panic("frame decode err"),
            .frame => |f_val| {
                let f = f_val;
                defer f.deinit(alloc);
                assertTrue(f.header.tag == Tag.Data);
                assertTrue(f.header.stream_id.val() == 3);
                assertTrue(std.mem.eql(u8, f.body, "hello yamux!"));
                got_frame = true;
            },
        }
    }
    assertTrue(got_frame);
    assertTrue(fio.frames_read_total == 1);

    // 3. Full client <-> server loopback multiplexing, RTT ping/pong, split send & flow control
    let client_cfg = Config.defaultValue();
    client_cfg.setSplitSendSize(16); // force splitting
    const server_cfg = Config.defaultValue();

    let pair = LoopbackPair.init(client_cfg, server_cfg, 1_000_000);
    defer pair.deinit(alloc);

    // RTT ping -> pong on client AND server (so server also has an RTT measurement for BDP auto-tuning)
    assertTrue(pair.client.pollRttPing(alloc) == null);
    assertTrue(pair.server.pollRttPing(alloc) == null);
    // Transfer pings to peers
    const ping_c2s = try pair.client.takeOutboundBytes(alloc);
    defer alloc.free(ping_c2s);
    const ping_s2c = try pair.server.takeOutboundBytes(alloc);
    defer alloc.free(ping_s2c);
    assertTrue(pair.server.feedWireBytes(alloc, ping_c2s) == null);
    assertTrue(pair.client.feedWireBytes(alloc, ping_s2c) == null);
    // Advance clock by 25ms before pongs arrive
    pair.advanceTime(25_000_000);
    assertTrue(pair.pump(alloc) == null);
    assertTrue(pair.client.rttNs() != null);
    assertTrue(pair.client.rttNs().? == 25_000_000);
    assertTrue(pair.server.rttNs() != null);
    assertTrue(pair.server.rttNs().? == 25_000_000);

    // Open two concurrent outbound streams from client (StreamId 1 and 3)
    const s1 = switch (pair.client.openOutboundStream(alloc)) {
        .ok => |id| id,
        .err => @panic("open s1 failed"),
    };
    const s3 = switch (pair.client.openOutboundStream(alloc)) {
        .ok => |id| id,
        .err => @panic("open s3 failed"),
    };
    assertTrue(s1.val() == 1);
    assertTrue(s3.val() == 3);

    // Write payload > split_send_size (16 bytes) on s1
    const msg1 = "0123456789abcdef_GHIJKLMNOPQRSTUVWXYZ";
    switch (pair.client.writeStream(alloc, s1, msg1)) {
        .bytes => |n| assertTrue(n == msg1.len),
        .err => @panic("write s1 failed"),
    }
    switch (pair.client.writeStream(alloc, s3, "stream-3-ping")) {
        .bytes => |n| assertTrue(n == 13),
        .err => @panic("write s3 failed"),
    }

    assertTrue(pair.pump(alloc) == null);

    // Server accepts both inbound streams
    const in1 = pair.server.nextInboundStream().?;
    const in3 = pair.server.nextInboundStream().?;
    assertTrue(in1.val() == 1);
    assertTrue(in3.val() == 3);

    let rbuf: [128]u8 = undefined;
    switch (pair.server.readStream(alloc, in1, &rbuf)) {
        .bytes => |n| {
            assertTrue(n == msg1.len);
            assertTrue(std.mem.eql(u8, rbuf[0..n], msg1));
        },
        else => @panic("read in1 failed"),
    }
    switch (pair.server.readStream(alloc, in3, &rbuf)) {
        .bytes => |n| {
            assertTrue(n == 13);
            assertTrue(std.mem.eql(u8, rbuf[0..n], "stream-3-ping"));
        },
        else => @panic("read in3 failed"),
    }

    // Server replies on s3 and half-closes (FIN)
    switch (pair.server.writeStream(alloc, in3, "stream-3-pong")) {
        .bytes => |n| assertTrue(n == 13),
        .err => @panic("server write s3 failed"),
    }
    assertTrue(pair.server.closeStream(alloc, in3) == null);
    assertTrue(pair.pump(alloc) == null);

    switch (pair.client.readStream(alloc, s3, &rbuf)) {
        .bytes => |n| assertTrue(std.mem.eql(u8, rbuf[0..n], "stream-3-pong")),
        else => @panic("client read s3 failed"),
    }
    // Next read on s3 sees EOF because server sent FIN
    switch (pair.client.readStream(alloc, s3, &rbuf)) {
        .eof => {},
        else => @panic("expected eof on s3"),
    }

    // 4. Flow-control window update & BDP auto-tuning (> 50% of 256 KiB consumed)
    const half_plus = (@as(usize, @intCast(DEFAULT_CREDIT)) / 2) + 4096;
    const big_chunk = try alloc.alloc(u8, half_plus);
    defer alloc.free(big_chunk);
    @memset(big_chunk, 0x5A);

    switch (pair.client.writeStream(alloc, s1, big_chunk)) {
        .bytes => |n| assertTrue(n == half_plus),
        .err => @panic("big write failed"),
    }
    assertTrue(pair.pump(alloc) == null);

    const sink_buf = try alloc.alloc(u8, half_plus);
    defer alloc.free(sink_buf);
    switch (pair.server.readStream(alloc, in1, sink_buf)) {
        .bytes => |n| assertTrue(n == half_plus),
        else => @panic("big read failed"),
    }
    // Server emitted WindowUpdate (with BDP doubling since RTT=25ms and elapsed < 50ms)
    assertTrue(pair.server.pendingOutboundBytes() >= HEADER_SIZE);
    assertTrue(pair.pump(alloc) == null);
    // Client's send window on s1 should now be > DEFAULT_CREDIT due to BDP auto-tuning!
    const c_s1 = pair.client.getStream(s1).?;
    assertTrue(c_s1.sendWindow() > DEFAULT_CREDIT);

    // 5. Closing, Cleanup, TaggedStream, ConnectionMetrics
    let closing = Closing.init(GoAwayCode.Normal);
    defer closing.deinit(alloc);
    let close_wire = std.ArrayList(u8).empty;
    defer close_wire.deinit(alloc);
    while (!(try closing.step(alloc, &close_wire))) {}
    assertTrue(closing.isDone());
    assertTrue(close_wire.items.len == HEADER_SIZE);

    let cleanup = Cleanup.init();
    defer cleanup.deinit(alloc);
    try cleanup.addStream(alloc, s1);
    assertTrue(cleanup.nextStreamToClean().?.val() == 1);
    assertTrue(cleanup.isDone());

    let ts = TaggedStream.init(42, s1);
    assertTrue(ts.getTag() == 42);
    ts.markClosed();
    assertTrue(ts.isClosed());

    const m = ConnectionMetrics.zero();
    assertTrue(m.bytes_sent == 0);
}
