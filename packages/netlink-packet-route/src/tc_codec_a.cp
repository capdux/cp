// RTNetlink Traffic Control (Qdisc/Filter/Action) constants & codec part 1.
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

pub const TcConstsA = struct {
    pub const TCA_KIND: u16 = 1;
    pub const TCA_OPTIONS: u16 = 2;
    pub const TCA_STATS: u16 = 3;
    pub const TCA_XSTATS: u16 = 4;
    pub const TCA_RATE: u16 = 5;
    pub const TCA_FCNT: u16 = 6;
    pub const TCA_STATS2: u16 = 7;
    pub const TCA_STAB: u16 = 8;
    pub const TCA_DUMP_INVISIBLE: u16 = 10;
    pub const TCA_CHAIN: u16 = 11;
    pub const TCA_HW_OFFLOAD: u16 = 12;
    pub const TCM_IFINDEX_MAGIC_BLOCK: u32 = 0xFFFFFFFF;
    pub const MIN_PRIORITY: u16 = 0xFFE0;
    pub const MIN_INGRESS: u16 = 0xFFF2;
    pub const MIN_EGRESS: u16 = 0xFFF3;
    pub const TCA_ACT_TAB: u16 = 1;
    pub const TCA_ACT_KIND: u16 = 1;
    pub const TCA_ACT_OPTIONS: u16 = 2;
    pub const TCA_ACT_INDEX: u16 = 3;
    pub const TCA_ACT_STATS: u16 = 4;
    pub const TCA_ACT_COOKIE: u16 = 6;
    pub const TCA_ACT_IN_HW_COUNT: u16 = 10;
    pub const TC_ACT_OK: i32 = 0;
    pub const TC_ACT_RECLASSIFY: i32 = 1;
    pub const TC_ACT_SHOT: i32 = 2;
    pub const TC_ACT_PIPE: i32 = 3;
    pub const TC_ACT_STOLEN: i32 = 4;
    pub const TC_ACT_QUEUED: i32 = 5;
    pub const TC_ACT_REPEAT: i32 = 6;
    pub const TC_ACT_REDIRECT: i32 = 7;
    pub const TC_ACT_TRAP: i32 = 8;
    pub const TCA_HEADER_LEN: usize = 4;
    pub const TCA_ACT_FLAG_LARGE_DUMP_ON: u32 = 1 << 0;
    pub const TCA_ACT_FLAG_TERSE_DUMP: u32 = 1 << 1;
    pub const TCA_ROOT_FLAGS: u16 = 2;
    pub const TCA_ROOT_COUNT: u16 = 3;
    pub const TCA_ROOT_TIME_DELTA: u16 = 4;
    pub const TCA_ROOT_EXT_WARN_MSG: u16 = 5;
    pub const TCA_MIRRED_TM: u16 = 1;
    pub const TCA_MIRRED_PARMS: u16 = 2;
    pub const TCA_EGRESS_REDIR: i32 = 1;
    pub const TCA_EGRESS_MIRROR: i32 = 2;
    pub const TCA_INGRESS_REDIR: i32 = 3;
    pub const TCA_INGRESS_MIRROR: i32 = 4;
    pub const TCA_NAT_PARMS: u16 = 1;
    pub const TCA_NAT_TM: u16 = 2;
    pub const TCA_NAT_FLAG_EGRESS: u32 = 1;
    pub const TCA_ACT_FLAGS_USER_BITS: u32 = 16;
    pub const TCA_TUNNEL_KEY_TM: u16 = 1;
    pub const TCA_TUNNEL_KEY_PARMS: u16 = 2;
    pub const TCA_TUNNEL_KEY_ENC_IPV4_SRC: u16 = 3;
    pub const TCA_TUNNEL_KEY_ENC_IPV4_DST: u16 = 4;
    pub const TCA_TUNNEL_KEY_ENC_IPV6_SRC: u16 = 5;
    pub const TCA_TUNNEL_KEY_ENC_IPV6_DST: u16 = 6;
    pub const TCA_TUNNEL_KEY_ENC_KEY_ID: u16 = 7;
    pub const TCA_TUNNEL_KEY_ENC_DST_PORT: u16 = 9;
    pub const TCA_TUNNEL_KEY_NO_CSUM: u16 = 10;
    pub const TCA_TUNNEL_KEY_ENC_TOS: u16 = 12;
    pub const TCA_TUNNEL_KEY_ENC_TTL: u16 = 13;
    pub const TCA_BPF_CLASSID: u16 = 3;
    pub const TCA_BPF_FD: u16 = 6;
    pub const TCA_BPF_NAME: u16 = 7;
    pub const TCA_BPF_FLAGS: u16 = 8;
    pub const TCA_BPF_FLAGS_GEN: u16 = 9;
    pub const TCA_BPF_TAG: u16 = 10;
    pub const TCA_BPF_ID: u16 = 11;
    pub const BPF_TAG_SIZE: usize = 8;
    pub const TCA_BPF_FLAG_ACT_DIRECT: u32 = 1 << 0;
    pub const TCA_U32_CLASSID: u16 = 1;
    pub const TCA_U32_HASH: u16 = 2;
    pub const TCA_U32_LINK: u16 = 3;
    pub const TCA_U32_DIVISOR: u16 = 4;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            TCA_KIND => "TCA_KIND",
            TCA_OPTIONS => "TCA_OPTIONS",
            TCA_STATS => "TCA_STATS",
            TCA_XSTATS => "TCA_XSTATS",
            TCA_RATE => "TCA_RATE",
            TCA_FCNT => "TCA_FCNT",
            TCA_STATS2 => "TCA_STATS2",
            TCA_STAB => "TCA_STAB",
            TCA_DUMP_INVISIBLE => "TCA_DUMP_INVISIBLE",
            TCA_CHAIN => "TCA_CHAIN",
            TCA_HW_OFFLOAD => "TCA_HW_OFFLOAD",
            MIN_PRIORITY => "MIN_PRIORITY",
            MIN_INGRESS => "MIN_INGRESS",
            MIN_EGRESS => "MIN_EGRESS",
            TCA_TUNNEL_KEY_ENC_DST_PORT => "TCA_TUNNEL_KEY_ENC_DST_PORT",
            TCA_TUNNEL_KEY_ENC_TTL => "TCA_TUNNEL_KEY_ENC_TTL",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            TCA_KIND => true,
            TCA_OPTIONS => true,
            TCA_STATS => true,
            TCA_XSTATS => true,
            TCA_RATE => true,
            TCA_FCNT => true,
            TCA_STATS2 => true,
            TCA_STAB => true,
            TCA_DUMP_INVISIBLE => true,
            TCA_CHAIN => true,
            TCA_HW_OFFLOAD => true,
            MIN_PRIORITY => true,
            MIN_INGRESS => true,
            MIN_EGRESS => true,
            TCA_TUNNEL_KEY_ENC_DST_PORT => true,
            TCA_TUNNEL_KEY_ENC_TTL => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 72;
    }
};

/// Typed RTNetlink NLA codec for TcAttrCodecA attributes.
pub struct TcAttrCodecA {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): TcAttrCodecA {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TcAttrCodecA! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasTcaKind(): bool {
        return _.has(TcConstsA.TCA_KIND);
    }

    pub fn getTcaKind(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_KIND) orelse return null;
        return item.value;
    }

    pub fn setTcaKind(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_KIND, val);
    }

    pub fn hasTcaOptions(): bool {
        return _.has(TcConstsA.TCA_OPTIONS);
    }

    pub fn getTcaOptions(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_OPTIONS) orelse return null;
        return item.value;
    }

    pub fn setTcaOptions(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_OPTIONS, val);
    }

    pub fn hasTcaStats(): bool {
        return _.has(TcConstsA.TCA_STATS);
    }

    pub fn getTcaStats(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_STATS) orelse return null;
        return item.value;
    }

    pub fn setTcaStats(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_STATS, val);
    }

    pub fn hasTcaXstats(): bool {
        return _.has(TcConstsA.TCA_XSTATS);
    }

    pub fn getTcaXstats(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_XSTATS) orelse return null;
        return item.value;
    }

    pub fn setTcaXstats(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_XSTATS, val);
    }

    pub fn hasTcaRate(): bool {
        return _.has(TcConstsA.TCA_RATE);
    }

    pub fn getTcaRate(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_RATE) orelse return null;
        return item.value;
    }

    pub fn setTcaRate(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_RATE, val);
    }

    pub fn hasTcaFcnt(): bool {
        return _.has(TcConstsA.TCA_FCNT);
    }

    pub fn getTcaFcnt(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_FCNT) orelse return null;
        return item.value;
    }

    pub fn setTcaFcnt(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_FCNT, val);
    }

    pub fn hasTcaStats2(): bool {
        return _.has(TcConstsA.TCA_STATS2);
    }

    pub fn getTcaStats2(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_STATS2) orelse return null;
        return item.value;
    }

    pub fn setTcaStats2(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_STATS2, val);
    }

    pub fn hasTcaStab(): bool {
        return _.has(TcConstsA.TCA_STAB);
    }

    pub fn getTcaStab(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_STAB) orelse return null;
        return item.value;
    }

    pub fn setTcaStab(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_STAB, val);
    }

    pub fn hasTcaDumpInvisible(): bool {
        return _.has(TcConstsA.TCA_DUMP_INVISIBLE);
    }

    pub fn getTcaDumpInvisible(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_DUMP_INVISIBLE) orelse return null;
        return item.value;
    }

    pub fn setTcaDumpInvisible(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_DUMP_INVISIBLE, val);
    }

    pub fn hasTcaChain(): bool {
        return _.has(TcConstsA.TCA_CHAIN);
    }

    pub fn getTcaChain(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_CHAIN) orelse return null;
        return item.value;
    }

    pub fn setTcaChain(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_CHAIN, val);
    }

    pub fn hasTcaHwOffload(): bool {
        return _.has(TcConstsA.TCA_HW_OFFLOAD);
    }

    pub fn getTcaHwOffload(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_HW_OFFLOAD) orelse return null;
        return item.value;
    }

    pub fn setTcaHwOffload(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_HW_OFFLOAD, val);
    }

    pub fn hasMinPriority(): bool {
        return _.has(TcConstsA.MIN_PRIORITY);
    }

    pub fn getMinPriority(): ([]const u8)? {
        const item = _.find(TcConstsA.MIN_PRIORITY) orelse return null;
        return item.value;
    }

    pub fn setMinPriority(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.MIN_PRIORITY, val);
    }

    pub fn hasMinIngress(): bool {
        return _.has(TcConstsA.MIN_INGRESS);
    }

    pub fn getMinIngress(): ([]const u8)? {
        const item = _.find(TcConstsA.MIN_INGRESS) orelse return null;
        return item.value;
    }

    pub fn setMinIngress(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.MIN_INGRESS, val);
    }

    pub fn hasMinEgress(): bool {
        return _.has(TcConstsA.MIN_EGRESS);
    }

    pub fn getMinEgress(): ([]const u8)? {
        const item = _.find(TcConstsA.MIN_EGRESS) orelse return null;
        return item.value;
    }

    pub fn setMinEgress(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.MIN_EGRESS, val);
    }

    pub fn hasTcaActTab(): bool {
        return _.has(TcConstsA.TCA_ACT_TAB);
    }

    pub fn getTcaActTab(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ACT_TAB) orelse return null;
        return item.value;
    }

    pub fn setTcaActTab(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ACT_TAB, val);
    }

    pub fn hasTcaActKind(): bool {
        return _.has(TcConstsA.TCA_ACT_KIND);
    }

    pub fn getTcaActKind(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ACT_KIND) orelse return null;
        return item.value;
    }

    pub fn setTcaActKind(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ACT_KIND, val);
    }

    pub fn hasTcaActOptions(): bool {
        return _.has(TcConstsA.TCA_ACT_OPTIONS);
    }

    pub fn getTcaActOptions(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ACT_OPTIONS) orelse return null;
        return item.value;
    }

    pub fn setTcaActOptions(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ACT_OPTIONS, val);
    }

    pub fn hasTcaActIndex(): bool {
        return _.has(TcConstsA.TCA_ACT_INDEX);
    }

    pub fn getTcaActIndex(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ACT_INDEX) orelse return null;
        return item.value;
    }

    pub fn setTcaActIndex(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ACT_INDEX, val);
    }

    pub fn hasTcaActStats(): bool {
        return _.has(TcConstsA.TCA_ACT_STATS);
    }

    pub fn getTcaActStats(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ACT_STATS) orelse return null;
        return item.value;
    }

    pub fn setTcaActStats(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ACT_STATS, val);
    }

    pub fn hasTcaActCookie(): bool {
        return _.has(TcConstsA.TCA_ACT_COOKIE);
    }

    pub fn getTcaActCookie(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ACT_COOKIE) orelse return null;
        return item.value;
    }

    pub fn setTcaActCookie(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ACT_COOKIE, val);
    }

    pub fn hasTcaActInHwCount(): bool {
        return _.has(TcConstsA.TCA_ACT_IN_HW_COUNT);
    }

    pub fn getTcaActInHwCount(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ACT_IN_HW_COUNT) orelse return null;
        return item.value;
    }

    pub fn setTcaActInHwCount(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ACT_IN_HW_COUNT, val);
    }

    pub fn hasTcaRootFlags(): bool {
        return _.has(TcConstsA.TCA_ROOT_FLAGS);
    }

    pub fn getTcaRootFlags(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ROOT_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setTcaRootFlags(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ROOT_FLAGS, val);
    }

    pub fn hasTcaRootCount(): bool {
        return _.has(TcConstsA.TCA_ROOT_COUNT);
    }

    pub fn getTcaRootCount(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ROOT_COUNT) orelse return null;
        return item.value;
    }

    pub fn setTcaRootCount(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ROOT_COUNT, val);
    }

    pub fn hasTcaRootTimeDelta(): bool {
        return _.has(TcConstsA.TCA_ROOT_TIME_DELTA);
    }

    pub fn getTcaRootTimeDelta(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ROOT_TIME_DELTA) orelse return null;
        return item.value;
    }

    pub fn setTcaRootTimeDelta(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ROOT_TIME_DELTA, val);
    }

    pub fn hasTcaRootExtWarnMsg(): bool {
        return _.has(TcConstsA.TCA_ROOT_EXT_WARN_MSG);
    }

    pub fn getTcaRootExtWarnMsg(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_ROOT_EXT_WARN_MSG) orelse return null;
        return item.value;
    }

    pub fn setTcaRootExtWarnMsg(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_ROOT_EXT_WARN_MSG, val);
    }

    pub fn hasTcaMirredTm(): bool {
        return _.has(TcConstsA.TCA_MIRRED_TM);
    }

    pub fn getTcaMirredTm(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_MIRRED_TM) orelse return null;
        return item.value;
    }

    pub fn setTcaMirredTm(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_MIRRED_TM, val);
    }

    pub fn hasTcaMirredParms(): bool {
        return _.has(TcConstsA.TCA_MIRRED_PARMS);
    }

    pub fn getTcaMirredParms(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_MIRRED_PARMS) orelse return null;
        return item.value;
    }

    pub fn setTcaMirredParms(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_MIRRED_PARMS, val);
    }

    pub fn hasTcaNatParms(): bool {
        return _.has(TcConstsA.TCA_NAT_PARMS);
    }

    pub fn getTcaNatParms(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_NAT_PARMS) orelse return null;
        return item.value;
    }

    pub fn setTcaNatParms(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_NAT_PARMS, val);
    }

    pub fn hasTcaNatTm(): bool {
        return _.has(TcConstsA.TCA_NAT_TM);
    }

    pub fn getTcaNatTm(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_NAT_TM) orelse return null;
        return item.value;
    }

    pub fn setTcaNatTm(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_NAT_TM, val);
    }

    pub fn hasTcaTunnelKeyTm(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_TM);
    }

    pub fn getTcaTunnelKeyTm(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_TM) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyTm(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_TM, val);
    }

    pub fn hasTcaTunnelKeyParms(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_PARMS);
    }

    pub fn getTcaTunnelKeyParms(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_PARMS) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyParms(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_PARMS, val);
    }

    pub fn hasTcaTunnelKeyEncIpv4Src(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV4_SRC);
    }

    pub fn getTcaTunnelKeyEncIpv4Src(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV4_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncIpv4Src(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV4_SRC, val);
    }

    pub fn hasTcaTunnelKeyEncIpv4Dst(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV4_DST);
    }

    pub fn getTcaTunnelKeyEncIpv4Dst(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV4_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncIpv4Dst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV4_DST, val);
    }

    pub fn hasTcaTunnelKeyEncIpv6Src(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV6_SRC);
    }

    pub fn getTcaTunnelKeyEncIpv6Src(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV6_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncIpv6Src(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV6_SRC, val);
    }

    pub fn hasTcaTunnelKeyEncIpv6Dst(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV6_DST);
    }

    pub fn getTcaTunnelKeyEncIpv6Dst(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV6_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncIpv6Dst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_IPV6_DST, val);
    }

    pub fn hasTcaTunnelKeyEncKeyId(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_KEY_ID);
    }

    pub fn getTcaTunnelKeyEncKeyId(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_KEY_ID) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncKeyId(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_KEY_ID, val);
    }

    pub fn hasTcaTunnelKeyEncDstPort(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_DST_PORT);
    }

    pub fn getTcaTunnelKeyEncDstPort(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_DST_PORT) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncDstPort(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_DST_PORT, val);
    }

    pub fn hasTcaTunnelKeyNoCsum(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_NO_CSUM);
    }

    pub fn getTcaTunnelKeyNoCsum(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_NO_CSUM) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyNoCsum(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_NO_CSUM, val);
    }

    pub fn hasTcaTunnelKeyEncTos(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_TOS);
    }

    pub fn getTcaTunnelKeyEncTos(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_TOS) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncTos(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_TOS, val);
    }

    pub fn hasTcaTunnelKeyEncTtl(): bool {
        return _.has(TcConstsA.TCA_TUNNEL_KEY_ENC_TTL);
    }

    pub fn getTcaTunnelKeyEncTtl(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_TUNNEL_KEY_ENC_TTL) orelse return null;
        return item.value;
    }

    pub fn setTcaTunnelKeyEncTtl(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_TUNNEL_KEY_ENC_TTL, val);
    }

    pub fn hasTcaBpfClassid(): bool {
        return _.has(TcConstsA.TCA_BPF_CLASSID);
    }

    pub fn getTcaBpfClassid(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_BPF_CLASSID) orelse return null;
        return item.value;
    }

    pub fn setTcaBpfClassid(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_BPF_CLASSID, val);
    }

    pub fn hasTcaBpfFd(): bool {
        return _.has(TcConstsA.TCA_BPF_FD);
    }

    pub fn getTcaBpfFd(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_BPF_FD) orelse return null;
        return item.value;
    }

    pub fn setTcaBpfFd(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_BPF_FD, val);
    }

    pub fn hasTcaBpfName(): bool {
        return _.has(TcConstsA.TCA_BPF_NAME);
    }

    pub fn getTcaBpfName(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_BPF_NAME) orelse return null;
        return item.value;
    }

    pub fn setTcaBpfName(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_BPF_NAME, val);
    }

    pub fn hasTcaBpfFlags(): bool {
        return _.has(TcConstsA.TCA_BPF_FLAGS);
    }

    pub fn getTcaBpfFlags(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_BPF_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setTcaBpfFlags(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_BPF_FLAGS, val);
    }

    pub fn hasTcaBpfFlagsGen(): bool {
        return _.has(TcConstsA.TCA_BPF_FLAGS_GEN);
    }

    pub fn getTcaBpfFlagsGen(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_BPF_FLAGS_GEN) orelse return null;
        return item.value;
    }

    pub fn setTcaBpfFlagsGen(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_BPF_FLAGS_GEN, val);
    }

    pub fn hasTcaBpfTag(): bool {
        return _.has(TcConstsA.TCA_BPF_TAG);
    }

    pub fn getTcaBpfTag(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_BPF_TAG) orelse return null;
        return item.value;
    }

    pub fn setTcaBpfTag(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_BPF_TAG, val);
    }

    pub fn hasTcaBpfId(): bool {
        return _.has(TcConstsA.TCA_BPF_ID);
    }

    pub fn getTcaBpfId(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_BPF_ID) orelse return null;
        return item.value;
    }

    pub fn setTcaBpfId(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_BPF_ID, val);
    }

    pub fn hasTcaU32Classid(): bool {
        return _.has(TcConstsA.TCA_U32_CLASSID);
    }

    pub fn getTcaU32Classid(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_U32_CLASSID) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Classid(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_U32_CLASSID, val);
    }

    pub fn hasTcaU32Hash(): bool {
        return _.has(TcConstsA.TCA_U32_HASH);
    }

    pub fn getTcaU32Hash(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_U32_HASH) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Hash(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_U32_HASH, val);
    }

    pub fn hasTcaU32Link(): bool {
        return _.has(TcConstsA.TCA_U32_LINK);
    }

    pub fn getTcaU32Link(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_U32_LINK) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Link(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_U32_LINK, val);
    }

    pub fn hasTcaU32Divisor(): bool {
        return _.has(TcConstsA.TCA_U32_DIVISOR);
    }

    pub fn getTcaU32Divisor(): ([]const u8)? {
        const item = _.find(TcConstsA.TCA_U32_DIVISOR) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Divisor(*_, val: []const u8): void! {
        try _.setRaw(TcConstsA.TCA_U32_DIVISOR, val);
    }
}

/// Fixed-layout RTNetlink binary structure (12 bytes).
pub struct TcStatsBasic {
    bytes: u64 = 0;
    packets: u32 = 0;

    pub const WIRE_LEN: usize = 12;

    pub static fn parse(b: []const u8): TcStatsBasic! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .bytes = try readU64LeSafe(b[0..8]),
            .packets = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.bytes);
        try buf.writeU32Le(_.packets);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (20 bytes).
pub struct TcStatsQueue {
    qlen: u32 = 0;
    backlog: u32 = 0;
    drops: u32 = 0;
    requeues: u32 = 0;
    overlimits: u32 = 0;

    pub const WIRE_LEN: usize = 20;

    pub static fn parse(b: []const u8): TcStatsQueue! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .qlen = try readU32LeSafe(b[0..4]),
            .backlog = try readU32LeSafe(b[4..8]),
            .drops = try readU32LeSafe(b[8..12]),
            .requeues = try readU32LeSafe(b[12..16]),
            .overlimits = try readU32LeSafe(b[16..20]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.qlen);
        try buf.writeU32Le(_.backlog);
        try buf.writeU32Le(_.drops);
        try buf.writeU32Le(_.requeues);
        try buf.writeU32Le(_.overlimits);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct TcStatsRateEst {
    bps: u32 = 0;
    pps: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): TcStatsRateEst! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .bps = try readU32LeSafe(b[0..4]),
            .pps = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.bps);
        try buf.writeU32Le(_.pps);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
