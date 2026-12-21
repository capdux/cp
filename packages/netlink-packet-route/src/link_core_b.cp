// RTNetlink Link core constants & attribute codec part 2.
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

pub const LinkCoreConstsB = struct {
    pub const ARPHRD_DDCMP: u16 = 517;
    pub const ARPHRD_RAWHDLC: u16 = 518;
    pub const ARPHRD_RAWIP: u16 = 519;
    pub const ARPHRD_FRAD: u16 = 770;
    pub const ARPHRD_SKIP: u16 = 771;
    pub const ARPHRD_LOOPBACK: u16 = 772;
    pub const ARPHRD_LOCALTLK: u16 = 773;
    pub const ARPHRD_FDDI: u16 = 774;
    pub const ARPHRD_BIF: u16 = 775;
    pub const ARPHRD_SIT: u16 = 776;
    pub const ARPHRD_IPDDP: u16 = 777;
    pub const ARPHRD_PIMREG: u16 = 779;
    pub const ARPHRD_HIPPI: u16 = 780;
    pub const ARPHRD_ASH: u16 = 781;
    pub const ARPHRD_ECONET: u16 = 782;
    pub const ARPHRD_IRDA: u16 = 783;
    pub const ARPHRD_FCPP: u16 = 784;
    pub const ARPHRD_FCAL: u16 = 785;
    pub const ARPHRD_FCPL: u16 = 786;
    pub const ARPHRD_FCFABRIC: u16 = 787;
    pub const ARPHRD_IEEE802_TR: u16 = 800;
    pub const ARPHRD_IEEE80211: u16 = 801;
    pub const ARPHRD_IEEE80211_PRISM: u16 = 802;
    pub const ARPHRD_IEEE80211_RADIOTAP: u16 = 803;
    pub const ARPHRD_IEEE802154: u16 = 804;
    pub const ARPHRD_IEEE802154_MONITOR: u16 = 805;
    pub const ARPHRD_PHONET: u16 = 820;
    pub const ARPHRD_PHONET_PIPE: u16 = 821;
    pub const ARPHRD_CAIF: u16 = 822;
    pub const ARPHRD_NETLINK: u16 = 824;
    pub const ARPHRD_6LOWPAN: u16 = 825;
    pub const ARPHRD_VSOCKMON: u16 = 826;
    pub const ARPHRD_VOID: u16 = 0xffff;
    pub const ARPHRD_NONE: u16 = 0xfffe;
    pub const IF_LINK_MODE_DEFAULT: u8 = 0;
    pub const IF_LINK_MODE_DORMANT: u8 = 1;
    pub const IF_LINK_MODE_TESTING: u8 = 2;
    pub const IF_OPER_UNKNOWN: u8 = 0;
    pub const IF_OPER_NOTPRESENT: u8 = 1;
    pub const IF_OPER_DOWN: u8 = 2;
    pub const IF_OPER_LOWERLAYERDOWN: u8 = 3;
    pub const IF_OPER_TESTING: u8 = 4;
    pub const IF_OPER_DORMANT: u8 = 5;
    pub const IF_OPER_UP: u8 = 6;
    pub const LINK_MAP_LEN: usize = 32;
    pub const MAX_PHYS_ITEM_ID_LEN: usize = 32;
    pub const IFLA_ALT_IFNAME: u16 = 53;
    pub const ETH_P_8021Q: u16 = 0x8100;
    pub const ETH_P_8021AD: u16 = 0x88A8;
    pub const IWEVASSOCREQIE: u16 = 0x8C07;
    pub const IWEVASSOCRESPIE: u16 = 0x8C08;
    pub const IW_HEADER_LEN: usize = 4;
    pub const IFLA_XDP_FD: u32 = 1;
    pub const IFLA_XDP_ATTACHED: u32 = 2;
    pub const IFLA_XDP_FLAGS: u32 = 3;
    pub const IFLA_XDP_PROG_ID: u32 = 4;
    pub const IFLA_XDP_DRV_PROG_ID: u32 = 5;
    pub const IFLA_XDP_SKB_PROG_ID: u32 = 6;
    pub const IFLA_XDP_HW_PROG_ID: u32 = 7;
    pub const IFLA_XDP_EXPECTED_FD: u32 = 8;
    pub const XDP_ATTACHED_NONE: u8 = 0;
    pub const XDP_ATTACHED_DRV: u8 = 1;
    pub const XDP_ATTACHED_SKB: u8 = 2;
    pub const XDP_ATTACHED_HW: u8 = 3;
    pub const XDP_ATTACHED_MULTI: u8 = 4;
    pub const LENGTH: usize = 2;
    pub const IN6_ADDR_GEN_MODE_EUI64: u8 = 0;
    pub const IN6_ADDR_GEN_MODE_NONE: u8 = 1;
    pub const IN6_ADDR_GEN_MODE_STABLE_PRIVACY: u8 = 2;
    pub const IN6_ADDR_GEN_MODE_RANDOM: u8 = 3;
    pub const IF_RA_OTHERCONF: u32 = 0x80;
    pub const IF_RA_MANAGED: u32 = 0x40;
    pub const IF_RA_RCVD: u32 = 0x20;
    pub const IF_RS_SENT: u32 = 0x10;
    pub const IF_READY: u32 = 0x80000000;
    pub const IFLA_AMT_MODE: u16 = 1;
    pub const IFLA_AMT_RELAY_PORT: u16 = 2;
    pub const IFLA_AMT_GATEWAY_PORT: u16 = 3;
    pub const IFLA_AMT_LINK: u16 = 4;
    pub const IFLA_AMT_LOCAL_IP: u16 = 5;
    pub const IFLA_AMT_REMOTE_IP: u16 = 6;
    pub const IFLA_AMT_DISCOVERY_IP: u16 = 7;
    pub const AMT_MODE_GATEWAY: u32 = 0;
    pub const AMT_MODE_RELAY: u32 = 1;
    pub const IFLA_BATADV_ALGO_NAME: u16 = 1;
    pub const BUFF_LEN: usize = 8;
    pub const BR_BOOLOPT_NO_LL_LEARN: u32 = 1 << 0;
    pub const BR_BOOLOPT_MST_ENABLE: u32 = 1 << 2;
    pub const BR_STATE_DISABLED: u8 = 0;
    pub const BR_STATE_LISTENING: u8 = 1;
    pub const BR_STATE_LEARNING: u8 = 2;
    pub const BR_STATE_FORWARDING: u8 = 3;
    pub const BR_STATE_BLOCKING: u8 = 4;
    pub const IFLA_DSA_UNSPEC: u16 = 0;
    pub const IFLA_DSA_CONDUIT: u16 = 1;
    pub const IFLA_INFO_DATA: u16 = 2;
    pub const IFLA_INFO_KIND: u16 = 1;
    pub const IFLA_INFO_XSTATS: u16 = 3;
    pub const IP6_TNL_F_IGN_ENCAP_LIMIT: u32 = 0x1;
    pub const IP6_TNL_F_USE_ORIG_TCLASS: u32 = 0x2;
    pub const IP6_TNL_F_USE_ORIG_FLOWLABEL: u32 = 0x4;
    pub const IP6_TNL_F_MIP6_DEV: u32 = 0x8;
    pub const IP6_TNL_F_RCV_DSCP_COPY: u32 = 0x10;
    pub const IP6_TNL_F_USE_ORIG_FWMARK: u32 = 0x20;
    pub const IP6_TNL_F_ALLOW_LOCAL_REMOTE: u32 = 0x40;
    pub const IP6_TNL_F_CAP_XMIT: u32 = 0x10000;
    pub const IP6_TNL_F_CAP_RCV: u32 = 0x20000;
    pub const IP6_TNL_F_CAP_PER_PACKET: u32 = 0x40000;
    pub const IFLA_RMNET_MUX_ID: u16 = 1;
    pub const IFLA_RMNET_FLAGS: u16 = 2;
    pub const VETH_INFO_PEER: u16 = 1;
    pub const IFLA_WWAN_LINK_ID: u16 = 1;
    pub const MAX_ADDR_LEN: usize = 32;
    pub const UUID_LEN: usize = 16;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            ARPHRD_DDCMP => "ARPHRD_DDCMP",
            ARPHRD_RAWHDLC => "ARPHRD_RAWHDLC",
            ARPHRD_RAWIP => "ARPHRD_RAWIP",
            ARPHRD_FRAD => "ARPHRD_FRAD",
            ARPHRD_SKIP => "ARPHRD_SKIP",
            ARPHRD_LOOPBACK => "ARPHRD_LOOPBACK",
            ARPHRD_LOCALTLK => "ARPHRD_LOCALTLK",
            ARPHRD_FDDI => "ARPHRD_FDDI",
            ARPHRD_BIF => "ARPHRD_BIF",
            ARPHRD_SIT => "ARPHRD_SIT",
            ARPHRD_IPDDP => "ARPHRD_IPDDP",
            ARPHRD_PIMREG => "ARPHRD_PIMREG",
            ARPHRD_HIPPI => "ARPHRD_HIPPI",
            ARPHRD_ASH => "ARPHRD_ASH",
            ARPHRD_ECONET => "ARPHRD_ECONET",
            ARPHRD_IRDA => "ARPHRD_IRDA",
            ARPHRD_FCPP => "ARPHRD_FCPP",
            ARPHRD_FCAL => "ARPHRD_FCAL",
            ARPHRD_FCPL => "ARPHRD_FCPL",
            ARPHRD_FCFABRIC => "ARPHRD_FCFABRIC",
            ARPHRD_IEEE802_TR => "ARPHRD_IEEE802_TR",
            ARPHRD_IEEE80211 => "ARPHRD_IEEE80211",
            ARPHRD_IEEE80211_PRISM => "ARPHRD_IEEE80211_PRISM",
            ARPHRD_IEEE80211_RADIOTAP => "ARPHRD_IEEE80211_RADIOTAP",
            ARPHRD_IEEE802154 => "ARPHRD_IEEE802154",
            ARPHRD_IEEE802154_MONITOR => "ARPHRD_IEEE802154_MONITOR",
            ARPHRD_PHONET => "ARPHRD_PHONET",
            ARPHRD_PHONET_PIPE => "ARPHRD_PHONET_PIPE",
            ARPHRD_CAIF => "ARPHRD_CAIF",
            ARPHRD_NETLINK => "ARPHRD_NETLINK",
            ARPHRD_6LOWPAN => "ARPHRD_6LOWPAN",
            ARPHRD_VSOCKMON => "ARPHRD_VSOCKMON",
            ARPHRD_VOID => "ARPHRD_VOID",
            ARPHRD_NONE => "ARPHRD_NONE",
            IFLA_ALT_IFNAME => "IFLA_ALT_IFNAME",
            ETH_P_8021Q => "ETH_P_8021Q",
            ETH_P_8021AD => "ETH_P_8021AD",
            IWEVASSOCREQIE => "IWEVASSOCREQIE",
            IWEVASSOCRESPIE => "IWEVASSOCRESPIE",
            IFLA_AMT_MODE => "IFLA_AMT_MODE",
            IFLA_AMT_RELAY_PORT => "IFLA_AMT_RELAY_PORT",
            IFLA_AMT_GATEWAY_PORT => "IFLA_AMT_GATEWAY_PORT",
            IFLA_AMT_LINK => "IFLA_AMT_LINK",
            IFLA_AMT_LOCAL_IP => "IFLA_AMT_LOCAL_IP",
            IFLA_AMT_REMOTE_IP => "IFLA_AMT_REMOTE_IP",
            IFLA_AMT_DISCOVERY_IP => "IFLA_AMT_DISCOVERY_IP",
            IFLA_DSA_UNSPEC => "IFLA_DSA_UNSPEC",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            ARPHRD_DDCMP => true,
            ARPHRD_RAWHDLC => true,
            ARPHRD_RAWIP => true,
            ARPHRD_FRAD => true,
            ARPHRD_SKIP => true,
            ARPHRD_LOOPBACK => true,
            ARPHRD_LOCALTLK => true,
            ARPHRD_FDDI => true,
            ARPHRD_BIF => true,
            ARPHRD_SIT => true,
            ARPHRD_IPDDP => true,
            ARPHRD_PIMREG => true,
            ARPHRD_HIPPI => true,
            ARPHRD_ASH => true,
            ARPHRD_ECONET => true,
            ARPHRD_IRDA => true,
            ARPHRD_FCPP => true,
            ARPHRD_FCAL => true,
            ARPHRD_FCPL => true,
            ARPHRD_FCFABRIC => true,
            ARPHRD_IEEE802_TR => true,
            ARPHRD_IEEE80211 => true,
            ARPHRD_IEEE80211_PRISM => true,
            ARPHRD_IEEE80211_RADIOTAP => true,
            ARPHRD_IEEE802154 => true,
            ARPHRD_IEEE802154_MONITOR => true,
            ARPHRD_PHONET => true,
            ARPHRD_PHONET_PIPE => true,
            ARPHRD_CAIF => true,
            ARPHRD_NETLINK => true,
            ARPHRD_6LOWPAN => true,
            ARPHRD_VSOCKMON => true,
            ARPHRD_VOID => true,
            ARPHRD_NONE => true,
            IFLA_ALT_IFNAME => true,
            ETH_P_8021Q => true,
            ETH_P_8021AD => true,
            IWEVASSOCREQIE => true,
            IWEVASSOCRESPIE => true,
            IFLA_AMT_MODE => true,
            IFLA_AMT_RELAY_PORT => true,
            IFLA_AMT_GATEWAY_PORT => true,
            IFLA_AMT_LINK => true,
            IFLA_AMT_LOCAL_IP => true,
            IFLA_AMT_REMOTE_IP => true,
            IFLA_AMT_DISCOVERY_IP => true,
            IFLA_DSA_UNSPEC => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 114;
    }
};

/// Typed RTNetlink NLA codec for LinkCoreCodecB attributes.
pub struct LinkCoreCodecB {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): LinkCoreCodecB {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): LinkCoreCodecB! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasArphrdDdcmp(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_DDCMP);
    }

    pub fn getArphrdDdcmp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_DDCMP) orelse return null;
        return item.value;
    }

    pub fn setArphrdDdcmp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_DDCMP, val);
    }

    pub fn hasArphrdRawhdlc(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_RAWHDLC);
    }

    pub fn getArphrdRawhdlc(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_RAWHDLC) orelse return null;
        return item.value;
    }

    pub fn setArphrdRawhdlc(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_RAWHDLC, val);
    }

    pub fn hasArphrdRawip(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_RAWIP);
    }

    pub fn getArphrdRawip(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_RAWIP) orelse return null;
        return item.value;
    }

    pub fn setArphrdRawip(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_RAWIP, val);
    }

    pub fn hasArphrdFrad(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_FRAD);
    }

    pub fn getArphrdFrad(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_FRAD) orelse return null;
        return item.value;
    }

    pub fn setArphrdFrad(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_FRAD, val);
    }

    pub fn hasArphrdSkip(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_SKIP);
    }

    pub fn getArphrdSkip(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_SKIP) orelse return null;
        return item.value;
    }

    pub fn setArphrdSkip(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_SKIP, val);
    }

    pub fn hasArphrdLoopback(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_LOOPBACK);
    }

    pub fn getArphrdLoopback(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_LOOPBACK) orelse return null;
        return item.value;
    }

    pub fn setArphrdLoopback(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_LOOPBACK, val);
    }

    pub fn hasArphrdLocaltlk(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_LOCALTLK);
    }

    pub fn getArphrdLocaltlk(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_LOCALTLK) orelse return null;
        return item.value;
    }

    pub fn setArphrdLocaltlk(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_LOCALTLK, val);
    }

    pub fn hasArphrdFddi(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_FDDI);
    }

    pub fn getArphrdFddi(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_FDDI) orelse return null;
        return item.value;
    }

    pub fn setArphrdFddi(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_FDDI, val);
    }

    pub fn hasArphrdBif(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_BIF);
    }

    pub fn getArphrdBif(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_BIF) orelse return null;
        return item.value;
    }

    pub fn setArphrdBif(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_BIF, val);
    }

    pub fn hasArphrdSit(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_SIT);
    }

    pub fn getArphrdSit(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_SIT) orelse return null;
        return item.value;
    }

    pub fn setArphrdSit(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_SIT, val);
    }

    pub fn hasArphrdIpddp(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IPDDP);
    }

    pub fn getArphrdIpddp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IPDDP) orelse return null;
        return item.value;
    }

    pub fn setArphrdIpddp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IPDDP, val);
    }

    pub fn hasArphrdPimreg(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_PIMREG);
    }

    pub fn getArphrdPimreg(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_PIMREG) orelse return null;
        return item.value;
    }

    pub fn setArphrdPimreg(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_PIMREG, val);
    }

    pub fn hasArphrdHippi(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_HIPPI);
    }

    pub fn getArphrdHippi(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_HIPPI) orelse return null;
        return item.value;
    }

    pub fn setArphrdHippi(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_HIPPI, val);
    }

    pub fn hasArphrdAsh(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_ASH);
    }

    pub fn getArphrdAsh(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_ASH) orelse return null;
        return item.value;
    }

    pub fn setArphrdAsh(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_ASH, val);
    }

    pub fn hasArphrdEconet(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_ECONET);
    }

    pub fn getArphrdEconet(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_ECONET) orelse return null;
        return item.value;
    }

    pub fn setArphrdEconet(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_ECONET, val);
    }

    pub fn hasArphrdIrda(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IRDA);
    }

    pub fn getArphrdIrda(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IRDA) orelse return null;
        return item.value;
    }

    pub fn setArphrdIrda(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IRDA, val);
    }

    pub fn hasArphrdFcpp(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_FCPP);
    }

    pub fn getArphrdFcpp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_FCPP) orelse return null;
        return item.value;
    }

    pub fn setArphrdFcpp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_FCPP, val);
    }

    pub fn hasArphrdFcal(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_FCAL);
    }

    pub fn getArphrdFcal(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_FCAL) orelse return null;
        return item.value;
    }

    pub fn setArphrdFcal(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_FCAL, val);
    }

    pub fn hasArphrdFcpl(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_FCPL);
    }

    pub fn getArphrdFcpl(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_FCPL) orelse return null;
        return item.value;
    }

    pub fn setArphrdFcpl(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_FCPL, val);
    }

    pub fn hasArphrdFcfabric(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_FCFABRIC);
    }

    pub fn getArphrdFcfabric(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_FCFABRIC) orelse return null;
        return item.value;
    }

    pub fn setArphrdFcfabric(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_FCFABRIC, val);
    }

    pub fn hasArphrdIeee802Tr(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IEEE802_TR);
    }

    pub fn getArphrdIeee802Tr(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IEEE802_TR) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee802Tr(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IEEE802_TR, val);
    }

    pub fn hasArphrdIeee80211(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IEEE80211);
    }

    pub fn getArphrdIeee80211(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IEEE80211) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee80211(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IEEE80211, val);
    }

    pub fn hasArphrdIeee80211Prism(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IEEE80211_PRISM);
    }

    pub fn getArphrdIeee80211Prism(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IEEE80211_PRISM) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee80211Prism(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IEEE80211_PRISM, val);
    }

    pub fn hasArphrdIeee80211Radiotap(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IEEE80211_RADIOTAP);
    }

    pub fn getArphrdIeee80211Radiotap(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IEEE80211_RADIOTAP) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee80211Radiotap(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IEEE80211_RADIOTAP, val);
    }

    pub fn hasArphrdIeee802154(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IEEE802154);
    }

    pub fn getArphrdIeee802154(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IEEE802154) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee802154(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IEEE802154, val);
    }

    pub fn hasArphrdIeee802154Monitor(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_IEEE802154_MONITOR);
    }

    pub fn getArphrdIeee802154Monitor(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_IEEE802154_MONITOR) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee802154Monitor(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_IEEE802154_MONITOR, val);
    }

    pub fn hasArphrdPhonet(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_PHONET);
    }

    pub fn getArphrdPhonet(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_PHONET) orelse return null;
        return item.value;
    }

    pub fn setArphrdPhonet(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_PHONET, val);
    }

    pub fn hasArphrdPhonetPipe(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_PHONET_PIPE);
    }

    pub fn getArphrdPhonetPipe(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_PHONET_PIPE) orelse return null;
        return item.value;
    }

    pub fn setArphrdPhonetPipe(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_PHONET_PIPE, val);
    }

    pub fn hasArphrdCaif(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_CAIF);
    }

    pub fn getArphrdCaif(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_CAIF) orelse return null;
        return item.value;
    }

    pub fn setArphrdCaif(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_CAIF, val);
    }

    pub fn hasArphrdNetlink(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_NETLINK);
    }

    pub fn getArphrdNetlink(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_NETLINK) orelse return null;
        return item.value;
    }

    pub fn setArphrdNetlink(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_NETLINK, val);
    }

    pub fn hasArphrd6lowpan(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_6LOWPAN);
    }

    pub fn getArphrd6lowpan(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_6LOWPAN) orelse return null;
        return item.value;
    }

    pub fn setArphrd6lowpan(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_6LOWPAN, val);
    }

    pub fn hasArphrdVsockmon(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_VSOCKMON);
    }

    pub fn getArphrdVsockmon(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_VSOCKMON) orelse return null;
        return item.value;
    }

    pub fn setArphrdVsockmon(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_VSOCKMON, val);
    }

    pub fn hasArphrdVoid(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_VOID);
    }

    pub fn getArphrdVoid(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_VOID) orelse return null;
        return item.value;
    }

    pub fn setArphrdVoid(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_VOID, val);
    }

    pub fn hasArphrdNone(): bool {
        return _.has(LinkCoreConstsB.ARPHRD_NONE);
    }

    pub fn getArphrdNone(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ARPHRD_NONE) orelse return null;
        return item.value;
    }

    pub fn setArphrdNone(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ARPHRD_NONE, val);
    }

    pub fn hasIflaAltIfname(): bool {
        return _.has(LinkCoreConstsB.IFLA_ALT_IFNAME);
    }

    pub fn getIflaAltIfname(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_ALT_IFNAME) orelse return null;
        return item.value;
    }

    pub fn setIflaAltIfname(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_ALT_IFNAME, val);
    }

    pub fn hasEthP8021q(): bool {
        return _.has(LinkCoreConstsB.ETH_P_8021Q);
    }

    pub fn getEthP8021q(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ETH_P_8021Q) orelse return null;
        return item.value;
    }

    pub fn setEthP8021q(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ETH_P_8021Q, val);
    }

    pub fn hasEthP8021ad(): bool {
        return _.has(LinkCoreConstsB.ETH_P_8021AD);
    }

    pub fn getEthP8021ad(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.ETH_P_8021AD) orelse return null;
        return item.value;
    }

    pub fn setEthP8021ad(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.ETH_P_8021AD, val);
    }

    pub fn hasIwevassocreqie(): bool {
        return _.has(LinkCoreConstsB.IWEVASSOCREQIE);
    }

    pub fn getIwevassocreqie(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IWEVASSOCREQIE) orelse return null;
        return item.value;
    }

    pub fn setIwevassocreqie(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IWEVASSOCREQIE, val);
    }

    pub fn hasIwevassocrespie(): bool {
        return _.has(LinkCoreConstsB.IWEVASSOCRESPIE);
    }

    pub fn getIwevassocrespie(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IWEVASSOCRESPIE) orelse return null;
        return item.value;
    }

    pub fn setIwevassocrespie(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IWEVASSOCRESPIE, val);
    }

    pub fn hasIflaAmtMode(): bool {
        return _.has(LinkCoreConstsB.IFLA_AMT_MODE);
    }

    pub fn getIflaAmtMode(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_AMT_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtMode(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_AMT_MODE, val);
    }

    pub fn hasIflaAmtRelayPort(): bool {
        return _.has(LinkCoreConstsB.IFLA_AMT_RELAY_PORT);
    }

    pub fn getIflaAmtRelayPort(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_AMT_RELAY_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtRelayPort(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_AMT_RELAY_PORT, val);
    }

    pub fn hasIflaAmtGatewayPort(): bool {
        return _.has(LinkCoreConstsB.IFLA_AMT_GATEWAY_PORT);
    }

    pub fn getIflaAmtGatewayPort(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_AMT_GATEWAY_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtGatewayPort(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_AMT_GATEWAY_PORT, val);
    }

    pub fn hasIflaAmtLink(): bool {
        return _.has(LinkCoreConstsB.IFLA_AMT_LINK);
    }

    pub fn getIflaAmtLink(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_AMT_LINK) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtLink(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_AMT_LINK, val);
    }

    pub fn hasIflaAmtLocalIp(): bool {
        return _.has(LinkCoreConstsB.IFLA_AMT_LOCAL_IP);
    }

    pub fn getIflaAmtLocalIp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_AMT_LOCAL_IP) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtLocalIp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_AMT_LOCAL_IP, val);
    }

    pub fn hasIflaAmtRemoteIp(): bool {
        return _.has(LinkCoreConstsB.IFLA_AMT_REMOTE_IP);
    }

    pub fn getIflaAmtRemoteIp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_AMT_REMOTE_IP) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtRemoteIp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_AMT_REMOTE_IP, val);
    }

    pub fn hasIflaAmtDiscoveryIp(): bool {
        return _.has(LinkCoreConstsB.IFLA_AMT_DISCOVERY_IP);
    }

    pub fn getIflaAmtDiscoveryIp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_AMT_DISCOVERY_IP) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtDiscoveryIp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_AMT_DISCOVERY_IP, val);
    }

    pub fn hasIflaBatadvAlgoName(): bool {
        return _.has(LinkCoreConstsB.IFLA_BATADV_ALGO_NAME);
    }

    pub fn getIflaBatadvAlgoName(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_BATADV_ALGO_NAME) orelse return null;
        return item.value;
    }

    pub fn setIflaBatadvAlgoName(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_BATADV_ALGO_NAME, val);
    }

    pub fn hasIflaDsaUnspec(): bool {
        return _.has(LinkCoreConstsB.IFLA_DSA_UNSPEC);
    }

    pub fn getIflaDsaUnspec(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_DSA_UNSPEC) orelse return null;
        return item.value;
    }

    pub fn setIflaDsaUnspec(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_DSA_UNSPEC, val);
    }

    pub fn hasIflaDsaConduit(): bool {
        return _.has(LinkCoreConstsB.IFLA_DSA_CONDUIT);
    }

    pub fn getIflaDsaConduit(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_DSA_CONDUIT) orelse return null;
        return item.value;
    }

    pub fn setIflaDsaConduit(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_DSA_CONDUIT, val);
    }

    pub fn hasIflaInfoData(): bool {
        return _.has(LinkCoreConstsB.IFLA_INFO_DATA);
    }

    pub fn getIflaInfoData(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_INFO_DATA) orelse return null;
        return item.value;
    }

    pub fn setIflaInfoData(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_INFO_DATA, val);
    }

    pub fn hasIflaInfoKind(): bool {
        return _.has(LinkCoreConstsB.IFLA_INFO_KIND);
    }

    pub fn getIflaInfoKind(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_INFO_KIND) orelse return null;
        return item.value;
    }

    pub fn setIflaInfoKind(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_INFO_KIND, val);
    }

    pub fn hasIflaInfoXstats(): bool {
        return _.has(LinkCoreConstsB.IFLA_INFO_XSTATS);
    }

    pub fn getIflaInfoXstats(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_INFO_XSTATS) orelse return null;
        return item.value;
    }

    pub fn setIflaInfoXstats(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_INFO_XSTATS, val);
    }

    pub fn hasIflaRmnetMuxId(): bool {
        return _.has(LinkCoreConstsB.IFLA_RMNET_MUX_ID);
    }

    pub fn getIflaRmnetMuxId(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_RMNET_MUX_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaRmnetMuxId(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_RMNET_MUX_ID, val);
    }

    pub fn hasIflaRmnetFlags(): bool {
        return _.has(LinkCoreConstsB.IFLA_RMNET_FLAGS);
    }

    pub fn getIflaRmnetFlags(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_RMNET_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaRmnetFlags(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_RMNET_FLAGS, val);
    }

    pub fn hasVethInfoPeer(): bool {
        return _.has(LinkCoreConstsB.VETH_INFO_PEER);
    }

    pub fn getVethInfoPeer(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.VETH_INFO_PEER) orelse return null;
        return item.value;
    }

    pub fn setVethInfoPeer(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.VETH_INFO_PEER, val);
    }

    pub fn hasIflaWwanLinkId(): bool {
        return _.has(LinkCoreConstsB.IFLA_WWAN_LINK_ID);
    }

    pub fn getIflaWwanLinkId(): ([]const u8)? {
        const item = _.find(LinkCoreConstsB.IFLA_WWAN_LINK_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaWwanLinkId(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsB.IFLA_WWAN_LINK_ID, val);
    }
}

/// Fixed-layout RTNetlink binary structure (192 bytes).
pub struct LinkStats64 {
    rx_packets: u64 = 0;
    tx_packets: u64 = 0;
    rx_bytes: u64 = 0;
    tx_bytes: u64 = 0;
    rx_errors: u64 = 0;
    tx_errors: u64 = 0;
    rx_dropped: u64 = 0;
    tx_dropped: u64 = 0;
    multicast: u64 = 0;
    collisions: u64 = 0;
    rx_length_errors: u64 = 0;
    rx_over_errors: u64 = 0;
    rx_crc_errors: u64 = 0;
    rx_frame_errors: u64 = 0;
    rx_fifo_errors: u64 = 0;
    rx_missed_errors: u64 = 0;
    tx_aborted_errors: u64 = 0;
    tx_carrier_errors: u64 = 0;
    tx_fifo_errors: u64 = 0;
    tx_heartbeat_errors: u64 = 0;
    tx_window_errors: u64 = 0;
    rx_compressed: u64 = 0;
    tx_compressed: u64 = 0;
    rx_nohandler: u64 = 0;

    pub const WIRE_LEN: usize = 192;

    pub static fn parse(b: []const u8): LinkStats64! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .rx_packets = try readU64LeSafe(b[0..8]),
            .tx_packets = try readU64LeSafe(b[8..16]),
            .rx_bytes = try readU64LeSafe(b[16..24]),
            .tx_bytes = try readU64LeSafe(b[24..32]),
            .rx_errors = try readU64LeSafe(b[32..40]),
            .tx_errors = try readU64LeSafe(b[40..48]),
            .rx_dropped = try readU64LeSafe(b[48..56]),
            .tx_dropped = try readU64LeSafe(b[56..64]),
            .multicast = try readU64LeSafe(b[64..72]),
            .collisions = try readU64LeSafe(b[72..80]),
            .rx_length_errors = try readU64LeSafe(b[80..88]),
            .rx_over_errors = try readU64LeSafe(b[88..96]),
            .rx_crc_errors = try readU64LeSafe(b[96..104]),
            .rx_frame_errors = try readU64LeSafe(b[104..112]),
            .rx_fifo_errors = try readU64LeSafe(b[112..120]),
            .rx_missed_errors = try readU64LeSafe(b[120..128]),
            .tx_aborted_errors = try readU64LeSafe(b[128..136]),
            .tx_carrier_errors = try readU64LeSafe(b[136..144]),
            .tx_fifo_errors = try readU64LeSafe(b[144..152]),
            .tx_heartbeat_errors = try readU64LeSafe(b[152..160]),
            .tx_window_errors = try readU64LeSafe(b[160..168]),
            .rx_compressed = try readU64LeSafe(b[168..176]),
            .tx_compressed = try readU64LeSafe(b[176..184]),
            .rx_nohandler = try readU64LeSafe(b[184..192]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.rx_packets);
        try buf.writeU64Le(_.tx_packets);
        try buf.writeU64Le(_.rx_bytes);
        try buf.writeU64Le(_.tx_bytes);
        try buf.writeU64Le(_.rx_errors);
        try buf.writeU64Le(_.tx_errors);
        try buf.writeU64Le(_.rx_dropped);
        try buf.writeU64Le(_.tx_dropped);
        try buf.writeU64Le(_.multicast);
        try buf.writeU64Le(_.collisions);
        try buf.writeU64Le(_.rx_length_errors);
        try buf.writeU64Le(_.rx_over_errors);
        try buf.writeU64Le(_.rx_crc_errors);
        try buf.writeU64Le(_.rx_frame_errors);
        try buf.writeU64Le(_.rx_fifo_errors);
        try buf.writeU64Le(_.rx_missed_errors);
        try buf.writeU64Le(_.tx_aborted_errors);
        try buf.writeU64Le(_.tx_carrier_errors);
        try buf.writeU64Le(_.tx_fifo_errors);
        try buf.writeU64Le(_.tx_heartbeat_errors);
        try buf.writeU64Le(_.tx_window_errors);
        try buf.writeU64Le(_.rx_compressed);
        try buf.writeU64Le(_.tx_compressed);
        try buf.writeU64Le(_.rx_nohandler);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (28 bytes).
pub struct LinkMap {
    mem_start: u64 = 0;
    mem_end: u64 = 0;
    base_addr: u64 = 0;
    irq: u16 = 0;
    dma: u8 = 0;
    port: u8 = 0;

    pub const WIRE_LEN: usize = 28;

    pub static fn parse(b: []const u8): LinkMap! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .mem_start = try readU64LeSafe(b[0..8]),
            .mem_end = try readU64LeSafe(b[8..16]),
            .base_addr = try readU64LeSafe(b[16..24]),
            .irq = try readU16LeSafe(b[24..26]),
            .dma = b[26],
            .port = b[27],
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.mem_start);
        try buf.writeU64Le(_.mem_end);
        try buf.writeU64Le(_.base_addr);
        try buf.writeU16Le(_.irq);
        try buf.writeU8(_.dma);
        try buf.writeU8(_.port);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
