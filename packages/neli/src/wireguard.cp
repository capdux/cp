// Linux WireGuard Generic Netlink ("wireguard") protocol constants and message codec.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";

pub const WG_GENL_NAME: []const u8 = "wireguard";
pub const WG_GENL_VERSION: u8 = 1;
pub const WG_KEY_LEN: usize = 32;

/// WireGuard Generic Netlink commands (`WG_CMD_*`).
pub const WgCmd = struct {
    pub const GET_DEVICE: u8 = 0;
    pub const SET_DEVICE: u8 = 1;
};

/// WireGuard device attributes (`WGDEVICE_A_*`).
pub const WgDeviceAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const IFINDEX: u16 = 1;
    pub const IFNAME: u16 = 2;
    pub const PRIVATE_KEY: u16 = 3;
    pub const PUBLIC_KEY: u16 = 4;
    pub const FLAGS: u16 = 5;
    pub const LISTEN_PORT: u16 = 6;
    pub const FWMARK: u16 = 7;
    pub const PEERS: u16 = 8;
};

/// WireGuard device flags (`WGDEVICE_F_*`).
pub const WgDeviceFlags = struct {
    pub const REPLACE_PEERS: u32 = 1 << 0;
};

/// WireGuard peer attributes (`WGPEER_A_*`).
pub const WgPeerAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const PUBLIC_KEY: u16 = 1;
    pub const PRESHARED_KEY: u16 = 2;
    pub const FLAGS: u16 = 3;
    pub const ENDPOINT: u16 = 4;
    pub const PERSISTENT_KEEPALIVE_INTERVAL: u16 = 5;
    pub const LAST_HANDSHAKE_TIME: u16 = 6;
    pub const RX_BYTES: u16 = 7;
    pub const TX_BYTES: u16 = 8;
    pub const ALLOWEDIPS: u16 = 9;
    pub const PROTOCOL_VERSION: u16 = 10;
};

/// WireGuard peer flags (`WGPEER_F_*`).
pub const WgPeerFlags = struct {
    pub const REMOVE_ME: u32 = 1 << 0;
    pub const REPLACE_ALLOWEDIPS: u32 = 1 << 1;
    pub const UPDATE_ONLY: u32 = 1 << 2;
};

/// WireGuard allowed IP attributes (`WGALLOWEDIP_A_*`).
pub const WgAllowedIpAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const FAMILY: u16 = 1;
    pub const IPADDR: u16 = 2;
    pub const CIDR_MASK: u16 = 3;
};

/// Parsed WireGuard peer summary.
pub struct WgPeerSummary {
    public_key: [32]u8 = std.mem.zeroes([32]u8);
    has_public_key: bool = false;
    keepalive_secs: u16 = 0;
    rx_bytes: u64 = 0;
    tx_bytes: u64 = 0;
    protocol_version: u32 = 0;
}

/// Parsed WireGuard device summary from `WG_CMD_GET_DEVICE`.
pub struct WgDeviceSummary {
    allocator: std.mem.Allocator;
    ifindex: u32 = 0;
    ifname: []u8;
    listen_port: u16 = 0;
    fwmark: u32 = 0;
    public_key: [32]u8 = std.mem.zeroes([32]u8);
    has_public_key: bool = false;
    peers: std.ArrayListUnmanaged(WgPeerSummary);

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.ifname); }
        _.peers.deinit(_.allocator);
    }

    pub static fn parse(allocator: std.mem.Allocator, genl_payload: []const u8): WgDeviceSummary! {
        let genl = try Genlmsghdr.deserialize(allocator, genl_payload);
        defer genl.deinit();

        const ifindex = (try genl.attrs.getU32(WgDeviceAttr.IFINDEX)) orelse 0;
        const ifname = try unsafe { allocator.dupe(u8, genl.attrs.getString(WgDeviceAttr.IFNAME) orelse "") };
        errdefer { unsafe { allocator.free(ifname); } }

        const listen_port = (try genl.attrs.getU16(WgDeviceAttr.LISTEN_PORT)) orelse 0;
        const fwmark = (try genl.attrs.getU32(WgDeviceAttr.FWMARK)) orelse 0;

        let pubkey: [32]u8 = std.mem.zeroes([32]u8);
        let has_pk = false;
        if (pk := genl.attrs.find(WgDeviceAttr.PUBLIC_KEY)) {
            if (pk.payloadBytes().len >= WG_KEY_LEN) {
                @memcpy(&pubkey, pk.payloadBytes()[0..WG_KEY_LEN]);
                has_pk = true;
            }
        }

        let peers = ManagedVec<WgPeerSummary>.init(allocator);

        if (peers_opt := try genl.attrs.getNested(allocator, WgDeviceAttr.PEERS)) {
            let plist = peers_opt;
            defer plist.deinit();
            let i: usize = 0;
            while (i < plist.items.items.len) {
                let pattrs = try AttrList.parseAll(allocator, plist.items.items[i].payloadBytes());
                defer pattrs.deinit();
                let ps: WgPeerSummary = .{};
                if (ppk := pattrs.find(WgPeerAttr.PUBLIC_KEY)) {
                    if (ppk.payloadBytes().len >= WG_KEY_LEN) {
                        @memcpy(&ps.public_key, ppk.payloadBytes()[0..WG_KEY_LEN]);
                        ps.has_public_key = true;
                    }
                }
                if (ka := try pattrs.getU16(WgPeerAttr.PERSISTENT_KEEPALIVE_INTERVAL)) ps.keepalive_secs = ka;
                if (rx_a := pattrs.find(WgPeerAttr.RX_BYTES)) ps.rx_bytes = rx_a.getPayloadAsU64() catch 0;
                if (tx_a := pattrs.find(WgPeerAttr.TX_BYTES)) ps.tx_bytes = tx_a.getPayloadAsU64() catch 0;
                if (pv := try pattrs.getU32(WgPeerAttr.PROTOCOL_VERSION)) ps.protocol_version = pv;
                try peers.push(ps);
                i += 1;
            }
        }

        return .{
            .allocator = allocator,
            .ifindex = ifindex,
            .ifname = ifname,
            .listen_port = listen_port,
            .fwmark = fwmark,
            .public_key = pubkey,
            .has_public_key = has_pk,
            .peers = peers,
        };
    }
}

/// Build a `WG_CMD_GET_DEVICE` request targeting `ifname`.
pub fn buildWgGetDeviceRequest(allocator: std.mem.Allocator, wg_family_id: u16, ifname: []const u8, seq: u32): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, WgCmd.GET_DEVICE, WG_GENL_VERSION);
    defer genl.deinit();
    try genl.attrs.pushString(WgDeviceAttr.IFNAME, ifname);
    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
    return Nlmsghdr.init(wg_family_id, flags, seq, 0, .{ .payload = body });
}
