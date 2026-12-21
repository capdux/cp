// Linux Ethtool Generic Netlink ("ethtool") protocol constants and request/response codec.
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";

pub const ETHTOOL_GENL_NAME: []const u8 = "ethtool";
pub const ETHTOOL_GENL_VERSION: u8 = 1;

/// Ethtool Generic Netlink commands (`ETHTOOL_MSG_*`).
pub const EthtoolCmd = struct {
    pub const NONE: u8 = 0;
    pub const STRSET_GET: u8 = 1;
    pub const LINKINFO_GET: u8 = 2;
    pub const LINKINFO_SET: u8 = 3;
    pub const LINKMODES_GET: u8 = 4;
    pub const LINKMODES_SET: u8 = 5;
    pub const LINKSTATE_GET: u8 = 6;
    pub const DEBUG_GET: u8 = 7;
    pub const DEBUG_SET: u8 = 8;
    pub const WOL_GET: u8 = 9;
    pub const WOL_SET: u8 = 10;
    pub const FEATURES_GET: u8 = 11;
    pub const FEATURES_SET: u8 = 12;
    pub const PRIVFLAGS_GET: u8 = 13;
    pub const PRIVFLAGS_SET: u8 = 14;
    pub const RINGS_GET: u8 = 15;
    pub const RINGS_SET: u8 = 16;
    pub const CHANNELS_GET: u8 = 17;
    pub const CHANNELS_SET: u8 = 18;
    pub const COALESCE_GET: u8 = 19;
    pub const COALESCE_SET: u8 = 20;
    pub const PAUSE_GET: u8 = 21;
    pub const PAUSE_SET: u8 = 22;
    pub const EEE_GET: u8 = 23;
    pub const EEE_SET: u8 = 24;
    pub const TSINFO_GET: u8 = 25;
};

/// Ethtool nested request/reply header attributes (`ETHTOOL_A_HEADER_*`).
pub const EthtoolHeaderAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const DEV_INDEX: u16 = 1;
    pub const DEV_NAME: u16 = 2;
    pub const FLAGS: u16 = 3;
};

/// Ethtool linkstate attributes (`ETHTOOL_A_LINKSTATE_*`).
pub const EthtoolLinkStateAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const HEADER: u16 = 1;
    pub const LINK: u16 = 2;
    pub const SQI: u16 = 3;
    pub const SQI_MAX: u16 = 4;
    pub const EXT_STATE: u16 = 5;
    pub const EXT_SUBSTATE: u16 = 6;
};

/// Ethtool linkmodes attributes (`ETHTOOL_A_LINKMODES_*`).
pub const EthtoolLinkModesAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const HEADER: u16 = 1;
    pub const AUTONEG: u16 = 2;
    pub const OURS: u16 = 3;
    pub const PEER: u16 = 4;
    pub const SPEED: u16 = 5;
    pub const DUPLEX: u16 = 6;
    pub const MASTER_SLAVE_CFG: u16 = 7;
    pub const MASTER_SLAVE_STATE: u16 = 8;
    pub const LANES: u16 = 9;
};

/// Parsed ethtool link state response.
pub struct EthtoolLinkState {
    allocator: std.mem.Allocator;
    dev_index: u32 = 0;
    dev_name: []u8;
    link_up: bool = false;
    sqi: u32? = null;
    ext_state: u8? = null;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.dev_name); }
    }

    pub static fn parse(allocator: std.mem.Allocator, genl_payload: []const u8): EthtoolLinkState! {
        let genl = try Genlmsghdr.deserialize(allocator, genl_payload);
        defer genl.deinit();

        let dev_idx: u32 = 0;
        let dev_name_slice: []const u8 = "";
        if (hdr_opt := try genl.attrs.getNested(allocator, EthtoolLinkStateAttr.HEADER)) {
            let hdr = hdr_opt;
            defer hdr.deinit();
            dev_idx = (try hdr.getU32(EthtoolHeaderAttr.DEV_INDEX)) orelse 0;
            dev_name_slice = hdr.getString(EthtoolHeaderAttr.DEV_NAME) orelse "";
        }
        const name_dup = try unsafe { allocator.dupe(u8, dev_name_slice) };
        errdefer { unsafe { allocator.free(name_dup); } }

        let link_up = false;
        if (la := genl.attrs.find(EthtoolLinkStateAttr.LINK)) {
            const v = la.getPayloadAsU8() catch 0;
            link_up = v != 0;
        }
        const sqi = try genl.attrs.getU32(EthtoolLinkStateAttr.SQI);
        let ext_state: u8? = null;
        if (ea := genl.attrs.find(EthtoolLinkStateAttr.EXT_STATE)) {
            ext_state = ea.getPayloadAsU8() catch null;
        }

        return .{
            .allocator = allocator,
            .dev_index = dev_idx,
            .dev_name = name_dup,
            .link_up = link_up,
            .sqi = sqi,
            .ext_state = ext_state,
        };
    }
}

/// Build an `ETHTOOL_MSG_LINKSTATE_GET` request for interface `dev_name`.
pub fn buildEthtoolGetLinkStateReq(allocator: std.mem.Allocator, ethtool_family_id: u16, dev_name: []const u8, seq: u32): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, EthtoolCmd.LINKSTATE_GET, ETHTOOL_GENL_VERSION);
    defer genl.deinit();

    let hdr_items: [1]Nlattr = [try Nlattr.initString(allocator, EthtoolHeaderAttr.DEV_NAME, dev_name)];
    defer hdr_items[0].deinit();
    const hdr_nested = try Nlattr.initNested(allocator, EthtoolLinkStateAttr.HEADER, &hdr_items);
    try genl.attrs.push(hdr_nested);

    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
    return Nlmsghdr.init(ethtool_family_id, flags, seq, 0, .{ .payload = body });
}
