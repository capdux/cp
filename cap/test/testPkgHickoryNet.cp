// Isolated test suite for packages/hickory-net (crates.io/hickory-net@0.26.4)
const std = @import("std");
import {
    Ipv4Addr, SocketAddr, RuntimeContext,
    RecordType, DnsClass, DnsHeader, DnsQuery, DnsRecord, DnsMessage,
    UdpClientStreamBuilder, TcpFrameDecoder, TcpDnsStream,
    DnsClient, MemoizeClientHandle,
    Nsec3IterationLimits,
    NsRdata, CnameRdata, DsRdata, UriRdata, ZonemdRdata,
    UdpSocketPool, TcpDnsMultiplexer, TlsAlpnNegotiator, H2DnsStreamMux,
    H3DnsFrameCodec, QuicCongestionCtrl, MdnsResponderEngine, HappyEyeballsV2,
    RsaSha256Verifier, EcdsaP256Verifier, Ed25519Verifier,
    EdnsCookieCodec, EdnsEdeRegistry,
} from "../../packages/hickory-net/src/index.cp";

fn assertEq(comptime T: type, actual: T, expected: T) {
    if (actual != expected) {
        std.debug.print("ASSERT FAILED: actual={any} expected={any}\n", .{ actual, expected });
        std.process.exit(1);
    }
}

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Wire DNS Header + Message encode/decode
    let rt = RuntimeContext.init(42, 1000);
    const ns_addr = SocketAddr.initV4(Ipv4Addr.init(1, 1, 1, 1), 53);
    let client = DnsClient.init(ns_addr);
    * = client.withTimeoutMs(3000);
    * = client.enableEdns(true);
    * = client.enableDnssec(true);

    let qmsg = client.buildQuery(alloc, &rt, "example.com.", RecordType.A)?;
    defer qmsg.deinit(alloc);
    assertEq(usize, qmsg.queries.items.len, 1);
    assertTrue(qmsg.header.recursion_desired, "RD flag should be set");

    // 2. TCP 2-byte length-prefixed framing
    let tcp_stream = TcpDnsStream.init(ns_addr);
    defer tcp_stream.deinit(alloc);
    tcp_stream.sendMessage(alloc, &qmsg)?;
    assertTrue(!tcp_stream.isClosed(), "TCP stream should be open");

    let decoder = TcpFrameDecoder.init();
    defer decoder.deinit(alloc);
    const payload = "hello-dns";
    let frame_buf: [11]u8 = std.mem.zeroes([11]u8);
    frame_buf[0] = 0;
    frame_buf[1] = 9;
    for (i of 0..9) {
        const idx: usize = @intCast(i);
        frame_buf[2 + idx] = payload[idx];
    }
    decoder.feedBytes(alloc, frame_buf[0..11])?;
    const maybe_frame = decoder.nextFrame(alloc)?;
    assertTrue(maybe_frame != null, "TCP decoder should yield 1 frame");
    if (f := maybe_frame) {
        defer alloc.free(f);
        assertEq(usize, f.len, 9);
        assertTrue(std.mem.eql(u8, f, payload), "TCP frame payload mismatch");
    }

    // 3. UDP builder & source port selection
    let udp_builder = UdpClientStreamBuilder.init(ns_addr);
    defer udp_builder.deinit(alloc);
    * = udp_builder.withTimeoutMs(2500);
    * = udp_builder.withMaxPayload(1232);
    udp_builder.avoidPort(alloc, 5353)?;
    assertTrue(udp_builder.isPortAvoided(5353), "5353 should be avoided");
    const sport = udp_builder.selectSourcePort(&rt);
    assertTrue(sport >= 1024, "Ephemeral source port >= 1024");

    // 4. MemoizeClientHandle cache
    let memo = MemoizeClientHandle.init();
    defer memo.deinit(alloc);
    memo.put(alloc, "example.com.", RecordType.A, &qmsg)?;
    assertEq(usize, memo.len(), 1);
    const cached = memo.get(alloc, "example.com.", RecordType.A)?;
    assertTrue(cached != null, "Memoized entry should hit");
    if (cmsg := cached) {
        let mut_cmsg = cmsg;
        mut_cmsg.deinit(alloc);
    }

    // 5. DNSSEC NSEC3 iteration limits
    const lims = Nsec3IterationLimits.defaultLimits();
    assertTrue(lims.evaluate(50) == .Secure, "50 iterations should be Secure");
    assertTrue(lims.evaluate(600) == .Bogus, "600 iterations should be Bogus");

    // 6. RFC RDATA Wire Codecs (codecs/*.cp)
    let ns_rr = NsRdata.init();
    * = ns_rr.withHeader(0, 0, 0, 0);
    ns_rr.setPrimary("ns1.example.com.")?;
    let wire_out: [512]u8 = std.mem.zeroes([512]u8);
    const n_written = ns_rr.encodeWire(wire_out[0..512])?;
    let ns_dec = NsRdata.decodeWire(wire_out[0..n_written])?;
    assertTrue(std.mem.eql(u8, ns_dec.primarySlice(), "ns1.example.com."), "NS RDATA roundtrip");
    assertEq(u64, ns_rr.canonicalHash(), ns_dec.canonicalHash());

    let ds_rr = DsRdata.init();
    * = ds_rr.withHeader(0, 20326, 8, 2);
    const ds_bytes: [4]u8 = [0xE0, 0x6D, 0x44, 0xB8];
    ds_rr.setRawPayload(&ds_bytes)?;
    assertTrue(ds_rr.isValid(), "DS RDATA valid");
    const ds_line = ds_rr.formatZoneLine(alloc, ".")?;
    defer alloc.free(ds_line);
    assertTrue(ds_line.len > 10, "DS zone line formatted");

    let uri_rr = UriRdata.init();
    * = uri_rr.withHeader(10, 1, 0, 0);
    uri_rr.setPrimary("https://dns.example.com/dns-query")?;
    assertTrue(UriRdata.metadata().rtype == 256, "URI rtype == 256");

    let zmd = ZonemdRdata.init();
    * = zmd.withHeader(1, 1, 1, 2);
    assertTrue(ZonemdRdata.metadata().rtype == 63, "ZONEMD rtype == 63");

    // 7. Transport State Machines (transports/*.cp)
    let udp_pool = UdpSocketPool.init(UdpSocketPool.defaultConfig());
    udp_pool.setPeerHost("1.1.1.1");
    assertTrue(udp_pool.transition(.Ready, 1000), "UDP pool -> Ready");
    const seq1 = udp_pool.recordSend(64, 1010);
    assertTrue(seq1 != null, "UDP pool recordSend");
    udp_pool.recordRecv(128, 18000, 1028);
    assertEq(u64, udp_pool.stats.packets_recv, 1);

    let quic_cc = QuicCongestionCtrl.init(QuicCongestionCtrl.defaultConfig());
    assertTrue(quic_cc.transition(.Connecting, 100), "QUIC -> Connecting");
    assertTrue(quic_cc.transition(.Handshaking, 120), "QUIC -> Handshaking");
    assertTrue(quic_cc.transition(.Ready, 150), "QUIC -> Ready");
    * = quic_cc.recordSend(400, 160);
    quic_cc.recordTimeout(500);
    assertEq(u64, quic_cc.stats.timeouts, 1);

    let h2_mux = H2DnsStreamMux.init(H2DnsStreamMux.defaultConfig());
    assertTrue(h2_mux.transition(.Ready, 200), "H2 mux -> Ready");
    const h2_sum = h2_mux.summary(alloc)?;
    defer alloc.free(h2_sum);
    assertTrue(h2_sum.len > 10, "H2 summary formatted");

    let hev2 = HappyEyeballsV2.init(HappyEyeballsV2.defaultConfig());
    assertTrue(hev2.transition(.Ready, 300), "HappyEyeballsV2 -> Ready");

    // 8. DNSSEC / EDNS Extensions (dnssec_ext/*.cp)
    let ed25519_v = Ed25519Verifier.init(Ed25519Verifier.defaultPolicy());
    const key32 = "0123456789abcdef0123456789abcdef";
    const sig64 = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    assertTrue(ed25519_v.verifyEnvelope(12345, key32, sig64, 0) == .Verified, "Ed25519 envelope verified");
    assertEq(u32, ed25519_v.passRatePercent(), 100);
    const hex_pfx = ed25519_v.digestPrefixHex(alloc)?;
    defer alloc.free(hex_pfx);
    assertEq(usize, hex_pfx.len, 8);

    let cookie = EdnsCookieCodec.init(EdnsCookieCodec.defaultPolicy());
    assertTrue(cookie.checkValidityWindow(1000, 2000, 1500) == .Verified, "Validity window check");

    let ede = EdnsEdeRegistry.init(EdnsEdeRegistry.defaultPolicy());
    assertTrue(ede.describe().len > 10, "EDE description non-empty");

    std.debug.print("PASS: testPkgHickoryNet (all DNS wire/transport/DNSSEC/RDATA checks passed)\n", .{});
}
