// RTNetlink Route constants & attribute codec part 1.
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

pub const RouteConstsA = struct {
    pub const RTA_DST: u16 = 1;
    pub const RTA_SRC: u16 = 2;
    pub const RTA_IIF: u16 = 3;
    pub const RTA_OIF: u16 = 4;
    pub const RTA_GATEWAY: u16 = 5;
    pub const RTA_PRIORITY: u16 = 6;
    pub const RTA_PREFSRC: u16 = 7;
    pub const RTA_METRICS: u16 = 8;
    pub const RTA_MULTIPATH: u16 = 9;
    pub const RTA_FLOW: u16 = 11;
    pub const RTA_CACHEINFO: u16 = 12;
    pub const RTA_TABLE: u16 = 15;
    pub const RTA_MARK: u16 = 16;
    pub const RTA_MFC_STATS: u16 = 17;
    pub const RTA_VIA: u16 = 18;
    pub const RTA_NEWDST: u16 = 19;
    pub const RTA_PREF: u16 = 20;
    pub const RTA_ENCAP_TYPE: u16 = 21;
    pub const RTA_ENCAP: u16 = 22;
    pub const RTA_EXPIRES: u16 = 23;
    pub const RTA_UID: u16 = 25;
    pub const RTA_TTL_PROPAGATE: u16 = 26;
    pub const RTA_IP_PROTO: u16 = 27;
    pub const RTA_SPORT: u16 = 28;
    pub const RTA_DPORT: u16 = 29;
    pub const RTA_NH_ID: u16 = 30;
    pub const RTA_FLOWLABEL: u16 = 31;
    pub const RT_TABLE_MAIN: u8 = 254;
    pub const RT_TABLE_UNSPEC: u8 = 0;
    pub const RTPROT_UNSPEC: u8 = 0;
    pub const RTPROT_REDIRECT: u8 = 1;
    pub const RTPROT_KERNEL: u8 = 2;
    pub const RTPROT_BOOT: u8 = 3;
    pub const RTPROT_STATIC: u8 = 4;
    pub const RTPROT_GATED: u8 = 8;
    pub const RTPROT_RA: u8 = 9;
    pub const RTPROT_MRT: u8 = 10;
    pub const RTPROT_ZEBRA: u8 = 11;
    pub const RTPROT_BIRD: u8 = 12;
    pub const RTPROT_DNROUTED: u8 = 13;
    pub const RTPROT_XORP: u8 = 14;
    pub const RTPROT_NTK: u8 = 15;
    pub const RTPROT_DHCP: u8 = 16;
    pub const RTPROT_MROUTED: u8 = 17;
    pub const RTPROT_KEEPALIVED: u8 = 18;
    pub const RTPROT_BABEL: u8 = 42;
    pub const RTPROT_BGP: u8 = 186;
    pub const RTPROT_ISIS: u8 = 187;
    pub const RTPROT_OSPF: u8 = 188;
    pub const RTPROT_RIP: u8 = 189;
    pub const RTPROT_EIGRP: u8 = 192;
    pub const RTN_UNSPEC: u8 = 0;
    pub const RTN_UNICAST: u8 = 1;
    pub const RTN_LOCAL: u8 = 2;
    pub const RTN_BROADCAST: u8 = 3;
    pub const RTN_ANYCAST: u8 = 4;
    pub const RTN_MULTICAST: u8 = 5;
    pub const RTN_BLACKHOLE: u8 = 6;
    pub const RTN_UNREACHABLE: u8 = 7;
    pub const RTN_PROHIBIT: u8 = 8;
    pub const RTN_THROW: u8 = 9;
    pub const RTN_NAT: u8 = 10;
    pub const RTN_XRESOLVE: u8 = 11;
    pub const IOAM6_IPTUNNEL_UNSPEC: u16 = 0;
    pub const IOAM6_IPTUNNEL_MODE: u16 = 1;
    pub const IOAM6_IPTUNNEL_DST: u16 = 2;
    pub const IOAM6_IPTUNNEL_TRACE: u16 = 3;
    pub const IOAM6_IPTUNNEL_FREQ_K: u16 = 4;
    pub const IOAM6_IPTUNNEL_FREQ_N: u16 = 5;
    pub const IOAM6_IPTUNNEL_SRC: u16 = 6;
    pub const IOAM6_IPTUNNEL_MODE_INLINE: u8 = 1;
    pub const IOAM6_IPTUNNEL_MODE_ENCAP: u8 = 2;
    pub const IOAM6_IPTUNNEL_MODE_AUTO: u8 = 3;
    pub const LWTUNNEL_ENCAP_NONE: u16 = 0;
    pub const LWTUNNEL_ENCAP_MPLS: u16 = 1;
    pub const LWTUNNEL_ENCAP_IP: u16 = 2;
    pub const LWTUNNEL_ENCAP_ILA: u16 = 3;
    pub const LWTUNNEL_ENCAP_IP6: u16 = 4;
    pub const LWTUNNEL_ENCAP_SEG6: u16 = 5;
    pub const LWTUNNEL_ENCAP_BPF: u16 = 6;
    pub const LWTUNNEL_ENCAP_SEG6_LOCAL: u16 = 7;
    pub const LWTUNNEL_ENCAP_RPL: u16 = 8;
    pub const LWTUNNEL_ENCAP_IOAM6: u16 = 9;
    pub const LWTUNNEL_ENCAP_XFRM: u16 = 10;
    pub const LWTUNNEL_IP_UNSPEC: u16 = 0;
    pub const LWTUNNEL_IP_ID: u16 = 1;
    pub const LWTUNNEL_IP_DST: u16 = 2;
    pub const LWTUNNEL_IP_SRC: u16 = 3;
    pub const LWTUNNEL_IP_TTL: u16 = 4;
    pub const LWTUNNEL_IP_TOS: u16 = 5;
    pub const LWTUNNEL_IP_FLAGS: u16 = 6;
    pub const LWTUNNEL_IP6_UNSPEC: u16 = 0;
    pub const LWTUNNEL_IP6_ID: u16 = 1;
    pub const LWTUNNEL_IP6_DST: u16 = 2;
    pub const LWTUNNEL_IP6_SRC: u16 = 3;
    pub const LWTUNNEL_IP6_HOPLIMIT: u16 = 4;
    pub const LWTUNNEL_IP6_TC: u16 = 5;
    pub const LWTUNNEL_IP6_FLAGS: u16 = 6;
    pub const IP_TUNNEL_CSUM_BIT: u16 = 1;
    pub const IP_TUNNEL_KEY_BIT: u16 = 4;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            RTA_DST => "RTA_DST",
            RTA_SRC => "RTA_SRC",
            RTA_IIF => "RTA_IIF",
            RTA_OIF => "RTA_OIF",
            RTA_GATEWAY => "RTA_GATEWAY",
            RTA_PRIORITY => "RTA_PRIORITY",
            RTA_PREFSRC => "RTA_PREFSRC",
            RTA_METRICS => "RTA_METRICS",
            RTA_MULTIPATH => "RTA_MULTIPATH",
            RTA_FLOW => "RTA_FLOW",
            RTA_CACHEINFO => "RTA_CACHEINFO",
            RTA_TABLE => "RTA_TABLE",
            RTA_MARK => "RTA_MARK",
            RTA_MFC_STATS => "RTA_MFC_STATS",
            RTA_VIA => "RTA_VIA",
            RTA_NEWDST => "RTA_NEWDST",
            RTA_PREF => "RTA_PREF",
            RTA_ENCAP_TYPE => "RTA_ENCAP_TYPE",
            RTA_ENCAP => "RTA_ENCAP",
            RTA_EXPIRES => "RTA_EXPIRES",
            RTA_UID => "RTA_UID",
            RTA_TTL_PROPAGATE => "RTA_TTL_PROPAGATE",
            RTA_IP_PROTO => "RTA_IP_PROTO",
            RTA_SPORT => "RTA_SPORT",
            RTA_DPORT => "RTA_DPORT",
            RTA_NH_ID => "RTA_NH_ID",
            RTA_FLOWLABEL => "RTA_FLOWLABEL",
            IOAM6_IPTUNNEL_UNSPEC => "IOAM6_IPTUNNEL_UNSPEC",
            LWTUNNEL_ENCAP_XFRM => "LWTUNNEL_ENCAP_XFRM",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            RTA_DST => true,
            RTA_SRC => true,
            RTA_IIF => true,
            RTA_OIF => true,
            RTA_GATEWAY => true,
            RTA_PRIORITY => true,
            RTA_PREFSRC => true,
            RTA_METRICS => true,
            RTA_MULTIPATH => true,
            RTA_FLOW => true,
            RTA_CACHEINFO => true,
            RTA_TABLE => true,
            RTA_MARK => true,
            RTA_MFC_STATS => true,
            RTA_VIA => true,
            RTA_NEWDST => true,
            RTA_PREF => true,
            RTA_ENCAP_TYPE => true,
            RTA_ENCAP => true,
            RTA_EXPIRES => true,
            RTA_UID => true,
            RTA_TTL_PROPAGATE => true,
            RTA_IP_PROTO => true,
            RTA_SPORT => true,
            RTA_DPORT => true,
            RTA_NH_ID => true,
            RTA_FLOWLABEL => true,
            IOAM6_IPTUNNEL_UNSPEC => true,
            LWTUNNEL_ENCAP_XFRM => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 100;
    }
};

/// Typed RTNetlink NLA codec for RouteAttrCodecA attributes.
pub struct RouteAttrCodecA {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): RouteAttrCodecA {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): RouteAttrCodecA! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasRtaDst(): bool {
        return _.has(RouteConstsA.RTA_DST);
    }

    pub fn getRtaDst(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_DST) orelse return null;
        return item.value;
    }

    pub fn setRtaDst(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_DST, val);
    }

    pub fn hasRtaSrc(): bool {
        return _.has(RouteConstsA.RTA_SRC);
    }

    pub fn getRtaSrc(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_SRC) orelse return null;
        return item.value;
    }

    pub fn setRtaSrc(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_SRC, val);
    }

    pub fn hasRtaIif(): bool {
        return _.has(RouteConstsA.RTA_IIF);
    }

    pub fn getRtaIif(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_IIF) orelse return null;
        return item.value;
    }

    pub fn setRtaIif(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_IIF, val);
    }

    pub fn hasRtaOif(): bool {
        return _.has(RouteConstsA.RTA_OIF);
    }

    pub fn getRtaOif(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_OIF) orelse return null;
        return item.value;
    }

    pub fn setRtaOif(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_OIF, val);
    }

    pub fn hasRtaGateway(): bool {
        return _.has(RouteConstsA.RTA_GATEWAY);
    }

    pub fn getRtaGateway(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_GATEWAY) orelse return null;
        return item.value;
    }

    pub fn setRtaGateway(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_GATEWAY, val);
    }

    pub fn hasRtaPriority(): bool {
        return _.has(RouteConstsA.RTA_PRIORITY);
    }

    pub fn getRtaPriority(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_PRIORITY) orelse return null;
        return item.value;
    }

    pub fn setRtaPriority(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_PRIORITY, val);
    }

    pub fn hasRtaPrefsrc(): bool {
        return _.has(RouteConstsA.RTA_PREFSRC);
    }

    pub fn getRtaPrefsrc(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_PREFSRC) orelse return null;
        return item.value;
    }

    pub fn setRtaPrefsrc(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_PREFSRC, val);
    }

    pub fn hasRtaMetrics(): bool {
        return _.has(RouteConstsA.RTA_METRICS);
    }

    pub fn getRtaMetrics(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_METRICS) orelse return null;
        return item.value;
    }

    pub fn setRtaMetrics(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_METRICS, val);
    }

    pub fn hasRtaMultipath(): bool {
        return _.has(RouteConstsA.RTA_MULTIPATH);
    }

    pub fn getRtaMultipath(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_MULTIPATH) orelse return null;
        return item.value;
    }

    pub fn setRtaMultipath(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_MULTIPATH, val);
    }

    pub fn hasRtaFlow(): bool {
        return _.has(RouteConstsA.RTA_FLOW);
    }

    pub fn getRtaFlow(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_FLOW) orelse return null;
        return item.value;
    }

    pub fn setRtaFlow(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_FLOW, val);
    }

    pub fn hasRtaCacheinfo(): bool {
        return _.has(RouteConstsA.RTA_CACHEINFO);
    }

    pub fn getRtaCacheinfo(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_CACHEINFO) orelse return null;
        return item.value;
    }

    pub fn setRtaCacheinfo(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_CACHEINFO, val);
    }

    pub fn hasRtaTable(): bool {
        return _.has(RouteConstsA.RTA_TABLE);
    }

    pub fn getRtaTable(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_TABLE) orelse return null;
        return item.value;
    }

    pub fn setRtaTable(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_TABLE, val);
    }

    pub fn hasRtaMark(): bool {
        return _.has(RouteConstsA.RTA_MARK);
    }

    pub fn getRtaMark(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_MARK) orelse return null;
        return item.value;
    }

    pub fn setRtaMark(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_MARK, val);
    }

    pub fn hasRtaMfcStats(): bool {
        return _.has(RouteConstsA.RTA_MFC_STATS);
    }

    pub fn getRtaMfcStats(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_MFC_STATS) orelse return null;
        return item.value;
    }

    pub fn setRtaMfcStats(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_MFC_STATS, val);
    }

    pub fn hasRtaVia(): bool {
        return _.has(RouteConstsA.RTA_VIA);
    }

    pub fn getRtaVia(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_VIA) orelse return null;
        return item.value;
    }

    pub fn setRtaVia(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_VIA, val);
    }

    pub fn hasRtaNewdst(): bool {
        return _.has(RouteConstsA.RTA_NEWDST);
    }

    pub fn getRtaNewdst(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_NEWDST) orelse return null;
        return item.value;
    }

    pub fn setRtaNewdst(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_NEWDST, val);
    }

    pub fn hasRtaPref(): bool {
        return _.has(RouteConstsA.RTA_PREF);
    }

    pub fn getRtaPref(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_PREF) orelse return null;
        return item.value;
    }

    pub fn setRtaPref(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_PREF, val);
    }

    pub fn hasRtaEncapType(): bool {
        return _.has(RouteConstsA.RTA_ENCAP_TYPE);
    }

    pub fn getRtaEncapType(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_ENCAP_TYPE) orelse return null;
        return item.value;
    }

    pub fn setRtaEncapType(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_ENCAP_TYPE, val);
    }

    pub fn hasRtaEncap(): bool {
        return _.has(RouteConstsA.RTA_ENCAP);
    }

    pub fn getRtaEncap(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_ENCAP) orelse return null;
        return item.value;
    }

    pub fn setRtaEncap(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_ENCAP, val);
    }

    pub fn hasRtaExpires(): bool {
        return _.has(RouteConstsA.RTA_EXPIRES);
    }

    pub fn getRtaExpires(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_EXPIRES) orelse return null;
        return item.value;
    }

    pub fn setRtaExpires(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_EXPIRES, val);
    }

    pub fn hasRtaUid(): bool {
        return _.has(RouteConstsA.RTA_UID);
    }

    pub fn getRtaUid(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_UID) orelse return null;
        return item.value;
    }

    pub fn setRtaUid(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_UID, val);
    }

    pub fn hasRtaTtlPropagate(): bool {
        return _.has(RouteConstsA.RTA_TTL_PROPAGATE);
    }

    pub fn getRtaTtlPropagate(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_TTL_PROPAGATE) orelse return null;
        return item.value;
    }

    pub fn setRtaTtlPropagate(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_TTL_PROPAGATE, val);
    }

    pub fn hasRtaIpProto(): bool {
        return _.has(RouteConstsA.RTA_IP_PROTO);
    }

    pub fn getRtaIpProto(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_IP_PROTO) orelse return null;
        return item.value;
    }

    pub fn setRtaIpProto(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_IP_PROTO, val);
    }

    pub fn hasRtaSport(): bool {
        return _.has(RouteConstsA.RTA_SPORT);
    }

    pub fn getRtaSport(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_SPORT) orelse return null;
        return item.value;
    }

    pub fn setRtaSport(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_SPORT, val);
    }

    pub fn hasRtaDport(): bool {
        return _.has(RouteConstsA.RTA_DPORT);
    }

    pub fn getRtaDport(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_DPORT) orelse return null;
        return item.value;
    }

    pub fn setRtaDport(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_DPORT, val);
    }

    pub fn hasRtaNhId(): bool {
        return _.has(RouteConstsA.RTA_NH_ID);
    }

    pub fn getRtaNhId(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_NH_ID) orelse return null;
        return item.value;
    }

    pub fn setRtaNhId(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_NH_ID, val);
    }

    pub fn hasRtaFlowlabel(): bool {
        return _.has(RouteConstsA.RTA_FLOWLABEL);
    }

    pub fn getRtaFlowlabel(): ([]const u8)? {
        const item = _.find(RouteConstsA.RTA_FLOWLABEL) orelse return null;
        return item.value;
    }

    pub fn setRtaFlowlabel(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.RTA_FLOWLABEL, val);
    }

    pub fn hasIoam6IptunnelUnspec(): bool {
        return _.has(RouteConstsA.IOAM6_IPTUNNEL_UNSPEC);
    }

    pub fn getIoam6IptunnelUnspec(): ([]const u8)? {
        const item = _.find(RouteConstsA.IOAM6_IPTUNNEL_UNSPEC) orelse return null;
        return item.value;
    }

    pub fn setIoam6IptunnelUnspec(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IOAM6_IPTUNNEL_UNSPEC, val);
    }

    pub fn hasIoam6IptunnelMode(): bool {
        return _.has(RouteConstsA.IOAM6_IPTUNNEL_MODE);
    }

    pub fn getIoam6IptunnelMode(): ([]const u8)? {
        const item = _.find(RouteConstsA.IOAM6_IPTUNNEL_MODE) orelse return null;
        return item.value;
    }

    pub fn setIoam6IptunnelMode(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IOAM6_IPTUNNEL_MODE, val);
    }

    pub fn hasIoam6IptunnelDst(): bool {
        return _.has(RouteConstsA.IOAM6_IPTUNNEL_DST);
    }

    pub fn getIoam6IptunnelDst(): ([]const u8)? {
        const item = _.find(RouteConstsA.IOAM6_IPTUNNEL_DST) orelse return null;
        return item.value;
    }

    pub fn setIoam6IptunnelDst(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IOAM6_IPTUNNEL_DST, val);
    }

    pub fn hasIoam6IptunnelTrace(): bool {
        return _.has(RouteConstsA.IOAM6_IPTUNNEL_TRACE);
    }

    pub fn getIoam6IptunnelTrace(): ([]const u8)? {
        const item = _.find(RouteConstsA.IOAM6_IPTUNNEL_TRACE) orelse return null;
        return item.value;
    }

    pub fn setIoam6IptunnelTrace(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IOAM6_IPTUNNEL_TRACE, val);
    }

    pub fn hasIoam6IptunnelFreqK(): bool {
        return _.has(RouteConstsA.IOAM6_IPTUNNEL_FREQ_K);
    }

    pub fn getIoam6IptunnelFreqK(): ([]const u8)? {
        const item = _.find(RouteConstsA.IOAM6_IPTUNNEL_FREQ_K) orelse return null;
        return item.value;
    }

    pub fn setIoam6IptunnelFreqK(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IOAM6_IPTUNNEL_FREQ_K, val);
    }

    pub fn hasIoam6IptunnelFreqN(): bool {
        return _.has(RouteConstsA.IOAM6_IPTUNNEL_FREQ_N);
    }

    pub fn getIoam6IptunnelFreqN(): ([]const u8)? {
        const item = _.find(RouteConstsA.IOAM6_IPTUNNEL_FREQ_N) orelse return null;
        return item.value;
    }

    pub fn setIoam6IptunnelFreqN(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IOAM6_IPTUNNEL_FREQ_N, val);
    }

    pub fn hasIoam6IptunnelSrc(): bool {
        return _.has(RouteConstsA.IOAM6_IPTUNNEL_SRC);
    }

    pub fn getIoam6IptunnelSrc(): ([]const u8)? {
        const item = _.find(RouteConstsA.IOAM6_IPTUNNEL_SRC) orelse return null;
        return item.value;
    }

    pub fn setIoam6IptunnelSrc(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IOAM6_IPTUNNEL_SRC, val);
    }

    pub fn hasLwtunnelEncapNone(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_NONE);
    }

    pub fn getLwtunnelEncapNone(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_NONE) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapNone(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_NONE, val);
    }

    pub fn hasLwtunnelEncapMpls(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_MPLS);
    }

    pub fn getLwtunnelEncapMpls(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_MPLS) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapMpls(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_MPLS, val);
    }

    pub fn hasLwtunnelEncapIp(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_IP);
    }

    pub fn getLwtunnelEncapIp(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_IP) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapIp(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_IP, val);
    }

    pub fn hasLwtunnelEncapIla(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_ILA);
    }

    pub fn getLwtunnelEncapIla(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_ILA) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapIla(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_ILA, val);
    }

    pub fn hasLwtunnelEncapIp6(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_IP6);
    }

    pub fn getLwtunnelEncapIp6(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_IP6) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapIp6(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_IP6, val);
    }

    pub fn hasLwtunnelEncapSeg6(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_SEG6);
    }

    pub fn getLwtunnelEncapSeg6(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_SEG6) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapSeg6(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_SEG6, val);
    }

    pub fn hasLwtunnelEncapBpf(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_BPF);
    }

    pub fn getLwtunnelEncapBpf(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_BPF) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapBpf(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_BPF, val);
    }

    pub fn hasLwtunnelEncapSeg6Local(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_SEG6_LOCAL);
    }

    pub fn getLwtunnelEncapSeg6Local(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_SEG6_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapSeg6Local(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_SEG6_LOCAL, val);
    }

    pub fn hasLwtunnelEncapRpl(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_RPL);
    }

    pub fn getLwtunnelEncapRpl(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_RPL) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapRpl(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_RPL, val);
    }

    pub fn hasLwtunnelEncapIoam6(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_IOAM6);
    }

    pub fn getLwtunnelEncapIoam6(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_IOAM6) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapIoam6(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_IOAM6, val);
    }

    pub fn hasLwtunnelEncapXfrm(): bool {
        return _.has(RouteConstsA.LWTUNNEL_ENCAP_XFRM);
    }

    pub fn getLwtunnelEncapXfrm(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_ENCAP_XFRM) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelEncapXfrm(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_ENCAP_XFRM, val);
    }

    pub fn hasLwtunnelIpUnspec(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP_UNSPEC);
    }

    pub fn getLwtunnelIpUnspec(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP_UNSPEC) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpUnspec(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP_UNSPEC, val);
    }

    pub fn hasLwtunnelIpId(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP_ID);
    }

    pub fn getLwtunnelIpId(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP_ID) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpId(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP_ID, val);
    }

    pub fn hasLwtunnelIpDst(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP_DST);
    }

    pub fn getLwtunnelIpDst(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP_DST) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpDst(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP_DST, val);
    }

    pub fn hasLwtunnelIpSrc(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP_SRC);
    }

    pub fn getLwtunnelIpSrc(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP_SRC) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpSrc(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP_SRC, val);
    }

    pub fn hasLwtunnelIpTtl(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP_TTL);
    }

    pub fn getLwtunnelIpTtl(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP_TTL) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpTtl(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP_TTL, val);
    }

    pub fn hasLwtunnelIpTos(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP_TOS);
    }

    pub fn getLwtunnelIpTos(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP_TOS) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpTos(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP_TOS, val);
    }

    pub fn hasLwtunnelIpFlags(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP_FLAGS);
    }

    pub fn getLwtunnelIpFlags(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIpFlags(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP_FLAGS, val);
    }

    pub fn hasLwtunnelIp6Unspec(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP6_UNSPEC);
    }

    pub fn getLwtunnelIp6Unspec(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP6_UNSPEC) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIp6Unspec(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP6_UNSPEC, val);
    }

    pub fn hasLwtunnelIp6Id(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP6_ID);
    }

    pub fn getLwtunnelIp6Id(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP6_ID) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIp6Id(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP6_ID, val);
    }

    pub fn hasLwtunnelIp6Dst(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP6_DST);
    }

    pub fn getLwtunnelIp6Dst(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP6_DST) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIp6Dst(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP6_DST, val);
    }

    pub fn hasLwtunnelIp6Src(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP6_SRC);
    }

    pub fn getLwtunnelIp6Src(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP6_SRC) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIp6Src(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP6_SRC, val);
    }

    pub fn hasLwtunnelIp6Hoplimit(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP6_HOPLIMIT);
    }

    pub fn getLwtunnelIp6Hoplimit(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP6_HOPLIMIT) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIp6Hoplimit(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP6_HOPLIMIT, val);
    }

    pub fn hasLwtunnelIp6Tc(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP6_TC);
    }

    pub fn getLwtunnelIp6Tc(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP6_TC) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIp6Tc(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP6_TC, val);
    }

    pub fn hasLwtunnelIp6Flags(): bool {
        return _.has(RouteConstsA.LWTUNNEL_IP6_FLAGS);
    }

    pub fn getLwtunnelIp6Flags(): ([]const u8)? {
        const item = _.find(RouteConstsA.LWTUNNEL_IP6_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setLwtunnelIp6Flags(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.LWTUNNEL_IP6_FLAGS, val);
    }

    pub fn hasIpTunnelCsumBit(): bool {
        return _.has(RouteConstsA.IP_TUNNEL_CSUM_BIT);
    }

    pub fn getIpTunnelCsumBit(): ([]const u8)? {
        const item = _.find(RouteConstsA.IP_TUNNEL_CSUM_BIT) orelse return null;
        return item.value;
    }

    pub fn setIpTunnelCsumBit(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IP_TUNNEL_CSUM_BIT, val);
    }

    pub fn hasIpTunnelKeyBit(): bool {
        return _.has(RouteConstsA.IP_TUNNEL_KEY_BIT);
    }

    pub fn getIpTunnelKeyBit(): ([]const u8)? {
        const item = _.find(RouteConstsA.IP_TUNNEL_KEY_BIT) orelse return null;
        return item.value;
    }

    pub fn setIpTunnelKeyBit(*_, val: []const u8): void! {
        try _.setRaw(RouteConstsA.IP_TUNNEL_KEY_BIT, val);
    }
}

/// Fixed-layout RTNetlink binary structure (32 bytes).
pub struct RouteCacheInfo {
    clntref: u32 = 0;
    last_use: u32 = 0;
    expires: u32 = 0;
    error_cnt: u32 = 0;
    used: u32 = 0;
    id: u32 = 0;
    ts: u32 = 0;
    tsage: u32 = 0;

    pub const WIRE_LEN: usize = 32;

    pub static fn parse(b: []const u8): RouteCacheInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .clntref = try readU32LeSafe(b[0..4]),
            .last_use = try readU32LeSafe(b[4..8]),
            .expires = try readU32LeSafe(b[8..12]),
            .error_cnt = try readU32LeSafe(b[12..16]),
            .used = try readU32LeSafe(b[16..20]),
            .id = try readU32LeSafe(b[20..24]),
            .ts = try readU32LeSafe(b[24..28]),
            .tsage = try readU32LeSafe(b[28..32]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.clntref);
        try buf.writeU32Le(_.last_use);
        try buf.writeU32Le(_.expires);
        try buf.writeU32Le(_.error_cnt);
        try buf.writeU32Le(_.used);
        try buf.writeU32Le(_.id);
        try buf.writeU32Le(_.ts);
        try buf.writeU32Le(_.tsage);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (24 bytes).
pub struct RouteMfcStats {
    packets: u64 = 0;
    bytes: u64 = 0;
    wrong_if: u64 = 0;

    pub const WIRE_LEN: usize = 24;

    pub static fn parse(b: []const u8): RouteMfcStats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .packets = try readU64LeSafe(b[0..8]),
            .bytes = try readU64LeSafe(b[8..16]),
            .wrong_if = try readU64LeSafe(b[16..24]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.packets);
        try buf.writeU64Le(_.bytes);
        try buf.writeU64Le(_.wrong_if);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
