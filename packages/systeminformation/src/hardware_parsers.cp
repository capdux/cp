// Extended cross-platform hardware & peripheral parsers:
// `iw` / `iwlist` Wi-Fi, `pactl` / `aplay` Audio, `upower` / `acpi` Battery,
// macOS `system_profiler` suites, and Docker CLI fallback parsers.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toInt,
    toU32,
    toU64,
    toFloat,
    roundTo,
    parseHumanSize,
} from "./util.cp";
import { WifiNetworkData, WifiConnectionData, wifiFrequencyToChannel, wifiDbmToQuality } from "./wifi.cp";
import { AudioData, inferAudioManufacturer } from "./audio.cp";
import { BatteryData } from "./battery.cp";
import { DockerContainerData, DockerContainerStatsData } from "./docker.cp";

// ============================================================================
// Linux `iw dev <iface> link` & `iw dev <iface> scan` Wi-Fi Parsers
// ============================================================================

/// Parses Linux `iw dev <iface> link` output into `WifiConnectionData`.
pub fn parseIwDevLink(iface: []const u8, text: []const u8): WifiConnectionData {
    let item = WifiConnectionData{};
    item.id.set(iface);
    item.iface.set(iface);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (startsWithIgnoreCase(line, "Connected to ")) {
            let toks: [4][]const u8 = undefined;
            if (splitWhitespace(line[13..], &toks) >= 1) {
                item.bssid.set(toks[0]);
            }
        } else if (startsWithIgnoreCase(line, "SSID:")) {
            item.ssid.set(trimSpaces(line[5..]));
        } else if (startsWithIgnoreCase(line, "freq:")) {
            item.frequency = toU32(trimSpaces(line[5..]), 0);
            item.channel = wifiFrequencyToChannel(item.frequency);
        } else if (startsWithIgnoreCase(line, "signal:")) {
            item.signal_level = toInt(trimSpaces(line[7..]));
            item.quality = wifiDbmToQuality(item.signal_level);
        } else if (startsWithIgnoreCase(line, "tx bitrate:")) {
            item.tx_rate = roundTo(toFloat(trimSpaces(line[11..]), 0.0), 1);
        }
    }
    return item;
}

/// Parses Linux `iw dev <iface> scan` output into `WifiNetworkData` list.
pub fn parseIwDevScan(allocator: std.mem.Allocator, text: []const u8): ![]WifiNetworkData {
    let list = std.ArrayListUnmanaged(WifiNetworkData).empty;
    errdefer list.deinit(allocator);

    let current = WifiNetworkData{};
    let has_current = false;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;

        if (startsWithIgnoreCase(line, "BSS ")) {
            if (has_current) list.append(allocator, current)?;
            current = WifiNetworkData{};
            has_current = true;
            const after = line[4..];
            const end = std.mem.indexOfAny(u8, after, " (") orelse after.len;
            current.bssid.set(after[0..end]);
            current.mode.set("Infra");
            continue;
        }
        if (!has_current) continue;

        if (startsWithIgnoreCase(line, "SSID:")) {
            current.ssid.set(trimSpaces(line[5..]));
        } else if (startsWithIgnoreCase(line, "freq:")) {
            current.frequency = toU32(trimSpaces(line[5..]), 0);
            current.channel = wifiFrequencyToChannel(current.frequency);
        } else if (startsWithIgnoreCase(line, "signal:")) {
            current.signal_level = toInt(trimSpaces(line[7..]));
            current.quality = wifiDbmToQuality(current.signal_level);
        } else if (startsWithIgnoreCase(line, "RSN:")) {
            current.security.set("WPA2");
        } else if (startsWithIgnoreCase(line, "WPA:")) {
            if (current.security.isEmpty()) current.security.set("WPA");
        }
    }
    if (has_current) list.append(allocator, current)?;
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Linux `aplay -l` & `pactl list short sinks` Audio Parsers
// ============================================================================

/// Parses Linux `aplay -l` playback hardware device list into `AudioData`.
pub fn parseAplayList(allocator: std.mem.Allocator, text: []const u8): ![]AudioData {
    let list = std.ArrayListUnmanaged(AudioData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (!startsWithIgnoreCase(line, "card ")) continue;
        // Format: card 0: PCH [HDA Intel PCH], device 0: ALC892 Analog [ALC892 Analog]
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        let item = AudioData{};
        item.id.set(trimSpaces(line[5..colon]));
        item.out_capable = true;
        item.status.set("online");
        item.is_default = list.items.len == 0;

        if (lb := std.mem.indexOfScalar(u8, line[colon..], '[')) {
            const start = colon + lb + 1;
            if (rb := std.mem.indexOfScalar(u8, line[start..], ']')) {
                item.name.set(line[start .. start + rb]);
            }
        }
        const mfg = inferAudioManufacturer(item.name.slice());
        if (mfg.len > 0) item.manufacturer.set(mfg);
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses PulseAudio/PipeWire `pactl list short sinks` output into `AudioData`.
pub fn parsePactlShortSinks(allocator: std.mem.Allocator, text: []const u8): ![]AudioData {
    let list = std.ArrayListUnmanaged(AudioData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 5) continue;

        let item = AudioData{};
        item.id.set(toks[0]);
        item.name.set(toks[1]);
        item.driver.set(toks[2]);
        item.status.set(toks[n - 1]);
        item.out_capable = true;
        item.is_default = list.items.len == 0;
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Linux `upower -i` Battery Parser
// ============================================================================

/// Parses Linux `upower -i /org/freedesktop/UPower/devices/battery_BAT0` output into `BatteryData`.
pub fn parseUpowerBattery(text: []const u8): BatteryData {
    let b = BatteryData{};
    const present = getValue(text, "present", ':', true, false);
    if (!eqlIgnoreCase(present, "yes")) return b;

    b.has_battery = true;
    b.capacity_unit.set("mWh");
    const state = getValue(text, "state", ':', true, false);
    b.is_charging = eqlIgnoreCase(state, "charging");
    b.ac_connected = b.is_charging or eqlIgnoreCase(state, "fully-charged");

    b.percent = roundTo(toFloat(getValue(text, "percentage", ':', true, false), 0.0), 1);
    b.voltage = roundTo(toFloat(getValue(text, "voltage", ':', true, false), 0.0), 2);
    b.cycle_count = toU32(getValue(text, "charge-cycles", ':', true, false), 0);

    const e_design = toFloat(getValue(text, "energy-full-design", ':', true, false), 0.0);
    const e_full = toFloat(getValue(text, "energy-full", ':', true, false), 0.0);
    const e_now = toFloat(getValue(text, "energy", ':', true, false), 0.0);
    if (e_design > 0.0) b.designed_capacity = @intFromFloat(@round(e_design * 1000.0));
    if (e_full > 0.0) b.max_capacity = @intFromFloat(@round(e_full * 1000.0));
    if (e_now > 0.0) b.current_capacity = @intFromFloat(@round(e_now * 1000.0));

    b.bat_type.set(getValue(text, "technology", ':', true, false));
    b.manufacturer.set(getValue(text, "vendor", ':', true, false));
    b.model.set(getValue(text, "model", ':', true, false));
    b.serial.set(getValue(text, "serial", ':', true, false));
    return b;
}

// ============================================================================
// Docker CLI Tab-Separated Fallback Parsers (`docker ps`, `docker stats`)
// ============================================================================

/// Parses `docker ps --format "{{.ID}}\t{{.Names}}\t{{.Image}}\t{{.State}}\t{{.Status}}"` output.
pub fn parseDockerPsTsv(allocator: std.mem.Allocator, text: []const u8): ![]DockerContainerData {
    let list = std.ArrayListUnmanaged(DockerContainerData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = std.mem.trimEnd(u8, raw, "\r");
        if (line.len == 0) continue;
        let parts: [6][]const u8 = undefined;
        let pcount: usize = 0;
        let pit = std.mem.splitScalar(u8, line, '\t');
        while (p := pit.next()) {
            if (pcount >= parts.len) break;
            parts[pcount] = trimSpaces(p);
            pcount += 1;
        }
        if (pcount < 5) continue;

        let c = DockerContainerData{};
        c.id.set(parts[0]);
        c.name.set(parts[1]);
        c.image.set(parts[2]);
        c.state.set(parts[3]);
        c.status.set(parts[4]);
        list.append(allocator, c)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses `docker stats --no-stream --format "{{.ID}}\t{{.CPUPerc}}\t{{.MemUsage}}\t{{.MemPerc}}\t{{.PIDs}}"` output.
pub fn parseDockerStatsTsv(allocator: std.mem.Allocator, text: []const u8): ![]DockerContainerStatsData {
    let list = std.ArrayListUnmanaged(DockerContainerStatsData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = std.mem.trimEnd(u8, raw, "\r");
        if (line.len == 0) continue;
        let parts: [6][]const u8 = undefined;
        let pcount: usize = 0;
        let pit = std.mem.splitScalar(u8, line, '\t');
        while (p := pit.next()) {
            if (pcount >= parts.len) break;
            parts[pcount] = trimSpaces(p);
            pcount += 1;
        }
        if (pcount < 5) continue;

        let st = DockerContainerStatsData{};
        st.id.set(parts[0]);
        st.cpu_percent = roundTo(toFloat(parts[1], 0.0), 2);
        if (slash := std.mem.indexOfScalar(u8, parts[2], '/')) {
            st.mem_usage = parseHumanSize(parts[2][0..slash]);
            st.mem_limit = parseHumanSize(parts[2][slash + 1 ..]);
        }
        st.mem_percent = roundTo(toFloat(parts[3], 0.0), 2);
        st.pids = toU32(parts[4], 0);
        list.append(allocator, st)?;
    }
    return list.toOwnedSlice(allocator);
}
