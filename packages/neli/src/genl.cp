// Generic Netlink (GENL) header, family discovery, and multicast group resolution
// (mirrors neli/src/genl.rs).
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    CtrlAttr,
    CtrlAttrMcastGrp,
    CtrlCmd,
    GENL_HDRLEN,
    GenlId,
    NlmF,
} from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

/// Generic Netlink header (`genlmsghdr`: cmd, version, reserved) + attribute list
/// (mirrors `neli::genl::Genlmsghdr`).
pub struct Genlmsghdr {
    cmd: u8 = 0;
    version: u8 = 1;
    reserved: u16 = 0;
    attrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator, cmd: u8, version: u8): Genlmsghdr {
        return .{
            .cmd = cmd,
            .version = version,
            .reserved = 0,
            .attrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.attrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.cmd);
        try dst.appendByte(_.version);
        try dst.appendU16Le(_.reserved);
        try _.attrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): Genlmsghdr! {
        let reader = ByteReader.init(payload);
        if (reader.remaining() < GENL_HDRLEN) {
            return NeliErr.UnexpectedEof;
        }
        const cmd = try reader.readU8();
        const version = try reader.readU8();
        const reserved = try reader.readU16Le();
        const attrs = try AttrList.parseAll(allocator, reader.remainingSlice());
        return .{
            .cmd = cmd,
            .version = version,
            .reserved = reserved,
            .attrs = attrs,
        };
    }
}

/// Discovered Generic Netlink multicast group (`name` + numeric `id`).
pub struct GenlMcastGroup {
    name: []u8;
    id: u32;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Parsed Generic Netlink family metadata returned by `CTRL_CMD_NEWFAMILY`.
pub struct GenlFamilyInfo {
    allocator: std.mem.Allocator;
    family_id: u16;
    family_name: []u8;
    version: u32;
    hdrsize: u32;
    maxattr: u32;
    mcast_groups: std.ArrayListUnmanaged(GenlMcastGroup);

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.family_name); }
        let i: usize = 0;
        while (i < _.mcast_groups.items.len) {
            _.mcast_groups.items[i].deinit(_.allocator);
            i += 1;
        }
        _.mcast_groups.deinit(_.allocator);
    }

    pub fn findMcastGroup(name: []const u8): u32? {
        let i: usize = 0;
        while (i < _.mcast_groups.items.len) {
            if (std.mem.eql(u8, _.mcast_groups.items[i].name, name)) {
                return _.mcast_groups.items[i].id;
            }
            i += 1;
        }
        return null;
    }
}

/// Build a `CTRL_CMD_GETFAMILY` request message for resolving `family_name` to its numeric family ID.
pub fn buildGetFamilyRequest(allocator: std.mem.Allocator, family_name: []const u8, seq: u32): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, CtrlCmd.getfamily.raw(), 1);
    defer genl.deinit();
    try genl.attrs.pushString(CtrlAttr.FAMILY_NAME, family_name);

    const payload_buf = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
    return Nlmsghdr.init(GenlId.CTRL, flags, seq, 0, .{ .payload = payload_buf });
}

/// Build a synthetic `CTRL_CMD_NEWFAMILY` response (for testing or embedded Generic Netlink servers).
pub fn buildNewFamilyResponse(
    allocator: std.mem.Allocator,
    family_id: u16,
    family_name: []const u8,
    version: u32,
    groups: []const struct { name: []const u8, id: u32 },
    seq: u32,
): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, CtrlCmd.newfamily.raw(), 1);
    defer genl.deinit();

    try genl.attrs.pushU16(CtrlAttr.FAMILY_ID, family_id);
    try genl.attrs.pushString(CtrlAttr.FAMILY_NAME, family_name);
    try genl.attrs.pushU32(CtrlAttr.VERSION, version);

    if (groups.len > 0) {
        let grp_entries = try unsafe { allocator.alloc(Nlattr, groups.len) };
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                grp_entries[k].deinit();
                k += 1;
            }
            unsafe { allocator.free(grp_entries); }
        }

        let i: usize = 0;
        while (i < groups.len) {
            let pair: [2]Nlattr = [
                try Nlattr.initString(allocator, CtrlAttrMcastGrp.NAME, groups[i].name),
                try Nlattr.initU32(allocator, CtrlAttrMcastGrp.ID, groups[i].id),
            ];
            defer pair[0].deinit();
            defer pair[1].deinit();
            grp_entries[i] = try Nlattr.initNested(allocator, @intCast(i + 1), &pair);
            built += 1;
            i += 1;
        }
        defer {
            let k: usize = 0;
            while (k < built) {
                grp_entries[k].deinit();
                k += 1;
            }
            unsafe { allocator.free(grp_entries); }
        }
        const mcast_attr = try Nlattr.initNested(allocator, CtrlAttr.MCAST_GROUPS, grp_entries);
        try genl.attrs.push(mcast_attr);
    }

    const payload_buf = try genl.toBytes(allocator);
    return Nlmsghdr.init(GenlId.CTRL, NlmFFlags.empty(), seq, 0, .{ .payload = payload_buf });
}

/// Parse a `CTRL_CMD_NEWFAMILY` Generic Netlink response into `GenlFamilyInfo`.
pub fn parseNewFamilyResponse(allocator: std.mem.Allocator, payload: []const u8): GenlFamilyInfo! {
    let genl = try Genlmsghdr.deserialize(allocator, payload);
    defer genl.deinit();

    const fid = (try genl.attrs.getU16(CtrlAttr.FAMILY_ID)) orelse return NeliErr.FamilyNotFound;
    const fname_slice = genl.attrs.getString(CtrlAttr.FAMILY_NAME) orelse "";
    const fname = try unsafe { allocator.dupe(u8, fname_slice) };
    errdefer { unsafe { allocator.free(fname); } }

    const ver = (try genl.attrs.getU32(CtrlAttr.VERSION)) orelse 1;
    const hdrsize = (try genl.attrs.getU32(CtrlAttr.HDRSIZE)) orelse 0;
    const maxattr = (try genl.attrs.getU32(CtrlAttr.MAXATTR)) orelse 0;

    let mcast_groups = ManagedVec<GenlMcastGroup>.init(allocator);
    errdefer {
        let i: usize = 0;
        while (i < mcast_groups.items.len) {
            mcast_groups.items[i].deinit(allocator);
            i += 1;
        }
        mcast_groups.deinit();
    }

    if (mcast_opt := try genl.attrs.getNested(allocator, CtrlAttr.MCAST_GROUPS)) {
        let mcast_list = mcast_opt;
        defer mcast_list.deinit();
        let i: usize = 0;
        while (i < mcast_list.items.items.len) {
            let grp_attrs = try AttrList.parseAll(allocator, mcast_list.items.items[i].payloadBytes());
            defer grp_attrs.deinit();
            const gname = grp_attrs.getString(CtrlAttrMcastGrp.NAME) orelse "";
            const gid = (try grp_attrs.getU32(CtrlAttrMcastGrp.ID)) orelse 0;
            if (gname.len > 0 && gid != 0) {
                try mcast_groups.push(.{
                    .name = try unsafe { allocator.dupe(u8, gname) },
                    .id = gid,
                });
            }
            i += 1;
        }
    }

    return .{
        .allocator = allocator,
        .family_id = fid,
        .family_name = fname,
        .version = ver,
        .hdrsize = hdrsize,
        .maxattr = maxattr,
        .mcast_groups = mcast_groups,
    };
}
