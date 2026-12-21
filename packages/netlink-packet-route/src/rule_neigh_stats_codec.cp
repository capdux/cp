// RTNetlink Rule, Neighbour, NeighbourTable, and Stats constants & typed codecs.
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

pub const RuleConsts = struct {
    pub const FR_ACT_UNSPEC: u8 = 0;
    pub const FR_ACT_TO_TBL: u8 = 1;
    pub const FR_ACT_GOTO: u8 = 2;
    pub const FR_ACT_NOP: u8 = 3;
    pub const FR_ACT_BLACKHOLE: u8 = 6;
    pub const FR_ACT_UNREACHABLE: u8 = 7;
    pub const FR_ACT_PROHIBIT: u8 = 8;
    pub const FRA_DST: u16 = 1;
    pub const FRA_SRC: u16 = 2;
    pub const FRA_IIFNAME: u16 = 3;
    pub const FRA_GOTO: u16 = 4;
    pub const FRA_PRIORITY: u16 = 6;
    pub const FRA_FWMARK: u16 = 10;
    pub const FRA_FLOW: u16 = 11;
    pub const FRA_TUN_ID: u16 = 12;
    pub const FRA_SUPPRESS_IFGROUP: u16 = 13;
    pub const FRA_SUPPRESS_PREFIXLEN: u16 = 14;
    pub const FRA_TABLE: u16 = 15;
    pub const FRA_FWMASK: u16 = 16;
    pub const FRA_OIFNAME: u16 = 17;
    pub const FRA_L3MDEV: u16 = 19;
    pub const FRA_UID_RANGE: u16 = 20;
    pub const FRA_PROTOCOL: u16 = 21;
    pub const FRA_IP_PROTO: u16 = 22;
    pub const FRA_SPORT_RANGE: u16 = 23;
    pub const FRA_DPORT_RANGE: u16 = 24;
    pub const FIB_RULE_PERMANENT: u32 = 0x00000001;
    pub const FIB_RULE_INVERT: u32 = 0x00000002;
    pub const FIB_RULE_UNRESOLVED: u32 = 0x00000004;
    pub const FIB_RULE_IIF_DETACHED: u32 = 0x00000008;
    pub const FIB_RULE_OIF_DETACHED: u32 = 0x00000010;
    pub const RULE_PORT_RANGE_LEN: usize = 4;
    pub const RULE_UID_RANGE_LEN: usize = 8;

    pub fn nameOf(val: u8): []const u8 {
        return switch (val) {
            FR_ACT_UNSPEC => "FR_ACT_UNSPEC",
            FR_ACT_TO_TBL => "FR_ACT_TO_TBL",
            FR_ACT_GOTO => "FR_ACT_GOTO",
            FR_ACT_NOP => "FR_ACT_NOP",
            FR_ACT_BLACKHOLE => "FR_ACT_BLACKHOLE",
            FR_ACT_UNREACHABLE => "FR_ACT_UNREACHABLE",
            FR_ACT_PROHIBIT => "FR_ACT_PROHIBIT",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u8): bool {
        return switch (val) {
            FR_ACT_UNSPEC => true,
            FR_ACT_TO_TBL => true,
            FR_ACT_GOTO => true,
            FR_ACT_NOP => true,
            FR_ACT_BLACKHOLE => true,
            FR_ACT_UNREACHABLE => true,
            FR_ACT_PROHIBIT => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 33;
    }
};

/// Typed RTNetlink NLA codec for RuleAttrCodec attributes.
pub struct RuleAttrCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): RuleAttrCodec {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): RuleAttrCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasFraDst(): bool {
        return _.has(RuleConsts.FRA_DST);
    }

    pub fn getFraDst(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_DST) orelse return null;
        return item.value;
    }

    pub fn setFraDst(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_DST, val);
    }

    pub fn hasFraSrc(): bool {
        return _.has(RuleConsts.FRA_SRC);
    }

    pub fn getFraSrc(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_SRC) orelse return null;
        return item.value;
    }

    pub fn setFraSrc(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_SRC, val);
    }

    pub fn hasFraIifname(): bool {
        return _.has(RuleConsts.FRA_IIFNAME);
    }

    pub fn getFraIifname(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_IIFNAME) orelse return null;
        return item.value;
    }

    pub fn setFraIifname(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_IIFNAME, val);
    }

    pub fn hasFraGoto(): bool {
        return _.has(RuleConsts.FRA_GOTO);
    }

    pub fn getFraGoto(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_GOTO) orelse return null;
        return item.value;
    }

    pub fn setFraGoto(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_GOTO, val);
    }

    pub fn hasFraPriority(): bool {
        return _.has(RuleConsts.FRA_PRIORITY);
    }

    pub fn getFraPriority(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_PRIORITY) orelse return null;
        return item.value;
    }

    pub fn setFraPriority(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_PRIORITY, val);
    }

    pub fn hasFraFwmark(): bool {
        return _.has(RuleConsts.FRA_FWMARK);
    }

    pub fn getFraFwmark(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_FWMARK) orelse return null;
        return item.value;
    }

    pub fn setFraFwmark(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_FWMARK, val);
    }

    pub fn hasFraFlow(): bool {
        return _.has(RuleConsts.FRA_FLOW);
    }

    pub fn getFraFlow(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_FLOW) orelse return null;
        return item.value;
    }

    pub fn setFraFlow(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_FLOW, val);
    }

    pub fn hasFraTunId(): bool {
        return _.has(RuleConsts.FRA_TUN_ID);
    }

    pub fn getFraTunId(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_TUN_ID) orelse return null;
        return item.value;
    }

    pub fn setFraTunId(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_TUN_ID, val);
    }

    pub fn hasFraSuppressIfgroup(): bool {
        return _.has(RuleConsts.FRA_SUPPRESS_IFGROUP);
    }

    pub fn getFraSuppressIfgroup(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_SUPPRESS_IFGROUP) orelse return null;
        return item.value;
    }

    pub fn setFraSuppressIfgroup(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_SUPPRESS_IFGROUP, val);
    }

    pub fn hasFraSuppressPrefixlen(): bool {
        return _.has(RuleConsts.FRA_SUPPRESS_PREFIXLEN);
    }

    pub fn getFraSuppressPrefixlen(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_SUPPRESS_PREFIXLEN) orelse return null;
        return item.value;
    }

    pub fn setFraSuppressPrefixlen(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_SUPPRESS_PREFIXLEN, val);
    }

    pub fn hasFraTable(): bool {
        return _.has(RuleConsts.FRA_TABLE);
    }

    pub fn getFraTable(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_TABLE) orelse return null;
        return item.value;
    }

    pub fn setFraTable(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_TABLE, val);
    }

    pub fn hasFraFwmask(): bool {
        return _.has(RuleConsts.FRA_FWMASK);
    }

    pub fn getFraFwmask(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_FWMASK) orelse return null;
        return item.value;
    }

    pub fn setFraFwmask(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_FWMASK, val);
    }

    pub fn hasFraOifname(): bool {
        return _.has(RuleConsts.FRA_OIFNAME);
    }

    pub fn getFraOifname(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_OIFNAME) orelse return null;
        return item.value;
    }

    pub fn setFraOifname(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_OIFNAME, val);
    }

    pub fn hasFraL3mdev(): bool {
        return _.has(RuleConsts.FRA_L3MDEV);
    }

    pub fn getFraL3mdev(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_L3MDEV) orelse return null;
        return item.value;
    }

    pub fn setFraL3mdev(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_L3MDEV, val);
    }

    pub fn hasFraUidRange(): bool {
        return _.has(RuleConsts.FRA_UID_RANGE);
    }

    pub fn getFraUidRange(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_UID_RANGE) orelse return null;
        return item.value;
    }

    pub fn setFraUidRange(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_UID_RANGE, val);
    }

    pub fn hasFraProtocol(): bool {
        return _.has(RuleConsts.FRA_PROTOCOL);
    }

    pub fn getFraProtocol(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_PROTOCOL) orelse return null;
        return item.value;
    }

    pub fn setFraProtocol(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_PROTOCOL, val);
    }

    pub fn hasFraIpProto(): bool {
        return _.has(RuleConsts.FRA_IP_PROTO);
    }

    pub fn getFraIpProto(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_IP_PROTO) orelse return null;
        return item.value;
    }

    pub fn setFraIpProto(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_IP_PROTO, val);
    }

    pub fn hasFraSportRange(): bool {
        return _.has(RuleConsts.FRA_SPORT_RANGE);
    }

    pub fn getFraSportRange(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_SPORT_RANGE) orelse return null;
        return item.value;
    }

    pub fn setFraSportRange(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_SPORT_RANGE, val);
    }

    pub fn hasFraDportRange(): bool {
        return _.has(RuleConsts.FRA_DPORT_RANGE);
    }

    pub fn getFraDportRange(): ([]const u8)? {
        const item = _.find(RuleConsts.FRA_DPORT_RANGE) orelse return null;
        return item.value;
    }

    pub fn setFraDportRange(*_, val: []const u8): void! {
        try _.setRaw(RuleConsts.FRA_DPORT_RANGE, val);
    }
}

/// Fixed-layout RTNetlink binary structure (4 bytes).
pub struct RulePortRange {
    start: u16 = 0;
    end: u16 = 0;

    pub const WIRE_LEN: usize = 4;

    pub static fn parse(b: []const u8): RulePortRange! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .start = try readU16LeSafe(b[0..2]),
            .end = try readU16LeSafe(b[2..4]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU16Le(_.start);
        try buf.writeU16Le(_.end);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct RuleUidRange {
    start: u32 = 0;
    end: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): RuleUidRange! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .start = try readU32LeSafe(b[0..4]),
            .end = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.start);
        try buf.writeU32Le(_.end);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

pub const NeighbourConsts = struct {
    pub const NDA_DST: u16 = 1;
    pub const NDA_LLADDR: u16 = 2;
    pub const NDA_CACHEINFO: u16 = 3;
    pub const NDA_PROBES: u16 = 4;
    pub const NDA_VLAN: u16 = 5;
    pub const NDA_PORT: u16 = 6;
    pub const NDA_VNI: u16 = 7;
    pub const NDA_IFINDEX: u16 = 8;
    pub const NDA_CONTROLLER: u16 = 9;
    pub const NDA_LINK_NETNSID: u16 = 10;
    pub const NDA_SRC_VNI: u16 = 11;
    pub const NDA_PROTOCOL: u16 = 12;
    pub const NDA_FLAGS_EXT: u16 = 15;
    pub const NTF_USE: u8 = 1 << 0;
    pub const NTF_SELF: u8 = 1 << 1;
    pub const NTF_CONTROLLER: u8 = 1 << 2;
    pub const NTF_PROXY: u8 = 1 << 3;
    pub const NTF_EXT_LEARNED: u8 = 1 << 4;
    pub const NTF_OFFLOADED: u8 = 1 << 5;
    pub const NTF_STICKY: u8 = 1 << 6;
    pub const NTF_ROUTER: u8 = 1 << 7;
    pub const NTF_EXT_MANAGED: u32 = 1 << 0;
    pub const NTF_EXT_LOCKED: u32 = 1 << 1;
    pub const NTF_EXT_EXT_VALIDATED: u32 = 1 << 2;
    pub const NUD_INCOMPLETE: u16 = 0x01;
    pub const NUD_REACHABLE: u16 = 0x02;
    pub const NUD_STALE: u16 = 0x04;
    pub const NUD_DELAY: u16 = 0x08;
    pub const NUD_PROBE: u16 = 0x10;
    pub const NUD_FAILED: u16 = 0x20;
    pub const NUD_NOARP: u16 = 0x40;
    pub const NUD_PERMANENT: u16 = 0x80;
    pub const NUD_NONE: u16 = 0x00;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            NDA_DST => "NDA_DST",
            NDA_LLADDR => "NDA_LLADDR",
            NDA_CACHEINFO => "NDA_CACHEINFO",
            NDA_PROBES => "NDA_PROBES",
            NDA_VLAN => "NDA_VLAN",
            NDA_PORT => "NDA_PORT",
            NDA_VNI => "NDA_VNI",
            NDA_IFINDEX => "NDA_IFINDEX",
            NDA_CONTROLLER => "NDA_CONTROLLER",
            NDA_LINK_NETNSID => "NDA_LINK_NETNSID",
            NDA_SRC_VNI => "NDA_SRC_VNI",
            NDA_PROTOCOL => "NDA_PROTOCOL",
            NDA_FLAGS_EXT => "NDA_FLAGS_EXT",
            NUD_PROBE => "NUD_PROBE",
            NUD_FAILED => "NUD_FAILED",
            NUD_NOARP => "NUD_NOARP",
            NUD_PERMANENT => "NUD_PERMANENT",
            NUD_NONE => "NUD_NONE",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            NDA_DST => true,
            NDA_LLADDR => true,
            NDA_CACHEINFO => true,
            NDA_PROBES => true,
            NDA_VLAN => true,
            NDA_PORT => true,
            NDA_VNI => true,
            NDA_IFINDEX => true,
            NDA_CONTROLLER => true,
            NDA_LINK_NETNSID => true,
            NDA_SRC_VNI => true,
            NDA_PROTOCOL => true,
            NDA_FLAGS_EXT => true,
            NUD_PROBE => true,
            NUD_FAILED => true,
            NUD_NOARP => true,
            NUD_PERMANENT => true,
            NUD_NONE => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 33;
    }
};

/// Typed RTNetlink NLA codec for NeighbourAttrCodec attributes.
pub struct NeighbourAttrCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): NeighbourAttrCodec {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): NeighbourAttrCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasNdaDst(): bool {
        return _.has(NeighbourConsts.NDA_DST);
    }

    pub fn getNdaDst(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_DST) orelse return null;
        return item.value;
    }

    pub fn setNdaDst(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_DST, val);
    }

    pub fn hasNdaLladdr(): bool {
        return _.has(NeighbourConsts.NDA_LLADDR);
    }

    pub fn getNdaLladdr(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_LLADDR) orelse return null;
        return item.value;
    }

    pub fn setNdaLladdr(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_LLADDR, val);
    }

    pub fn hasNdaCacheinfo(): bool {
        return _.has(NeighbourConsts.NDA_CACHEINFO);
    }

    pub fn getNdaCacheinfo(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_CACHEINFO) orelse return null;
        return item.value;
    }

    pub fn setNdaCacheinfo(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_CACHEINFO, val);
    }

    pub fn hasNdaProbes(): bool {
        return _.has(NeighbourConsts.NDA_PROBES);
    }

    pub fn getNdaProbes(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_PROBES) orelse return null;
        return item.value;
    }

    pub fn setNdaProbes(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_PROBES, val);
    }

    pub fn hasNdaVlan(): bool {
        return _.has(NeighbourConsts.NDA_VLAN);
    }

    pub fn getNdaVlan(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_VLAN) orelse return null;
        return item.value;
    }

    pub fn setNdaVlan(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_VLAN, val);
    }

    pub fn hasNdaPort(): bool {
        return _.has(NeighbourConsts.NDA_PORT);
    }

    pub fn getNdaPort(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_PORT) orelse return null;
        return item.value;
    }

    pub fn setNdaPort(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_PORT, val);
    }

    pub fn hasNdaVni(): bool {
        return _.has(NeighbourConsts.NDA_VNI);
    }

    pub fn getNdaVni(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_VNI) orelse return null;
        return item.value;
    }

    pub fn setNdaVni(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_VNI, val);
    }

    pub fn hasNdaIfindex(): bool {
        return _.has(NeighbourConsts.NDA_IFINDEX);
    }

    pub fn getNdaIfindex(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_IFINDEX) orelse return null;
        return item.value;
    }

    pub fn setNdaIfindex(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_IFINDEX, val);
    }

    pub fn hasNdaController(): bool {
        return _.has(NeighbourConsts.NDA_CONTROLLER);
    }

    pub fn getNdaController(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_CONTROLLER) orelse return null;
        return item.value;
    }

    pub fn setNdaController(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_CONTROLLER, val);
    }

    pub fn hasNdaLinkNetnsid(): bool {
        return _.has(NeighbourConsts.NDA_LINK_NETNSID);
    }

    pub fn getNdaLinkNetnsid(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_LINK_NETNSID) orelse return null;
        return item.value;
    }

    pub fn setNdaLinkNetnsid(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_LINK_NETNSID, val);
    }

    pub fn hasNdaSrcVni(): bool {
        return _.has(NeighbourConsts.NDA_SRC_VNI);
    }

    pub fn getNdaSrcVni(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_SRC_VNI) orelse return null;
        return item.value;
    }

    pub fn setNdaSrcVni(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_SRC_VNI, val);
    }

    pub fn hasNdaProtocol(): bool {
        return _.has(NeighbourConsts.NDA_PROTOCOL);
    }

    pub fn getNdaProtocol(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_PROTOCOL) orelse return null;
        return item.value;
    }

    pub fn setNdaProtocol(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_PROTOCOL, val);
    }

    pub fn hasNdaFlagsExt(): bool {
        return _.has(NeighbourConsts.NDA_FLAGS_EXT);
    }

    pub fn getNdaFlagsExt(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NDA_FLAGS_EXT) orelse return null;
        return item.value;
    }

    pub fn setNdaFlagsExt(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NDA_FLAGS_EXT, val);
    }

    pub fn hasNudIncomplete(): bool {
        return _.has(NeighbourConsts.NUD_INCOMPLETE);
    }

    pub fn getNudIncomplete(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_INCOMPLETE) orelse return null;
        return item.value;
    }

    pub fn setNudIncomplete(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_INCOMPLETE, val);
    }

    pub fn hasNudReachable(): bool {
        return _.has(NeighbourConsts.NUD_REACHABLE);
    }

    pub fn getNudReachable(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_REACHABLE) orelse return null;
        return item.value;
    }

    pub fn setNudReachable(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_REACHABLE, val);
    }

    pub fn hasNudStale(): bool {
        return _.has(NeighbourConsts.NUD_STALE);
    }

    pub fn getNudStale(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_STALE) orelse return null;
        return item.value;
    }

    pub fn setNudStale(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_STALE, val);
    }

    pub fn hasNudDelay(): bool {
        return _.has(NeighbourConsts.NUD_DELAY);
    }

    pub fn getNudDelay(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_DELAY) orelse return null;
        return item.value;
    }

    pub fn setNudDelay(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_DELAY, val);
    }

    pub fn hasNudProbe(): bool {
        return _.has(NeighbourConsts.NUD_PROBE);
    }

    pub fn getNudProbe(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_PROBE) orelse return null;
        return item.value;
    }

    pub fn setNudProbe(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_PROBE, val);
    }

    pub fn hasNudFailed(): bool {
        return _.has(NeighbourConsts.NUD_FAILED);
    }

    pub fn getNudFailed(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_FAILED) orelse return null;
        return item.value;
    }

    pub fn setNudFailed(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_FAILED, val);
    }

    pub fn hasNudNoarp(): bool {
        return _.has(NeighbourConsts.NUD_NOARP);
    }

    pub fn getNudNoarp(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_NOARP) orelse return null;
        return item.value;
    }

    pub fn setNudNoarp(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_NOARP, val);
    }

    pub fn hasNudPermanent(): bool {
        return _.has(NeighbourConsts.NUD_PERMANENT);
    }

    pub fn getNudPermanent(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_PERMANENT) orelse return null;
        return item.value;
    }

    pub fn setNudPermanent(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_PERMANENT, val);
    }

    pub fn hasNudNone(): bool {
        return _.has(NeighbourConsts.NUD_NONE);
    }

    pub fn getNudNone(): ([]const u8)? {
        const item = _.find(NeighbourConsts.NUD_NONE) orelse return null;
        return item.value;
    }

    pub fn setNudNone(*_, val: []const u8): void! {
        try _.setRaw(NeighbourConsts.NUD_NONE, val);
    }
}

/// Fixed-layout RTNetlink binary structure (16 bytes).
pub struct NeighbourCacheInfo {
    confirmed: u32 = 0;
    used: u32 = 0;
    updated: u32 = 0;
    refcnt: u32 = 0;

    pub const WIRE_LEN: usize = 16;

    pub static fn parse(b: []const u8): NeighbourCacheInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .confirmed = try readU32LeSafe(b[0..4]),
            .used = try readU32LeSafe(b[4..8]),
            .updated = try readU32LeSafe(b[8..12]),
            .refcnt = try readU32LeSafe(b[12..16]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.confirmed);
        try buf.writeU32Le(_.used);
        try buf.writeU32Le(_.updated);
        try buf.writeU32Le(_.refcnt);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

pub const NeighbourTableConsts = struct {
    pub const NDTA_NAME: u16 = 1;
    pub const NDTA_THRESH1: u16 = 2;
    pub const NDTA_THRESH2: u16 = 3;
    pub const NDTA_THRESH3: u16 = 4;
    pub const NDTA_CONFIG: u16 = 5;
    pub const NDTA_PARMS: u16 = 6;
    pub const NDTA_STATS: u16 = 7;
    pub const NDTA_GC_INTERVAL: u16 = 8;
    pub const NDTPA_IFINDEX: u16 = 1;
    pub const NDTPA_REFCNT: u16 = 2;
    pub const NDTPA_REACHABLE_TIME: u16 = 3;
    pub const NDTPA_BASE_REACHABLE_TIME: u16 = 4;
    pub const NDTPA_RETRANS_TIME: u16 = 5;
    pub const NDTPA_GC_STALETIME: u16 = 6;
    pub const NDTPA_DELAY_PROBE_TIME: u16 = 7;
    pub const NDTPA_QUEUE_LEN: u16 = 8;
    pub const NDTPA_APP_PROBES: u16 = 9;
    pub const NDTPA_UCAST_PROBES: u16 = 10;
    pub const NDTPA_MCAST_PROBES: u16 = 11;
    pub const NDTPA_ANYCAST_DELAY: u16 = 12;
    pub const NDTPA_PROXY_DELAY: u16 = 13;
    pub const NDTPA_PROXY_QLEN: u16 = 14;
    pub const NDTPA_LOCKTIME: u16 = 15;
    pub const NDTPA_QUEUE_LENBYTES: u16 = 16;
    pub const NDTPA_MCAST_REPROBES: u16 = 17;
    pub const NDTPA_INTERVAL_PROBE_TIME_MS: u16 = 19;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            NDTA_NAME => "NDTA_NAME",
            NDTA_THRESH1 => "NDTA_THRESH1",
            NDTA_THRESH2 => "NDTA_THRESH2",
            NDTA_THRESH3 => "NDTA_THRESH3",
            NDTA_CONFIG => "NDTA_CONFIG",
            NDTA_PARMS => "NDTA_PARMS",
            NDTA_STATS => "NDTA_STATS",
            NDTA_GC_INTERVAL => "NDTA_GC_INTERVAL",
            NDTPA_APP_PROBES => "NDTPA_APP_PROBES",
            NDTPA_UCAST_PROBES => "NDTPA_UCAST_PROBES",
            NDTPA_MCAST_PROBES => "NDTPA_MCAST_PROBES",
            NDTPA_ANYCAST_DELAY => "NDTPA_ANYCAST_DELAY",
            NDTPA_PROXY_DELAY => "NDTPA_PROXY_DELAY",
            NDTPA_PROXY_QLEN => "NDTPA_PROXY_QLEN",
            NDTPA_LOCKTIME => "NDTPA_LOCKTIME",
            NDTPA_QUEUE_LENBYTES => "NDTPA_QUEUE_LENBYTES",
            NDTPA_MCAST_REPROBES => "NDTPA_MCAST_REPROBES",
            NDTPA_INTERVAL_PROBE_TIME_MS => "NDTPA_INTERVAL_PROBE_TIME_MS",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            NDTA_NAME => true,
            NDTA_THRESH1 => true,
            NDTA_THRESH2 => true,
            NDTA_THRESH3 => true,
            NDTA_CONFIG => true,
            NDTA_PARMS => true,
            NDTA_STATS => true,
            NDTA_GC_INTERVAL => true,
            NDTPA_APP_PROBES => true,
            NDTPA_UCAST_PROBES => true,
            NDTPA_MCAST_PROBES => true,
            NDTPA_ANYCAST_DELAY => true,
            NDTPA_PROXY_DELAY => true,
            NDTPA_PROXY_QLEN => true,
            NDTPA_LOCKTIME => true,
            NDTPA_QUEUE_LENBYTES => true,
            NDTPA_MCAST_REPROBES => true,
            NDTPA_INTERVAL_PROBE_TIME_MS => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 26;
    }
};

/// Typed RTNetlink NLA codec for NeighbourTableAttrCodec attributes.
pub struct NeighbourTableAttrCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): NeighbourTableAttrCodec {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): NeighbourTableAttrCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasNdtaName(): bool {
        return _.has(NeighbourTableConsts.NDTA_NAME);
    }

    pub fn getNdtaName(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_NAME) orelse return null;
        return item.value;
    }

    pub fn setNdtaName(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_NAME, val);
    }

    pub fn hasNdtaThresh1(): bool {
        return _.has(NeighbourTableConsts.NDTA_THRESH1);
    }

    pub fn getNdtaThresh1(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_THRESH1) orelse return null;
        return item.value;
    }

    pub fn setNdtaThresh1(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_THRESH1, val);
    }

    pub fn hasNdtaThresh2(): bool {
        return _.has(NeighbourTableConsts.NDTA_THRESH2);
    }

    pub fn getNdtaThresh2(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_THRESH2) orelse return null;
        return item.value;
    }

    pub fn setNdtaThresh2(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_THRESH2, val);
    }

    pub fn hasNdtaThresh3(): bool {
        return _.has(NeighbourTableConsts.NDTA_THRESH3);
    }

    pub fn getNdtaThresh3(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_THRESH3) orelse return null;
        return item.value;
    }

    pub fn setNdtaThresh3(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_THRESH3, val);
    }

    pub fn hasNdtaConfig(): bool {
        return _.has(NeighbourTableConsts.NDTA_CONFIG);
    }

    pub fn getNdtaConfig(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_CONFIG) orelse return null;
        return item.value;
    }

    pub fn setNdtaConfig(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_CONFIG, val);
    }

    pub fn hasNdtaParms(): bool {
        return _.has(NeighbourTableConsts.NDTA_PARMS);
    }

    pub fn getNdtaParms(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_PARMS) orelse return null;
        return item.value;
    }

    pub fn setNdtaParms(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_PARMS, val);
    }

    pub fn hasNdtaStats(): bool {
        return _.has(NeighbourTableConsts.NDTA_STATS);
    }

    pub fn getNdtaStats(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_STATS) orelse return null;
        return item.value;
    }

    pub fn setNdtaStats(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_STATS, val);
    }

    pub fn hasNdtaGcInterval(): bool {
        return _.has(NeighbourTableConsts.NDTA_GC_INTERVAL);
    }

    pub fn getNdtaGcInterval(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTA_GC_INTERVAL) orelse return null;
        return item.value;
    }

    pub fn setNdtaGcInterval(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTA_GC_INTERVAL, val);
    }

    pub fn hasNdtpaIfindex(): bool {
        return _.has(NeighbourTableConsts.NDTPA_IFINDEX);
    }

    pub fn getNdtpaIfindex(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_IFINDEX) orelse return null;
        return item.value;
    }

    pub fn setNdtpaIfindex(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_IFINDEX, val);
    }

    pub fn hasNdtpaRefcnt(): bool {
        return _.has(NeighbourTableConsts.NDTPA_REFCNT);
    }

    pub fn getNdtpaRefcnt(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_REFCNT) orelse return null;
        return item.value;
    }

    pub fn setNdtpaRefcnt(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_REFCNT, val);
    }

    pub fn hasNdtpaReachableTime(): bool {
        return _.has(NeighbourTableConsts.NDTPA_REACHABLE_TIME);
    }

    pub fn getNdtpaReachableTime(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_REACHABLE_TIME) orelse return null;
        return item.value;
    }

    pub fn setNdtpaReachableTime(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_REACHABLE_TIME, val);
    }

    pub fn hasNdtpaBaseReachableTime(): bool {
        return _.has(NeighbourTableConsts.NDTPA_BASE_REACHABLE_TIME);
    }

    pub fn getNdtpaBaseReachableTime(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_BASE_REACHABLE_TIME) orelse return null;
        return item.value;
    }

    pub fn setNdtpaBaseReachableTime(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_BASE_REACHABLE_TIME, val);
    }

    pub fn hasNdtpaRetransTime(): bool {
        return _.has(NeighbourTableConsts.NDTPA_RETRANS_TIME);
    }

    pub fn getNdtpaRetransTime(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_RETRANS_TIME) orelse return null;
        return item.value;
    }

    pub fn setNdtpaRetransTime(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_RETRANS_TIME, val);
    }

    pub fn hasNdtpaGcStaletime(): bool {
        return _.has(NeighbourTableConsts.NDTPA_GC_STALETIME);
    }

    pub fn getNdtpaGcStaletime(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_GC_STALETIME) orelse return null;
        return item.value;
    }

    pub fn setNdtpaGcStaletime(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_GC_STALETIME, val);
    }

    pub fn hasNdtpaDelayProbeTime(): bool {
        return _.has(NeighbourTableConsts.NDTPA_DELAY_PROBE_TIME);
    }

    pub fn getNdtpaDelayProbeTime(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_DELAY_PROBE_TIME) orelse return null;
        return item.value;
    }

    pub fn setNdtpaDelayProbeTime(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_DELAY_PROBE_TIME, val);
    }

    pub fn hasNdtpaQueueLen(): bool {
        return _.has(NeighbourTableConsts.NDTPA_QUEUE_LEN);
    }

    pub fn getNdtpaQueueLen(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_QUEUE_LEN) orelse return null;
        return item.value;
    }

    pub fn setNdtpaQueueLen(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_QUEUE_LEN, val);
    }

    pub fn hasNdtpaAppProbes(): bool {
        return _.has(NeighbourTableConsts.NDTPA_APP_PROBES);
    }

    pub fn getNdtpaAppProbes(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_APP_PROBES) orelse return null;
        return item.value;
    }

    pub fn setNdtpaAppProbes(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_APP_PROBES, val);
    }

    pub fn hasNdtpaUcastProbes(): bool {
        return _.has(NeighbourTableConsts.NDTPA_UCAST_PROBES);
    }

    pub fn getNdtpaUcastProbes(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_UCAST_PROBES) orelse return null;
        return item.value;
    }

    pub fn setNdtpaUcastProbes(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_UCAST_PROBES, val);
    }

    pub fn hasNdtpaMcastProbes(): bool {
        return _.has(NeighbourTableConsts.NDTPA_MCAST_PROBES);
    }

    pub fn getNdtpaMcastProbes(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_MCAST_PROBES) orelse return null;
        return item.value;
    }

    pub fn setNdtpaMcastProbes(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_MCAST_PROBES, val);
    }

    pub fn hasNdtpaAnycastDelay(): bool {
        return _.has(NeighbourTableConsts.NDTPA_ANYCAST_DELAY);
    }

    pub fn getNdtpaAnycastDelay(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_ANYCAST_DELAY) orelse return null;
        return item.value;
    }

    pub fn setNdtpaAnycastDelay(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_ANYCAST_DELAY, val);
    }

    pub fn hasNdtpaProxyDelay(): bool {
        return _.has(NeighbourTableConsts.NDTPA_PROXY_DELAY);
    }

    pub fn getNdtpaProxyDelay(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_PROXY_DELAY) orelse return null;
        return item.value;
    }

    pub fn setNdtpaProxyDelay(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_PROXY_DELAY, val);
    }

    pub fn hasNdtpaProxyQlen(): bool {
        return _.has(NeighbourTableConsts.NDTPA_PROXY_QLEN);
    }

    pub fn getNdtpaProxyQlen(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_PROXY_QLEN) orelse return null;
        return item.value;
    }

    pub fn setNdtpaProxyQlen(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_PROXY_QLEN, val);
    }

    pub fn hasNdtpaLocktime(): bool {
        return _.has(NeighbourTableConsts.NDTPA_LOCKTIME);
    }

    pub fn getNdtpaLocktime(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_LOCKTIME) orelse return null;
        return item.value;
    }

    pub fn setNdtpaLocktime(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_LOCKTIME, val);
    }

    pub fn hasNdtpaQueueLenbytes(): bool {
        return _.has(NeighbourTableConsts.NDTPA_QUEUE_LENBYTES);
    }

    pub fn getNdtpaQueueLenbytes(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_QUEUE_LENBYTES) orelse return null;
        return item.value;
    }

    pub fn setNdtpaQueueLenbytes(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_QUEUE_LENBYTES, val);
    }

    pub fn hasNdtpaMcastReprobes(): bool {
        return _.has(NeighbourTableConsts.NDTPA_MCAST_REPROBES);
    }

    pub fn getNdtpaMcastReprobes(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_MCAST_REPROBES) orelse return null;
        return item.value;
    }

    pub fn setNdtpaMcastReprobes(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_MCAST_REPROBES, val);
    }

    pub fn hasNdtpaIntervalProbeTimeMs(): bool {
        return _.has(NeighbourTableConsts.NDTPA_INTERVAL_PROBE_TIME_MS);
    }

    pub fn getNdtpaIntervalProbeTimeMs(): ([]const u8)? {
        const item = _.find(NeighbourTableConsts.NDTPA_INTERVAL_PROBE_TIME_MS) orelse return null;
        return item.value;
    }

    pub fn setNdtpaIntervalProbeTimeMs(*_, val: []const u8): void! {
        try _.setRaw(NeighbourTableConsts.NDTPA_INTERVAL_PROBE_TIME_MS, val);
    }
}

/// Fixed-layout RTNetlink binary structure (88 bytes).
pub struct NeighbourTableStats {
    allocs: u64 = 0;
    destroys: u64 = 0;
    hash_grows: u64 = 0;
    res_failed: u64 = 0;
    lookups: u64 = 0;
    hits: u64 = 0;
    rcv_probes_mcast: u64 = 0;
    rcv_probes_ucast: u64 = 0;
    periodic_gc_runs: u64 = 0;
    forced_gc_runs: u64 = 0;
    table_fulls: u64 = 0;

    pub const WIRE_LEN: usize = 88;

    pub static fn parse(b: []const u8): NeighbourTableStats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .allocs = try readU64LeSafe(b[0..8]),
            .destroys = try readU64LeSafe(b[8..16]),
            .hash_grows = try readU64LeSafe(b[16..24]),
            .res_failed = try readU64LeSafe(b[24..32]),
            .lookups = try readU64LeSafe(b[32..40]),
            .hits = try readU64LeSafe(b[40..48]),
            .rcv_probes_mcast = try readU64LeSafe(b[48..56]),
            .rcv_probes_ucast = try readU64LeSafe(b[56..64]),
            .periodic_gc_runs = try readU64LeSafe(b[64..72]),
            .forced_gc_runs = try readU64LeSafe(b[72..80]),
            .table_fulls = try readU64LeSafe(b[80..88]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.allocs);
        try buf.writeU64Le(_.destroys);
        try buf.writeU64Le(_.hash_grows);
        try buf.writeU64Le(_.res_failed);
        try buf.writeU64Le(_.lookups);
        try buf.writeU64Le(_.hits);
        try buf.writeU64Le(_.rcv_probes_mcast);
        try buf.writeU64Le(_.rcv_probes_ucast);
        try buf.writeU64Le(_.periodic_gc_runs);
        try buf.writeU64Le(_.forced_gc_runs);
        try buf.writeU64Le(_.table_fulls);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

pub const StatsConsts = struct {
    pub const AF_MPLS: u16 = 28;
    pub const MPLS_STATS_LINK: u16 = 1;
    pub const IFLA_STATS_LINK_64: u16 = 1;
    pub const IFLA_STATS_LINK_XSTATS: u16 = 2;
    pub const IFLA_STATS_LINK_XSTATS_SLAVE: u16 = 3;
    pub const IFLA_STATS_LINK_OFFLOAD_XSTATS: u16 = 4;
    pub const IFLA_STATS_AF_SPEC: u16 = 5;
    pub const BOND_XSTATS_3AD: u16 = 1;
    pub const BOND_3AD_STAT_LACPDU_RX: u16 = 0;
    pub const BOND_3AD_STAT_LACPDU_TX: u16 = 1;
    pub const BOND_3AD_STAT_LACPDU_UNKNOWN_RX: u16 = 2;
    pub const BOND_3AD_STAT_LACPDU_ILLEGAL_RX: u16 = 3;
    pub const BOND_3AD_STAT_MARKER_RX: u16 = 4;
    pub const BOND_3AD_STAT_MARKER_TX: u16 = 5;
    pub const BOND_3AD_STAT_MARKER_RESP_RX: u16 = 6;
    pub const BOND_3AD_STAT_MARKER_RESP_TX: u16 = 7;
    pub const BOND_3AD_STAT_MARKER_UNKNOWN_RX: u16 = 8;
    pub const BRIDGE_XSTATS_VLAN: u16 = 1;
    pub const BRIDGE_XSTATS_MCAST: u16 = 2;
    pub const BRIDGE_XSTATS_STP: u16 = 4;
    pub const IFLA_OFFLOAD_XSTATS_CPU_HIT: u16 = 1;
    pub const IFLA_OFFLOAD_XSTATS_HW_S_INFO: u16 = 2;
    pub const IFLA_OFFLOAD_XSTATS_L3_STATS: u16 = 3;
    pub const IFLA_OFFLOAD_XSTATS_HW_S_INFO_REQUEST: u16 = 1;
    pub const IFLA_OFFLOAD_XSTATS_HW_S_INFO_USED: u16 = 2;
    pub const LINK_XSTATS_TYPE_BRIDGE: u16 = 1;
    pub const LINK_XSTATS_TYPE_BOND: u16 = 2;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            AF_MPLS => "AF_MPLS",
            MPLS_STATS_LINK => "MPLS_STATS_LINK",
            IFLA_STATS_LINK_XSTATS => "IFLA_STATS_LINK_XSTATS",
            IFLA_STATS_LINK_XSTATS_SLAVE => "IFLA_STATS_LINK_XSTATS_SLAVE",
            IFLA_STATS_LINK_OFFLOAD_XSTATS => "IFLA_STATS_LINK_OFFLOAD_XSTATS",
            IFLA_STATS_AF_SPEC => "IFLA_STATS_AF_SPEC",
            BOND_3AD_STAT_LACPDU_RX => "BOND_3AD_STAT_LACPDU_RX",
            BOND_3AD_STAT_MARKER_RESP_RX => "BOND_3AD_STAT_MARKER_RESP_RX",
            BOND_3AD_STAT_MARKER_RESP_TX => "BOND_3AD_STAT_MARKER_RESP_TX",
            BOND_3AD_STAT_MARKER_UNKNOWN_RX => "BOND_3AD_STAT_MARKER_UNKNOWN_RX",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            AF_MPLS => true,
            MPLS_STATS_LINK => true,
            IFLA_STATS_LINK_XSTATS => true,
            IFLA_STATS_LINK_XSTATS_SLAVE => true,
            IFLA_STATS_LINK_OFFLOAD_XSTATS => true,
            IFLA_STATS_AF_SPEC => true,
            BOND_3AD_STAT_LACPDU_RX => true,
            BOND_3AD_STAT_MARKER_RESP_RX => true,
            BOND_3AD_STAT_MARKER_RESP_TX => true,
            BOND_3AD_STAT_MARKER_UNKNOWN_RX => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 27;
    }
};

/// Typed RTNetlink NLA codec for StatsAttrCodec attributes.
pub struct StatsAttrCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): StatsAttrCodec {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): StatsAttrCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasAfMpls(): bool {
        return _.has(StatsConsts.AF_MPLS);
    }

    pub fn getAfMpls(): ([]const u8)? {
        const item = _.find(StatsConsts.AF_MPLS) orelse return null;
        return item.value;
    }

    pub fn setAfMpls(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.AF_MPLS, val);
    }

    pub fn hasMplsStatsLink(): bool {
        return _.has(StatsConsts.MPLS_STATS_LINK);
    }

    pub fn getMplsStatsLink(): ([]const u8)? {
        const item = _.find(StatsConsts.MPLS_STATS_LINK) orelse return null;
        return item.value;
    }

    pub fn setMplsStatsLink(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.MPLS_STATS_LINK, val);
    }

    pub fn hasIflaStatsLink64(): bool {
        return _.has(StatsConsts.IFLA_STATS_LINK_64);
    }

    pub fn getIflaStatsLink64(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_STATS_LINK_64) orelse return null;
        return item.value;
    }

    pub fn setIflaStatsLink64(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_STATS_LINK_64, val);
    }

    pub fn hasIflaStatsLinkXstats(): bool {
        return _.has(StatsConsts.IFLA_STATS_LINK_XSTATS);
    }

    pub fn getIflaStatsLinkXstats(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_STATS_LINK_XSTATS) orelse return null;
        return item.value;
    }

    pub fn setIflaStatsLinkXstats(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_STATS_LINK_XSTATS, val);
    }

    pub fn hasIflaStatsLinkXstatsSlave(): bool {
        return _.has(StatsConsts.IFLA_STATS_LINK_XSTATS_SLAVE);
    }

    pub fn getIflaStatsLinkXstatsSlave(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_STATS_LINK_XSTATS_SLAVE) orelse return null;
        return item.value;
    }

    pub fn setIflaStatsLinkXstatsSlave(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_STATS_LINK_XSTATS_SLAVE, val);
    }

    pub fn hasIflaStatsLinkOffloadXstats(): bool {
        return _.has(StatsConsts.IFLA_STATS_LINK_OFFLOAD_XSTATS);
    }

    pub fn getIflaStatsLinkOffloadXstats(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_STATS_LINK_OFFLOAD_XSTATS) orelse return null;
        return item.value;
    }

    pub fn setIflaStatsLinkOffloadXstats(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_STATS_LINK_OFFLOAD_XSTATS, val);
    }

    pub fn hasIflaStatsAfSpec(): bool {
        return _.has(StatsConsts.IFLA_STATS_AF_SPEC);
    }

    pub fn getIflaStatsAfSpec(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_STATS_AF_SPEC) orelse return null;
        return item.value;
    }

    pub fn setIflaStatsAfSpec(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_STATS_AF_SPEC, val);
    }

    pub fn hasBondXstats3ad(): bool {
        return _.has(StatsConsts.BOND_XSTATS_3AD);
    }

    pub fn getBondXstats3ad(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_XSTATS_3AD) orelse return null;
        return item.value;
    }

    pub fn setBondXstats3ad(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_XSTATS_3AD, val);
    }

    pub fn hasBond3adStatLacpduRx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_LACPDU_RX);
    }

    pub fn getBond3adStatLacpduRx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_LACPDU_RX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatLacpduRx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_LACPDU_RX, val);
    }

    pub fn hasBond3adStatLacpduTx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_LACPDU_TX);
    }

    pub fn getBond3adStatLacpduTx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_LACPDU_TX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatLacpduTx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_LACPDU_TX, val);
    }

    pub fn hasBond3adStatLacpduUnknownRx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_LACPDU_UNKNOWN_RX);
    }

    pub fn getBond3adStatLacpduUnknownRx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_LACPDU_UNKNOWN_RX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatLacpduUnknownRx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_LACPDU_UNKNOWN_RX, val);
    }

    pub fn hasBond3adStatLacpduIllegalRx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_LACPDU_ILLEGAL_RX);
    }

    pub fn getBond3adStatLacpduIllegalRx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_LACPDU_ILLEGAL_RX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatLacpduIllegalRx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_LACPDU_ILLEGAL_RX, val);
    }

    pub fn hasBond3adStatMarkerRx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_MARKER_RX);
    }

    pub fn getBond3adStatMarkerRx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_MARKER_RX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatMarkerRx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_MARKER_RX, val);
    }

    pub fn hasBond3adStatMarkerTx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_MARKER_TX);
    }

    pub fn getBond3adStatMarkerTx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_MARKER_TX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatMarkerTx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_MARKER_TX, val);
    }

    pub fn hasBond3adStatMarkerRespRx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_MARKER_RESP_RX);
    }

    pub fn getBond3adStatMarkerRespRx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_MARKER_RESP_RX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatMarkerRespRx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_MARKER_RESP_RX, val);
    }

    pub fn hasBond3adStatMarkerRespTx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_MARKER_RESP_TX);
    }

    pub fn getBond3adStatMarkerRespTx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_MARKER_RESP_TX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatMarkerRespTx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_MARKER_RESP_TX, val);
    }

    pub fn hasBond3adStatMarkerUnknownRx(): bool {
        return _.has(StatsConsts.BOND_3AD_STAT_MARKER_UNKNOWN_RX);
    }

    pub fn getBond3adStatMarkerUnknownRx(): ([]const u8)? {
        const item = _.find(StatsConsts.BOND_3AD_STAT_MARKER_UNKNOWN_RX) orelse return null;
        return item.value;
    }

    pub fn setBond3adStatMarkerUnknownRx(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BOND_3AD_STAT_MARKER_UNKNOWN_RX, val);
    }

    pub fn hasBridgeXstatsVlan(): bool {
        return _.has(StatsConsts.BRIDGE_XSTATS_VLAN);
    }

    pub fn getBridgeXstatsVlan(): ([]const u8)? {
        const item = _.find(StatsConsts.BRIDGE_XSTATS_VLAN) orelse return null;
        return item.value;
    }

    pub fn setBridgeXstatsVlan(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BRIDGE_XSTATS_VLAN, val);
    }

    pub fn hasBridgeXstatsMcast(): bool {
        return _.has(StatsConsts.BRIDGE_XSTATS_MCAST);
    }

    pub fn getBridgeXstatsMcast(): ([]const u8)? {
        const item = _.find(StatsConsts.BRIDGE_XSTATS_MCAST) orelse return null;
        return item.value;
    }

    pub fn setBridgeXstatsMcast(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BRIDGE_XSTATS_MCAST, val);
    }

    pub fn hasBridgeXstatsStp(): bool {
        return _.has(StatsConsts.BRIDGE_XSTATS_STP);
    }

    pub fn getBridgeXstatsStp(): ([]const u8)? {
        const item = _.find(StatsConsts.BRIDGE_XSTATS_STP) orelse return null;
        return item.value;
    }

    pub fn setBridgeXstatsStp(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.BRIDGE_XSTATS_STP, val);
    }

    pub fn hasIflaOffloadXstatsCpuHit(): bool {
        return _.has(StatsConsts.IFLA_OFFLOAD_XSTATS_CPU_HIT);
    }

    pub fn getIflaOffloadXstatsCpuHit(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_OFFLOAD_XSTATS_CPU_HIT) orelse return null;
        return item.value;
    }

    pub fn setIflaOffloadXstatsCpuHit(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_OFFLOAD_XSTATS_CPU_HIT, val);
    }

    pub fn hasIflaOffloadXstatsHwSInfo(): bool {
        return _.has(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO);
    }

    pub fn getIflaOffloadXstatsHwSInfo(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO) orelse return null;
        return item.value;
    }

    pub fn setIflaOffloadXstatsHwSInfo(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO, val);
    }

    pub fn hasIflaOffloadXstatsL3Stats(): bool {
        return _.has(StatsConsts.IFLA_OFFLOAD_XSTATS_L3_STATS);
    }

    pub fn getIflaOffloadXstatsL3Stats(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_OFFLOAD_XSTATS_L3_STATS) orelse return null;
        return item.value;
    }

    pub fn setIflaOffloadXstatsL3Stats(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_OFFLOAD_XSTATS_L3_STATS, val);
    }

    pub fn hasIflaOffloadXstatsHwSInfoRequest(): bool {
        return _.has(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO_REQUEST);
    }

    pub fn getIflaOffloadXstatsHwSInfoRequest(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO_REQUEST) orelse return null;
        return item.value;
    }

    pub fn setIflaOffloadXstatsHwSInfoRequest(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO_REQUEST, val);
    }

    pub fn hasIflaOffloadXstatsHwSInfoUsed(): bool {
        return _.has(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO_USED);
    }

    pub fn getIflaOffloadXstatsHwSInfoUsed(): ([]const u8)? {
        const item = _.find(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO_USED) orelse return null;
        return item.value;
    }

    pub fn setIflaOffloadXstatsHwSInfoUsed(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.IFLA_OFFLOAD_XSTATS_HW_S_INFO_USED, val);
    }

    pub fn hasLinkXstatsTypeBridge(): bool {
        return _.has(StatsConsts.LINK_XSTATS_TYPE_BRIDGE);
    }

    pub fn getLinkXstatsTypeBridge(): ([]const u8)? {
        const item = _.find(StatsConsts.LINK_XSTATS_TYPE_BRIDGE) orelse return null;
        return item.value;
    }

    pub fn setLinkXstatsTypeBridge(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.LINK_XSTATS_TYPE_BRIDGE, val);
    }

    pub fn hasLinkXstatsTypeBond(): bool {
        return _.has(StatsConsts.LINK_XSTATS_TYPE_BOND);
    }

    pub fn getLinkXstatsTypeBond(): ([]const u8)? {
        const item = _.find(StatsConsts.LINK_XSTATS_TYPE_BOND) orelse return null;
        return item.value;
    }

    pub fn setLinkXstatsTypeBond(*_, val: []const u8): void! {
        try _.setRaw(StatsConsts.LINK_XSTATS_TYPE_BOND, val);
    }
}
