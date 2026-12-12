// Linux Network Namespace ID (RTM_NEWNSID / RTM_GETNSID / RTM_DELNSID) codec.
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { Rtm } from "./consts_rtnl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

/// Network namespace attribute types (`NETNSA_*` from `<linux/net_namespace.h>`).
pub const Netnsa = struct {
    pub const NONE: u16 = 0;
    pub const NSID: u16 = 1;
    pub const PID: u16 = 2;
    pub const FD: u16 = 3;
    pub const TARGET_NSID: u16 = 4;
    pub const CURRENT_NSID: u16 = 5;
};

pub const NETNSA_NSID_NOT_ASSIGNED: i32 = -1;

/// Network namespace RTNetlink message (`rtgenmsg` + `NETNSA_*` attributes).
pub struct NetnsMessage {
    family: u8 = 0;
    attrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator): NetnsMessage {
        return .{
            .family = 0,
            .attrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.attrs.deinit();
    }

    pub fn setNsid(*_, nsid: i32): void! {
        try _.attrs.push(try Nlattr.initI32(_.attrs.allocator, Netnsa.NSID, nsid));
    }

    pub fn setPid(*_, pid: u32): void! {
        try _.attrs.pushU32(Netnsa.PID, pid);
    }

    pub fn setFd(*_, fd: u32): void! {
        try _.attrs.pushU32(Netnsa.FD, fd);
    }

    pub fn getNsid(): i32?! {
        if (a := _.attrs.find(Netnsa.NSID)) {
            return try a.getPayloadAsI32();
        }
        return null;
    }

    pub fn getPid(): u32?! {
        return _.attrs.getU32(Netnsa.PID);
    }

    pub fn getFd(): u32?! {
        return _.attrs.getU32(Netnsa.FD);
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.family);
        try dst.padToAlign();
        try _.attrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): NetnsMessage! {
        let r = ByteReader.init(payload);
        if (r.remaining() < 4) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        try r.skip(3); // alignment padding
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .family = family,
            .attrs = attrs,
        };
    }

    pub fn buildGetByPid(allocator: std.mem.Allocator, pid: u32, seq: u32): Nlmsghdr! {
        let m = NetnsMessage.init(allocator);
        defer m.deinit();
        try m.setPid(pid);
        const body = try m.toBytes(allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
        return Nlmsghdr.init(Rtm.GETNSID, flags, seq, 0, .{ .payload = body });
    }

    pub fn buildSetForPid(allocator: std.mem.Allocator, pid: u32, nsid: i32, seq: u32): Nlmsghdr! {
        let m = NetnsMessage.init(allocator);
        defer m.deinit();
        try m.setPid(pid);
        try m.setNsid(nsid);
        const body = try m.toBytes(allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
        return Nlmsghdr.init(Rtm.NEWNSID, flags, seq, 0, .{ .payload = body });
    }
}
