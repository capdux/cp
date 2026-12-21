// Linux Devlink Generic Netlink ("devlink") protocol constants and device/port codec.
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";

pub const DEVLINK_GENL_NAME: []const u8 = "devlink";
pub const DEVLINK_GENL_VERSION: u8 = 1;

/// Devlink Generic Netlink commands (`DEVLINK_CMD_*`).
pub const DevlinkCmd = struct {
    pub const UNSPEC: u8 = 0;
    pub const GET: u8 = 1;
    pub const SET: u8 = 2;
    pub const NEW: u8 = 3;
    pub const DEL: u8 = 4;
    pub const PORT_GET: u8 = 5;
    pub const PORT_SET: u8 = 6;
    pub const PORT_NEW: u8 = 7;
    pub const PORT_DEL: u8 = 8;
    pub const PORT_SPLIT: u8 = 9;
    pub const PORT_UNSPLIT: u8 = 10;
    pub const SB_GET: u8 = 11;
    pub const ESWITCH_GET: u8 = 29;
    pub const ESWITCH_SET: u8 = 30;
    pub const INFO_GET: u8 = 51;
};

/// Devlink attributes (`DEVLINK_ATTR_*`).
pub const DevlinkAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const BUS_NAME: u16 = 1;
    pub const DEV_NAME: u16 = 2;
    pub const PORT_INDEX: u16 = 3;
    pub const PORT_TYPE: u16 = 4;
    pub const PORT_DESIRED_TYPE: u16 = 5;
    pub const PORT_NETDEV_IFINDEX: u16 = 6;
    pub const PORT_NETDEV_NAME: u16 = 7;
    pub const PORT_IBDEV_NAME: u16 = 8;
    pub const PORT_SPLIT_COUNT: u16 = 9;
    pub const PORT_SPLIT_GROUP: u16 = 10;
    pub const ESWITCH_MODE: u16 = 25;
    pub const INFO_DRIVER_NAME: u16 = 98;
    pub const INFO_SERIAL_NUMBER: u16 = 99;
};

/// Devlink port types (`DEVLINK_PORT_TYPE_*`).
pub const DevlinkPortType = enum(u16) {
    notset = 0,
    auto = 1,
    eth = 2,
    ib = 3,
};

/// Parsed devlink port summary.
pub struct DevlinkPortInfo {
    allocator: std.mem.Allocator;
    bus_name: []u8;
    dev_name: []u8;
    port_index: u32 = 0;
    port_type: u16 = 0;
    netdev_ifindex: u32? = null;
    netdev_name: ([]u8)?;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.bus_name); }
        unsafe { _.allocator.free(_.dev_name); }
        if (n := _.netdev_name) {
            unsafe { _.allocator.free(n); }
            _.netdev_name = null;
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, genl_payload: []const u8): DevlinkPortInfo! {
        let genl = try Genlmsghdr.deserialize(allocator, genl_payload);
        defer genl.deinit();

        const bus = try unsafe { allocator.dupe(u8, genl.attrs.getString(DevlinkAttr.BUS_NAME) orelse "") };
        errdefer { unsafe { allocator.free(bus); } }
        const dev = try unsafe { allocator.dupe(u8, genl.attrs.getString(DevlinkAttr.DEV_NAME) orelse "") };
        errdefer { unsafe { allocator.free(dev); } }

        let nd_name: ([]u8)? = null;
        if (s := genl.attrs.getString(DevlinkAttr.PORT_NETDEV_NAME)) {
            nd_name = try unsafe { allocator.dupe(u8, s) };
        }

        return .{
            .allocator = allocator,
            .bus_name = bus,
            .dev_name = dev,
            .port_index = (try genl.attrs.getU32(DevlinkAttr.PORT_INDEX)) orelse 0,
            .port_type = (try genl.attrs.getU16(DevlinkAttr.PORT_TYPE)) orelse 0,
            .netdev_ifindex = try genl.attrs.getU32(DevlinkAttr.PORT_NETDEV_IFINDEX),
            .netdev_name = nd_name,
        };
    }
}

/// Build a `DEVLINK_CMD_GET` dump request.
pub fn buildDevlinkGetDump(allocator: std.mem.Allocator, devlink_family_id: u16, seq: u32): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, DevlinkCmd.GET, DEVLINK_GENL_VERSION);
    defer genl.deinit();
    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
    return Nlmsghdr.init(devlink_family_id, flags, seq, 0, .{ .payload = body });
}

/// Build a `DEVLINK_CMD_PORT_GET` dump request for a specific `(bus_name, dev_name)`.
pub fn buildDevlinkPortGetReq(
    allocator: std.mem.Allocator,
    devlink_family_id: u16,
    bus_name: []const u8,
    dev_name: []const u8,
    seq: u32,
): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, DevlinkCmd.PORT_GET, DEVLINK_GENL_VERSION);
    defer genl.deinit();
    try genl.attrs.pushString(DevlinkAttr.BUS_NAME, bus_name);
    try genl.attrs.pushString(DevlinkAttr.DEV_NAME, dev_name);
    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
    return Nlmsghdr.init(devlink_family_id, flags, seq, 0, .{ .payload = body });
}
