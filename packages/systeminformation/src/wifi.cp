// Wi-Fi networks, interfaces, and active connections.
// Ported from systeminformation/lib/wifi.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileIntoBuf,
    readFileTrimmedBuf,
    listDirNamesAlloc,
    freeStringSlice,
    joinPath3Buf,
    pathExists,
    getValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toInt,
    toU32,
    toFloat,
    roundTo,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct WifiNetworkData {
    pub ssid: SmallStr = SmallStr.empty(),
    pub bssid: SmallStr = SmallStr.empty(),
    pub mode: SmallStr = SmallStr.empty(),
    pub channel: u32 = 0,
    pub frequency: u32 = 0,
    pub signal_level: i32 = 0,
    pub quality: u32 = 0,
    pub security: SmallStr = SmallStr.empty(),
    pub wpa_flags: SmallStr = SmallStr.empty(),
    pub rsn_flags: SmallStr = SmallStr.empty(),
}

pub struct WifiInterfaceData {
    pub id: SmallStr = SmallStr.empty(),
    pub iface: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub vendor: SmallStr = SmallStr.empty(),
    pub mac: SmallStr = SmallStr.empty(),
}

pub struct WifiConnectionData {
    pub id: SmallStr = SmallStr.empty(),
    pub iface: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub ssid: SmallStr = SmallStr.empty(),
    pub bssid: SmallStr = SmallStr.empty(),
    pub mode: SmallStr = SmallStr.empty(),
    pub channel: u32 = 0,
    pub frequency: u32 = 0,
    pub wifi_type: SmallStr = SmallStr.empty(),
    pub security: SmallStr = SmallStr.empty(),
    pub signal_level: i32 = 0,
    pub quality: u32 = 0,
    pub tx_rate: f64 = 0.0,
}

// ============================================================================
// Frequency <-> Channel & dBm <-> Quality Conversion Helpers
// ============================================================================

/// Converts Wi-Fi center frequency (MHz) to 802.11 channel number (2.4 GHz, 5 GHz, 6 GHz).
pub fn wifiFrequencyToChannel(freq_mhz: u32): u32 {
    if (freq_mhz == 2484) return 14;
    if (freq_mhz >= 2412 and freq_mhz <= 2472) {
        return (freq_mhz - 2407) / 5;
    }
    if (freq_mhz >= 5180 and freq_mhz <= 5885) {
        return (freq_mhz - 5000) / 5;
    }
    if (freq_mhz >= 5955 and freq_mhz <= 7115) {
        return (freq_mhz - 5950) / 5;
    }
    return 0;
}

/// Converts 802.11 channel number to center frequency (MHz).
pub fn wifiChannelToFrequency(channel: u32): u32 {
    if (channel == 14) return 2484;
    if (channel >= 1 and channel <= 13) return 2407 + channel * 5;
    if (channel >= 32 and channel <= 177) return 5000 + channel * 5;
    return 0;
}

/// Converts RSSI signal level in dBm (e.g. -100..-50) to quality percentage (0..100).
pub fn wifiDbmToQuality(dbm: i32): u32 {
    if (dbm <= -100) return 0;
    if (dbm >= -50) return 100;
    return @intCast(2 * (dbm + 100));
}

/// Converts quality percentage (0..100) to estimated RSSI dBm (-100..-50).
pub fn wifiQualityToDbm(quality: u32): i32 {
    const q: i32 = @intCast(@min(quality, 100));
    return @divTrunc(q, 2) - 100;
}

// ============================================================================
// Linux `/proc/net/wireless` & `/sys/class/net/*/wireless` Readers
// ============================================================================

/// Parses Linux `/proc/net/wireless` text into active `WifiConnectionData` entries.
pub fn parseProcNetWireless(allocator: std.mem.Allocator, text: []const u8): ![]WifiConnectionData {
    let list = std.ArrayListUnmanaged(WifiConnectionData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const iface = trimSpaces(line[0..colon]);
        if (iface.len == 0 or containsIgnoreCase(iface, "|")) continue;

        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line[colon + 1 ..], &toks);
        if (n < 4) continue;

        let item = WifiConnectionData{};
        item.id.set(iface);
        item.iface.set(iface);
        const link_q = toFloat(toks[1], 0.0);
        const level = toInt(toks[2]);
        item.signal_level = if (level > 0) level - 256 else level;
        item.quality = if (link_q > 0.0 and link_q <= 70.0)
            @intFromFloat(@round(link_q * 100.0 / 70.0))
        else
            wifiDbmToQuality(item.signal_level);
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Scans Linux `/sys/class/net/*` for wireless interfaces (containing `wireless/` or `phy80211/`).
pub fn wifiInterfaces(allocator: std.mem.Allocator): ![]WifiInterfaceData {
    let list = std.ArrayListUnmanaged(WifiInterfaceData).empty;
    errdefer list.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        const names = listDirNamesAlloc(allocator, "/sys/class/net") catch return list.toOwnedSlice(allocator);
        defer freeStringSlice(allocator, names);

        for (ifname of names) {
            let pbuf: [256]u8 = undefined;
            const wpath = joinPath3Buf("/sys/class/net", ifname, "wireless", &pbuf) orelse continue;
            const phy_path = joinPath3Buf("/sys/class/net", ifname, "phy80211", &pbuf) orelse continue;
            if (!pathExists(wpath) and !pathExists(phy_path)) continue;

            let item = WifiInterfaceData{};
            item.id.set(ifname);
            item.iface.set(ifname);
            let vbuf: [128]u8 = undefined;
            if (mp := joinPath3Buf("/sys/class/net", ifname, "address", &pbuf)) {
                if (v := readFileTrimmedBuf(mp, &vbuf)) item.mac.set(v);
            }
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

/// Reads active Wi-Fi connections from Linux `/proc/net/wireless`.
pub fn wifiConnections(allocator: std.mem.Allocator): ![]WifiConnectionData {
    if (comptime builtin.os.tag == .linux) {
        let buf: [8192]u8 = undefined;
        if (text := readFileIntoBuf("/proc/net/wireless", &buf)) {
            return parseProcNetWireless(allocator, text);
        }
    }
    return unsafe { allocator.alloc(WifiConnectionData, 0) };
}

/// Returns scanned Wi-Fi networks (empty without active scan privilege; use `parseNmcliWifi` / `parseNetshWifi`).
pub fn wifiNetworks(allocator: std.mem.Allocator): ![]WifiNetworkData {
    return unsafe { allocator.alloc(WifiNetworkData, 0) };
}

// ============================================================================
// Cross-platform Parsers (`nmcli`, `iw`, `netsh wlan`)
// ============================================================================

/// Parses `nmcli -t -f SSID,BSSID,MODE,CHAN,FREQ,SIGNAL,SECURITY dev wifi` colon-delimited output.
pub fn parseNmcliWifi(allocator: std.mem.Allocator, text: []const u8): ![]WifiNetworkData {
    let list = std.ArrayListUnmanaged(WifiNetworkData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        // Split on unescaped ':'
        let fields: [8][]const u8 = undefined;
        let fcount: usize = 0;
        let start: usize = 0;
        let i: usize = 0;
        while (i < line.len and fcount < 7) : (i += 1) {
            if (line[i] == ':' and (i == 0 or line[i - 1] != '\\')) {
                fields[fcount] = line[start..i];
                fcount += 1;
                start = i + 1;
            }
        }
        if (fcount < 8) {
            fields[fcount] = line[start..];
            fcount += 1;
        }
        if (fcount < 7) continue;

        let item = WifiNetworkData{};
        item.ssid.set(fields[0]);
        item.bssid.set(fields[1]);
        item.mode.set(fields[2]);
        item.channel = toU32(fields[3], 0);
        item.frequency = toU32(fields[4], wifiChannelToFrequency(item.channel));
        item.quality = toU32(fields[5], 0);
        item.signal_level = wifiQualityToDbm(item.quality);
        item.security.set(fields[6]);
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Windows `netsh wlan show interfaces` output into `WifiConnectionData`.
pub fn parseNetshWifiConnection(text: []const u8): WifiConnectionData {
    let item = WifiConnectionData{};
    item.iface.set(getValue(text, "Name", ':', true, false));
    item.id = item.iface;
    item.model.set(getValue(text, "Description", ':', true, false));
    item.ssid.set(getValue(text, "SSID", ':', true, false));
    item.bssid.set(getValue(text, "BSSID", ':', true, false));
    item.wifi_type.set(getValue(text, "Radio type", ':', true, false));
    item.security.set(getValue(text, "Authentication", ':', true, false));
    item.channel = toU32(getValue(text, "Channel", ':', true, false), 0);
    item.frequency = wifiChannelToFrequency(item.channel);
    item.quality = toU32(getValue(text, "Signal", ':', true, false), 0);
    item.signal_level = wifiQualityToDbm(item.quality);
    item.tx_rate = roundTo(toFloat(getValue(text, "Transmit rate", ':', true, true), 0.0), 1);
    return item;
}
