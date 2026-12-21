// RTNetlink Route constants & attribute codec part 2.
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

pub const RouteConstsB = struct {
    pub const IP_TUNNEL_SEQ_BIT: u16 = 8;
    pub const LWT_XFRM_UNSPEC: u16 = 0;
    pub const LWT_XFRM_IF_ID: u16 = 1;
    pub const LWT_XFRM_LINK: u16 = 2;
    pub const RTAX_LOCK: u16 = 1;
    pub const RTAX_MTU: u16 = 2;
    pub const RTAX_WINDOW: u16 = 3;
    pub const RTAX_RTT: u16 = 4;
    pub const RTAX_RTTVAR: u16 = 5;
    pub const RTAX_SSTHRESH: u16 = 6;
    pub const RTAX_CWND: u16 = 7;
    pub const RTAX_ADVMSS: u16 = 8;
    pub const RTAX_REORDERING: u16 = 9;
    pub const RTAX_HOPLIMIT: u16 = 10;
    pub const RTAX_INITCWND: u16 = 11;
    pub const RTAX_FEATURES: u16 = 12;
    pub const RTAX_RTO_MIN: u16 = 13;
    pub const RTAX_INITRWND: u16 = 14;
    pub const RTAX_QUICKACK: u16 = 15;
    pub const RTAX_CC_ALGO: u16 = 16;
    pub const RTAX_FASTOPEN_NO_COOKIE: u16 = 17;
    pub const MPLS_IPTUNNEL_DST: u16 = 1;
    pub const MPLS_IPTUNNEL_TTL: u16 = 2;
    pub const MPLS_LS_LABEL_MASK: u32 = 0xFFFFF000;
    pub const MPLS_LS_LABEL_SHIFT: u32 = 12;
    pub const MPLS_LS_TC_MASK: u32 = 0x00000E00;
    pub const MPLS_LS_TC_SHIFT: u32 = 9;
    pub const MPLS_LS_S_MASK: u32 = 0x00000100;
    pub const MPLS_LS_S_SHIFT: u32 = 8;
    pub const MPLS_LS_TTL_MASK: u32 = 0x000000FF;
    pub const MPLS_LS_TTL_SHIFT: u32 = 0;
    pub const MPLS_TTL_PROP_DISABLED: u8 = 0;
    pub const MPLS_TTL_PROP_ENABLED: u8 = 1;
    pub const RTNH_F_DEAD: u8 = 1;
    pub const RTNH_F_PERVASIVE: u8 = 2;
    pub const RTNH_F_ONLINK: u8 = 4;
    pub const RTNH_F_OFFLOAD: u8 = 8;
    pub const RTNH_F_LINKDOWN: u8 = 16;
    pub const RTNH_F_UNRESOLVED: u8 = 32;
    pub const RTNH_F_TRAP: u8 = 64;
    pub const ICMPV6_ROUTER_PREF_LOW: u8 = 0x3;
    pub const ICMPV6_ROUTER_PREF_MEDIUM: u8 = 0x0;
    pub const ICMPV6_ROUTER_PREF_HIGH: u8 = 0x1;
    pub const ICMPV6_ROUTER_PREF_INVALID: u8 = 0x2;
    pub const RULE_REALM_LEN: usize = 4;
    pub const RPL_IPTUNNEL_UNSPEC: u16 = 0;
    pub const RPL_IPTUNNEL_SRH: u16 = 1;
    pub const RPL_SRH_FIXED_LEN: usize = 8;
    pub const RPL_SEGMENT_LEN: usize = 16;
    pub const SEG6_IPTUN_MODE_INLINE: u32 = 0;
    pub const SEG6_IPTUN_MODE_ENCAP: u32 = 1;
    pub const SEG6_IPTUNNEL_SRH: u16 = 1;
    pub const SEG6_IPTUNNEL_SRC: u16 = 2;
    pub const SEG6_IPTUNNEL_TABLE: u16 = 3;
    pub const SR6_FLAG1_HMAC: u8 = 1 << 3;
    pub const SR6_TLV_HMAC: u8 = 5;
    pub const SR6_HMAC_TLV_LEN: usize = 40;
    pub const SEG6_IPTUN_MODE_LEN: usize = 4;
    pub const SEG6_SRH_FIXED_LEN: usize = 8;
    pub const SEG6_SEGMENT_LEN: usize = 16;
    pub const SEG6_LOCAL_UNSPEC: u16 = 0;
    pub const SEG6_LOCAL_ACTION: u16 = 1;
    pub const SEG6_LOCAL_SRH: u16 = 2;
    pub const SEG6_LOCAL_TABLE: u16 = 3;
    pub const SEG6_LOCAL_NH4: u16 = 4;
    pub const SEG6_LOCAL_NH6: u16 = 5;
    pub const SEG6_LOCAL_IIF: u16 = 6;
    pub const SEG6_LOCAL_OIF: u16 = 7;
    pub const SEG6_LOCAL_VRFTABLE: u16 = 9;
    pub const SEG6_LOCAL_SRH_FIXED_LEN: usize = 8;
    pub const SEG6_LOCAL_SEGMENT_LEN: usize = 16;
    pub const SEG6_LOCAL_ACTION_END: u32 = 1;
    pub const SEG6_LOCAL_ACTION_END_X: u32 = 2;
    pub const SEG6_LOCAL_ACTION_END_T: u32 = 3;
    pub const SEG6_LOCAL_ACTION_END_DX2: u32 = 4;
    pub const SEG6_LOCAL_ACTION_END_DX6: u32 = 5;
    pub const SEG6_LOCAL_ACTION_END_DX4: u32 = 6;
    pub const SEG6_LOCAL_ACTION_END_DT6: u32 = 7;
    pub const SEG6_LOCAL_ACTION_END_DT4: u32 = 8;
    pub const SEG6_LOCAL_ACTION_END_B6: u32 = 9;
    pub const SEG6_LOCAL_ACTION_END_B6_ENCAP: u32 = 10;
    pub const SEG6_LOCAL_ACTION_END_BM: u32 = 11;
    pub const SEG6_LOCAL_ACTION_END_S: u32 = 12;
    pub const SEG6_LOCAL_ACTION_END_AS: u32 = 13;
    pub const SEG6_LOCAL_ACTION_END_AM: u32 = 14;
    pub const SEG6_LOCAL_ACTION_END_BPF: u32 = 15;
    pub const SEG6_LOCAL_ACTION_END_DT46: u32 = 16;
    pub const LWTUNNEL_IP_OPTS: u16 = 8;
    pub const LWTUNNEL_IP_OPTS_GENEVE: u16 = 1;
    pub const LWTUNNEL_IP_OPTS_VXLAN: u16 = 2;
    pub const LWTUNNEL_IP_OPTS_ERSPAN: u16 = 3;
    pub const LWTUNNEL_IP_OPT_GENEVE_CLASS: u16 = 1;
    pub const LWTUNNEL_IP_OPT_GENEVE_TYPE: u16 = 2;
    pub const LWTUNNEL_IP_OPT_GENEVE_DATA: u16 = 3;
    pub const LWTUNNEL_IP_OPT_VXLAN_GBP: u16 = 1;
    pub const LWTUNNEL_IP_OPT_ERSPAN_VER: u16 = 1;
    pub const LWTUNNEL_IP_OPT_ERSPAN_INDEX: u16 = 2;
    pub const LWTUNNEL_IP_OPT_ERSPAN_DIR: u16 = 3;
    pub const LWTUNNEL_IP_OPT_ERSPAN_HWID: u16 = 4;
    pub const RTVIA_LEN: usize = 2;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            IP_TUNNEL_SEQ_BIT => "IP_TUNNEL_SEQ_BIT",
            LWT_XFRM_UNSPEC => "LWT_XFRM_UNSPEC",
            LWT_XFRM_IF_ID => "LWT_XFRM_IF_ID",
            LWT_XFRM_LINK => "LWT_XFRM_LINK",
            RTAX_WINDOW => "RTAX_WINDOW",
            RTAX_RTT => "RTAX_RTT",
            RTAX_RTTVAR => "RTAX_RTTVAR",
            RTAX_SSTHRESH => "RTAX_SSTHRESH",
            RTAX_CWND => "RTAX_CWND",
            RTAX_REORDERING => "RTAX_REORDERING",
            RTAX_HOPLIMIT => "RTAX_HOPLIMIT",
            RTAX_INITCWND => "RTAX_INITCWND",
            RTAX_FEATURES => "RTAX_FEATURES",
            RTAX_RTO_MIN => "RTAX_RTO_MIN",
            RTAX_INITRWND => "RTAX_INITRWND",
            RTAX_QUICKACK => "RTAX_QUICKACK",
            RTAX_CC_ALGO => "RTAX_CC_ALGO",
            RTAX_FASTOPEN_NO_COOKIE => "RTAX_FASTOPEN_NO_COOKIE",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            IP_TUNNEL_SEQ_BIT => true,
            LWT_XFRM_UNSPEC => true,
            LWT_XFRM_IF_ID => true,
            LWT_XFRM_LINK => true,
            RTAX_WINDOW => true,
            RTAX_RTT => true,
            RTAX_RTTVAR => true,
            RTAX_SSTHRESH => true,
            RTAX_CWND => true,
            RTAX_REORDERING => true,
            RTAX_HOPLIMIT => true,
            RTAX_INITCWND => true,
            RTAX_FEATURES => true,
            RTAX_RTO_MIN => true,
            RTAX_INITRWND => true,
            RTAX_QUICKACK => true,
            RTAX_CC_ALGO => true,
            RTAX_FASTOPEN_NO_COOKIE => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 100;
    }
};

/// Typed RTNetlink NLA codec for RouteAttrCodecB attributes.
pub struct RouteAttrCodecB {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): RouteAttrCodecB {
        return .{ .allocator = allocator, .items = .{} };
    }

    pub fn deinit(*_) {
        freeRawNlas(_.allocator, &_.items);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn find(kind: u16): RawRouteNla? {
        return findRawNla(_.items.items, kind);
    }

    pub fn has(kind: u16): bool {
        return findRawNla(_.items.items, kind) != null;
    }

    pub fn setRaw(*_, kind: u16, value: []const u8): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].kind == kind) {
                const dup = try unsafe { _.allocator.dupe(u8, value) };
                unsafe { _.allocator.free(_.items.items[i].value); }
                _.items.items[i].value = dup;
                return;
            }
            i += 1;
        }
        try _.items.append(_.allocator, try RawRouteNla.init(_.allocator, kind, value));
    }

    pub fn setU8(*_, kind: u16, val: u8): void! {
        const b: [1]u8 = [val];
        try _.setRaw(kind, &b);
    }

    pub fn setU16(*_, kind: u16, val: u16): void! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setU32(*_, kind: u16, val: u32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setU64(*_, kind: u16, val: u64): void! {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setString(*_, kind: u16, text: []const u8): void! {
        let tmp = try unsafe { _.allocator.alloc(u8, text.len + 1) };
        defer { unsafe { _.allocator.free(tmp); } }
        @memcpy(tmp[0..text.len], text);
        tmp[text.len] = 0;
        try _.setRaw(kind, tmp);
    }

    pub fn getU8(kind: u16): u8? {
        const item = _.find(kind) orelse return null;
        if (item.value.len < 1) return null;
        return item.value[0];
    }

    pub fn getU16(kind: u16): u16? {
        const item = _.find(kind) orelse return null;
        return readU16LeSafe(item.value) catch null;
    }

    pub fn getU32(kind: u16): u32? {
        const item = _.find(kind) orelse return null;
        return readU32LeSafe(item.value) catch null;
    }

    pub fn getU64(kind: u16): u64? {
        const item = _.find(kind) orelse return null;
        return readU64LeSafe(item.value) catch null;
    }

    pub fn getString(kind: u16): ([]const u8)? {
        const item = _.find(kind) orelse return null;
        return readCStringSafe(item.value);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            try _.items.items[i].emit(buf);
            i += 1;
        }
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): RouteAttrCodecB! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIpTunnelSeqBit(): bool {
        return _.has(RouteConstsB.IP_TUNNEL_SEQ_BIT);
    }

    pub fn getIpTunnelSeqBit(): ([]const u8)? {
        const item = _.find(RouteConstsB.IP_TUNNEL_SEQ_BIT) orelse return null;
        return item.value;
    }

    pub fn setIpTunnelSeqBit(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.IP_TUNNEL_SEQ_BIT, val);
    }

    pub fn hasLwtXfrmUnspec(): bool {
        return _.has(RouteConstsB.LWT_XFRM_UNSPEC);
    }

    pub fn getLwtXfrmUnspec(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWT_XFRM_UNSPEC) orelse return null;
        return item.value;
    }

    pub fn setLwtXfrmUnspec(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWT_XFRM_UNSPEC, val);
    }

    pub fn hasLwtXfrmIfId(): bool {
        return _.has(RouteConstsB.LWT_XFRM_IF_ID);
    }

    pub fn getLwtXfrmIfId(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWT_XFRM_IF_ID) orelse return null;
        return item.value;
    }

    pub fn setLwtXfrmIfId(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWT_XFRM_IF_ID, val);
    }

    pub fn hasLwtXfrmLink(): bool {
        return _.has(RouteConstsB.LWT_XFRM_LINK);
    }

    pub fn getLwtXfrmLink(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWT_XFRM_LINK) orelse return null;
        return item.value;
    }

    pub fn setLwtXfrmLink(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWT_XFRM_LINK, val);
    }

    pub fn hasRtaxLock(): bool {
        return _.has(RouteConstsB.RTAX_LOCK);
    }

    pub fn getRtaxLock(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_LOCK) orelse return null;
        return item.value;
    }

    pub fn setRtaxLock(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_LOCK, val);
    }

    pub fn hasRtaxMtu(): bool {
        return _.has(RouteConstsB.RTAX_MTU);
    }

    pub fn getRtaxMtu(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_MTU) orelse return null;
        return item.value;
    }

    pub fn setRtaxMtu(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_MTU, val);
    }

    pub fn hasRtaxWindow(): bool {
        return _.has(RouteConstsB.RTAX_WINDOW);
    }

    pub fn getRtaxWindow(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_WINDOW) orelse return null;
        return item.value;
    }

    pub fn setRtaxWindow(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_WINDOW, val);
    }

    pub fn hasRtaxRtt(): bool {
        return _.has(RouteConstsB.RTAX_RTT);
    }

    pub fn getRtaxRtt(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_RTT) orelse return null;
        return item.value;
    }

    pub fn setRtaxRtt(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_RTT, val);
    }

    pub fn hasRtaxRttvar(): bool {
        return _.has(RouteConstsB.RTAX_RTTVAR);
    }

    pub fn getRtaxRttvar(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_RTTVAR) orelse return null;
        return item.value;
    }

    pub fn setRtaxRttvar(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_RTTVAR, val);
    }

    pub fn hasRtaxSsthresh(): bool {
        return _.has(RouteConstsB.RTAX_SSTHRESH);
    }

    pub fn getRtaxSsthresh(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_SSTHRESH) orelse return null;
        return item.value;
    }

    pub fn setRtaxSsthresh(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_SSTHRESH, val);
    }

    pub fn hasRtaxCwnd(): bool {
        return _.has(RouteConstsB.RTAX_CWND);
    }

    pub fn getRtaxCwnd(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_CWND) orelse return null;
        return item.value;
    }

    pub fn setRtaxCwnd(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_CWND, val);
    }

    pub fn hasRtaxAdvmss(): bool {
        return _.has(RouteConstsB.RTAX_ADVMSS);
    }

    pub fn getRtaxAdvmss(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_ADVMSS) orelse return null;
        return item.value;
    }

    pub fn setRtaxAdvmss(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_ADVMSS, val);
    }

    pub fn hasRtaxReordering(): bool {
        return _.has(RouteConstsB.RTAX_REORDERING);
    }

    pub fn getRtaxReordering(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_REORDERING) orelse return null;
        return item.value;
    }

    pub fn setRtaxReordering(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_REORDERING, val);
    }

    pub fn hasRtaxHoplimit(): bool {
        return _.has(RouteConstsB.RTAX_HOPLIMIT);
    }

    pub fn getRtaxHoplimit(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_HOPLIMIT) orelse return null;
        return item.value;
    }

    pub fn setRtaxHoplimit(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_HOPLIMIT, val);
    }

    pub fn hasRtaxInitcwnd(): bool {
        return _.has(RouteConstsB.RTAX_INITCWND);
    }

    pub fn getRtaxInitcwnd(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_INITCWND) orelse return null;
        return item.value;
    }

    pub fn setRtaxInitcwnd(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_INITCWND, val);
    }

    pub fn hasRtaxFeatures(): bool {
        return _.has(RouteConstsB.RTAX_FEATURES);
    }

    pub fn getRtaxFeatures(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_FEATURES) orelse return null;
        return item.value;
    }

    pub fn setRtaxFeatures(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_FEATURES, val);
    }

    pub fn hasRtaxRtoMin(): bool {
        return _.has(RouteConstsB.RTAX_RTO_MIN);
    }

    pub fn getRtaxRtoMin(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_RTO_MIN) orelse return null;
        return item.value;
    }

    pub fn setRtaxRtoMin(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_RTO_MIN, val);
    }

    pub fn hasRtaxInitrwnd(): bool {
        return _.has(RouteConstsB.RTAX_INITRWND);
    }

    pub fn getRtaxInitrwnd(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_INITRWND) orelse return null;
        return item.value;
    }

    pub fn setRtaxInitrwnd(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_INITRWND, val);
    }

    pub fn hasRtaxQuickack(): bool {
        return _.has(RouteConstsB.RTAX_QUICKACK);
    }

    pub fn getRtaxQuickack(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_QUICKACK) orelse return null;
        return item.value;
    }

    pub fn setRtaxQuickack(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_QUICKACK, val);
    }

    pub fn hasRtaxCcAlgo(): bool {
        return _.has(RouteConstsB.RTAX_CC_ALGO);
    }

    pub fn getRtaxCcAlgo(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_CC_ALGO) orelse return null;
        return item.value;
    }

    pub fn setRtaxCcAlgo(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_CC_ALGO, val);
    }

    pub fn hasRtaxFastopenNoCookie(): bool {
        return _.has(RouteConstsB.RTAX_FASTOPEN_NO_COOKIE);
    }

    pub fn getRtaxFastopenNoCookie(): ([]const u8)? {
        const item = _.find(RouteConstsB.RTAX_FASTOPEN_NO_COOKIE) orelse return null;
        return item.value;
    }

    pub fn setRtaxFastopenNoCookie(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RTAX_FASTOPEN_NO_COOKIE, val);
    }

    pub fn hasMplsIptunnelDst(): bool {
        return _.has(RouteConstsB.MPLS_IPTUNNEL_DST);
    }

    pub fn getMplsIptunnelDst(): ([]const u8)? {
        const item = _.find(RouteConstsB.MPLS_IPTUNNEL_DST) orelse return null;
        return item.value;
    }

    pub fn setMplsIptunnelDst(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.MPLS_IPTUNNEL_DST, val);
    }

    pub fn hasMplsIptunnelTtl(): bool {
        return _.has(RouteConstsB.MPLS_IPTUNNEL_TTL);
    }

    pub fn getMplsIptunnelTtl(): ([]const u8)? {
        const item = _.find(RouteConstsB.MPLS_IPTUNNEL_TTL) orelse return null;
        return item.value;
    }

    pub fn setMplsIptunnelTtl(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.MPLS_IPTUNNEL_TTL, val);
    }

    pub fn hasRplIptunnelUnspec(): bool {
        return _.has(RouteConstsB.RPL_IPTUNNEL_UNSPEC);
    }

    pub fn getRplIptunnelUnspec(): ([]const u8)? {
        const item = _.find(RouteConstsB.RPL_IPTUNNEL_UNSPEC) orelse return null;
        return item.value;
    }

    pub fn setRplIptunnelUnspec(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RPL_IPTUNNEL_UNSPEC, val);
    }

    pub fn hasRplIptunnelSrh(): bool {
        return _.has(RouteConstsB.RPL_IPTUNNEL_SRH);
    }

    pub fn getRplIptunnelSrh(): ([]const u8)? {
        const item = _.find(RouteConstsB.RPL_IPTUNNEL_SRH) orelse return null;
        return item.value;
    }

    pub fn setRplIptunnelSrh(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.RPL_IPTUNNEL_SRH, val);
    }

    pub fn hasSeg6IptunnelSrh(): bool {
        return _.has(RouteConstsB.SEG6_IPTUNNEL_SRH);
    }

    pub fn getSeg6IptunnelSrh(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_IPTUNNEL_SRH) orelse return null;
        return item.value;
    }

    pub fn setSeg6IptunnelSrh(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_IPTUNNEL_SRH, val);
    }

    pub fn hasSeg6IptunnelSrc(): bool {
        return _.has(RouteConstsB.SEG6_IPTUNNEL_SRC);
    }

    pub fn getSeg6IptunnelSrc(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_IPTUNNEL_SRC) orelse return null;
        return item.value;
    }

    pub fn setSeg6IptunnelSrc(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_IPTUNNEL_SRC, val);
    }

    pub fn hasSeg6IptunnelTable(): bool {
        return _.has(RouteConstsB.SEG6_IPTUNNEL_TABLE);
    }

    pub fn getSeg6IptunnelTable(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_IPTUNNEL_TABLE) orelse return null;
        return item.value;
    }

    pub fn setSeg6IptunnelTable(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_IPTUNNEL_TABLE, val);
    }

    pub fn hasSeg6LocalUnspec(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_UNSPEC);
    }

    pub fn getSeg6LocalUnspec(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_UNSPEC) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalUnspec(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_UNSPEC, val);
    }

    pub fn hasSeg6LocalAction(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_ACTION);
    }

    pub fn getSeg6LocalAction(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_ACTION) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalAction(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_ACTION, val);
    }

    pub fn hasSeg6LocalSrh(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_SRH);
    }

    pub fn getSeg6LocalSrh(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_SRH) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalSrh(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_SRH, val);
    }

    pub fn hasSeg6LocalTable(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_TABLE);
    }

    pub fn getSeg6LocalTable(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_TABLE) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalTable(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_TABLE, val);
    }

    pub fn hasSeg6LocalNh4(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_NH4);
    }

    pub fn getSeg6LocalNh4(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_NH4) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalNh4(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_NH4, val);
    }

    pub fn hasSeg6LocalNh6(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_NH6);
    }

    pub fn getSeg6LocalNh6(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_NH6) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalNh6(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_NH6, val);
    }

    pub fn hasSeg6LocalIif(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_IIF);
    }

    pub fn getSeg6LocalIif(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_IIF) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalIif(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_IIF, val);
    }

    pub fn hasSeg6LocalOif(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_OIF);
    }

    pub fn getSeg6LocalOif(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_OIF) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalOif(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_OIF, val);
    }

    pub fn hasSeg6LocalVrftable(): bool {
        return _.has(RouteConstsB.SEG6_LOCAL_VRFTABLE);
    }

    pub fn getSeg6LocalVrftable(): ([]const u8)? {
        const item = _.find(RouteConstsB.SEG6_LOCAL_VRFTABLE) orelse return null;
        return item.value;
    }

    pub fn setSeg6LocalVrftable(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.SEG6_LOCAL_VRFTABLE, val);
    }

    pub fn hasLwtunnelIpOpts(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPTS);
    }

    pub fn getLwtunnelIpOpts(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPTS) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOpts(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPTS, val);
    }

    pub fn hasLwtunnelIpOptsGeneve(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPTS_GENEVE);
    }

    pub fn getLwtunnelIpOptsGeneve(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPTS_GENEVE) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptsGeneve(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPTS_GENEVE, val);
    }

    pub fn hasLwtunnelIpOptsVxlan(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPTS_VXLAN);
    }

    pub fn getLwtunnelIpOptsVxlan(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPTS_VXLAN) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptsVxlan(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPTS_VXLAN, val);
    }

    pub fn hasLwtunnelIpOptsErspan(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPTS_ERSPAN);
    }

    pub fn getLwtunnelIpOptsErspan(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPTS_ERSPAN) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptsErspan(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPTS_ERSPAN, val);
    }

    pub fn hasLwtunnelIpOptGeneveClass(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_CLASS);
    }

    pub fn getLwtunnelIpOptGeneveClass(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_CLASS) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptGeneveClass(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_CLASS, val);
    }

    pub fn hasLwtunnelIpOptGeneveType(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_TYPE);
    }

    pub fn getLwtunnelIpOptGeneveType(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_TYPE) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptGeneveType(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_TYPE, val);
    }

    pub fn hasLwtunnelIpOptGeneveData(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_DATA);
    }

    pub fn getLwtunnelIpOptGeneveData(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_DATA) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptGeneveData(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_GENEVE_DATA, val);
    }

    pub fn hasLwtunnelIpOptVxlanGbp(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_VXLAN_GBP);
    }

    pub fn getLwtunnelIpOptVxlanGbp(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_VXLAN_GBP) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptVxlanGbp(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_VXLAN_GBP, val);
    }

    pub fn hasLwtunnelIpOptErspanVer(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_VER);
    }

    pub fn getLwtunnelIpOptErspanVer(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_VER) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptErspanVer(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_VER, val);
    }

    pub fn hasLwtunnelIpOptErspanIndex(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_INDEX);
    }

    pub fn getLwtunnelIpOptErspanIndex(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_INDEX) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptErspanIndex(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_INDEX, val);
    }

    pub fn hasLwtunnelIpOptErspanDir(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_DIR);
    }

    pub fn getLwtunnelIpOptErspanDir(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_DIR) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptErspanDir(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_DIR, val);
    }

    pub fn hasLwtunnelIpOptErspanHwid(): bool {
        return _.has(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_HWID);
    }

    pub fn getLwtunnelIpOptErspanHwid(): ([]const u8)? {
        const item = _.find(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_HWID) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpOptErspanHwid(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsB.LWTUNNEL_IP_OPT_ERSPAN_HWID, val);
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct RouteNextHopHdr {
    len: u16 = 0;
    flags: u8 = 0;
    hops: u8 = 0;
    ifindex: i32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): RouteNextHopHdr! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .len = try readU16LeSafe(b[0..2]),
            .flags = b[2],
            .hops = b[3],
            .ifindex = try readI32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU16Le(_.len);
        try buf.writeU8(_.flags);
        try buf.writeU8(_.hops);
        try buf.writeI32Le(_.ifindex);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
