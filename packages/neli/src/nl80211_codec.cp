// IEEE 802.11 nl80211 message builders, interface/station parsers, and channel/frequency conversion.
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { Nl80211Attr, Nl80211Cmd, Nl80211IfType } from "./consts_nl80211.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";

/// Convert an IEEE 802.11 center frequency in MHz (2.4 GHz / 5 GHz / 6 GHz) to a channel number.
pub fn freqMhzToChannel(freq_mhz: u32): u32? {
    if (freq_mhz == 2484) return 14;
    if (freq_mhz >= 2412 && freq_mhz <= 2472) {
        if ((freq_mhz - 2407) % 5 != 0) return null;
        return (freq_mhz - 2407) / 5;
    }
    if (freq_mhz >= 5180 && freq_mhz <= 5885) {
        if ((freq_mhz - 5000) % 5 != 0) return null;
        return (freq_mhz - 5000) / 5;
    }
    if (freq_mhz >= 5955 && freq_mhz <= 7115) {
        if ((freq_mhz - 5950) % 5 != 0) return null;
        return (freq_mhz - 5950) / 5;
    }
    return null;
}

/// Convert an IEEE 802.11 channel number and band (24 / 50 / 60) to center frequency in MHz.
pub fn channelToFreqMhz(band: u8, channel: u32): u32? {
    if (band == 24) {
        if (channel == 14) return 2484;
        if (channel >= 1 && channel <= 13) return 2407 + channel * 5;
        return null;
    }
    if (band == 50) {
        if (channel >= 36 && channel <= 177) return 5000 + channel * 5;
        return null;
    }
    if (band == 60) {
        if (channel >= 1 && channel <= 233) return 5950 + channel * 5;
        return null;
    }
    return null;
}

/// Parsed wireless interface descriptor from `NL80211_CMD_NEW_INTERFACE`.
pub struct WlanInterfaceInfo {
    allocator: std.mem.Allocator;
    wiphy: u32 = 0;
    ifindex: u32 = 0;
    ifname: []u8;
    iftype: u32 = 0;
    mac: [6]u8 = [0, 0, 0, 0, 0, 0];
    has_mac: bool = false;
    freq_mhz: u32? = null;
    ssid: ([]u8)?;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.ifname); }
        if (s := _.ssid) {
            unsafe { _.allocator.free(s); }
            _.ssid = null;
        }
    }

    pub fn channel(): u32? {
        const f = _.freq_mhz orelse return null;
        return freqMhzToChannel(f);
    }

    pub static fn parse(allocator: std.mem.Allocator, genl_payload: []const u8): WlanInterfaceInfo! {
        let genl = try Genlmsghdr.deserialize(allocator, genl_payload);
        defer genl.deinit();

        const wiphy = (try genl.attrs.getU32(Nl80211Attr.WIPHY)) orelse 0;
        const ifindex = (try genl.attrs.getU32(Nl80211Attr.IFINDEX)) orelse 0;
        const iftype = (try genl.attrs.getU32(Nl80211Attr.IFTYPE)) orelse 0;
        const freq = try genl.attrs.getU32(Nl80211Attr.WIPHY_FREQ);
        const name_str = genl.attrs.getString(Nl80211Attr.IFNAME) orelse "";

        const name_dup = try unsafe { allocator.dupe(u8, name_str) };
        errdefer { unsafe { allocator.free(name_dup); } }

        let mac: [6]u8 = [0, 0, 0, 0, 0, 0];
        let has_mac = false;
        if (m_attr := genl.attrs.find(Nl80211Attr.MAC)) {
            const mb = m_attr.payloadBytes();
            if (mb.len >= 6) {
                @memcpy(&mac, mb[0..6]);
                has_mac = true;
            }
        }

        let ssid_dup: ([]u8)? = null;
        if (s_attr := genl.attrs.find(Nl80211Attr.SSID)) {
            ssid_dup = try unsafe { allocator.dupe(u8, s_attr.payloadBytes()) };
        }

        return .{
            .allocator = allocator,
            .wiphy = wiphy,
            .ifindex = ifindex,
            .ifname = name_dup,
            .iftype = iftype,
            .mac = mac,
            .has_mac = has_mac,
            .freq_mhz = freq,
            .ssid = ssid_dup,
        };
    }
}

/// Build an `NL80211_CMD_GET_INTERFACE` dump request for the given resolved `nl80211_family_id`.
pub fn buildGetInterfacesDump(allocator: std.mem.Allocator, nl80211_family_id: u16, seq: u32): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, Nl80211Cmd.GET_INTERFACE, 0);
    defer genl.deinit();
    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
    return Nlmsghdr.init(nl80211_family_id, flags, seq, 0, .{ .payload = body });
}

/// Build an `NL80211_CMD_GET_WIPHY` dump request with `NL80211_ATTR_SPLIT_WIPHY_DUMP`.
pub fn buildGetWiphyDump(allocator: std.mem.Allocator, nl80211_family_id: u16, seq: u32): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, Nl80211Cmd.GET_WIPHY, 0);
    defer genl.deinit();
    try genl.attrs.push(try Nlattr.initFlag(allocator, Nl80211Attr.SPLIT_WIPHY_DUMP));
    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
    return Nlmsghdr.init(nl80211_family_id, flags, seq, 0, .{ .payload = body });
}

/// Build an `NL80211_CMD_TRIGGER_SCAN` request for `ifindex` with optional SSIDs.
pub fn buildTriggerScanRequest(
    allocator: std.mem.Allocator,
    nl80211_family_id: u16,
    ifindex: u32,
    ssids: []const []const u8,
    seq: u32,
): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, Nl80211Cmd.TRIGGER_SCAN, 0);
    defer genl.deinit();
    try genl.attrs.pushU32(Nl80211Attr.IFINDEX, ifindex);

    if (ssids.len > 0) {
        let nested = try unsafe { allocator.alloc(Nlattr, ssids.len) };
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                nested[k].deinit();
                k += 1;
            }
            unsafe { allocator.free(nested); }
        }
        let i: usize = 0;
        while (i < ssids.len) {
            nested[i] = try Nlattr.initBytes(allocator, @intCast(i + 1), ssids[i]);
            built += 1;
            i += 1;
        }
        defer {
            let k: usize = 0;
            while (k < built) {
                nested[k].deinit();
                k += 1;
            }
            unsafe { allocator.free(nested); }
        }
        try genl.attrs.push(try Nlattr.initNested(allocator, Nl80211Attr.SCAN_SSIDS, nested));
    }

    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
    return Nlmsghdr.init(nl80211_family_id, flags, seq, 0, .{ .payload = body });
}

/// Build a synthetic `NL80211_CMD_NEW_INTERFACE` message (for tests and mock wireless daemons).
pub fn buildNewInterfaceEvent(
    allocator: std.mem.Allocator,
    nl80211_family_id: u16,
    wiphy: u32,
    ifindex: u32,
    ifname: []const u8,
    iftype: Nl80211IfType,
    freq_mhz: u32,
    mac: [6]u8,
    seq: u32,
): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, Nl80211Cmd.NEW_INTERFACE, 0);
    defer genl.deinit();
    try genl.attrs.pushU32(Nl80211Attr.WIPHY, wiphy);
    try genl.attrs.pushU32(Nl80211Attr.IFINDEX, ifindex);
    try genl.attrs.pushString(Nl80211Attr.IFNAME, ifname);
    try genl.attrs.pushU32(Nl80211Attr.IFTYPE, iftype.raw());
    try genl.attrs.pushU32(Nl80211Attr.WIPHY_FREQ, freq_mhz);
    try genl.attrs.pushBytes(Nl80211Attr.MAC, &mac);
    const body = try genl.toBytes(allocator);
    return Nlmsghdr.init(nl80211_family_id, NlmFFlags.empty(), seq, 0, .{ .payload = body });
}
