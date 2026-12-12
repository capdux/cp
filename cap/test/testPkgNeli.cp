// Tests for neli (crates.io/neli@0.7.5)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    NlFamily,
    Nlmsg,
    NlmF,
    NlmFFlags,
    Rtm,
    Iff,
    Ifla,
    Ifa,
    Rta,
    RtAddrFamily,
    RtTable,
    Rtn,
    Rtprot,
    RtScope,
    Nl80211IfType,
    Buffer,
    ByteReader,
    Groups,
    Nlattr,
    AttrList,
    Nlmsghdr,
    NlPayload,
    Nlmsgerr,
    Genlmsghdr,
    GenlFamilyRegistry,
    parseNewFamilyResponse,
    Ifinfomsg,
    Rtmsg,
    RtnlLinkStats64,
    LinkRequestBuilder,
    RouteRequestBuilder,
    AddrRequestBuilder,
    RtnlStateCache,
    CbId,
    CnMsg,
    ProcEvent,
    ProcEventType,
    Nfgenmsg,
    NfnlBatch,
    NfnlSubsys,
    NftMsg,
    freqMhzToChannel,
    channelToFreqMhz,
    buildNewInterfaceEvent,
    WlanInterfaceInfo,
    InetDiagReqV2,
    InetDiagMsg,
    TcpState,
    AuditStatus,
    findAuditField,
    KobjectUevent,
    UeventAction,
    XfrmId,
    XfrmSelector,
    TaskstatsSummary,
    FibRuleHdr,
    NetnsMessage,
    NlRouter,
    AsyncNlRouter,
    validateNetlinkDatagram,
    formatMacAlloc,
    parseMac,
} from "neli";

test("neli: Nlmsghdr, Nlattr nested attributes, and RTNetlink Link/Route/Addr round-trip", () => {
    const allocator = std.testing.allocator;

    // Build an RTM_NEWLINK message via LinkRequestBuilder
    let lb = LinkRequestBuilder.init(allocator);
    defer lb.deinit();
    * = lb.setIndex(2).setUp(true);
    try lb.setName("eth0");
    try lb.setMtu(1500);
    const mac = try parseMac("aa:bb:cc:dd:ee:ff");
    try lb.setMacAddress(mac);

    let link_msg = try lb.buildSetLink(10);
    defer link_msg.deinit();
    link_msg.nl_type = Rtm.NEWLINK;

    let wire = Buffer.init(allocator);
    defer wire.deinit();
    try link_msg.serialize(&wire);

    const vrep = validateNetlinkDatagram(wire.asSlice());
    expect(vrep.is_valid);
    expect(vrep.message_count == 1);

    let r = ByteReader.init(wire.asSlice());
    let decoded = try Nlmsghdr.deserialize(allocator, &r);
    defer decoded.deinit();
    expect(decoded.nl_type == Rtm.NEWLINK);
    expect(decoded.nl_seq == 10);

    // Apply to RtnlStateCache
    let cache = RtnlStateCache.init(allocator);
    defer cache.deinit();
    try cache.applyMessage(&decoded);
    expect(cache.linkCount() == 1);
    const cached = cache.findLinkByName("eth0").?;
    expect(cached.ifindex == 2);
    expect(cached.mtu == 1500);
    expect(cached.isUp());
    const mac_str = try formatMacAlloc(allocator, cached.mac);
    defer allocator.free(mac_str);
    expect(std.mem.eql(u8, mac_str, "aa:bb:cc:dd:ee:ff"));

    // RouteRequestBuilder + AddrRequestBuilder + RtnlLinkStats64
    let rb = RouteRequestBuilder.initV4(allocator);
    defer rb.deinit();
    try rb.setDstV4([10, 0, 0, 0], 8);
    try rb.setGatewayV4([192, 168, 1, 1]);
    try rb.setOif(2);
    let rmsg = try rb.buildAddRoute(11);
    defer rmsg.deinit();
    try cache.applyMessage(&rmsg);
    expect(cache.routeCount() == 1);

    let ab = try AddrRequestBuilder.initV4(allocator, 2, [192, 168, 1, 10], 24);
    defer ab.deinit();
    let amsg = try ab.buildAdd(12);
    defer amsg.deinit();
    try cache.applyMessage(&amsg);
    expect(cache.addrCount() == 1);

    let stats_buf = Buffer.init(allocator);
    defer stats_buf.deinit();
    const st_in = RtnlLinkStats64{ .rx_packets = 100, .tx_packets = 200, .rx_bytes = 9000, .tx_bytes = 18000 };
    try st_in.serialize(&stats_buf);
    const st_out = try RtnlLinkStats64.deserialize(stats_buf.asSlice());
    expect(st_out.rx_packets == 100 && st_out.tx_bytes == 18000);
});

test("neli: GenlFamilyRegistry + NlRouter family resolution and multicast dispatch", () => {
    const allocator = std.testing.allocator;

    let reg = GenlFamilyRegistry.init(allocator);
    defer reg.deinit();
    const fam = try reg.registerFamily("nl80211", 1);
    const scan_gid = reg.allocMcastGroupId();
    try fam.addMcastGroup("scan", scan_gid);

    let groups = Groups.empty(allocator);
    defer groups.deinit();
    try groups.addGroup(scan_gid);

    let router = try NlRouter.connect(allocator, .generic, 4242, groups);
    defer router.deinit();

    const rx = try router.requestGenlFamily("nl80211");
    defer router.destroyReceiver(rx);

    // Pop sent GETFAMILY request and answer via GenlFamilyRegistry
    let sent_raw = router.socketMut().popOutgoingRaw().?;
    defer sent_raw.deinit();
    let req_r = ByteReader.init(sent_raw.bytes.asSlice());
    let req_msg = try Nlmsghdr.deserialize(allocator, &req_r);
    defer req_msg.deinit();

    let reply_msg = try reg.handleGetFamilyRequest(allocator, &req_msg);
    defer reply_msg.deinit();
    try router.socketMut().injectIncomingMsg(&reply_msg, 0, 0);

    const dispatched = try router.dispatchIncoming();
    expect(dispatched == 1);

    let fam_info = try router.resolveGenlFamilyFromRx(rx);
    defer fam_info.deinit();
    expect(std.mem.eql(u8, fam_info.family_name, "nl80211"));
    expect(fam_info.findMcastGroup("scan").? == scan_gid);

    // NL80211 interface event round-trip
    expect(freqMhzToChannel(2412).? == 1);
    expect(channelToFreqMhz(50, 36).? == 5180);
    let ev = try buildNewInterfaceEvent(allocator, fam_info.family_id, 0, 3, "wlan0", .station, 5180, [1, 2, 3, 4, 5, 6], 0);
    defer ev.deinit();
    let winfo = try WlanInterfaceInfo.parse(allocator, ev.nl_payload.payloadSlice().?);
    defer winfo.deinit();
    expect(std.mem.eql(u8, winfo.ifname, "wlan0"));
    expect(winfo.channel().? == 36);
});

test("neli: Process Connector, Netfilter batch, SockDiag, Audit, Uevent, XFRM, FibRule, Netns, Taskstats", () => {
    const allocator = std.testing.allocator;

    // Process Connector
    let pe_buf = Buffer.init(allocator);
    defer pe_buf.deinit();
    const pe = ProcEvent{
        .what = ProcEventType.FORK,
        .cpu = 2,
        .timestamp_ns = 123456789,
        .event_data = .{ .fork = .{ .parent_pid = 100, .parent_tgid = 100, .child_pid = 200, .child_tgid = 200 } },
    };
    try pe.serialize(&pe_buf);
    let cn = try CnMsg.init(allocator, CbId.init(1, 1), 1, 0, pe_buf.asSlice());
    defer cn.deinit();
    let cn_wire = try cn.toBytes(allocator);
    defer cn_wire.deinit();
    let cn_dec = try CnMsg.deserialize(allocator, cn_wire.asSlice());
    defer cn_dec.deinit();
    const pe_dec = try ProcEvent.deserialize(cn_dec.data.asSlice());
    expect(pe_dec.what == ProcEventType.FORK);

    // Netfilter batch
    let batch = NfnlBatch.init(allocator, NfnlSubsys.NFTABLES, 1);
    defer batch.deinit();
    let nf = Nfgenmsg.init(allocator, RtAddrFamily.INET, 0);
    defer nf.deinit();
    try batch.addMessage(NftMsg.NEWTABLE, NlmFFlags.fromBits(NlmF.REQUEST | NlmF.CREATE), &nf);
    let framed = try batch.serializeFramed(allocator);
    defer framed.deinit();
    expect(validateNetlinkDatagram(framed.asSlice()).message_count == 3);

    // SockDiag
    const diag_req = InetDiagReqV2.tcpV4All();
    let diag_buf = Buffer.init(allocator);
    defer diag_buf.deinit();
    try diag_req.serialize(&diag_buf);
    const diag_dec = try InetDiagReqV2.deserialize(diag_buf.asSlice());
    expect(diag_dec.sdiag_protocol == 6);
    expect(std.mem.eql(u8, TcpState.name(TcpState.LISTEN), "LISTEN"));

    // Audit
    let aud_buf = Buffer.init(allocator);
    defer aud_buf.deinit();
    try AuditStatus.enableForPid(999).serialize(&aud_buf);
    const aud_dec = try AuditStatus.deserialize(aud_buf.asSlice());
    expect(aud_dec.enabled == 1 && aud_dec.pid == 999);
    expect(std.mem.eql(u8, findAuditField("pid=42 exe=\"/usr/bin/app\"", "exe").?, "/usr/bin/app"));

    // Uevent
    let uev = try KobjectUevent.init(allocator, .add, "/devices/pci0000:00/net/eth0", "net", 55);
    defer uev.deinit();
    try uev.setProp("INTERFACE", "eth0");
    let uev_wire = try uev.serialize(allocator);
    defer uev_wire.deinit();
    let uev_dec = try KobjectUevent.parse(allocator, uev_wire.asSlice());
    defer uev_dec.deinit();
    expect(uev_dec.action == .add && uev_dec.seqnum == 55);
    expect(std.mem.eql(u8, uev_dec.getProp("INTERFACE").?, "eth0"));

    // XFRM + Taskstats + FibRule + Netns
    let xbuf = Buffer.init(allocator);
    defer xbuf.deinit();
    const xid = XfrmId{ .spi = 0x12345678, .proto = 50 };
    try xid.serialize(&xbuf);
    let xr = ByteReader.init(xbuf.asSlice());
    const xid_dec = try XfrmId.deserialize(&xr);
    expect(xid_dec.spi == 0x12345678);

    let ts_buf = Buffer.init(allocator);
    defer ts_buf.deinit();
    const ts = TaskstatsSummary{ .version = 8, .cpu_count = 4, .cpu_delay_total = 4000 };
    try ts.serialize(&ts_buf);
    const ts_dec = try TaskstatsSummary.deserialize(ts_buf.asSlice());
    expect(ts_dec.avgCpuDelayNs() == 1000);

    let fr = FibRuleHdr.init(allocator, RtAddrFamily.INET);
    defer fr.deinit();
    let fr_wire = try fr.toBytes(allocator);
    defer fr_wire.deinit();
    let fr_dec = try FibRuleHdr.deserialize(allocator, fr_wire.asSlice());
    defer fr_dec.deinit();
    expect(fr_dec.family == RtAddrFamily.INET);

    let ns = NetnsMessage.init(allocator);
    defer ns.deinit();
    try ns.setNsid(7);
    let ns_wire = try ns.toBytes(allocator);
    defer ns_wire.deinit();
    let ns_dec = try NetnsMessage.deserialize(allocator, ns_wire.asSlice());
    defer ns_dec.deinit();
    expect((try ns_dec.getNsid()).? == 7);
});
