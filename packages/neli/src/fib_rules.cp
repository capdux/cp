// Linux FIB policy routing rules (struct fib_rule_hdr & FRA_* attributes).
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { Rtm } from "./consts_rtnl.cp";
import { AttrList } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

/// FIB rule actions (`FR_ACT_*` from `<linux/fib_rules.h>`).
pub const FrAct = struct {
    pub const UNSPEC: u8 = 0;
    pub const TO_TBL: u8 = 1;
    pub const GOTO: u8 = 2;
    pub const NOP: u8 = 3;
    pub const BLACKHOLE: u8 = 6;
    pub const UNREACHABLE: u8 = 7;
    pub const PROHIBIT: u8 = 8;
};

/// FIB rule header flags (`FIB_RULE_*`).
pub const FibRuleFlags = struct {
    pub const PERMANENT: u32 = 0x0000_0001;
    pub const INVERT: u32 = 0x0000_0002;
    pub const UNRESOLVED: u32 = 0x0000_0004;
    pub const IIF_DETACHED: u32 = 0x0000_0008;
    pub const OIF_DETACHED: u32 = 0x0000_0010;
    pub const FIND_SADDR: u32 = 0x0001_0000;
};

/// FIB rule attribute types (`FRA_*`).
pub const Fra = struct {
    pub const UNSPEC: u16 = 0;
    pub const DST: u16 = 1;
    pub const SRC: u16 = 2;
    pub const IIFNAME: u16 = 3;
    pub const GOTO: u16 = 4;
    pub const PRIORITY: u16 = 6;
    pub const FWMARK: u16 = 10;
    pub const FLOW: u16 = 11;
    pub const TUN_ID: u16 = 12;
    pub const SUPPRESS_IFGROUP: u16 = 13;
    pub const SUPPRESS_PREFIXLEN: u16 = 14;
    pub const TABLE: u16 = 15;
    pub const FWMASK: u16 = 16;
    pub const OIFNAME: u16 = 17;
    pub const PAD: u16 = 18;
    pub const L3MDEV: u16 = 19;
    pub const UID_RANGE: u16 = 20;
    pub const PROTOCOL: u16 = 21;
    pub const IP_PROTO: u16 = 22;
    pub const SPORT_RANGE: u16 = 23;
    pub const DPORT_RANGE: u16 = 24;
};

/// 12-byte `struct fib_rule_hdr` + `FRA_*` attributes.
pub struct FibRuleHdr {
    family: u8 = 2;
    dst_len: u8 = 0;
    src_len: u8 = 0;
    tos: u8 = 0;
    table: u8 = 0;
    res1: u8 = 0;
    res2: u8 = 0;
    action: u8 = FrAct.TO_TBL;
    flags: u32 = 0;
    attrs: AttrList;

    pub const WIRE_SIZE: usize = 12;

    pub static fn init(allocator: std.mem.Allocator, family: u8): FibRuleHdr {
        return .{
            .family = family,
            .attrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.attrs.deinit();
    }

    pub fn isInverted(): bool {
        return (_.flags & FibRuleFlags.INVERT) != 0;
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.family);
        try dst.appendByte(_.dst_len);
        try dst.appendByte(_.src_len);
        try dst.appendByte(_.tos);
        try dst.appendByte(_.table);
        try dst.appendByte(_.res1);
        try dst.appendByte(_.res2);
        try dst.appendByte(_.action);
        try dst.appendU32Le(_.flags);
        try _.attrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, bytes: []const u8): FibRuleHdr! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const dst_len = try r.readU8();
        const src_len = try r.readU8();
        const tos = try r.readU8();
        const table = try r.readU8();
        const res1 = try r.readU8();
        const res2 = try r.readU8();
        const action = try r.readU8();
        const flags = try r.readU32Le();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .family = family,
            .dst_len = dst_len,
            .src_len = src_len,
            .tos = tos,
            .table = table,
            .res1 = res1,
            .res2 = res2,
            .action = action,
            .flags = flags,
            .attrs = attrs,
        };
    }

    pub fn buildNewRule(allocator: std.mem.Allocator, seq: u32): Nlmsghdr! {
        const body = try _.toBytes(allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK | NlmF.CREATE | NlmF.EXCL);
        return Nlmsghdr.init(Rtm.NEWRULE, flags, seq, 0, .{ .payload = body });
    }

    pub fn buildGetDump(allocator: std.mem.Allocator, seq: u32): Nlmsghdr! {
        const body = try _.toBytes(allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
        return Nlmsghdr.init(Rtm.GETRULE, flags, seq, 0, .{ .payload = body });
    }
}
