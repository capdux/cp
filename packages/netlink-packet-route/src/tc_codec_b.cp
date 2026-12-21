// RTNetlink Traffic Control (Qdisc/Filter/Action) constants & codec part 2.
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

pub const TcConstsB = struct {
    pub const TCA_U32_SEL: u16 = 5;
    pub const TCA_U32_POLICE: u16 = 6;
    pub const TCA_U32_ACT: u16 = 7;
    pub const TCA_U32_INDEV: u16 = 8;
    pub const TCA_U32_PCNT: u16 = 9;
    pub const TCA_U32_MARK: u16 = 10;
    pub const TCA_U32_FLAGS: u16 = 11;
    pub const TCA_MATCHALL_CLASSID: u16 = 1;
    pub const TCA_MATCHALL_ACT: u16 = 2;
    pub const TCA_MATCHALL_FLAGS: u16 = 3;
    pub const TCA_MATCHALL_PCNT: u16 = 4;
    pub const TC_U32_TERMINAL: u8 = 1;
    pub const TC_U32_OFFSET: u8 = 2;
    pub const TC_U32_VAROFFSET: u8 = 4;
    pub const TC_U32_EAT: u8 = 8;
    pub const TCA_CLS_FLAGS_SKIP_HW: u32 = 1 << 0;
    pub const TCA_CLS_FLAGS_SKIP_SW: u32 = 1 << 1;
    pub const TCA_CLS_FLAGS_IN_HW: u32 = 1 << 2;
    pub const TCA_CLS_FLAGS_NOT_IN_HW: u32 = 1 << 3;
    pub const TCA_CLS_FLAGS_VERBOSE: u32 = 1 << 4;
    pub const TCA_FLOWER_CLASSID: u16 = 1;
    pub const TCA_FLOWER_INDEV: u16 = 2;
    pub const TCA_FLOWER_ACT: u16 = 3;
    pub const TCA_FLOWER_KEY_ETH_DST: u16 = 4;
    pub const TCA_FLOWER_KEY_ETH_DST_MASK: u16 = 5;
    pub const TCA_FLOWER_KEY_ETH_SRC: u16 = 6;
    pub const TCA_FLOWER_KEY_ETH_SRC_MASK: u16 = 7;
    pub const TCA_FLOWER_KEY_ETH_TYPE: u16 = 8;
    pub const TCA_FLOWER_KEY_IP_PROTO: u16 = 9;
    pub const TCA_FLOWER_KEY_IPV4_SRC: u16 = 10;
    pub const TCA_FLOWER_KEY_IPV4_SRC_MASK: u16 = 11;
    pub const TCA_FLOWER_KEY_IPV4_DST: u16 = 12;
    pub const TCA_FLOWER_KEY_IPV4_DST_MASK: u16 = 13;
    pub const TCA_FLOWER_KEY_IPV6_SRC: u16 = 14;
    pub const TCA_FLOWER_KEY_IPV6_SRC_MASK: u16 = 15;
    pub const TCA_FLOWER_KEY_IPV6_DST: u16 = 16;
    pub const TCA_FLOWER_KEY_IPV6_DST_MASK: u16 = 17;
    pub const TCA_FLOWER_KEY_TCP_SRC: u16 = 18;
    pub const TCA_FLOWER_KEY_TCP_DST: u16 = 19;
    pub const TCA_FLOWER_KEY_UDP_SRC: u16 = 20;
    pub const TCA_FLOWER_KEY_UDP_DST: u16 = 21;
    pub const TCA_FLOWER_FLAGS: u16 = 22;
    pub const TCA_FLOWER_KEY_VLAN_ID: u16 = 23;
    pub const TCA_FLOWER_KEY_VLAN_PRIO: u16 = 24;
    pub const TCA_FLOWER_KEY_VLAN_ETH_TYPE: u16 = 25;
    pub const TCA_FLOWER_KEY_ENC_KEY_ID: u16 = 26;
    pub const TCA_FLOWER_KEY_ENC_IPV4_SRC: u16 = 27;
    pub const TCA_FLOWER_KEY_ENC_IPV4_SRC_MASK: u16 = 28;
    pub const TCA_FLOWER_KEY_ENC_IPV4_DST: u16 = 29;
    pub const TCA_FLOWER_KEY_ENC_IPV4_DST_MASK: u16 = 30;
    pub const TCA_FLOWER_KEY_ENC_IPV6_SRC: u16 = 31;
    pub const TCA_FLOWER_KEY_ENC_IPV6_SRC_MASK: u16 = 32;
    pub const TCA_FLOWER_KEY_ENC_IPV6_DST: u16 = 33;
    pub const TCA_FLOWER_KEY_ENC_IPV6_DST_MASK: u16 = 34;
    pub const TCA_FLOWER_KEY_TCP_SRC_MASK: u16 = 35;
    pub const TCA_FLOWER_KEY_TCP_DST_MASK: u16 = 36;
    pub const TCA_FLOWER_KEY_UDP_SRC_MASK: u16 = 37;
    pub const TCA_FLOWER_KEY_UDP_DST_MASK: u16 = 38;
    pub const TCA_FLOWER_KEY_SCTP_SRC_MASK: u16 = 39;
    pub const TCA_FLOWER_KEY_SCTP_DST_MASK: u16 = 40;
    pub const TCA_FLOWER_KEY_SCTP_SRC: u16 = 41;
    pub const TCA_FLOWER_KEY_SCTP_DST: u16 = 42;
    pub const TCA_FLOWER_KEY_ENC_UDP_SRC_PORT: u16 = 43;
    pub const TCA_FLOWER_KEY_ENC_UDP_SRC_PORT_MASK: u16 = 44;
    pub const TCA_FLOWER_KEY_ENC_UDP_DST_PORT: u16 = 45;
    pub const TCA_FLOWER_KEY_ENC_UDP_DST_PORT_MASK: u16 = 46;
    pub const TCA_FLOWER_KEY_FLAGS: u16 = 47;
    pub const TCA_FLOWER_KEY_FLAGS_MASK: u16 = 48;
    pub const TCA_FLOWER_KEY_ICMPV4_CODE: u16 = 49;
    pub const TCA_FLOWER_KEY_ICMPV4_CODE_MASK: u16 = 50;
    pub const TCA_FLOWER_KEY_ICMPV4_TYPE: u16 = 51;
    pub const TCA_FLOWER_KEY_ICMPV4_TYPE_MASK: u16 = 52;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            TCA_U32_SEL => "TCA_U32_SEL",
            TCA_U32_POLICE => "TCA_U32_POLICE",
            TCA_U32_ACT => "TCA_U32_ACT",
            TCA_U32_INDEV => "TCA_U32_INDEV",
            TCA_U32_PCNT => "TCA_U32_PCNT",
            TCA_U32_MARK => "TCA_U32_MARK",
            TCA_U32_FLAGS => "TCA_U32_FLAGS",
            TCA_MATCHALL_CLASSID => "TCA_MATCHALL_CLASSID",
            TCA_MATCHALL_ACT => "TCA_MATCHALL_ACT",
            TCA_MATCHALL_FLAGS => "TCA_MATCHALL_FLAGS",
            TCA_MATCHALL_PCNT => "TCA_MATCHALL_PCNT",
            TCA_FLOWER_KEY_IPV4_DST => "TCA_FLOWER_KEY_IPV4_DST",
            TCA_FLOWER_KEY_IPV4_DST_MASK => "TCA_FLOWER_KEY_IPV4_DST_MASK",
            TCA_FLOWER_KEY_IPV6_SRC => "TCA_FLOWER_KEY_IPV6_SRC",
            TCA_FLOWER_KEY_IPV6_SRC_MASK => "TCA_FLOWER_KEY_IPV6_SRC_MASK",
            TCA_FLOWER_KEY_IPV6_DST => "TCA_FLOWER_KEY_IPV6_DST",
            TCA_FLOWER_KEY_IPV6_DST_MASK => "TCA_FLOWER_KEY_IPV6_DST_MASK",
            TCA_FLOWER_KEY_TCP_SRC => "TCA_FLOWER_KEY_TCP_SRC",
            TCA_FLOWER_KEY_TCP_DST => "TCA_FLOWER_KEY_TCP_DST",
            TCA_FLOWER_KEY_UDP_SRC => "TCA_FLOWER_KEY_UDP_SRC",
            TCA_FLOWER_KEY_UDP_DST => "TCA_FLOWER_KEY_UDP_DST",
            TCA_FLOWER_FLAGS => "TCA_FLOWER_FLAGS",
            TCA_FLOWER_KEY_VLAN_ID => "TCA_FLOWER_KEY_VLAN_ID",
            TCA_FLOWER_KEY_VLAN_PRIO => "TCA_FLOWER_KEY_VLAN_PRIO",
            TCA_FLOWER_KEY_VLAN_ETH_TYPE => "TCA_FLOWER_KEY_VLAN_ETH_TYPE",
            TCA_FLOWER_KEY_ENC_KEY_ID => "TCA_FLOWER_KEY_ENC_KEY_ID",
            TCA_FLOWER_KEY_ENC_IPV4_SRC => "TCA_FLOWER_KEY_ENC_IPV4_SRC",
            TCA_FLOWER_KEY_ENC_IPV4_SRC_MASK => "TCA_FLOWER_KEY_ENC_IPV4_SRC_MASK",
            TCA_FLOWER_KEY_ENC_IPV4_DST => "TCA_FLOWER_KEY_ENC_IPV4_DST",
            TCA_FLOWER_KEY_ENC_IPV4_DST_MASK => "TCA_FLOWER_KEY_ENC_IPV4_DST_MASK",
            TCA_FLOWER_KEY_ENC_IPV6_SRC => "TCA_FLOWER_KEY_ENC_IPV6_SRC",
            TCA_FLOWER_KEY_ENC_IPV6_SRC_MASK => "TCA_FLOWER_KEY_ENC_IPV6_SRC_MASK",
            TCA_FLOWER_KEY_ENC_IPV6_DST => "TCA_FLOWER_KEY_ENC_IPV6_DST",
            TCA_FLOWER_KEY_ENC_IPV6_DST_MASK => "TCA_FLOWER_KEY_ENC_IPV6_DST_MASK",
            TCA_FLOWER_KEY_TCP_SRC_MASK => "TCA_FLOWER_KEY_TCP_SRC_MASK",
            TCA_FLOWER_KEY_TCP_DST_MASK => "TCA_FLOWER_KEY_TCP_DST_MASK",
            TCA_FLOWER_KEY_UDP_SRC_MASK => "TCA_FLOWER_KEY_UDP_SRC_MASK",
            TCA_FLOWER_KEY_UDP_DST_MASK => "TCA_FLOWER_KEY_UDP_DST_MASK",
            TCA_FLOWER_KEY_SCTP_SRC_MASK => "TCA_FLOWER_KEY_SCTP_SRC_MASK",
            TCA_FLOWER_KEY_SCTP_DST_MASK => "TCA_FLOWER_KEY_SCTP_DST_MASK",
            TCA_FLOWER_KEY_SCTP_SRC => "TCA_FLOWER_KEY_SCTP_SRC",
            TCA_FLOWER_KEY_SCTP_DST => "TCA_FLOWER_KEY_SCTP_DST",
            TCA_FLOWER_KEY_ENC_UDP_SRC_PORT => "TCA_FLOWER_KEY_ENC_UDP_SRC_PORT",
            TCA_FLOWER_KEY_ENC_UDP_SRC_PORT_MASK => "TCA_FLOWER_KEY_ENC_UDP_SRC_PORT_MASK",
            TCA_FLOWER_KEY_ENC_UDP_DST_PORT => "TCA_FLOWER_KEY_ENC_UDP_DST_PORT",
            TCA_FLOWER_KEY_ENC_UDP_DST_PORT_MASK => "TCA_FLOWER_KEY_ENC_UDP_DST_PORT_MASK",
            TCA_FLOWER_KEY_FLAGS => "TCA_FLOWER_KEY_FLAGS",
            TCA_FLOWER_KEY_FLAGS_MASK => "TCA_FLOWER_KEY_FLAGS_MASK",
            TCA_FLOWER_KEY_ICMPV4_CODE => "TCA_FLOWER_KEY_ICMPV4_CODE",
            TCA_FLOWER_KEY_ICMPV4_CODE_MASK => "TCA_FLOWER_KEY_ICMPV4_CODE_MASK",
            TCA_FLOWER_KEY_ICMPV4_TYPE => "TCA_FLOWER_KEY_ICMPV4_TYPE",
            TCA_FLOWER_KEY_ICMPV4_TYPE_MASK => "TCA_FLOWER_KEY_ICMPV4_TYPE_MASK",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            TCA_U32_SEL => true,
            TCA_U32_POLICE => true,
            TCA_U32_ACT => true,
            TCA_U32_INDEV => true,
            TCA_U32_PCNT => true,
            TCA_U32_MARK => true,
            TCA_U32_FLAGS => true,
            TCA_MATCHALL_CLASSID => true,
            TCA_MATCHALL_ACT => true,
            TCA_MATCHALL_FLAGS => true,
            TCA_MATCHALL_PCNT => true,
            TCA_FLOWER_KEY_IPV4_DST => true,
            TCA_FLOWER_KEY_IPV4_DST_MASK => true,
            TCA_FLOWER_KEY_IPV6_SRC => true,
            TCA_FLOWER_KEY_IPV6_SRC_MASK => true,
            TCA_FLOWER_KEY_IPV6_DST => true,
            TCA_FLOWER_KEY_IPV6_DST_MASK => true,
            TCA_FLOWER_KEY_TCP_SRC => true,
            TCA_FLOWER_KEY_TCP_DST => true,
            TCA_FLOWER_KEY_UDP_SRC => true,
            TCA_FLOWER_KEY_UDP_DST => true,
            TCA_FLOWER_FLAGS => true,
            TCA_FLOWER_KEY_VLAN_ID => true,
            TCA_FLOWER_KEY_VLAN_PRIO => true,
            TCA_FLOWER_KEY_VLAN_ETH_TYPE => true,
            TCA_FLOWER_KEY_ENC_KEY_ID => true,
            TCA_FLOWER_KEY_ENC_IPV4_SRC => true,
            TCA_FLOWER_KEY_ENC_IPV4_SRC_MASK => true,
            TCA_FLOWER_KEY_ENC_IPV4_DST => true,
            TCA_FLOWER_KEY_ENC_IPV4_DST_MASK => true,
            TCA_FLOWER_KEY_ENC_IPV6_SRC => true,
            TCA_FLOWER_KEY_ENC_IPV6_SRC_MASK => true,
            TCA_FLOWER_KEY_ENC_IPV6_DST => true,
            TCA_FLOWER_KEY_ENC_IPV6_DST_MASK => true,
            TCA_FLOWER_KEY_TCP_SRC_MASK => true,
            TCA_FLOWER_KEY_TCP_DST_MASK => true,
            TCA_FLOWER_KEY_UDP_SRC_MASK => true,
            TCA_FLOWER_KEY_UDP_DST_MASK => true,
            TCA_FLOWER_KEY_SCTP_SRC_MASK => true,
            TCA_FLOWER_KEY_SCTP_DST_MASK => true,
            TCA_FLOWER_KEY_SCTP_SRC => true,
            TCA_FLOWER_KEY_SCTP_DST => true,
            TCA_FLOWER_KEY_ENC_UDP_SRC_PORT => true,
            TCA_FLOWER_KEY_ENC_UDP_SRC_PORT_MASK => true,
            TCA_FLOWER_KEY_ENC_UDP_DST_PORT => true,
            TCA_FLOWER_KEY_ENC_UDP_DST_PORT_MASK => true,
            TCA_FLOWER_KEY_FLAGS => true,
            TCA_FLOWER_KEY_FLAGS_MASK => true,
            TCA_FLOWER_KEY_ICMPV4_CODE => true,
            TCA_FLOWER_KEY_ICMPV4_CODE_MASK => true,
            TCA_FLOWER_KEY_ICMPV4_TYPE => true,
            TCA_FLOWER_KEY_ICMPV4_TYPE_MASK => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 72;
    }
};

/// Typed RTNetlink NLA codec for TcAttrCodecB attributes.
pub struct TcAttrCodecB {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): TcAttrCodecB {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TcAttrCodecB! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasTcaU32Sel(): bool {
        return _.has(TcConstsB.TCA_U32_SEL);
    }

    pub fn getTcaU32Sel(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_U32_SEL) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Sel(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_U32_SEL, val);
    }

    pub fn hasTcaU32Police(): bool {
        return _.has(TcConstsB.TCA_U32_POLICE);
    }

    pub fn getTcaU32Police(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_U32_POLICE) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Police(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_U32_POLICE, val);
    }

    pub fn hasTcaU32Act(): bool {
        return _.has(TcConstsB.TCA_U32_ACT);
    }

    pub fn getTcaU32Act(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_U32_ACT) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Act(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_U32_ACT, val);
    }

    pub fn hasTcaU32Indev(): bool {
        return _.has(TcConstsB.TCA_U32_INDEV);
    }

    pub fn getTcaU32Indev(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_U32_INDEV) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Indev(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_U32_INDEV, val);
    }

    pub fn hasTcaU32Pcnt(): bool {
        return _.has(TcConstsB.TCA_U32_PCNT);
    }

    pub fn getTcaU32Pcnt(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_U32_PCNT) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Pcnt(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_U32_PCNT, val);
    }

    pub fn hasTcaU32Mark(): bool {
        return _.has(TcConstsB.TCA_U32_MARK);
    }

    pub fn getTcaU32Mark(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_U32_MARK) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Mark(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_U32_MARK, val);
    }

    pub fn hasTcaU32Flags(): bool {
        return _.has(TcConstsB.TCA_U32_FLAGS);
    }

    pub fn getTcaU32Flags(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_U32_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setTcaU32Flags(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_U32_FLAGS, val);
    }

    pub fn hasTcaMatchallClassid(): bool {
        return _.has(TcConstsB.TCA_MATCHALL_CLASSID);
    }

    pub fn getTcaMatchallClassid(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_MATCHALL_CLASSID) orelse return null;
        return item.value;
    }

    pub fn setTcaMatchallClassid(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_MATCHALL_CLASSID, val);
    }

    pub fn hasTcaMatchallAct(): bool {
        return _.has(TcConstsB.TCA_MATCHALL_ACT);
    }

    pub fn getTcaMatchallAct(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_MATCHALL_ACT) orelse return null;
        return item.value;
    }

    pub fn setTcaMatchallAct(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_MATCHALL_ACT, val);
    }

    pub fn hasTcaMatchallFlags(): bool {
        return _.has(TcConstsB.TCA_MATCHALL_FLAGS);
    }

    pub fn getTcaMatchallFlags(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_MATCHALL_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setTcaMatchallFlags(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_MATCHALL_FLAGS, val);
    }

    pub fn hasTcaMatchallPcnt(): bool {
        return _.has(TcConstsB.TCA_MATCHALL_PCNT);
    }

    pub fn getTcaMatchallPcnt(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_MATCHALL_PCNT) orelse return null;
        return item.value;
    }

    pub fn setTcaMatchallPcnt(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_MATCHALL_PCNT, val);
    }

    pub fn hasTcaFlowerClassid(): bool {
        return _.has(TcConstsB.TCA_FLOWER_CLASSID);
    }

    pub fn getTcaFlowerClassid(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_CLASSID) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerClassid(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_CLASSID, val);
    }

    pub fn hasTcaFlowerIndev(): bool {
        return _.has(TcConstsB.TCA_FLOWER_INDEV);
    }

    pub fn getTcaFlowerIndev(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_INDEV) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerIndev(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_INDEV, val);
    }

    pub fn hasTcaFlowerAct(): bool {
        return _.has(TcConstsB.TCA_FLOWER_ACT);
    }

    pub fn getTcaFlowerAct(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_ACT) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerAct(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_ACT, val);
    }

    pub fn hasTcaFlowerKeyEthDst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ETH_DST);
    }

    pub fn getTcaFlowerKeyEthDst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ETH_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEthDst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ETH_DST, val);
    }

    pub fn hasTcaFlowerKeyEthDstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ETH_DST_MASK);
    }

    pub fn getTcaFlowerKeyEthDstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ETH_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEthDstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ETH_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeyEthSrc(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ETH_SRC);
    }

    pub fn getTcaFlowerKeyEthSrc(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ETH_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEthSrc(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ETH_SRC, val);
    }

    pub fn hasTcaFlowerKeyEthSrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ETH_SRC_MASK);
    }

    pub fn getTcaFlowerKeyEthSrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ETH_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEthSrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ETH_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeyEthType(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ETH_TYPE);
    }

    pub fn getTcaFlowerKeyEthType(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ETH_TYPE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEthType(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ETH_TYPE, val);
    }

    pub fn hasTcaFlowerKeyIpProto(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IP_PROTO);
    }

    pub fn getTcaFlowerKeyIpProto(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IP_PROTO) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpProto(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IP_PROTO, val);
    }

    pub fn hasTcaFlowerKeyIpv4Src(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV4_SRC);
    }

    pub fn getTcaFlowerKeyIpv4Src(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV4_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv4Src(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV4_SRC, val);
    }

    pub fn hasTcaFlowerKeyIpv4SrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV4_SRC_MASK);
    }

    pub fn getTcaFlowerKeyIpv4SrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV4_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv4SrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV4_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeyIpv4Dst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV4_DST);
    }

    pub fn getTcaFlowerKeyIpv4Dst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV4_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv4Dst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV4_DST, val);
    }

    pub fn hasTcaFlowerKeyIpv4DstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV4_DST_MASK);
    }

    pub fn getTcaFlowerKeyIpv4DstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV4_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv4DstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV4_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeyIpv6Src(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV6_SRC);
    }

    pub fn getTcaFlowerKeyIpv6Src(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV6_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv6Src(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV6_SRC, val);
    }

    pub fn hasTcaFlowerKeyIpv6SrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV6_SRC_MASK);
    }

    pub fn getTcaFlowerKeyIpv6SrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV6_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv6SrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV6_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeyIpv6Dst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV6_DST);
    }

    pub fn getTcaFlowerKeyIpv6Dst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV6_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv6Dst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV6_DST, val);
    }

    pub fn hasTcaFlowerKeyIpv6DstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_IPV6_DST_MASK);
    }

    pub fn getTcaFlowerKeyIpv6DstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_IPV6_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpv6DstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_IPV6_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeyTcpSrc(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_TCP_SRC);
    }

    pub fn getTcaFlowerKeyTcpSrc(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_TCP_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyTcpSrc(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_TCP_SRC, val);
    }

    pub fn hasTcaFlowerKeyTcpDst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_TCP_DST);
    }

    pub fn getTcaFlowerKeyTcpDst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_TCP_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyTcpDst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_TCP_DST, val);
    }

    pub fn hasTcaFlowerKeyUdpSrc(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_UDP_SRC);
    }

    pub fn getTcaFlowerKeyUdpSrc(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_UDP_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyUdpSrc(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_UDP_SRC, val);
    }

    pub fn hasTcaFlowerKeyUdpDst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_UDP_DST);
    }

    pub fn getTcaFlowerKeyUdpDst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_UDP_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyUdpDst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_UDP_DST, val);
    }

    pub fn hasTcaFlowerFlags(): bool {
        return _.has(TcConstsB.TCA_FLOWER_FLAGS);
    }

    pub fn getTcaFlowerFlags(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerFlags(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_FLAGS, val);
    }

    pub fn hasTcaFlowerKeyVlanId(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_VLAN_ID);
    }

    pub fn getTcaFlowerKeyVlanId(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_VLAN_ID) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyVlanId(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_VLAN_ID, val);
    }

    pub fn hasTcaFlowerKeyVlanPrio(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_VLAN_PRIO);
    }

    pub fn getTcaFlowerKeyVlanPrio(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_VLAN_PRIO) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyVlanPrio(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_VLAN_PRIO, val);
    }

    pub fn hasTcaFlowerKeyVlanEthType(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_VLAN_ETH_TYPE);
    }

    pub fn getTcaFlowerKeyVlanEthType(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_VLAN_ETH_TYPE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyVlanEthType(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_VLAN_ETH_TYPE, val);
    }

    pub fn hasTcaFlowerKeyEncKeyId(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_KEY_ID);
    }

    pub fn getTcaFlowerKeyEncKeyId(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_KEY_ID) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncKeyId(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_KEY_ID, val);
    }

    pub fn hasTcaFlowerKeyEncIpv4Src(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_SRC);
    }

    pub fn getTcaFlowerKeyEncIpv4Src(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv4Src(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_SRC, val);
    }

    pub fn hasTcaFlowerKeyEncIpv4SrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_SRC_MASK);
    }

    pub fn getTcaFlowerKeyEncIpv4SrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv4SrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeyEncIpv4Dst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_DST);
    }

    pub fn getTcaFlowerKeyEncIpv4Dst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv4Dst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_DST, val);
    }

    pub fn hasTcaFlowerKeyEncIpv4DstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_DST_MASK);
    }

    pub fn getTcaFlowerKeyEncIpv4DstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv4DstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV4_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeyEncIpv6Src(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_SRC);
    }

    pub fn getTcaFlowerKeyEncIpv6Src(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv6Src(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_SRC, val);
    }

    pub fn hasTcaFlowerKeyEncIpv6SrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_SRC_MASK);
    }

    pub fn getTcaFlowerKeyEncIpv6SrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv6SrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeyEncIpv6Dst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_DST);
    }

    pub fn getTcaFlowerKeyEncIpv6Dst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv6Dst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_DST, val);
    }

    pub fn hasTcaFlowerKeyEncIpv6DstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_DST_MASK);
    }

    pub fn getTcaFlowerKeyEncIpv6DstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpv6DstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_IPV6_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeyTcpSrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_TCP_SRC_MASK);
    }

    pub fn getTcaFlowerKeyTcpSrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_TCP_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyTcpSrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_TCP_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeyTcpDstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_TCP_DST_MASK);
    }

    pub fn getTcaFlowerKeyTcpDstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_TCP_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyTcpDstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_TCP_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeyUdpSrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_UDP_SRC_MASK);
    }

    pub fn getTcaFlowerKeyUdpSrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_UDP_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyUdpSrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_UDP_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeyUdpDstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_UDP_DST_MASK);
    }

    pub fn getTcaFlowerKeyUdpDstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_UDP_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyUdpDstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_UDP_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeySctpSrcMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_SCTP_SRC_MASK);
    }

    pub fn getTcaFlowerKeySctpSrcMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_SCTP_SRC_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeySctpSrcMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_SCTP_SRC_MASK, val);
    }

    pub fn hasTcaFlowerKeySctpDstMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_SCTP_DST_MASK);
    }

    pub fn getTcaFlowerKeySctpDstMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_SCTP_DST_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeySctpDstMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_SCTP_DST_MASK, val);
    }

    pub fn hasTcaFlowerKeySctpSrc(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_SCTP_SRC);
    }

    pub fn getTcaFlowerKeySctpSrc(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_SCTP_SRC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeySctpSrc(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_SCTP_SRC, val);
    }

    pub fn hasTcaFlowerKeySctpDst(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_SCTP_DST);
    }

    pub fn getTcaFlowerKeySctpDst(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_SCTP_DST) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeySctpDst(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_SCTP_DST, val);
    }

    pub fn hasTcaFlowerKeyEncUdpSrcPort(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_SRC_PORT);
    }

    pub fn getTcaFlowerKeyEncUdpSrcPort(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_SRC_PORT) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncUdpSrcPort(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_SRC_PORT, val);
    }

    pub fn hasTcaFlowerKeyEncUdpSrcPortMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_SRC_PORT_MASK);
    }

    pub fn getTcaFlowerKeyEncUdpSrcPortMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_SRC_PORT_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncUdpSrcPortMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_SRC_PORT_MASK, val);
    }

    pub fn hasTcaFlowerKeyEncUdpDstPort(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_DST_PORT);
    }

    pub fn getTcaFlowerKeyEncUdpDstPort(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_DST_PORT) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncUdpDstPort(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_DST_PORT, val);
    }

    pub fn hasTcaFlowerKeyEncUdpDstPortMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_DST_PORT_MASK);
    }

    pub fn getTcaFlowerKeyEncUdpDstPortMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_DST_PORT_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncUdpDstPortMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ENC_UDP_DST_PORT_MASK, val);
    }

    pub fn hasTcaFlowerKeyFlags(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_FLAGS);
    }

    pub fn getTcaFlowerKeyFlags(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyFlags(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_FLAGS, val);
    }

    pub fn hasTcaFlowerKeyFlagsMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_FLAGS_MASK);
    }

    pub fn getTcaFlowerKeyFlagsMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_FLAGS_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyFlagsMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_FLAGS_MASK, val);
    }

    pub fn hasTcaFlowerKeyIcmpv4Code(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ICMPV4_CODE);
    }

    pub fn getTcaFlowerKeyIcmpv4Code(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ICMPV4_CODE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv4Code(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ICMPV4_CODE, val);
    }

    pub fn hasTcaFlowerKeyIcmpv4CodeMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ICMPV4_CODE_MASK);
    }

    pub fn getTcaFlowerKeyIcmpv4CodeMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ICMPV4_CODE_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv4CodeMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ICMPV4_CODE_MASK, val);
    }

    pub fn hasTcaFlowerKeyIcmpv4Type(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ICMPV4_TYPE);
    }

    pub fn getTcaFlowerKeyIcmpv4Type(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ICMPV4_TYPE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv4Type(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ICMPV4_TYPE, val);
    }

    pub fn hasTcaFlowerKeyIcmpv4TypeMask(): bool {
        return _.has(TcConstsB.TCA_FLOWER_KEY_ICMPV4_TYPE_MASK);
    }

    pub fn getTcaFlowerKeyIcmpv4TypeMask(): ([]const u8)? {
        const item = _.find(TcConstsB.TCA_FLOWER_KEY_ICMPV4_TYPE_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv4TypeMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsB.TCA_FLOWER_KEY_ICMPV4_TYPE_MASK, val);
    }
}

/// Fixed-layout RTNetlink binary structure (36 bytes).
pub struct TcStatsLegacy {
    bytes: u64 = 0;
    packets: u32 = 0;
    drops: u32 = 0;
    overlimits: u32 = 0;
    bps: u32 = 0;
    pps: u32 = 0;
    qlen: u32 = 0;
    backlog: u32 = 0;

    pub const WIRE_LEN: usize = 36;

    pub static fn parse(b: []const u8): TcStatsLegacy! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .bytes = try readU64LeSafe(b[0..8]),
            .packets = try readU32LeSafe(b[8..12]),
            .drops = try readU32LeSafe(b[12..16]),
            .overlimits = try readU32LeSafe(b[16..20]),
            .bps = try readU32LeSafe(b[20..24]),
            .pps = try readU32LeSafe(b[24..28]),
            .qlen = try readU32LeSafe(b[28..32]),
            .backlog = try readU32LeSafe(b[32..36]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.bytes);
        try buf.writeU32Le(_.packets);
        try buf.writeU32Le(_.drops);
        try buf.writeU32Le(_.overlimits);
        try buf.writeU32Le(_.bps);
        try buf.writeU32Le(_.pps);
        try buf.writeU32Le(_.qlen);
        try buf.writeU32Le(_.backlog);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (16 bytes).
pub struct TcU32Key {
    mask: u32 = 0;
    val: u32 = 0;
    off: i32 = 0;
    offmask: i32 = 0;

    pub const WIRE_LEN: usize = 16;

    pub static fn parse(b: []const u8): TcU32Key! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .mask = try readU32LeSafe(b[0..4]),
            .val = try readU32LeSafe(b[4..8]),
            .off = try readI32LeSafe(b[8..12]),
            .offmask = try readI32LeSafe(b[12..16]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.mask);
        try buf.writeU32Le(_.val);
        try buf.writeI32Le(_.off);
        try buf.writeI32Le(_.offmask);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
