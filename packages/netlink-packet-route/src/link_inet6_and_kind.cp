// RTNetlink IPv6 DevConf/Stats/ICMP6 binary structures & LinkInfoKind registry.
const std = @import("std");
import {
    RawRouteNla,
    RouteDecodeErr,
    RouteWireBuf,
    findRawNla,
    freeRawNlas,
    parseRawNlas,
    readCStringSafe,
    readI32LeSafe,
    readU16LeSafe,
    readU32LeSafe,
    readU64LeSafe,
} from "./common.cp";

/// Fixed-layout RTNetlink binary structure (228 bytes).
pub struct Inet6DevConf {
    forwarding: i32 = 0;
    hoplimit: i32 = 0;
    mtu6: i32 = 0;
    accept_ra: i32 = 0;
    accept_redirects: i32 = 0;
    autoconf: i32 = 0;
    dad_transmits: i32 = 0;
    rtr_solicits: i32 = 0;
    rtr_solicit_interval: i32 = 0;
    rtr_solicit_delay: i32 = 0;
    use_tempaddr: i32 = 0;
    temp_valid_lft: i32 = 0;
    temp_prefered_lft: i32 = 0;
    regen_max_retry: i32 = 0;
    max_desync_factor: i32 = 0;
    max_addresses: i32 = 0;
    force_mld_version: i32 = 0;
    accept_ra_defrtr: i32 = 0;
    accept_ra_pinfo: i32 = 0;
    accept_ra_rtr_pref: i32 = 0;
    rtr_probe_interval: i32 = 0;
    accept_ra_rt_info_max_plen: i32 = 0;
    proxy_ndp: i32 = 0;
    optimistic_dad: i32 = 0;
    accept_source_route: i32 = 0;
    mc_forwarding: i32 = 0;
    disable_ipv6: i32 = 0;
    accept_dad: i32 = 0;
    force_tllao: i32 = 0;
    ndisc_notify: i32 = 0;
    mldv1_unsolicited_report_interval: i32 = 0;
    mldv2_unsolicited_report_interval: i32 = 0;
    suppress_frag_ndisc: i32 = 0;
    accept_ra_from_local: i32 = 0;
    use_optimistic: i32 = 0;
    accept_ra_mtu: i32 = 0;
    stable_secret: i32 = 0;
    use_oif_addrs_only: i32 = 0;
    accept_ra_min_hop_limit: i32 = 0;
    ignore_routes_with_linkdown: i32 = 0;
    drop_unicast_in_l2_multicast: i32 = 0;
    drop_unsolicited_na: i32 = 0;
    keep_addr_on_down: i32 = 0;
    rtr_solicit_max_interval: i32 = 0;
    seg6_enabled: i32 = 0;
    seg6_require_hmac: i32 = 0;
    enhanced_dad: i32 = 0;
    addr_gen_mode: i32 = 0;
    disable_policy: i32 = 0;
    accept_ra_rt_info_min_plen: i32 = 0;
    ndisc_tclass: i32 = 0;
    rpl_seg_enabled: i32 = 0;
    ra_defrtr_metric: i32 = 0;
    ioam6_enabled: i32 = 0;
    ioam6_id: i32 = 0;
    ioam6_id_wide: i32 = 0;
    ndisc_evict_nocarrier: i32 = 0;

    pub const WIRE_LEN: usize = 228;

    pub static fn parse(b: []const u8): Inet6DevConf! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .forwarding = try readI32LeSafe(b[0..4]),
            .hoplimit = try readI32LeSafe(b[4..8]),
            .mtu6 = try readI32LeSafe(b[8..12]),
            .accept_ra = try readI32LeSafe(b[12..16]),
            .accept_redirects = try readI32LeSafe(b[16..20]),
            .autoconf = try readI32LeSafe(b[20..24]),
            .dad_transmits = try readI32LeSafe(b[24..28]),
            .rtr_solicits = try readI32LeSafe(b[28..32]),
            .rtr_solicit_interval = try readI32LeSafe(b[32..36]),
            .rtr_solicit_delay = try readI32LeSafe(b[36..40]),
            .use_tempaddr = try readI32LeSafe(b[40..44]),
            .temp_valid_lft = try readI32LeSafe(b[44..48]),
            .temp_prefered_lft = try readI32LeSafe(b[48..52]),
            .regen_max_retry = try readI32LeSafe(b[52..56]),
            .max_desync_factor = try readI32LeSafe(b[56..60]),
            .max_addresses = try readI32LeSafe(b[60..64]),
            .force_mld_version = try readI32LeSafe(b[64..68]),
            .accept_ra_defrtr = try readI32LeSafe(b[68..72]),
            .accept_ra_pinfo = try readI32LeSafe(b[72..76]),
            .accept_ra_rtr_pref = try readI32LeSafe(b[76..80]),
            .rtr_probe_interval = try readI32LeSafe(b[80..84]),
            .accept_ra_rt_info_max_plen = try readI32LeSafe(b[84..88]),
            .proxy_ndp = try readI32LeSafe(b[88..92]),
            .optimistic_dad = try readI32LeSafe(b[92..96]),
            .accept_source_route = try readI32LeSafe(b[96..100]),
            .mc_forwarding = try readI32LeSafe(b[100..104]),
            .disable_ipv6 = try readI32LeSafe(b[104..108]),
            .accept_dad = try readI32LeSafe(b[108..112]),
            .force_tllao = try readI32LeSafe(b[112..116]),
            .ndisc_notify = try readI32LeSafe(b[116..120]),
            .mldv1_unsolicited_report_interval = try readI32LeSafe(b[120..124]),
            .mldv2_unsolicited_report_interval = try readI32LeSafe(b[124..128]),
            .suppress_frag_ndisc = try readI32LeSafe(b[128..132]),
            .accept_ra_from_local = try readI32LeSafe(b[132..136]),
            .use_optimistic = try readI32LeSafe(b[136..140]),
            .accept_ra_mtu = try readI32LeSafe(b[140..144]),
            .stable_secret = try readI32LeSafe(b[144..148]),
            .use_oif_addrs_only = try readI32LeSafe(b[148..152]),
            .accept_ra_min_hop_limit = try readI32LeSafe(b[152..156]),
            .ignore_routes_with_linkdown = try readI32LeSafe(b[156..160]),
            .drop_unicast_in_l2_multicast = try readI32LeSafe(b[160..164]),
            .drop_unsolicited_na = try readI32LeSafe(b[164..168]),
            .keep_addr_on_down = try readI32LeSafe(b[168..172]),
            .rtr_solicit_max_interval = try readI32LeSafe(b[172..176]),
            .seg6_enabled = try readI32LeSafe(b[176..180]),
            .seg6_require_hmac = try readI32LeSafe(b[180..184]),
            .enhanced_dad = try readI32LeSafe(b[184..188]),
            .addr_gen_mode = try readI32LeSafe(b[188..192]),
            .disable_policy = try readI32LeSafe(b[192..196]),
            .accept_ra_rt_info_min_plen = try readI32LeSafe(b[196..200]),
            .ndisc_tclass = try readI32LeSafe(b[200..204]),
            .rpl_seg_enabled = try readI32LeSafe(b[204..208]),
            .ra_defrtr_metric = try readI32LeSafe(b[208..212]),
            .ioam6_enabled = try readI32LeSafe(b[212..216]),
            .ioam6_id = try readI32LeSafe(b[216..220]),
            .ioam6_id_wide = try readI32LeSafe(b[220..224]),
            .ndisc_evict_nocarrier = try readI32LeSafe(b[224..228]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeI32Le(_.forwarding);
        try buf.writeI32Le(_.hoplimit);
        try buf.writeI32Le(_.mtu6);
        try buf.writeI32Le(_.accept_ra);
        try buf.writeI32Le(_.accept_redirects);
        try buf.writeI32Le(_.autoconf);
        try buf.writeI32Le(_.dad_transmits);
        try buf.writeI32Le(_.rtr_solicits);
        try buf.writeI32Le(_.rtr_solicit_interval);
        try buf.writeI32Le(_.rtr_solicit_delay);
        try buf.writeI32Le(_.use_tempaddr);
        try buf.writeI32Le(_.temp_valid_lft);
        try buf.writeI32Le(_.temp_prefered_lft);
        try buf.writeI32Le(_.regen_max_retry);
        try buf.writeI32Le(_.max_desync_factor);
        try buf.writeI32Le(_.max_addresses);
        try buf.writeI32Le(_.force_mld_version);
        try buf.writeI32Le(_.accept_ra_defrtr);
        try buf.writeI32Le(_.accept_ra_pinfo);
        try buf.writeI32Le(_.accept_ra_rtr_pref);
        try buf.writeI32Le(_.rtr_probe_interval);
        try buf.writeI32Le(_.accept_ra_rt_info_max_plen);
        try buf.writeI32Le(_.proxy_ndp);
        try buf.writeI32Le(_.optimistic_dad);
        try buf.writeI32Le(_.accept_source_route);
        try buf.writeI32Le(_.mc_forwarding);
        try buf.writeI32Le(_.disable_ipv6);
        try buf.writeI32Le(_.accept_dad);
        try buf.writeI32Le(_.force_tllao);
        try buf.writeI32Le(_.ndisc_notify);
        try buf.writeI32Le(_.mldv1_unsolicited_report_interval);
        try buf.writeI32Le(_.mldv2_unsolicited_report_interval);
        try buf.writeI32Le(_.suppress_frag_ndisc);
        try buf.writeI32Le(_.accept_ra_from_local);
        try buf.writeI32Le(_.use_optimistic);
        try buf.writeI32Le(_.accept_ra_mtu);
        try buf.writeI32Le(_.stable_secret);
        try buf.writeI32Le(_.use_oif_addrs_only);
        try buf.writeI32Le(_.accept_ra_min_hop_limit);
        try buf.writeI32Le(_.ignore_routes_with_linkdown);
        try buf.writeI32Le(_.drop_unicast_in_l2_multicast);
        try buf.writeI32Le(_.drop_unsolicited_na);
        try buf.writeI32Le(_.keep_addr_on_down);
        try buf.writeI32Le(_.rtr_solicit_max_interval);
        try buf.writeI32Le(_.seg6_enabled);
        try buf.writeI32Le(_.seg6_require_hmac);
        try buf.writeI32Le(_.enhanced_dad);
        try buf.writeI32Le(_.addr_gen_mode);
        try buf.writeI32Le(_.disable_policy);
        try buf.writeI32Le(_.accept_ra_rt_info_min_plen);
        try buf.writeI32Le(_.ndisc_tclass);
        try buf.writeI32Le(_.rpl_seg_enabled);
        try buf.writeI32Le(_.ra_defrtr_metric);
        try buf.writeI32Le(_.ioam6_enabled);
        try buf.writeI32Le(_.ioam6_id);
        try buf.writeI32Le(_.ioam6_id_wide);
        try buf.writeI32Le(_.ndisc_evict_nocarrier);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (296 bytes).
pub struct Inet6Stats {
    num: u64 = 0;
    in_pkts: u64 = 0;
    in_octets: u64 = 0;
    in_delivers: u64 = 0;
    out_forw_datagrams: u64 = 0;
    out_pkts: u64 = 0;
    out_octets: u64 = 0;
    in_hdr_errors: u64 = 0;
    in_too_big_errors: u64 = 0;
    in_no_routes: u64 = 0;
    in_addr_errors: u64 = 0;
    in_unknown_protos: u64 = 0;
    in_truncated_pkts: u64 = 0;
    in_discards: u64 = 0;
    out_discards: u64 = 0;
    out_no_routes: u64 = 0;
    reasm_timeout: u64 = 0;
    reasm_reqds: u64 = 0;
    reasm_oks: u64 = 0;
    reasm_fails: u64 = 0;
    frag_oks: u64 = 0;
    frag_fails: u64 = 0;
    frag_creates: u64 = 0;
    in_mcast_pkts: u64 = 0;
    out_mcast_pkts: u64 = 0;
    in_bcast_pkts: u64 = 0;
    out_bcast_pkts: u64 = 0;
    in_mcast_octets: u64 = 0;
    out_mcast_octets: u64 = 0;
    in_bcast_octets: u64 = 0;
    out_bcast_octets: u64 = 0;
    in_csum_errors: u64 = 0;
    in_no_ect_pkts: u64 = 0;
    in_ect1_pkts: u64 = 0;
    in_ect0_pkts: u64 = 0;
    in_ce_pkts: u64 = 0;
    reasm_overlaps: u64 = 0;

    pub const WIRE_LEN: usize = 296;

    pub static fn parse(b: []const u8): Inet6Stats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .num = try readU64LeSafe(b[0..8]),
            .in_pkts = try readU64LeSafe(b[8..16]),
            .in_octets = try readU64LeSafe(b[16..24]),
            .in_delivers = try readU64LeSafe(b[24..32]),
            .out_forw_datagrams = try readU64LeSafe(b[32..40]),
            .out_pkts = try readU64LeSafe(b[40..48]),
            .out_octets = try readU64LeSafe(b[48..56]),
            .in_hdr_errors = try readU64LeSafe(b[56..64]),
            .in_too_big_errors = try readU64LeSafe(b[64..72]),
            .in_no_routes = try readU64LeSafe(b[72..80]),
            .in_addr_errors = try readU64LeSafe(b[80..88]),
            .in_unknown_protos = try readU64LeSafe(b[88..96]),
            .in_truncated_pkts = try readU64LeSafe(b[96..104]),
            .in_discards = try readU64LeSafe(b[104..112]),
            .out_discards = try readU64LeSafe(b[112..120]),
            .out_no_routes = try readU64LeSafe(b[120..128]),
            .reasm_timeout = try readU64LeSafe(b[128..136]),
            .reasm_reqds = try readU64LeSafe(b[136..144]),
            .reasm_oks = try readU64LeSafe(b[144..152]),
            .reasm_fails = try readU64LeSafe(b[152..160]),
            .frag_oks = try readU64LeSafe(b[160..168]),
            .frag_fails = try readU64LeSafe(b[168..176]),
            .frag_creates = try readU64LeSafe(b[176..184]),
            .in_mcast_pkts = try readU64LeSafe(b[184..192]),
            .out_mcast_pkts = try readU64LeSafe(b[192..200]),
            .in_bcast_pkts = try readU64LeSafe(b[200..208]),
            .out_bcast_pkts = try readU64LeSafe(b[208..216]),
            .in_mcast_octets = try readU64LeSafe(b[216..224]),
            .out_mcast_octets = try readU64LeSafe(b[224..232]),
            .in_bcast_octets = try readU64LeSafe(b[232..240]),
            .out_bcast_octets = try readU64LeSafe(b[240..248]),
            .in_csum_errors = try readU64LeSafe(b[248..256]),
            .in_no_ect_pkts = try readU64LeSafe(b[256..264]),
            .in_ect1_pkts = try readU64LeSafe(b[264..272]),
            .in_ect0_pkts = try readU64LeSafe(b[272..280]),
            .in_ce_pkts = try readU64LeSafe(b[280..288]),
            .reasm_overlaps = try readU64LeSafe(b[288..296]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.num);
        try buf.writeU64Le(_.in_pkts);
        try buf.writeU64Le(_.in_octets);
        try buf.writeU64Le(_.in_delivers);
        try buf.writeU64Le(_.out_forw_datagrams);
        try buf.writeU64Le(_.out_pkts);
        try buf.writeU64Le(_.out_octets);
        try buf.writeU64Le(_.in_hdr_errors);
        try buf.writeU64Le(_.in_too_big_errors);
        try buf.writeU64Le(_.in_no_routes);
        try buf.writeU64Le(_.in_addr_errors);
        try buf.writeU64Le(_.in_unknown_protos);
        try buf.writeU64Le(_.in_truncated_pkts);
        try buf.writeU64Le(_.in_discards);
        try buf.writeU64Le(_.out_discards);
        try buf.writeU64Le(_.out_no_routes);
        try buf.writeU64Le(_.reasm_timeout);
        try buf.writeU64Le(_.reasm_reqds);
        try buf.writeU64Le(_.reasm_oks);
        try buf.writeU64Le(_.reasm_fails);
        try buf.writeU64Le(_.frag_oks);
        try buf.writeU64Le(_.frag_fails);
        try buf.writeU64Le(_.frag_creates);
        try buf.writeU64Le(_.in_mcast_pkts);
        try buf.writeU64Le(_.out_mcast_pkts);
        try buf.writeU64Le(_.in_bcast_pkts);
        try buf.writeU64Le(_.out_bcast_pkts);
        try buf.writeU64Le(_.in_mcast_octets);
        try buf.writeU64Le(_.out_mcast_octets);
        try buf.writeU64Le(_.in_bcast_octets);
        try buf.writeU64Le(_.out_bcast_octets);
        try buf.writeU64Le(_.in_csum_errors);
        try buf.writeU64Le(_.in_no_ect_pkts);
        try buf.writeU64Le(_.in_ect1_pkts);
        try buf.writeU64Le(_.in_ect0_pkts);
        try buf.writeU64Le(_.in_ce_pkts);
        try buf.writeU64Le(_.reasm_overlaps);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (48 bytes).
pub struct Inet6IcmpStats {
    num: u64 = 0;
    in_msgs: u64 = 0;
    in_errors: u64 = 0;
    out_msgs: u64 = 0;
    out_errors: u64 = 0;
    csum_errors: u64 = 0;

    pub const WIRE_LEN: usize = 48;

    pub static fn parse(b: []const u8): Inet6IcmpStats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .num = try readU64LeSafe(b[0..8]),
            .in_msgs = try readU64LeSafe(b[8..16]),
            .in_errors = try readU64LeSafe(b[16..24]),
            .out_msgs = try readU64LeSafe(b[24..32]),
            .out_errors = try readU64LeSafe(b[32..40]),
            .csum_errors = try readU64LeSafe(b[40..48]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.num);
        try buf.writeU64Le(_.in_msgs);
        try buf.writeU64Le(_.in_errors);
        try buf.writeU64Le(_.out_msgs);
        try buf.writeU64Le(_.out_errors);
        try buf.writeU64Le(_.csum_errors);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (28 bytes).
pub struct LinkXdpInfo {
    fd: i32 = 0;
    attached: u8 = 0;
    pad0: u8 = 0;
    pad1: u16 = 0;
    flags: u32 = 0;
    prog_id: u32 = 0;
    drv_prog_id: u32 = 0;
    skb_prog_id: u32 = 0;
    hw_prog_id: u32 = 0;

    pub const WIRE_LEN: usize = 28;

    pub static fn parse(b: []const u8): LinkXdpInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .fd = try readI32LeSafe(b[0..4]),
            .attached = b[4],
            .pad0 = b[5],
            .pad1 = try readU16LeSafe(b[6..8]),
            .flags = try readU32LeSafe(b[8..12]),
            .prog_id = try readU32LeSafe(b[12..16]),
            .drv_prog_id = try readU32LeSafe(b[16..20]),
            .skb_prog_id = try readU32LeSafe(b[20..24]),
            .hw_prog_id = try readU32LeSafe(b[24..28]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeI32Le(_.fd);
        try buf.writeU8(_.attached);
        try buf.writeU8(_.pad0);
        try buf.writeU16Le(_.pad1);
        try buf.writeU32Le(_.flags);
        try buf.writeU32Le(_.prog_id);
        try buf.writeU32Le(_.drv_prog_id);
        try buf.writeU32Le(_.skb_prog_id);
        try buf.writeU32Le(_.hw_prog_id);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Linux IFLA_INFO_KIND link device types.
pub const LinkInfoKind = enum(u8) {
    dummy,
    ifb,
    bridge,
    tun,
    nlmon,
    vlan,
    veth,
    vxlan,
    bond,
    ipvlan,
    ipvtap,
    macvlan,
    macvtap,
    gre_tap,
    gre_tap6,
    ip_tun,
    sit_tun,
    gre_tun,
    gre_tun6,
    vti,
    vrf,
    gtp,
    ipoib,
    wireguard,
    xfrm,
    macsec,
    hsr,
    geneve,
    bareudp,
    netkit,
    can,
    vcan,
    vxcan,
    team,
    ip6tnl,
    erspan,
    ip6erspan,
    lowpan,
    batadv,
    rmnet,
    other,

    pub static fn fromStr(s: []const u8): LinkInfoKind {
        if (std.mem.eql(u8, s, "dummy")) return .dummy;
        if (std.mem.eql(u8, s, "ifb")) return .ifb;
        if (std.mem.eql(u8, s, "bridge")) return .bridge;
        if (std.mem.eql(u8, s, "tun")) return .tun;
        if (std.mem.eql(u8, s, "nlmon")) return .nlmon;
        if (std.mem.eql(u8, s, "vlan")) return .vlan;
        if (std.mem.eql(u8, s, "veth")) return .veth;
        if (std.mem.eql(u8, s, "vxlan")) return .vxlan;
        if (std.mem.eql(u8, s, "bond")) return .bond;
        if (std.mem.eql(u8, s, "ipvlan")) return .ipvlan;
        if (std.mem.eql(u8, s, "ipvtap")) return .ipvtap;
        if (std.mem.eql(u8, s, "macvlan")) return .macvlan;
        if (std.mem.eql(u8, s, "macvtap")) return .macvtap;
        if (std.mem.eql(u8, s, "gretap")) return .gre_tap;
        if (std.mem.eql(u8, s, "ip6gretap")) return .gre_tap6;
        if (std.mem.eql(u8, s, "ipip")) return .ip_tun;
        if (std.mem.eql(u8, s, "sit")) return .sit_tun;
        if (std.mem.eql(u8, s, "gre")) return .gre_tun;
        if (std.mem.eql(u8, s, "ip6gre")) return .gre_tun6;
        if (std.mem.eql(u8, s, "vti")) return .vti;
        if (std.mem.eql(u8, s, "vrf")) return .vrf;
        if (std.mem.eql(u8, s, "gtp")) return .gtp;
        if (std.mem.eql(u8, s, "ipoib")) return .ipoib;
        if (std.mem.eql(u8, s, "wireguard")) return .wireguard;
        if (std.mem.eql(u8, s, "xfrm")) return .xfrm;
        if (std.mem.eql(u8, s, "macsec")) return .macsec;
        if (std.mem.eql(u8, s, "hsr")) return .hsr;
        if (std.mem.eql(u8, s, "geneve")) return .geneve;
        if (std.mem.eql(u8, s, "bareudp")) return .bareudp;
        if (std.mem.eql(u8, s, "netkit")) return .netkit;
        if (std.mem.eql(u8, s, "can")) return .can;
        if (std.mem.eql(u8, s, "vcan")) return .vcan;
        if (std.mem.eql(u8, s, "vxcan")) return .vxcan;
        if (std.mem.eql(u8, s, "team")) return .team;
        if (std.mem.eql(u8, s, "ip6tnl")) return .ip6tnl;
        if (std.mem.eql(u8, s, "erspan")) return .erspan;
        if (std.mem.eql(u8, s, "ip6erspan")) return .ip6erspan;
        if (std.mem.eql(u8, s, "lowpan")) return .lowpan;
        if (std.mem.eql(u8, s, "batadv")) return .batadv;
        if (std.mem.eql(u8, s, "rmnet")) return .rmnet;
        return .other;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .dummy => "dummy",
            .ifb => "ifb",
            .bridge => "bridge",
            .tun => "tun",
            .nlmon => "nlmon",
            .vlan => "vlan",
            .veth => "veth",
            .vxlan => "vxlan",
            .bond => "bond",
            .ipvlan => "ipvlan",
            .ipvtap => "ipvtap",
            .macvlan => "macvlan",
            .macvtap => "macvtap",
            .gre_tap => "gretap",
            .gre_tap6 => "ip6gretap",
            .ip_tun => "ipip",
            .sit_tun => "sit",
            .gre_tun => "gre",
            .gre_tun6 => "ip6gre",
            .vti => "vti",
            .vrf => "vrf",
            .gtp => "gtp",
            .ipoib => "ipoib",
            .wireguard => "wireguard",
            .xfrm => "xfrm",
            .macsec => "macsec",
            .hsr => "hsr",
            .geneve => "geneve",
            .bareudp => "bareudp",
            .netkit => "netkit",
            .can => "can",
            .vcan => "vcan",
            .vxcan => "vxcan",
            .team => "team",
            .ip6tnl => "ip6tnl",
            .erspan => "erspan",
            .ip6erspan => "ip6erspan",
            .lowpan => "lowpan",
            .batadv => "batadv",
            .rmnet => "rmnet",
            .other => "other",
        };
    }
};

/// RFC 2863 interface operational state (`IF_OPER_*`).
pub const LinkOperState = enum(u8) {
    unknown = 0,
    not_present = 1,
    down = 2,
    lower_layer_down = 3,
    testing = 4,
    dormant = 5,
    up = 6,

    pub static fn fromRaw(v: u8): LinkOperState {
        return switch (v) {
            0 => .unknown,
            1 => .not_present,
            2 => .down,
            3 => .lower_layer_down,
            4 => .testing,
            5 => .dormant,
            6 => .up,
            else => .unknown,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }
};
