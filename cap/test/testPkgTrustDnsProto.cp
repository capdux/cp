// Comprehensive integration & unit tests for trust-dns-proto@0.23.2 (Part A + Part B)
const std = @import("std");
import { bytesEq } from "cap:bin";
import {
    // Part A: Core RR, Domain, Wire, DNSSEC, Txt
    Name,
    LowerName,
    DNSClass,
    RecordType,
    A,
    AAAA,
    CNAME,
    MX,
    SOA,
    SRV,
    TXT,
    RData,
    Record,
    RecordSet,
    RrsetMap,
    BinEncoder,
    BinDecoder,
    TsigAlgorithm,
    TsigSigner,
    TrustAnchor,
    Proof,
    ZoneParser,
    // Part B: op_*
    DNS_HEADER_LEN,
    MessageType,
    OpCode,
    ResponseCode,
    HeaderFlags,
    HeaderCounts,
    Header,
    HeaderBuilder,
    ExtendedDnsErrorCode,
    TransactionIdGenerator,
    peekMessageId,
    patchMessageId,
    Query,
    LowerQuery,
    EdnsFlags,
    EdnsCookie,
    EdnsExtendedError,
    Edns,
    DnsMessage,
    MessageBuilder,
    MessageFinalizer,
    MessageVerifier,
    UpdateMessage,
    NotifyMessage,
    NotifyTarget,
    NotifyTracker,
    TsigKeyEntry,
    TsigKeyRing,
    CatalogZone,
    // Part B: xfer_*
    Protocol,
    DnsAddr,
    SerialMessage,
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
    DnsResponseStream,
    DnsRequestSender,
    DnsHandle,
    RetryPolicy,
    RetryableError,
    RetryDecision,
    RetryExecutionReport,
    RetryDnsHandle,
    DnsExchangeChannel,
    DnsExchange,
    DnsExchangeBackground,
    DnsExchangeConnect,
    QueryIdAllocator,
    DnsMultiplexer,
    DnsMultiplexerSerialResponse,
    DnssecDnsHandle,
    DnssecConfig,
    DnssecProofSummary,
    chaseCnameChain,
    synthesizeDnameTarget,
    AxfrClient,
    AxfrServer,
    IxfrClient,
    DnsCacheConfig,
    CacheLookupStatus,
    DnsResponseCache,
    NameServerEntry,
    NameServerPool,
    StubResolverConfig,
    WirePacketDissector,
    DigFormatOptions,
    formatMessageDig,
    EndpointCandidate,
    HappyEyeballsSelector,
    TransportFallbackChain,
    LatencyHistogram,
    // Part B: transport_*
    BufDnsStreamHandle,
    NextRandomUdpSocket,
    UdpSocketConfig,
    UdpValidationStatus,
    validateUdpResponsePacket,
    UdpStream,
    UdpClientStream,
    UdpRateLimiter,
    RrlAction,
    encodeTcpFrame,
    decodeTcpFrame,
    TcpKeepaliveConfig,
    TcpFrameReader,
    TcpStream,
    TcpClientStream,
    TcpConnectionPool,
    DOT_ALPN_PROTOCOL,
    TlsVersion,
    TlsVerifyMode,
    validateSniHostname,
    computeSpkiSha256Pin,
    verifySpkiPin,
    TlsConfig,
    TlsClientStream,
    TlsServer,
    OpensslTlsClientStream,
    NativeTlsClientStream,
    MIME_APPLICATION_DNS,
    HttpsMethod,
    HttpsRequest,
    HttpsResponse,
    HttpsClientStream,
    HttpsServer,
    H2DoHFrameType,
    H2DoHFrameHeader,
    H2DoHSettings,
    H2DoHConnection,
    DOQ_ALPN_PROTOCOL,
    DoqErrorCode,
    QuicConfig,
    isSafeForDoq0Rtt,
    QuicClientStream,
    QuicServer,
    MdnsQueryType,
    mdnsIpv4Addr,
    mdnsIpv6Addr,
    isMdnsLocalDomain,
    hasCacheFlushBit,
    withCacheFlushBit,
    stripCacheFlushBit,
    MdnsKnownAnswer,
    MdnsClientStream,
    MdnsServiceDescriptor,
    AclAction,
    CidrRule,
    ZoneAuthority,
    DnsRequestContext,
    DnsServerRouter,
    encodeQuicVarIntInto,
    decodeQuicVarInt,
    H3DoHClient,
    Query0x20Randomizer,
    ForwarderRule,
    ConditionalForwarder,
} from "trust-dns-proto";

fn expect(cond: bool): !void {
    if (!cond) {
        return error.TestAssertionFailed;
    }
}

fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // =========================================================================
    // 1. Header, OpCode, ResponseCode, Extended RCODE, TransactionIdGenerator
    // =========================================================================
    {
        let h = HeaderBuilder.new()
            .withId(0x42AF)
            .withMessageType(MessageType.Response)
            .withOpCode(OpCode.Query)
            .withAuthoritative(true)
            .withRecursionDesired(true)
            .withRecursionAvailable(true)
            .withAuthenticData(true)
            .withResponseCode(ResponseCode.BADVERS)
            .withCounts(HeaderCounts.init(1, 2, 0, 1))
            .build();

        const raw = h.toBytes();
        try expect(raw.len == DNS_HEADER_LEN);
        const decoded = try Header.fromBytes(raw[0..12]);
        try expect(decoded.getId() == 0x42AF);
        try expect(decoded.isResponse());
        try expect(decoded.isAuthoritative());
        try expect(decoded.isAuthenticData());
        try expect(decoded.getAnswerCount() == 2);
        // Base RCODE is low 4 bits of 16 (= 0); merge high bits (= 1) -> BADVERS (16)
        let merged = decoded;
        merged.mergeExtendedRcode(h.extendedRcodeHigh());
        try expect(merged.getResponseCode().equals(ResponseCode.BADVERS));

        let mut_raw = raw;
        try patchMessageId(mut_raw[0..12], 0x1337);
        try expect((try peekMessageId(mut_raw[0..12])) == 0x1337);

        let id_gen = TransactionIdGenerator.init(99);
        const id1 = id_gen.nextNonZeroId();
        const id2 = id_gen.nextNonZeroId();
        try expect(id1 != 0 && id2 != 0 && id1 != id2);
    }

    // =========================================================================
    // 2. Query, LowerQuery, Edns, Cookie, EDE, DnsMessage Wire Round-Trip & Truncation
    // =========================================================================
    {
        const q = try Query.fromAscii("Example.COM.", RecordType.A);
        const lq = q.toLower();
        const q2 = try Query.fromAscii("example.com.", RecordType.A);
        try expect(q.equals(q2));
        try expect(lq.equals(q2.toLower()));

        let msg = try DnsMessage.newDnssecQuery(alloc, 0xABCD, q);
        defer msg.deinit(alloc);
        msg.setMessageType(MessageType.Response);
        msg.setAuthoritative(true);
        msg.setResponseCode(ResponseCode.BADCOOKIE);

        const a_rec = Record.fromRdata(q.getName(), 300, RData { A: A.init(93, 184, 216, 34) });
        try msg.addAnswer(alloc, a_rec);

        const client_cookie: [8]u8 = [1, 2, 3, 4, 5, 6, 7, 8];
        const cookie = EdnsCookie.initClientOnly(client_cookie);
        try msg.extensionsMut().setCookie(alloc, cookie);
        try msg.extensionsMut().setExtendedError(alloc, ExtendedDnsErrorCode.DnssecBogus.toU16(), "bad sig");

        const wire = try msg.toBytes(alloc);
        defer alloc.free(wire);

        // Dissect wire offsets
        const offsets = try WirePacketDissector.dissect(wire);
        try expect(!offsets.has_trailing_bytes);
        try expect(offsets.end_offset == wire.len);

        // Round-trip decode
        let decoded = try DnsMessage.fromBytes(alloc, wire);
        defer decoded.deinit(alloc);
        try expect(decoded.getId() == 0xABCD);
        try expect(decoded.answerCount() == 1);
        try expect(decoded.hasEdns());
        try expect(decoded.getResponseCode().equals(ResponseCode.BADCOOKIE));
        if (ed := decoded.extensions()) {
            try expect(ed.isDnssecOk());
            const got_cookie_opt: EdnsCookie? = ed.getCookie() catch |e| return e;
            if (got_cookie := got_cookie_opt) {
                try expect(got_cookie.clientBytes()[0] == 1);
            } else {
                return error.TestAssertionFailed;
            }
            const ede_maybe: EdnsExtendedError? = ed.getExtendedError(alloc) catch |e| return e;
            if (ede_opt := ede_maybe) {
                let ede = ede_opt;
                defer ede.deinit(alloc);
                try expect(ede.getInfoCode() == 6);
                try expect(bytesEq(ede.getExtraText(), "bad sig"));
            } else {
                return error.TestAssertionFailed;
            }
        } else {
            return error.TestAssertionFailed;
        }

        // Format dig-style diagnostic output
        const dig_txt = try formatMessageDig(alloc, &decoded, DigFormatOptions.full());
        defer alloc.free(dig_txt);
        try expect(dig_txt.len > 40);

        // Truncation check: encode with tiny max_size = 48 -> TC=1
        const trunc_wire = try msg.toBytesWithMaxSize(alloc, 48);
        defer alloc.free(trunc_wire);
        let trunc_msg = try DnsMessage.fromBytes(alloc, trunc_wire);
        defer trunc_msg.deinit(alloc);
        try expect(trunc_msg.isTruncated());
    }

    // =========================================================================
    // 3. TSIG MessageFinalizer + MessageVerifier & TsigKeyRing
    // =========================================================================
    {
        const key_name = try Name.fromAscii("tsig.example.com.");
        const secret = "super-secret-tsig-key-material-32";
        const signer = try TsigSigner.init(alloc, key_name, TsigAlgorithm.HmacSha256, secret, 300);
        let fin = MessageFinalizer.withTsig(signer, 1700000000, 300);
        defer fin.deinit(alloc);

        const q = try Query.fromAscii("secure.example.com.", RecordType.A);
        let req = try DnsMessage.newQuery(alloc, 0x7777, q);
        defer req.deinit(alloc);

        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        const emit_res = try req.emitWithFinalizer(alloc, *enc, *fin);
        try expect(emit_res.isComplete());

        let decoded = try DnsMessage.fromBytes(alloc, enc.asSlice());
        defer decoded.deinit(alloc);
        try expect(decoded.sig0Count() == 1);

        let ring = TsigKeyRing.empty();
        defer ring.deinit(alloc);
        const kentry = try TsigKeyEntry.init(alloc, key_name, TsigAlgorithm.HmacSha256, secret, 1600000000, 1800000000);
        try ring.addKey(alloc, kentry);
        try expect(ring.findActive(key_name, 1700000000) != null);
        try expect(ring.findActive(key_name, 1900000000) == null);
    }

    // =========================================================================
    // 4. RFC 2136 Dynamic Update (UpdateMessage create/CAS/delete + applyToZone)
    // =========================================================================
    {
        const origin = try Name.fromAscii("dyn.example.com.");
        const host = try Name.fromAscii("web.dyn.example.com.");
        let zone = RrsetMap.empty();
        defer zone.deinit(alloc);

        let rr1 = try RecordSet.fromRecord(alloc, Record.fromRdata(host, 120, RData { A: A.init(10, 0, 0, 1) }));
        defer rr1.deinit(alloc);

        let upd_create = try UpdateMessage.create(alloc, 10, &rr1, origin, true);
        defer upd_create.deinit(alloc);
        try expect(upd_create.validate().isOk());
        const rc1 = try upd_create.applyToZone(alloc, *zone, 1);
        try expect(rc1.isNoError());
        try expect(zone.getByNameAndType(host, RecordType.A) != null);

        // Second create on existing RRset must fail with YXRRSet
        const rc_dup = try upd_create.applyToZone(alloc, *zone, 2);
        try expect(rc_dup.equals(ResponseCode.YXRRSet));

        // Compare-And-Swap 10.0.0.1 -> 10.0.0.2
        let rr2 = try RecordSet.fromRecord(alloc, Record.fromRdata(host, 120, RData { A: A.init(10, 0, 0, 2) }));
        defer rr2.deinit(alloc);
        let upd_cas = try UpdateMessage.compareAndSwap(alloc, 11, &rr1, &rr2, origin, false);
        defer upd_cas.deinit(alloc);
        const rc2 = try upd_cas.applyToZone(alloc, *zone, 3);
        try expect(rc2.isNoError());

        // Delete entire RRset
        let upd_del = try UpdateMessage.deleteRrset(alloc, 12, host, RecordType.A, origin, DNSClass.IN, false);
        defer upd_del.deinit(alloc);
        const rc3 = try upd_del.applyToZone(alloc, *zone, 4);
        try expect(rc3.isNoError());
    }

    // =========================================================================
    // 5. DnsExchange, RetryDnsHandle (SERVFAIL retry & TC=1 TCP fallback), Multiplexer
    // =========================================================================
    {
        const srv_addr = DnsAddr.initV4(8, 8, 8, 8, 53);
        let primary = DnsRequestSender.init(srv_addr, Protocol.Udp);
        let fallback = DnsRequestSender.init(srv_addr, Protocol.Tcp);

        // Queue 1: SERVFAIL on UDP; Queue 2: TC=1 truncated on UDP; Queue 3: clean answer on TCP
        const q = try Query.fromAscii("retry.example.com.", RecordType.A);
        let sf_msg = DnsMessage.errorMsg(1, OpCode.Query, ResponseCode.ServFail);
        try sf_msg.addQuery(alloc, q);
        try primary.enqueueResponse(alloc, try DnsResponse.fromMessage(alloc, sf_msg, srv_addr, Protocol.Udp));

        let tc_msg = DnsMessage.errorMsg(1, OpCode.Query, ResponseCode.NoError);
        tc_msg.setTruncated(true);
        try tc_msg.addQuery(alloc, q);
        try primary.enqueueResponse(alloc, try DnsResponse.fromMessage(alloc, tc_msg, srv_addr, Protocol.Udp));

        let ok_msg = DnsMessage.errorMsg(1, OpCode.Query, ResponseCode.NoError);
        try ok_msg.addQuery(alloc, q);
        try ok_msg.addAnswer(alloc, Record.fromRdata(q.getName(), 60, RData { A: A.init(1, 2, 3, 4) }));
        try fallback.enqueueResponse(alloc, try DnsResponse.fromMessage(alloc, ok_msg, srv_addr, Protocol.Tcp));

        let retry_handle = RetryDnsHandle.withPolicy(primary, RetryPolicy.aggressive(3));
        retry_handle.setTcpFallback(alloc, fallback);
        defer retry_handle.deinit(alloc);

        let req = try DnsRequest.fromQuery(alloc, 1, q, DnsRequestOptions.defaultOptions());
        defer req.deinit(alloc);
        let rep = RetryExecutionReport.empty();
        defer rep.deinit(alloc);

        let final_resp = try retry_handle.sendWithReport(alloc, *req, *rep);
        defer final_resp.deinit(alloc);
        try expect(rep.didSucceed());
        try expect(rep.attemptCount() == 3);
        try expect(final_resp.getProtocol() == Protocol.Tcp);
        try expect(final_resp.answerCount() == 1);

        // DnsMultiplexer round-trip + timeout expiration
        let mux = DnsMultiplexer.withConfig(srv_addr, Protocol.Tcp, 1000, 16, 42);
        defer mux.deinit(alloc);
        const wid = try mux.sendRequest(alloc, *req, 100);
        try expect(mux.inFlightCount() == 1);
        let out_serial = mux.popOutgoing() orelse return error.TestAssertionFailed;
        defer out_serial.deinit(alloc);
        try expect((try out_serial.peekId()) == wid);

        // Build matching wire response using wid
        let mresp_msg = DnsMessage.errorMsg(wid, OpCode.Query, ResponseCode.NoError);
        defer mresp_msg.deinit(alloc);
        try mresp_msg.addQuery(alloc, q);
        let in_serial = try SerialMessage.fromMessage(alloc, &mresp_msg, srv_addr);
        defer in_serial.deinit(alloc);

        let demuxed = (try mux.receiveSerialMessage(alloc, &in_serial)).?;
        defer demuxed.deinit(alloc);
        try expect(demuxed.getOriginalId() == req.getId());
        try expect(mux.inFlightCount() == 0);
    }

    // =========================================================================
    // 6. DNSSEC CNAME/DNAME Chasing & AXFR/IXFR Zone Transfers & Cache/Resolver
    // =========================================================================
    {
        const alias1 = try Name.fromAscii("a.example.com.");
        const alias2 = try Name.fromAscii("b.example.com.");
        const target = try Name.fromAscii("c.example.com.");
        let cnames: [2]Record = [
            Record.fromRdata(alias1, 60, RData { CNAME: CNAME.init(alias2) }),
            Record.fromRdata(alias2, 60, RData { CNAME: CNAME.init(target) }),
        ];
        const chase = chaseCnameChain(alias1, cnames[0..2], 8);
        try expect(chase.isOk());
        try expect(chase.hops == 2);
        try expect(chase.final_name.equals(target));

        const dname_orig = try Name.fromAscii("old.example.");
        const dname_tgt = try Name.fromAscii("new.example.");
        const sub = try Name.fromAscii("www.old.example.");
        const synth_opt: Name? = synthesizeDnameTarget(sub, dname_orig, dname_tgt) catch |e| return e;
        const synth = synth_opt orelse return error.TestAssertionFailed;
        try expect(synth.equals(try Name.fromAscii("www.new.example.")));

        // AXFR Server -> Client round-trip
        const z_orig = try Name.fromAscii("axfr.example.");
        const soa = SOA.init(try Name.fromAscii("ns1.axfr.example."), try Name.fromAscii("host.axfr.example."), 20260101, 3600, 600, 86400, 300);
        const soa_rec = Record.fromRdata(z_orig, 3600, RData { SOA: soa });
        let body_recs: [1]Record = [
            Record.fromRdata(try Name.fromAscii("www.axfr.example."), 300, RData { A: A.init(192, 0, 2, 10) }),
        ];
        let axfr_client = AxfrClient.init(z_orig, DNSClass.IN);
        defer axfr_client.deinit(alloc);
        let axfr_req = try axfr_client.buildRequest(alloc, 55);
        defer axfr_req.deinit(alloc);

        const axfr_srv = AxfrServer.init();
        let chunks = std.ArrayListUnmanaged(DnsMessage).empty;
        defer {
            let ci: usize = 0;
            while (ci < chunks.items.len) { chunks.items[ci].deinit(alloc); ci += 1; }
            chunks.deinit(alloc);
        }
        const n_chunks = try axfr_srv.buildResponseChunks(alloc, axfr_req.getMessage(), &soa_rec, body_recs[0..1], *chunks);
        try expect(n_chunks == 1);
        const done = try axfr_client.ingestMessage(alloc, &chunks.items[0]);
        try expect(done && axfr_client.isComplete());

        // Cache + Serve-Stale + NameServerPool + StubResolverConfig
        let cache = DnsResponseCache.init(DnsCacheConfig.defaultConfig());
        defer cache.deinit(alloc);
        const cq = try Query.fromAscii("cached.example.", RecordType.A);
        let cmsg = DnsMessage.errorMsg(1, OpCode.Query, ResponseCode.NoError);
        defer cmsg.deinit(alloc);
        try cmsg.addQuery(alloc, cq);
        try cmsg.addAnswer(alloc, Record.fromRdata(cq.getName(), 60, RData { A: A.init(203, 0, 113, 5) }));
        try expect(try cache.insertMessage(alloc, cq, &cmsg, 1000));

        let status = CacheLookupStatus.Miss;
        const hit1_opt: DnsMessage? = cache.lookup(alloc, cq, 99, 1020, false, *status) catch |e| return e;
        let hit1 = hit1_opt orelse return error.TestAssertionFailed;
        defer hit1.deinit(alloc);
        try expect(status == CacheLookupStatus.PositiveHit);
        try expect(hit1.answersSlice()[0].getTtl() == 40);

        // Past fresh TTL (1060), serve-stale returns StaleHit
        const hit2_opt: DnsMessage? = cache.lookup(alloc, cq, 100, 1100, true, *status) catch |e| return e;
        let hit2 = hit2_opt orelse return error.TestAssertionFailed;
        defer hit2.deinit(alloc);
        try expect(status == CacheLookupStatus.StaleHit);

        let stub = StubResolverConfig.init(1);
        defer stub.deinit(alloc);
        try stub.addSearchDomain(alloc, try Name.fromAscii("corp.local."));
        let cands = std.ArrayListUnmanaged(Name).empty;
        defer cands.deinit(alloc);
        const n_cands = try stub.expandCandidates(alloc, "db", *cands);
        try expect(n_cands == 2);
    }

    // =========================================================================
    // 7. Transports: UDP, TCP, DoT (TLS/SPKI), DoH (GET+POST), H2, DoQ, DoH3, mDNS, Server
    // =========================================================================
    {
        // UDP port randomization & RRL
        let rng_sock = NextRandomUdpSocket.init(DnsAddr.unspecifiedV4(0), 12345);
        const b1 = try rng_sock.nextBindAddr();
        const b2 = try rng_sock.nextBindAddr();
        try expect(b1.getPort() >= 49152 && b2.getPort() >= 49152 && b1.getPort() != b2.getPort());

        let rrl = UdpRateLimiter.init(2, 2);
        const cli = DnsAddr.initV4(198, 51, 100, 7, 54321);
        try expect(rrl.evaluate(cli, 10) == RrlAction.Allow);

        // TCP incremental partial-read framing
        const q = try Query.fromAscii("tcp.example.", RecordType.A);
        let tmsg = try DnsMessage.newQuery(alloc, 0x3344, q);
        defer tmsg.deinit(alloc);
        const twire = try tmsg.toBytes(alloc);
        defer alloc.free(twire);
        const framed = try encodeTcpFrame(alloc, twire);
        defer alloc.free(framed);

        let reader = TcpFrameReader.init(DnsAddr.localhostV4(53));
        defer reader.deinit(alloc);
        let out_msgs = std.ArrayListUnmanaged(SerialMessage).empty;
        defer {
            let i: usize = 0;
            while (i < out_msgs.items.len) { out_msgs.items[i].deinit(alloc); i += 1; }
            out_msgs.deinit(alloc);
        }
        // Feed 1 byte at a time to stress partial reads
        let bi: usize = 0;
        while (bi < framed.len) {
            * = try reader.feedBytes(alloc, framed[bi..(bi + 1)], *out_msgs);
            bi += 1;
        }
        try expect(out_msgs.items.len == 1);
        try expect(bytesEq(out_msgs.items[0].bytes(), twire));

        // DoT TLS SNI + SPKI Pinning
        try expect(validateSniHostname("dns.google"));
        try expect(!validateSniHostname("1.1.1.1"));
        const fake_spki = "subject-public-key-info-der-bytes";
        const pin = computeSpkiSha256Pin(fake_spki);
        let tls_cfg = try TlsConfig.init("dns.google");
        try tls_cfg.addSpkiPin(alloc, pin);
        let tls_cli = TlsClientStream.init(DnsAddr.initV4(8, 8, 8, 8, 853), tls_cfg, 77, 1000);
        defer tls_cli.deinit(alloc);
        try tls_cli.tlsMut().completeHandshake(TlsVersion.Tls13, DOT_ALPN_PROTOCOL, fake_spki, false);
        try expect(tls_cli.isEstablished());

        // DoH GET (base64url) & POST round-trip via HttpsClientStream + HttpsServer
        let doh_cli = try HttpsClientStream.init(DnsAddr.initV4(1, 1, 1, 1, 443), "cloudflare-dns.com", "/dns-query");
        doh_cli.setMethod(HttpsMethod.Get);
        let doh_req_in = try DnsRequest.fromQuery(alloc, 0x9999, q, DnsRequestOptions.defaultOptions());
        defer doh_req_in.deinit(alloc);
        let http_get = try doh_cli.buildRequest(alloc, *doh_req_in);
        defer http_get.deinit(alloc);
        try expect(!http_get.validate().isError());

        let doh_srv = try HttpsServer.init(DnsAddr.unspecifiedV4(443), "/dns-query");
        let srv_decoded = try doh_srv.decodeRequest(alloc, &http_get);
        defer srv_decoded.deinit(alloc);
        try expect(srv_decoded.getId() == 0); // RFC 8484 ID=0

        // DoQ (RFC 9250) ID=0 enforcement + QuicClientStream <-> QuicServer
        const qcfg = try QuicConfig.init("dns.adguard.com");
        let doq_cli = QuicClientStream.init(DnsAddr.initV4(94, 140, 14, 14, 853), qcfg);
        defer doq_cli.deinit(alloc);
        try expect(isSafeForDoq0Rtt(&doh_req_in));
        const sid = try doq_cli.sendRequest(alloc, *doh_req_in);
        try expect(sid == 0);
        const qbytes = doq_cli.getStreamSendBytes(sid) orelse return error.TestAssertionFailed;
        let doq_srv = QuicServer.init(DnsAddr.unspecifiedV4(853));
        let doq_qmsg = try doq_srv.decodeQueryStream(alloc, sid, qbytes);
        defer doq_qmsg.deinit(alloc);
        try expect(doq_qmsg.getId() == 0);

        // DoH3 varint + frame codec + 0x20 case randomizer + Happy Eyeballs + LatencyHistogram
        let vbuf: [8]u8 = [0; 8];
        const vlen = try encodeQuicVarIntInto(vbuf[0..8], 151288809941952652);
        const vdec = try decodeQuicVarInt(vbuf[0..vlen]);
        try expect(vdec.value == 151288809941952652 && vdec.consumed == 8);

        let r0x20 = Query0x20Randomizer.init(42);
        const orig_n = try Name.fromAscii("www.example.com.");
        const rand_n = try r0x20.randomizeName(orig_n);
        try expect(rand_n.equals(orig_n));

        // mDNS (.local., cache-flush bit, service descriptor)
        try expect(mdnsIpv4Addr().isMulticast());
        try expect(mdnsIpv6Addr().isMulticast());
        try expect(isMdnsLocalDomain(try Name.fromAscii("printer.local.")));
        try expect(!isMdnsLocalDomain(try Name.fromAscii("example.com.")));
        try expect(hasCacheFlushBit(withCacheFlushBit(1)));
        try expect(stripCacheFlushBit(withCacheFlushBit(1)) == 1);

        const svc = try MdnsServiceDescriptor.init("_http._tcp.local.", "web._http._tcp.local.", "box.local.", 8080);
        let ann = try svc.buildAnnouncementMessage(alloc);
        defer ann.deinit(alloc);
        try expect(ann.isAuthoritative() && ann.answerCount() == 1 && ann.additionalCount() == 1);

        // Unified DnsServerRouter + ACL + ZoneAuthority
        let router = DnsServerRouter.init();
        defer router.deinit(alloc);
        const acl_net: [4]u8 = [10, 0, 0, 0];
        try router.aclMut().addRule(alloc, try CidrRule.initV4(acl_net, 8, AclAction.Allow));
        let zauth = ZoneAuthority.init(try Name.fromAscii("srv.test."), DNSClass.IN, 1);
        * = try zauth.upsertRecord(alloc, Record.fromRdata(try Name.fromAscii("api.srv.test."), 300, RData { A: A.init(10, 1, 2, 3) }));
        try router.storeMut().addZone(alloc, zauth);

        let sq = try DnsMessage.newQuery(alloc, 77, try Query.fromAscii("api.srv.test.", RecordType.A));
        defer sq.deinit(alloc);
        const req_ctx = DnsRequestContext.init(DnsAddr.initV4(10, 2, 3, 4, 12345), Protocol.Udp, 500, 32);
        const sresp_opt: DnsMessage? = router.handleMessage(alloc, &sq, req_ctx) catch |e| return e;
        let sresp = sresp_opt orelse return error.TestAssertionFailed;
        defer sresp.deinit(alloc);
        try expect(sresp.getResponseCode().isNoError());
        try expect(sresp.answerCount() == 1);

        // LatencyHistogram + HappyEyeballsSelector
        let hist = LatencyHistogram.init();
        hist.observe(2);
        hist.observe(8);
        hist.observe(40);
        try expect(hist.totalCount() == 3 && hist.minMs() == 2 && hist.maxMs() == 40);

        let he = HappyEyeballsSelector.init(true);
        let eps: [3]EndpointCandidate = [
            EndpointCandidate.init(DnsAddr.initV4(1, 1, 1, 1, 53), Protocol.Udp, 10),
            EndpointCandidate.init(DnsAddr.localhostV6(53), Protocol.Udp, 10),
            EndpointCandidate.init(DnsAddr.initV4(8, 8, 8, 8, 53), Protocol.Udp, 20),
        ];
        let ordered = std.ArrayListUnmanaged(EndpointCandidate).empty;
        defer ordered.deinit(alloc);
        const n_ord = try he.interleave(alloc, eps[0..3], *ordered);
        try expect(n_ord == 3 && ordered.items[0].isV6() && !ordered.items[1].isV6());
    }
}
