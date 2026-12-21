// RTNetlink Traffic Control (Qdisc/Filter/Action) constants & codec part 3.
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

pub const TcConstsC = struct {
    pub const TCA_FLOWER_KEY_ICMPV6_CODE: u16 = 53;
    pub const TCA_FLOWER_KEY_ICMPV6_CODE_MASK: u16 = 54;
    pub const TCA_FLOWER_KEY_ICMPV6_TYPE: u16 = 55;
    pub const TCA_FLOWER_KEY_ICMPV6_TYPE_MASK: u16 = 56;
    pub const TCA_FLOWER_KEY_ARP_SIP: u16 = 57;
    pub const TCA_FLOWER_KEY_ARP_SIP_MASK: u16 = 58;
    pub const TCA_FLOWER_KEY_ARP_TIP: u16 = 59;
    pub const TCA_FLOWER_KEY_ARP_TIP_MASK: u16 = 60;
    pub const TCA_FLOWER_KEY_ARP_OP: u16 = 61;
    pub const TCA_FLOWER_KEY_ARP_OP_MASK: u16 = 62;
    pub const TCA_FLOWER_KEY_ARP_SHA: u16 = 63;
    pub const TCA_FLOWER_KEY_ARP_SHA_MASK: u16 = 64;
    pub const TCA_FLOWER_KEY_ARP_THA: u16 = 65;
    pub const TCA_FLOWER_KEY_ARP_THA_MASK: u16 = 66;
    pub const TCA_FLOWER_KEY_MPLS_TTL: u16 = 67;
    pub const TCA_FLOWER_KEY_MPLS_BOS: u16 = 68;
    pub const TCA_FLOWER_KEY_MPLS_TC: u16 = 69;
    pub const TCA_FLOWER_KEY_MPLS_LABEL: u16 = 70;
    pub const TCA_FLOWER_KEY_TCP_FLAGS: u16 = 71;
    pub const TCA_FLOWER_KEY_TCP_FLAGS_MASK: u16 = 72;
    pub const TCA_FLOWER_KEY_IP_TOS: u16 = 73;
    pub const TCA_FLOWER_KEY_IP_TOS_MASK: u16 = 74;
    pub const TCA_FLOWER_KEY_IP_TTL: u16 = 75;
    pub const TCA_FLOWER_KEY_IP_TTL_MASK: u16 = 76;
    pub const TCA_FLOWER_KEY_CVLAN_ID: u16 = 77;
    pub const TCA_FLOWER_KEY_CVLAN_PRIO: u16 = 78;
    pub const TCA_FLOWER_KEY_CVLAN_ETH_TYPE: u16 = 79;
    pub const TCA_FLOWER_KEY_ENC_IP_TOS: u16 = 80;
    pub const TCA_FLOWER_KEY_ENC_IP_TOS_MASK: u16 = 81;
    pub const TCA_FLOWER_KEY_ENC_IP_TTL: u16 = 82;
    pub const TCA_FLOWER_KEY_ENC_IP_TTL_MASK: u16 = 83;
    pub const TCA_FLOWER_IN_HW_COUNT: u16 = 86;
    pub const TCA_FLOWER_KEY_PORT_SRC_MIN: u16 = 87;
    pub const TCA_FLOWER_KEY_PORT_SRC_MAX: u16 = 88;
    pub const TCA_FLOWER_KEY_PORT_DST_MIN: u16 = 89;
    pub const TCA_FLOWER_KEY_PORT_DST_MAX: u16 = 90;
    pub const TCA_FLOWER_KEY_CT_STATE: u16 = 91;
    pub const TCA_FLOWER_KEY_CT_STATE_MASK: u16 = 92;
    pub const TCA_FLOWER_KEY_CT_ZONE: u16 = 93;
    pub const TCA_FLOWER_KEY_CT_ZONE_MASK: u16 = 94;
    pub const TCA_FLOWER_KEY_CT_MARK: u16 = 95;
    pub const TCA_FLOWER_KEY_CT_MARK_MASK: u16 = 96;
    pub const TCA_FLOWER_KEY_CT_LABELS: u16 = 97;
    pub const TCA_FLOWER_KEY_CT_LABELS_MASK: u16 = 98;
    pub const TCA_FLOWER_KEY_MPLS_OPTS: u16 = 99;
    pub const TCA_FLOWER_KEY_HASH: u16 = 100;
    pub const TCA_FLOWER_KEY_HASH_MASK: u16 = 101;
    pub const TCA_FLOWER_KEY_MPLS_OPT_LSE: u16 = 1;
    pub const TCA_FLOWER_KEY_MPLS_OPT_LSE_DEPTH: u16 = 1;
    pub const TCA_FLOWER_KEY_MPLS_OPT_LSE_TTL: u16 = 2;
    pub const TCA_FLOWER_KEY_MPLS_OPT_LSE_BOS: u16 = 3;
    pub const TCA_FLOWER_KEY_MPLS_OPT_LSE_TC: u16 = 4;
    pub const TCA_FLOWER_KEY_MPLS_OPT_LSE_LABEL: u16 = 5;
    pub const TCA_FQ_CODEL_XSTATS_QDISC: u32 = 0;
    pub const TCA_FQ_CODEL_XSTATS_CLASS: u32 = 1;
    pub const TCA_FQ_CODEL_TARGET: u16 = 1;
    pub const TCA_FQ_CODEL_LIMIT: u16 = 2;
    pub const TCA_FQ_CODEL_INTERVAL: u16 = 3;
    pub const TCA_FQ_CODEL_ECN: u16 = 4;
    pub const TCA_FQ_CODEL_FLOWS: u16 = 5;
    pub const TCA_FQ_CODEL_QUANTUM: u16 = 6;
    pub const TCA_FQ_CODEL_CE_THRESHOLD: u16 = 7;
    pub const TCA_FQ_CODEL_DROP_BATCH_SIZE: u16 = 8;
    pub const TCA_FQ_CODEL_MEMORY_LIMIT: u16 = 9;
    pub const TCA_FQ_CODEL_CE_THRESHOLD_SELECTOR: u16 = 10;
    pub const TCA_FQ_CODEL_CE_THRESHOLD_MASK: u16 = 11;
    pub const TCA_STATS_BASIC: u16 = 1;
    pub const TCA_STATS_QUEUE: u16 = 3;
    pub const TCA_STATS_APP: u16 = 4;
    pub const TCA_STATS_BASIC_HW: u16 = 7;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            TCA_FLOWER_KEY_ICMPV6_CODE => "TCA_FLOWER_KEY_ICMPV6_CODE",
            TCA_FLOWER_KEY_ICMPV6_CODE_MASK => "TCA_FLOWER_KEY_ICMPV6_CODE_MASK",
            TCA_FLOWER_KEY_ICMPV6_TYPE => "TCA_FLOWER_KEY_ICMPV6_TYPE",
            TCA_FLOWER_KEY_ICMPV6_TYPE_MASK => "TCA_FLOWER_KEY_ICMPV6_TYPE_MASK",
            TCA_FLOWER_KEY_ARP_SIP => "TCA_FLOWER_KEY_ARP_SIP",
            TCA_FLOWER_KEY_ARP_SIP_MASK => "TCA_FLOWER_KEY_ARP_SIP_MASK",
            TCA_FLOWER_KEY_ARP_TIP => "TCA_FLOWER_KEY_ARP_TIP",
            TCA_FLOWER_KEY_ARP_TIP_MASK => "TCA_FLOWER_KEY_ARP_TIP_MASK",
            TCA_FLOWER_KEY_ARP_OP => "TCA_FLOWER_KEY_ARP_OP",
            TCA_FLOWER_KEY_ARP_OP_MASK => "TCA_FLOWER_KEY_ARP_OP_MASK",
            TCA_FLOWER_KEY_ARP_SHA => "TCA_FLOWER_KEY_ARP_SHA",
            TCA_FLOWER_KEY_ARP_SHA_MASK => "TCA_FLOWER_KEY_ARP_SHA_MASK",
            TCA_FLOWER_KEY_ARP_THA => "TCA_FLOWER_KEY_ARP_THA",
            TCA_FLOWER_KEY_ARP_THA_MASK => "TCA_FLOWER_KEY_ARP_THA_MASK",
            TCA_FLOWER_KEY_MPLS_TTL => "TCA_FLOWER_KEY_MPLS_TTL",
            TCA_FLOWER_KEY_MPLS_BOS => "TCA_FLOWER_KEY_MPLS_BOS",
            TCA_FLOWER_KEY_MPLS_TC => "TCA_FLOWER_KEY_MPLS_TC",
            TCA_FLOWER_KEY_MPLS_LABEL => "TCA_FLOWER_KEY_MPLS_LABEL",
            TCA_FLOWER_KEY_TCP_FLAGS => "TCA_FLOWER_KEY_TCP_FLAGS",
            TCA_FLOWER_KEY_TCP_FLAGS_MASK => "TCA_FLOWER_KEY_TCP_FLAGS_MASK",
            TCA_FLOWER_KEY_IP_TOS => "TCA_FLOWER_KEY_IP_TOS",
            TCA_FLOWER_KEY_IP_TOS_MASK => "TCA_FLOWER_KEY_IP_TOS_MASK",
            TCA_FLOWER_KEY_IP_TTL => "TCA_FLOWER_KEY_IP_TTL",
            TCA_FLOWER_KEY_IP_TTL_MASK => "TCA_FLOWER_KEY_IP_TTL_MASK",
            TCA_FLOWER_KEY_CVLAN_ID => "TCA_FLOWER_KEY_CVLAN_ID",
            TCA_FLOWER_KEY_CVLAN_PRIO => "TCA_FLOWER_KEY_CVLAN_PRIO",
            TCA_FLOWER_KEY_CVLAN_ETH_TYPE => "TCA_FLOWER_KEY_CVLAN_ETH_TYPE",
            TCA_FLOWER_KEY_ENC_IP_TOS => "TCA_FLOWER_KEY_ENC_IP_TOS",
            TCA_FLOWER_KEY_ENC_IP_TOS_MASK => "TCA_FLOWER_KEY_ENC_IP_TOS_MASK",
            TCA_FLOWER_KEY_ENC_IP_TTL => "TCA_FLOWER_KEY_ENC_IP_TTL",
            TCA_FLOWER_KEY_ENC_IP_TTL_MASK => "TCA_FLOWER_KEY_ENC_IP_TTL_MASK",
            TCA_FLOWER_IN_HW_COUNT => "TCA_FLOWER_IN_HW_COUNT",
            TCA_FLOWER_KEY_PORT_SRC_MIN => "TCA_FLOWER_KEY_PORT_SRC_MIN",
            TCA_FLOWER_KEY_PORT_SRC_MAX => "TCA_FLOWER_KEY_PORT_SRC_MAX",
            TCA_FLOWER_KEY_PORT_DST_MIN => "TCA_FLOWER_KEY_PORT_DST_MIN",
            TCA_FLOWER_KEY_PORT_DST_MAX => "TCA_FLOWER_KEY_PORT_DST_MAX",
            TCA_FLOWER_KEY_CT_STATE => "TCA_FLOWER_KEY_CT_STATE",
            TCA_FLOWER_KEY_CT_STATE_MASK => "TCA_FLOWER_KEY_CT_STATE_MASK",
            TCA_FLOWER_KEY_CT_ZONE => "TCA_FLOWER_KEY_CT_ZONE",
            TCA_FLOWER_KEY_CT_ZONE_MASK => "TCA_FLOWER_KEY_CT_ZONE_MASK",
            TCA_FLOWER_KEY_CT_MARK => "TCA_FLOWER_KEY_CT_MARK",
            TCA_FLOWER_KEY_CT_MARK_MASK => "TCA_FLOWER_KEY_CT_MARK_MASK",
            TCA_FLOWER_KEY_CT_LABELS => "TCA_FLOWER_KEY_CT_LABELS",
            TCA_FLOWER_KEY_CT_LABELS_MASK => "TCA_FLOWER_KEY_CT_LABELS_MASK",
            TCA_FLOWER_KEY_MPLS_OPTS => "TCA_FLOWER_KEY_MPLS_OPTS",
            TCA_FLOWER_KEY_HASH => "TCA_FLOWER_KEY_HASH",
            TCA_FLOWER_KEY_HASH_MASK => "TCA_FLOWER_KEY_HASH_MASK",
            TCA_FLOWER_KEY_MPLS_OPT_LSE => "TCA_FLOWER_KEY_MPLS_OPT_LSE",
            TCA_FLOWER_KEY_MPLS_OPT_LSE_TTL => "TCA_FLOWER_KEY_MPLS_OPT_LSE_TTL",
            TCA_FLOWER_KEY_MPLS_OPT_LSE_BOS => "TCA_FLOWER_KEY_MPLS_OPT_LSE_BOS",
            TCA_FLOWER_KEY_MPLS_OPT_LSE_TC => "TCA_FLOWER_KEY_MPLS_OPT_LSE_TC",
            TCA_FLOWER_KEY_MPLS_OPT_LSE_LABEL => "TCA_FLOWER_KEY_MPLS_OPT_LSE_LABEL",
            TCA_FQ_CODEL_QUANTUM => "TCA_FQ_CODEL_QUANTUM",
            TCA_FQ_CODEL_CE_THRESHOLD => "TCA_FQ_CODEL_CE_THRESHOLD",
            TCA_FQ_CODEL_DROP_BATCH_SIZE => "TCA_FQ_CODEL_DROP_BATCH_SIZE",
            TCA_FQ_CODEL_MEMORY_LIMIT => "TCA_FQ_CODEL_MEMORY_LIMIT",
            TCA_FQ_CODEL_CE_THRESHOLD_SELECTOR => "TCA_FQ_CODEL_CE_THRESHOLD_SELECTOR",
            TCA_FQ_CODEL_CE_THRESHOLD_MASK => "TCA_FQ_CODEL_CE_THRESHOLD_MASK",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            TCA_FLOWER_KEY_ICMPV6_CODE => true,
            TCA_FLOWER_KEY_ICMPV6_CODE_MASK => true,
            TCA_FLOWER_KEY_ICMPV6_TYPE => true,
            TCA_FLOWER_KEY_ICMPV6_TYPE_MASK => true,
            TCA_FLOWER_KEY_ARP_SIP => true,
            TCA_FLOWER_KEY_ARP_SIP_MASK => true,
            TCA_FLOWER_KEY_ARP_TIP => true,
            TCA_FLOWER_KEY_ARP_TIP_MASK => true,
            TCA_FLOWER_KEY_ARP_OP => true,
            TCA_FLOWER_KEY_ARP_OP_MASK => true,
            TCA_FLOWER_KEY_ARP_SHA => true,
            TCA_FLOWER_KEY_ARP_SHA_MASK => true,
            TCA_FLOWER_KEY_ARP_THA => true,
            TCA_FLOWER_KEY_ARP_THA_MASK => true,
            TCA_FLOWER_KEY_MPLS_TTL => true,
            TCA_FLOWER_KEY_MPLS_BOS => true,
            TCA_FLOWER_KEY_MPLS_TC => true,
            TCA_FLOWER_KEY_MPLS_LABEL => true,
            TCA_FLOWER_KEY_TCP_FLAGS => true,
            TCA_FLOWER_KEY_TCP_FLAGS_MASK => true,
            TCA_FLOWER_KEY_IP_TOS => true,
            TCA_FLOWER_KEY_IP_TOS_MASK => true,
            TCA_FLOWER_KEY_IP_TTL => true,
            TCA_FLOWER_KEY_IP_TTL_MASK => true,
            TCA_FLOWER_KEY_CVLAN_ID => true,
            TCA_FLOWER_KEY_CVLAN_PRIO => true,
            TCA_FLOWER_KEY_CVLAN_ETH_TYPE => true,
            TCA_FLOWER_KEY_ENC_IP_TOS => true,
            TCA_FLOWER_KEY_ENC_IP_TOS_MASK => true,
            TCA_FLOWER_KEY_ENC_IP_TTL => true,
            TCA_FLOWER_KEY_ENC_IP_TTL_MASK => true,
            TCA_FLOWER_IN_HW_COUNT => true,
            TCA_FLOWER_KEY_PORT_SRC_MIN => true,
            TCA_FLOWER_KEY_PORT_SRC_MAX => true,
            TCA_FLOWER_KEY_PORT_DST_MIN => true,
            TCA_FLOWER_KEY_PORT_DST_MAX => true,
            TCA_FLOWER_KEY_CT_STATE => true,
            TCA_FLOWER_KEY_CT_STATE_MASK => true,
            TCA_FLOWER_KEY_CT_ZONE => true,
            TCA_FLOWER_KEY_CT_ZONE_MASK => true,
            TCA_FLOWER_KEY_CT_MARK => true,
            TCA_FLOWER_KEY_CT_MARK_MASK => true,
            TCA_FLOWER_KEY_CT_LABELS => true,
            TCA_FLOWER_KEY_CT_LABELS_MASK => true,
            TCA_FLOWER_KEY_MPLS_OPTS => true,
            TCA_FLOWER_KEY_HASH => true,
            TCA_FLOWER_KEY_HASH_MASK => true,
            TCA_FLOWER_KEY_MPLS_OPT_LSE => true,
            TCA_FLOWER_KEY_MPLS_OPT_LSE_TTL => true,
            TCA_FLOWER_KEY_MPLS_OPT_LSE_BOS => true,
            TCA_FLOWER_KEY_MPLS_OPT_LSE_TC => true,
            TCA_FLOWER_KEY_MPLS_OPT_LSE_LABEL => true,
            TCA_FQ_CODEL_QUANTUM => true,
            TCA_FQ_CODEL_CE_THRESHOLD => true,
            TCA_FQ_CODEL_DROP_BATCH_SIZE => true,
            TCA_FQ_CODEL_MEMORY_LIMIT => true,
            TCA_FQ_CODEL_CE_THRESHOLD_SELECTOR => true,
            TCA_FQ_CODEL_CE_THRESHOLD_MASK => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 70;
    }
};

/// Typed RTNetlink NLA codec for TcAttrCodecC attributes.
pub struct TcAttrCodecC {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): TcAttrCodecC {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TcAttrCodecC! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasTcaFlowerKeyIcmpv6Code(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ICMPV6_CODE);
    }

    pub fn getTcaFlowerKeyIcmpv6Code(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ICMPV6_CODE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv6Code(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ICMPV6_CODE, val);
    }

    pub fn hasTcaFlowerKeyIcmpv6CodeMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ICMPV6_CODE_MASK);
    }

    pub fn getTcaFlowerKeyIcmpv6CodeMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ICMPV6_CODE_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv6CodeMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ICMPV6_CODE_MASK, val);
    }

    pub fn hasTcaFlowerKeyIcmpv6Type(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ICMPV6_TYPE);
    }

    pub fn getTcaFlowerKeyIcmpv6Type(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ICMPV6_TYPE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv6Type(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ICMPV6_TYPE, val);
    }

    pub fn hasTcaFlowerKeyIcmpv6TypeMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ICMPV6_TYPE_MASK);
    }

    pub fn getTcaFlowerKeyIcmpv6TypeMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ICMPV6_TYPE_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIcmpv6TypeMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ICMPV6_TYPE_MASK, val);
    }

    pub fn hasTcaFlowerKeyArpSip(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_SIP);
    }

    pub fn getTcaFlowerKeyArpSip(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_SIP) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpSip(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_SIP, val);
    }

    pub fn hasTcaFlowerKeyArpSipMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_SIP_MASK);
    }

    pub fn getTcaFlowerKeyArpSipMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_SIP_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpSipMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_SIP_MASK, val);
    }

    pub fn hasTcaFlowerKeyArpTip(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_TIP);
    }

    pub fn getTcaFlowerKeyArpTip(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_TIP) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpTip(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_TIP, val);
    }

    pub fn hasTcaFlowerKeyArpTipMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_TIP_MASK);
    }

    pub fn getTcaFlowerKeyArpTipMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_TIP_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpTipMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_TIP_MASK, val);
    }

    pub fn hasTcaFlowerKeyArpOp(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_OP);
    }

    pub fn getTcaFlowerKeyArpOp(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_OP) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpOp(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_OP, val);
    }

    pub fn hasTcaFlowerKeyArpOpMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_OP_MASK);
    }

    pub fn getTcaFlowerKeyArpOpMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_OP_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpOpMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_OP_MASK, val);
    }

    pub fn hasTcaFlowerKeyArpSha(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_SHA);
    }

    pub fn getTcaFlowerKeyArpSha(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_SHA) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpSha(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_SHA, val);
    }

    pub fn hasTcaFlowerKeyArpShaMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_SHA_MASK);
    }

    pub fn getTcaFlowerKeyArpShaMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_SHA_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpShaMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_SHA_MASK, val);
    }

    pub fn hasTcaFlowerKeyArpTha(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_THA);
    }

    pub fn getTcaFlowerKeyArpTha(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_THA) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpTha(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_THA, val);
    }

    pub fn hasTcaFlowerKeyArpThaMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ARP_THA_MASK);
    }

    pub fn getTcaFlowerKeyArpThaMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ARP_THA_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyArpThaMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ARP_THA_MASK, val);
    }

    pub fn hasTcaFlowerKeyMplsTtl(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_TTL);
    }

    pub fn getTcaFlowerKeyMplsTtl(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_TTL) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsTtl(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_TTL, val);
    }

    pub fn hasTcaFlowerKeyMplsBos(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_BOS);
    }

    pub fn getTcaFlowerKeyMplsBos(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_BOS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsBos(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_BOS, val);
    }

    pub fn hasTcaFlowerKeyMplsTc(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_TC);
    }

    pub fn getTcaFlowerKeyMplsTc(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_TC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsTc(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_TC, val);
    }

    pub fn hasTcaFlowerKeyMplsLabel(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_LABEL);
    }

    pub fn getTcaFlowerKeyMplsLabel(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_LABEL) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsLabel(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_LABEL, val);
    }

    pub fn hasTcaFlowerKeyTcpFlags(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_TCP_FLAGS);
    }

    pub fn getTcaFlowerKeyTcpFlags(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_TCP_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyTcpFlags(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_TCP_FLAGS, val);
    }

    pub fn hasTcaFlowerKeyTcpFlagsMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_TCP_FLAGS_MASK);
    }

    pub fn getTcaFlowerKeyTcpFlagsMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_TCP_FLAGS_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyTcpFlagsMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_TCP_FLAGS_MASK, val);
    }

    pub fn hasTcaFlowerKeyIpTos(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_IP_TOS);
    }

    pub fn getTcaFlowerKeyIpTos(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_IP_TOS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpTos(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_IP_TOS, val);
    }

    pub fn hasTcaFlowerKeyIpTosMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_IP_TOS_MASK);
    }

    pub fn getTcaFlowerKeyIpTosMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_IP_TOS_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpTosMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_IP_TOS_MASK, val);
    }

    pub fn hasTcaFlowerKeyIpTtl(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_IP_TTL);
    }

    pub fn getTcaFlowerKeyIpTtl(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_IP_TTL) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpTtl(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_IP_TTL, val);
    }

    pub fn hasTcaFlowerKeyIpTtlMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_IP_TTL_MASK);
    }

    pub fn getTcaFlowerKeyIpTtlMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_IP_TTL_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyIpTtlMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_IP_TTL_MASK, val);
    }

    pub fn hasTcaFlowerKeyCvlanId(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CVLAN_ID);
    }

    pub fn getTcaFlowerKeyCvlanId(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CVLAN_ID) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCvlanId(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CVLAN_ID, val);
    }

    pub fn hasTcaFlowerKeyCvlanPrio(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CVLAN_PRIO);
    }

    pub fn getTcaFlowerKeyCvlanPrio(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CVLAN_PRIO) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCvlanPrio(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CVLAN_PRIO, val);
    }

    pub fn hasTcaFlowerKeyCvlanEthType(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CVLAN_ETH_TYPE);
    }

    pub fn getTcaFlowerKeyCvlanEthType(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CVLAN_ETH_TYPE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCvlanEthType(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CVLAN_ETH_TYPE, val);
    }

    pub fn hasTcaFlowerKeyEncIpTos(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TOS);
    }

    pub fn getTcaFlowerKeyEncIpTos(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TOS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpTos(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TOS, val);
    }

    pub fn hasTcaFlowerKeyEncIpTosMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TOS_MASK);
    }

    pub fn getTcaFlowerKeyEncIpTosMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TOS_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpTosMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TOS_MASK, val);
    }

    pub fn hasTcaFlowerKeyEncIpTtl(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TTL);
    }

    pub fn getTcaFlowerKeyEncIpTtl(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TTL) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpTtl(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TTL, val);
    }

    pub fn hasTcaFlowerKeyEncIpTtlMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TTL_MASK);
    }

    pub fn getTcaFlowerKeyEncIpTtlMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TTL_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyEncIpTtlMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_ENC_IP_TTL_MASK, val);
    }

    pub fn hasTcaFlowerInHwCount(): bool {
        return _.has(TcConstsC.TCA_FLOWER_IN_HW_COUNT);
    }

    pub fn getTcaFlowerInHwCount(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_IN_HW_COUNT) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerInHwCount(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_IN_HW_COUNT, val);
    }

    pub fn hasTcaFlowerKeyPortSrcMin(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_PORT_SRC_MIN);
    }

    pub fn getTcaFlowerKeyPortSrcMin(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_PORT_SRC_MIN) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyPortSrcMin(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_PORT_SRC_MIN, val);
    }

    pub fn hasTcaFlowerKeyPortSrcMax(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_PORT_SRC_MAX);
    }

    pub fn getTcaFlowerKeyPortSrcMax(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_PORT_SRC_MAX) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyPortSrcMax(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_PORT_SRC_MAX, val);
    }

    pub fn hasTcaFlowerKeyPortDstMin(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_PORT_DST_MIN);
    }

    pub fn getTcaFlowerKeyPortDstMin(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_PORT_DST_MIN) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyPortDstMin(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_PORT_DST_MIN, val);
    }

    pub fn hasTcaFlowerKeyPortDstMax(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_PORT_DST_MAX);
    }

    pub fn getTcaFlowerKeyPortDstMax(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_PORT_DST_MAX) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyPortDstMax(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_PORT_DST_MAX, val);
    }

    pub fn hasTcaFlowerKeyCtState(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_STATE);
    }

    pub fn getTcaFlowerKeyCtState(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_STATE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtState(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_STATE, val);
    }

    pub fn hasTcaFlowerKeyCtStateMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_STATE_MASK);
    }

    pub fn getTcaFlowerKeyCtStateMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_STATE_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtStateMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_STATE_MASK, val);
    }

    pub fn hasTcaFlowerKeyCtZone(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_ZONE);
    }

    pub fn getTcaFlowerKeyCtZone(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_ZONE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtZone(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_ZONE, val);
    }

    pub fn hasTcaFlowerKeyCtZoneMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_ZONE_MASK);
    }

    pub fn getTcaFlowerKeyCtZoneMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_ZONE_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtZoneMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_ZONE_MASK, val);
    }

    pub fn hasTcaFlowerKeyCtMark(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_MARK);
    }

    pub fn getTcaFlowerKeyCtMark(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_MARK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtMark(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_MARK, val);
    }

    pub fn hasTcaFlowerKeyCtMarkMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_MARK_MASK);
    }

    pub fn getTcaFlowerKeyCtMarkMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_MARK_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtMarkMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_MARK_MASK, val);
    }

    pub fn hasTcaFlowerKeyCtLabels(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_LABELS);
    }

    pub fn getTcaFlowerKeyCtLabels(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_LABELS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtLabels(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_LABELS, val);
    }

    pub fn hasTcaFlowerKeyCtLabelsMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_CT_LABELS_MASK);
    }

    pub fn getTcaFlowerKeyCtLabelsMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_CT_LABELS_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyCtLabelsMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_CT_LABELS_MASK, val);
    }

    pub fn hasTcaFlowerKeyMplsOpts(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_OPTS);
    }

    pub fn getTcaFlowerKeyMplsOpts(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_OPTS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsOpts(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_OPTS, val);
    }

    pub fn hasTcaFlowerKeyHash(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_HASH);
    }

    pub fn getTcaFlowerKeyHash(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_HASH) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyHash(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_HASH, val);
    }

    pub fn hasTcaFlowerKeyHashMask(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_HASH_MASK);
    }

    pub fn getTcaFlowerKeyHashMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_HASH_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyHashMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_HASH_MASK, val);
    }

    pub fn hasTcaFlowerKeyMplsOptLse(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE);
    }

    pub fn getTcaFlowerKeyMplsOptLse(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsOptLse(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE, val);
    }

    pub fn hasTcaFlowerKeyMplsOptLseDepth(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_DEPTH);
    }

    pub fn getTcaFlowerKeyMplsOptLseDepth(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_DEPTH) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsOptLseDepth(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_DEPTH, val);
    }

    pub fn hasTcaFlowerKeyMplsOptLseTtl(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_TTL);
    }

    pub fn getTcaFlowerKeyMplsOptLseTtl(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_TTL) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsOptLseTtl(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_TTL, val);
    }

    pub fn hasTcaFlowerKeyMplsOptLseBos(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_BOS);
    }

    pub fn getTcaFlowerKeyMplsOptLseBos(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_BOS) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsOptLseBos(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_BOS, val);
    }

    pub fn hasTcaFlowerKeyMplsOptLseTc(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_TC);
    }

    pub fn getTcaFlowerKeyMplsOptLseTc(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_TC) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsOptLseTc(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_TC, val);
    }

    pub fn hasTcaFlowerKeyMplsOptLseLabel(): bool {
        return _.has(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_LABEL);
    }

    pub fn getTcaFlowerKeyMplsOptLseLabel(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_LABEL) orelse return null;
        return item.value;
    }

    pub fn setTcaFlowerKeyMplsOptLseLabel(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FLOWER_KEY_MPLS_OPT_LSE_LABEL, val);
    }

    pub fn hasTcaFqCodelTarget(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_TARGET);
    }

    pub fn getTcaFqCodelTarget(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_TARGET) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelTarget(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_TARGET, val);
    }

    pub fn hasTcaFqCodelLimit(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_LIMIT);
    }

    pub fn getTcaFqCodelLimit(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_LIMIT) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelLimit(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_LIMIT, val);
    }

    pub fn hasTcaFqCodelInterval(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_INTERVAL);
    }

    pub fn getTcaFqCodelInterval(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_INTERVAL) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelInterval(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_INTERVAL, val);
    }

    pub fn hasTcaFqCodelEcn(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_ECN);
    }

    pub fn getTcaFqCodelEcn(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_ECN) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelEcn(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_ECN, val);
    }

    pub fn hasTcaFqCodelFlows(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_FLOWS);
    }

    pub fn getTcaFqCodelFlows(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_FLOWS) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelFlows(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_FLOWS, val);
    }

    pub fn hasTcaFqCodelQuantum(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_QUANTUM);
    }

    pub fn getTcaFqCodelQuantum(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_QUANTUM) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelQuantum(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_QUANTUM, val);
    }

    pub fn hasTcaFqCodelCeThreshold(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD);
    }

    pub fn getTcaFqCodelCeThreshold(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelCeThreshold(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD, val);
    }

    pub fn hasTcaFqCodelDropBatchSize(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_DROP_BATCH_SIZE);
    }

    pub fn getTcaFqCodelDropBatchSize(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_DROP_BATCH_SIZE) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelDropBatchSize(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_DROP_BATCH_SIZE, val);
    }

    pub fn hasTcaFqCodelMemoryLimit(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_MEMORY_LIMIT);
    }

    pub fn getTcaFqCodelMemoryLimit(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_MEMORY_LIMIT) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelMemoryLimit(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_MEMORY_LIMIT, val);
    }

    pub fn hasTcaFqCodelCeThresholdSelector(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD_SELECTOR);
    }

    pub fn getTcaFqCodelCeThresholdSelector(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD_SELECTOR) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelCeThresholdSelector(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD_SELECTOR, val);
    }

    pub fn hasTcaFqCodelCeThresholdMask(): bool {
        return _.has(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD_MASK);
    }

    pub fn getTcaFqCodelCeThresholdMask(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD_MASK) orelse return null;
        return item.value;
    }

    pub fn setTcaFqCodelCeThresholdMask(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_FQ_CODEL_CE_THRESHOLD_MASK, val);
    }

    pub fn hasTcaStatsBasic(): bool {
        return _.has(TcConstsC.TCA_STATS_BASIC);
    }

    pub fn getTcaStatsBasic(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_STATS_BASIC) orelse return null;
        return item.value;
    }

    pub fn setTcaStatsBasic(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_STATS_BASIC, val);
    }

    pub fn hasTcaStatsQueue(): bool {
        return _.has(TcConstsC.TCA_STATS_QUEUE);
    }

    pub fn getTcaStatsQueue(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_STATS_QUEUE) orelse return null;
        return item.value;
    }

    pub fn setTcaStatsQueue(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_STATS_QUEUE, val);
    }

    pub fn hasTcaStatsApp(): bool {
        return _.has(TcConstsC.TCA_STATS_APP);
    }

    pub fn getTcaStatsApp(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_STATS_APP) orelse return null;
        return item.value;
    }

    pub fn setTcaStatsApp(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_STATS_APP, val);
    }

    pub fn hasTcaStatsBasicHw(): bool {
        return _.has(TcConstsC.TCA_STATS_BASIC_HW);
    }

    pub fn getTcaStatsBasicHw(): ([]const u8)? {
        const item = _.find(TcConstsC.TCA_STATS_BASIC_HW) orelse return null;
        return item.value;
    }

    pub fn setTcaStatsBasicHw(*_, val: []const u8): void! {
        try _.setRaw(TcConstsC.TCA_STATS_BASIC_HW, val);
    }
}

/// Fixed-layout RTNetlink binary structure (20 bytes).
pub struct TcActionGeneric {
    index: u32 = 0;
    capab: u32 = 0;
    action: i32 = 0;
    refcnt: i32 = 0;
    bindcnt: i32 = 0;

    pub const WIRE_LEN: usize = 20;

    pub static fn parse(b: []const u8): TcActionGeneric! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .index = try readU32LeSafe(b[0..4]),
            .capab = try readU32LeSafe(b[4..8]),
            .action = try readI32LeSafe(b[8..12]),
            .refcnt = try readI32LeSafe(b[12..16]),
            .bindcnt = try readI32LeSafe(b[16..20]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.index);
        try buf.writeU32Le(_.capab);
        try buf.writeI32Le(_.action);
        try buf.writeI32Le(_.refcnt);
        try buf.writeI32Le(_.bindcnt);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
