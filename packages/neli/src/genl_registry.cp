// Generic Netlink family registry, operation flags, and controller responder.
const std = @import("std");
import {
    CtrlAttr,
    CtrlAttrMcastGrp,
    CtrlAttrOp,
    CtrlCmd,
    GenlId,
} from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { GenlFamilyInfo, GenlMcastGroup, Genlmsghdr, buildNewFamilyResponse } from "./genl.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";

/// Generic Netlink operation capability flags (`GENL_ADMIN_PERM`, `GENL_CMD_CAP_*`).
pub const GenlOpFlags = struct {
    pub const ADMIN_PERM: u32 = 0x01;
    pub const CMD_CAP_DO: u32 = 0x02;
    pub const CMD_CAP_DUMP: u32 = 0x04;
    pub const CMD_CAP_HASPOL: u32 = 0x08;
    pub const UNS_ADMIN_PERM: u32 = 0x10;
};

/// Registered Generic Netlink operation descriptor (`CTRL_ATTR_OP_*`).
pub struct GenlOpSpec {
    id: u32;
    flags: u32;

    pub fn requiresAdmin(): bool {
        return (_.flags & GenlOpFlags.ADMIN_PERM) != 0;
    }

    pub fn supportsDo(): bool {
        return (_.flags & GenlOpFlags.CMD_CAP_DO) != 0;
    }

    pub fn supportsDump(): bool {
        return (_.flags & GenlOpFlags.CMD_CAP_DUMP) != 0;
    }
}

/// Entry stored inside `GenlFamilyRegistry`.
pub struct RegisteredFamily {
    allocator: std.mem.Allocator;
    id: u16;
    name: []u8;
    version: u32;
    hdrsize: u32;
    maxattr: u32;
    ops: std.ArrayListUnmanaged(GenlOpSpec);
    mcast_groups: std.ArrayListUnmanaged(GenlMcastGroup);

    pub static fn init(allocator: std.mem.Allocator, id: u16, name: []const u8, version: u32): RegisteredFamily! {
        return .{
            .allocator = allocator,
            .id = id,
            .name = try unsafe { allocator.dupe(u8, name) },
            .version = version,
            .hdrsize = 0,
            .maxattr = 0,
            .ops = .empty,
            .mcast_groups = .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.name); }
        _.ops.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.mcast_groups.items.len) {
            _.mcast_groups.items[i].deinit(_.allocator);
            i += 1;
        }
        _.mcast_groups.deinit(_.allocator);
    }

    pub fn addOp(*_, op_id: u32, flags: u32): void! {
        try _.ops.append(_.allocator, .{ .id = op_id, .flags = flags });
    }

    pub fn addMcastGroup(*_, group_name: []const u8, group_id: u32): void! {
        try _.mcast_groups.append(_.allocator, .{
            .name = try unsafe { _.allocator.dupe(u8, group_name) },
            .id = group_id,
        });
    }

    pub fn findMcastGroupId(group_name: []const u8): u32? {
        let i: usize = 0;
        while (i < _.mcast_groups.items.len) {
            if (std.mem.eql(u8, _.mcast_groups.items[i].name, group_name)) {
                return _.mcast_groups.items[i].id;
            }
            i += 1;
        }
        return null;
    }

    /// Encode this registered family as a `CTRL_CMD_NEWFAMILY` Netlink message.
    pub fn toNewFamilyMsg(allocator: std.mem.Allocator, seq: u32): Nlmsghdr! {
        let genl = Genlmsghdr.init(allocator, CtrlCmd.newfamily.raw(), 1);
        defer genl.deinit();

        try genl.attrs.pushU16(CtrlAttr.FAMILY_ID, _.id);
        try genl.attrs.pushString(CtrlAttr.FAMILY_NAME, _.name);
        try genl.attrs.pushU32(CtrlAttr.VERSION, _.version);
        try genl.attrs.pushU32(CtrlAttr.HDRSIZE, _.hdrsize);
        try genl.attrs.pushU32(CtrlAttr.MAXATTR, _.maxattr);

        if (_.ops.items.len > 0) {
            let op_attrs = try unsafe { allocator.alloc(Nlattr, _.ops.items.len) };
            let built: usize = 0;
            errdefer {
                let k: usize = 0;
                while (k < built) {
                    op_attrs[k].deinit();
                    k += 1;
                }
                unsafe { allocator.free(op_attrs); }
            }
            let i: usize = 0;
            while (i < _.ops.items.len) {
                let pair: [2]Nlattr = [
                    try Nlattr.initU32(allocator, CtrlAttrOp.ID, _.ops.items[i].id),
                    try Nlattr.initU32(allocator, CtrlAttrOp.FLAGS, _.ops.items[i].flags),
                ];
                defer pair[0].deinit();
                defer pair[1].deinit();
                op_attrs[i] = try Nlattr.initNested(allocator, @intCast(i + 1), &pair);
                built += 1;
                i += 1;
            }
            defer {
                let k: usize = 0;
                while (k < built) {
                    op_attrs[k].deinit();
                    k += 1;
                }
                unsafe { allocator.free(op_attrs); }
            }
            try genl.attrs.push(try Nlattr.initNested(allocator, CtrlAttr.OPS, op_attrs));
        }

        if (_.mcast_groups.items.len > 0) {
            let grp_attrs = try unsafe { allocator.alloc(Nlattr, _.mcast_groups.items.len) };
            let built: usize = 0;
            errdefer {
                let k: usize = 0;
                while (k < built) {
                    grp_attrs[k].deinit();
                    k += 1;
                }
                unsafe { allocator.free(grp_attrs); }
            }
            let i: usize = 0;
            while (i < _.mcast_groups.items.len) {
                let pair: [2]Nlattr = [
                    try Nlattr.initString(allocator, CtrlAttrMcastGrp.NAME, _.mcast_groups.items[i].name),
                    try Nlattr.initU32(allocator, CtrlAttrMcastGrp.ID, _.mcast_groups.items[i].id),
                ];
                defer pair[0].deinit();
                defer pair[1].deinit();
                grp_attrs[i] = try Nlattr.initNested(allocator, @intCast(i + 1), &pair);
                built += 1;
                i += 1;
            }
            defer {
                let k: usize = 0;
                while (k < built) {
                    grp_attrs[k].deinit();
                    k += 1;
                }
                unsafe { allocator.free(grp_attrs); }
            }
            try genl.attrs.push(try Nlattr.initNested(allocator, CtrlAttr.MCAST_GROUPS, grp_attrs));
        }

        const body = try genl.toBytes(allocator);
        return Nlmsghdr.init(GenlId.CTRL, NlmFFlags.empty(), seq, 0, .{ .payload = body });
    }
}

/// Local Generic Netlink controller registry capable of answering `CTRL_CMD_GETFAMILY`.
pub struct GenlFamilyRegistry {
    allocator: std.mem.Allocator;
    families: std.ArrayListUnmanaged(RegisteredFamily);
    next_id: u16;
    next_mcast_id: u32;

    pub static fn init(allocator: std.mem.Allocator): GenlFamilyRegistry {
        return .{
            .allocator = allocator,
            .families = .empty,
            .next_id = 0x13,
            .next_mcast_id = 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.families.items.len) {
            _.families.items[i].deinit();
            i += 1;
        }
        _.families.deinit(_.allocator);
    }

    pub fn registerFamily(*_, name: []const u8, version: u32): (*RegisteredFamily)! {
        const fid = _.next_id;
        _.next_id += 1;
        const fam = try RegisteredFamily.init(_.allocator, fid, name, version);
        try _.families.append(_.allocator, fam);
        return &_.families.items[_.families.items.len - 1];
    }

    pub fn allocMcastGroupId(*_): u32 {
        const gid = _.next_mcast_id;
        _.next_mcast_id += 1;
        return gid;
    }

    pub fn findByName(name: []const u8): RegisteredFamily? {
        let i: usize = 0;
        while (i < _.families.items.len) {
            if (std.mem.eql(u8, _.families.items[i].name, name)) {
                return _.families.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn findById(id: u16): RegisteredFamily? {
        let i: usize = 0;
        while (i < _.families.items.len) {
            if (_.families.items[i].id == id) {
                return _.families.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Handle an incoming `CTRL_CMD_GETFAMILY` request and produce a `CTRL_CMD_NEWFAMILY` reply.
    pub fn handleGetFamilyRequest(allocator: std.mem.Allocator, req: *const Nlmsghdr): Nlmsghdr! {
        const payload = req.nl_payload.payloadSlice() orelse return NeliErr.InvalidPayload;
        let genl = try Genlmsghdr.deserialize(allocator, payload);
        defer genl.deinit();

        if (genl.cmd != CtrlCmd.getfamily.raw()) {
            return NeliErr.InvalidPayload;
        }

        if (name := genl.attrs.getString(CtrlAttr.FAMILY_NAME)) {
            const fam = _.findByName(name) orelse return NeliErr.FamilyNotFound;
            return fam.toNewFamilyMsg(allocator, req.nl_seq);
        }
        if (fid := try genl.attrs.getU16(CtrlAttr.FAMILY_ID)) {
            const fam = _.findById(fid) orelse return NeliErr.FamilyNotFound;
            return fam.toNewFamilyMsg(allocator, req.nl_seq);
        }
        return NeliErr.FamilyNotFound;
    }
}
