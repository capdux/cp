// Apple Mac model identifier database and macOS `system_profiler` suite parsers.
// Ported from systeminformation/lib/system.js, memory.js, audio.js, usb.js, printer.js, wifi.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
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
import { MemLayoutData } from "./memory.cp";
import { AudioData } from "./audio.cp";
import { UsbData } from "./usb.cp";
import { PrinterData } from "./printer.cp";
import { WifiNetworkData, wifiChannelToFrequency, wifiDbmToQuality } from "./wifi.cp";

// ============================================================================
// Apple Hardware Model Identifier -> Marketing Name Database
// ============================================================================

pub struct AppleModelEntry {
    pub identifier: []const u8,
    pub marketing_name: []const u8,
    pub family: []const u8,
    pub year: u16,
    pub apple_silicon: bool,
}

pub const APPLE_MODELS: []const AppleModelEntry = &.{
    // MacBook Air
    .{ .identifier = "MacBookAir7,1", .marketing_name = "MacBook Air (11-inch, Early 2015)", .family = "MacBook Air", .year = 2015, .apple_silicon = false },
    .{ .identifier = "MacBookAir7,2", .marketing_name = "MacBook Air (13-inch, Early 2015 / 2017)", .family = "MacBook Air", .year = 2015, .apple_silicon = false },
    .{ .identifier = "MacBookAir8,1", .marketing_name = "MacBook Air (Retina, 13-inch, 2018)", .family = "MacBook Air", .year = 2018, .apple_silicon = false },
    .{ .identifier = "MacBookAir8,2", .marketing_name = "MacBook Air (Retina, 13-inch, 2019)", .family = "MacBook Air", .year = 2019, .apple_silicon = false },
    .{ .identifier = "MacBookAir9,1", .marketing_name = "MacBook Air (Retina, 13-inch, 2020)", .family = "MacBook Air", .year = 2020, .apple_silicon = false },
    .{ .identifier = "MacBookAir10,1", .marketing_name = "MacBook Air (M1, 2020)", .family = "MacBook Air", .year = 2020, .apple_silicon = true },
    .{ .identifier = "Mac14,2", .marketing_name = "MacBook Air (M2, 13-inch, 2022)", .family = "MacBook Air", .year = 2022, .apple_silicon = true },
    .{ .identifier = "Mac14,15", .marketing_name = "MacBook Air (M2, 15-inch, 2023)", .family = "MacBook Air", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac15,12", .marketing_name = "MacBook Air (M3, 13-inch, 2024)", .family = "MacBook Air", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac15,13", .marketing_name = "MacBook Air (M3, 15-inch, 2024)", .family = "MacBook Air", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac16,12", .marketing_name = "MacBook Air (M4, 13-inch, 2025)", .family = "MacBook Air", .year = 2025, .apple_silicon = true },
    .{ .identifier = "Mac16,13", .marketing_name = "MacBook Air (M4, 15-inch, 2025)", .family = "MacBook Air", .year = 2025, .apple_silicon = true },
    // MacBook Pro
    .{ .identifier = "MacBookPro11,4", .marketing_name = "MacBook Pro (Retina, 15-inch, Mid 2015)", .family = "MacBook Pro", .year = 2015, .apple_silicon = false },
    .{ .identifier = "MacBookPro11,5", .marketing_name = "MacBook Pro (Retina, 15-inch, Mid 2015)", .family = "MacBook Pro", .year = 2015, .apple_silicon = false },
    .{ .identifier = "MacBookPro13,1", .marketing_name = "MacBook Pro (13-inch, 2016, Two TBT3)", .family = "MacBook Pro", .year = 2016, .apple_silicon = false },
    .{ .identifier = "MacBookPro13,2", .marketing_name = "MacBook Pro (13-inch, 2016, Four TBT3)", .family = "MacBook Pro", .year = 2016, .apple_silicon = false },
    .{ .identifier = "MacBookPro13,3", .marketing_name = "MacBook Pro (15-inch, 2016)", .family = "MacBook Pro", .year = 2016, .apple_silicon = false },
    .{ .identifier = "MacBookPro14,1", .marketing_name = "MacBook Pro (13-inch, 2017, Two TBT3)", .family = "MacBook Pro", .year = 2017, .apple_silicon = false },
    .{ .identifier = "MacBookPro14,2", .marketing_name = "MacBook Pro (13-inch, 2017, Four TBT3)", .family = "MacBook Pro", .year = 2017, .apple_silicon = false },
    .{ .identifier = "MacBookPro14,3", .marketing_name = "MacBook Pro (15-inch, 2017)", .family = "MacBook Pro", .year = 2017, .apple_silicon = false },
    .{ .identifier = "MacBookPro15,1", .marketing_name = "MacBook Pro (15-inch, 2018 / 2019)", .family = "MacBook Pro", .year = 2018, .apple_silicon = false },
    .{ .identifier = "MacBookPro15,2", .marketing_name = "MacBook Pro (13-inch, 2018 / 2019)", .family = "MacBook Pro", .year = 2018, .apple_silicon = false },
    .{ .identifier = "MacBookPro15,3", .marketing_name = "MacBook Pro (15-inch, 2019)", .family = "MacBook Pro", .year = 2019, .apple_silicon = false },
    .{ .identifier = "MacBookPro15,4", .marketing_name = "MacBook Pro (13-inch, 2019, Two TBT3)", .family = "MacBook Pro", .year = 2019, .apple_silicon = false },
    .{ .identifier = "MacBookPro16,1", .marketing_name = "MacBook Pro (16-inch, 2019)", .family = "MacBook Pro", .year = 2019, .apple_silicon = false },
    .{ .identifier = "MacBookPro16,2", .marketing_name = "MacBook Pro (13-inch, 2020, Four TBT3)", .family = "MacBook Pro", .year = 2020, .apple_silicon = false },
    .{ .identifier = "MacBookPro16,3", .marketing_name = "MacBook Pro (13-inch, 2020, Two TBT3)", .family = "MacBook Pro", .year = 2020, .apple_silicon = false },
    .{ .identifier = "MacBookPro16,4", .marketing_name = "MacBook Pro (16-inch, 2019, 5600M)", .family = "MacBook Pro", .year = 2020, .apple_silicon = false },
    .{ .identifier = "MacBookPro17,1", .marketing_name = "MacBook Pro (13-inch, M1, 2020)", .family = "MacBook Pro", .year = 2020, .apple_silicon = true },
    .{ .identifier = "MacBookPro18,1", .marketing_name = "MacBook Pro (16-inch, M1 Pro, 2021)", .family = "MacBook Pro", .year = 2021, .apple_silicon = true },
    .{ .identifier = "MacBookPro18,2", .marketing_name = "MacBook Pro (16-inch, M1 Max, 2021)", .family = "MacBook Pro", .year = 2021, .apple_silicon = true },
    .{ .identifier = "MacBookPro18,3", .marketing_name = "MacBook Pro (14-inch, M1 Pro, 2021)", .family = "MacBook Pro", .year = 2021, .apple_silicon = true },
    .{ .identifier = "MacBookPro18,4", .marketing_name = "MacBook Pro (14-inch, M1 Max, 2021)", .family = "MacBook Pro", .year = 2021, .apple_silicon = true },
    .{ .identifier = "Mac14,7", .marketing_name = "MacBook Pro (13-inch, M2, 2022)", .family = "MacBook Pro", .year = 2022, .apple_silicon = true },
    .{ .identifier = "Mac14,5", .marketing_name = "MacBook Pro (14-inch, M2 Max, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac14,6", .marketing_name = "MacBook Pro (16-inch, M2 Max, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac14,9", .marketing_name = "MacBook Pro (14-inch, M2 Pro, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac14,10", .marketing_name = "MacBook Pro (16-inch, M2 Pro, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac15,3", .marketing_name = "MacBook Pro (14-inch, M3, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac15,6", .marketing_name = "MacBook Pro (14-inch, M3 Pro, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac15,7", .marketing_name = "MacBook Pro (16-inch, M3 Pro, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac15,8", .marketing_name = "MacBook Pro (14-inch, M3 Max, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac15,9", .marketing_name = "MacBook Pro (16-inch, M3 Max, 2023)", .family = "MacBook Pro", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac16,1", .marketing_name = "MacBook Pro (14-inch, M4, 2024)", .family = "MacBook Pro", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac16,5", .marketing_name = "MacBook Pro (16-inch, M4 Max, 2024)", .family = "MacBook Pro", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac16,6", .marketing_name = "MacBook Pro (14-inch, M4 Max, 2024)", .family = "MacBook Pro", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac16,7", .marketing_name = "MacBook Pro (16-inch, M4 Pro, 2024)", .family = "MacBook Pro", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac16,8", .marketing_name = "MacBook Pro (14-inch, M4 Pro, 2024)", .family = "MacBook Pro", .year = 2024, .apple_silicon = true },
    // Mac mini, Mac Studio, iMac, Mac Pro
    .{ .identifier = "Macmini8,1", .marketing_name = "Mac mini (2018)", .family = "Mac mini", .year = 2018, .apple_silicon = false },
    .{ .identifier = "Macmini9,1", .marketing_name = "Mac mini (M1, 2020)", .family = "Mac mini", .year = 2020, .apple_silicon = true },
    .{ .identifier = "Mac14,3", .marketing_name = "Mac mini (M2, 2023)", .family = "Mac mini", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac14,12", .marketing_name = "Mac mini (M2 Pro, 2023)", .family = "Mac mini", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac16,10", .marketing_name = "Mac mini (M4, 2024)", .family = "Mac mini", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac16,11", .marketing_name = "Mac mini (M4 Pro, 2024)", .family = "Mac mini", .year = 2024, .apple_silicon = true },
    .{ .identifier = "Mac13,1", .marketing_name = "Mac Studio (M1 Max, 2022)", .family = "Mac Studio", .year = 2022, .apple_silicon = true },
    .{ .identifier = "Mac13,2", .marketing_name = "Mac Studio (M1 Ultra, 2022)", .family = "Mac Studio", .year = 2022, .apple_silicon = true },
    .{ .identifier = "Mac14,13", .marketing_name = "Mac Studio (M2 Max, 2023)", .family = "Mac Studio", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac14,14", .marketing_name = "Mac Studio (M2 Ultra, 2023)", .family = "Mac Studio", .year = 2023, .apple_silicon = true },
    .{ .identifier = "iMac20,1", .marketing_name = "iMac (Retina 5K, 27-inch, 2020)", .family = "iMac", .year = 2020, .apple_silicon = false },
    .{ .identifier = "iMac21,1", .marketing_name = "iMac (24-inch, M1, 2021)", .family = "iMac", .year = 2021, .apple_silicon = true },
    .{ .identifier = "Mac15,4", .marketing_name = "iMac (24-inch, M3, 2023)", .family = "iMac", .year = 2023, .apple_silicon = true },
    .{ .identifier = "Mac16,2", .marketing_name = "iMac (24-inch, M4, 2024)", .family = "iMac", .year = 2024, .apple_silicon = true },
    .{ .identifier = "MacPro7,1", .marketing_name = "Mac Pro (2019)", .family = "Mac Pro", .year = 2019, .apple_silicon = false },
    .{ .identifier = "Mac14,8", .marketing_name = "Mac Pro (M2 Ultra, 2023)", .family = "Mac Pro", .year = 2023, .apple_silicon = true },
};

/// Looks up an Apple hardware model by its Model Identifier (e.g. `MacBookPro18,1`).
pub fn lookupAppleModel(identifier: []const u8): AppleModelEntry? {
    for (entry of APPLE_MODELS) {
        if (eqlIgnoreCase(entry.identifier, identifier)) return entry;
    }
    return null;
}

// ============================================================================
// macOS `system_profiler` Suite Parsers
// ============================================================================

/// Parses macOS `system_profiler SPMemoryDataType` output into `MemLayoutData`.
pub fn parseMacosMemoryLayout(allocator: std.mem.Allocator, text: []const u8): ![]MemLayoutData {
    let list = std.ArrayListUnmanaged(MemLayoutData).empty;
    errdefer list.deinit(allocator);

    let current = MemLayoutData{};
    let active = false;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;

        if (startsWithIgnoreCase(line, "BANK ") or startsWithIgnoreCase(line, "DIMM")) {
            if (active and current.size > 0) list.append(allocator, current)?;
            current = MemLayoutData{};
            active = true;
            current.bank.set(std.mem.trimEnd(u8, line, ":"));
            continue;
        }
        // Apple Silicon unified memory block: "Memory:" with "Memory: 32 GB"
        if (startsWithIgnoreCase(line, "Memory:") and !active) {
            const val = trimSpaces(line[7..]);
            if (val.len > 0) {
                let uni = MemLayoutData{};
                uni.size = parseHumanSize(val);
                uni.bank.set("Unified");
                uni.manufacturer.set("Apple");
                if (uni.size > 0) {
                    current = uni;
                    active = true;
                }
            }
            continue;
        }
        if (!active) continue;

        if (startsWithIgnoreCase(line, "Size:")) {
            current.size = parseHumanSize(trimSpaces(line[5..]));
        } else if (startsWithIgnoreCase(line, "Type:")) {
            current.mem_type.set(trimSpaces(line[5..]));
        } else if (startsWithIgnoreCase(line, "Speed:")) {
            current.clock_speed = toU32(trimSpaces(line[6..]), 0);
        } else if (startsWithIgnoreCase(line, "Manufacturer:")) {
            current.manufacturer.set(trimSpaces(line[13..]));
        } else if (startsWithIgnoreCase(line, "Part Number:")) {
            current.part_num.set(trimSpaces(line[12..]));
        } else if (startsWithIgnoreCase(line, "Serial Number:")) {
            current.serial_num.set(trimSpaces(line[14..]));
        }
    }
    if (active and current.size > 0) list.append(allocator, current)?;
    return list.toOwnedSlice(allocator);
}

/// Parses macOS `system_profiler SPAudioDataType` output into `AudioData`.
pub fn parseMacosAudioDevices(allocator: std.mem.Allocator, text: []const u8): ![]AudioData {
    let list = std.ArrayListUnmanaged(AudioData).empty;
    errdefer list.deinit(allocator);

    let current = AudioData{};
    let active = false;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (std.mem.endsWith(u8, line, ":") and !startsWithIgnoreCase(line, "Audio:") and !startsWithIgnoreCase(line, "Devices:")) {
            if (active and !current.name.isEmpty()) list.append(allocator, current)?;
            current = AudioData{};
            active = true;
            current.name.set(std.mem.trimEnd(u8, line, ":"));
            current.status.set("online");
            continue;
        }
        if (!active) continue;

        if (startsWithIgnoreCase(line, "Default Output Device:")) {
            current.is_default = containsIgnoreCase(line, "Yes");
            current.out_capable = true;
        } else if (startsWithIgnoreCase(line, "Output Channels:")) {
            current.out_capable = toU32(trimSpaces(line[16..]), 0) > 0;
        } else if (startsWithIgnoreCase(line, "Input Channels:")) {
            current.in_capable = toU32(trimSpaces(line[15..]), 0) > 0;
        } else if (startsWithIgnoreCase(line, "Manufacturer:")) {
            current.manufacturer.set(trimSpaces(line[13..]));
        } else if (startsWithIgnoreCase(line, "Transport:")) {
            current.audio_type.set(trimSpaces(line[10..]));
        }
    }
    if (active and !current.name.isEmpty()) list.append(allocator, current)?;
    return list.toOwnedSlice(allocator);
}

/// Parses macOS `system_profiler SPPrintersDataType` output into `PrinterData`.
pub fn parseMacosPrinters(allocator: std.mem.Allocator, text: []const u8): ![]PrinterData {
    let list = std.ArrayListUnmanaged(PrinterData).empty;
    errdefer list.deinit(allocator);

    let current = PrinterData{};
    let active = false;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (std.mem.endsWith(u8, line, ":") and !startsWithIgnoreCase(line, "Printers:")) {
            if (active and !current.name.isEmpty()) list.append(allocator, current)?;
            current = PrinterData{};
            active = true;
            const pname = std.mem.trimEnd(u8, line, ":");
            current.name.set(pname);
            current.id.set(pname);
            continue;
        }
        if (!active) continue;

        if (startsWithIgnoreCase(line, "Status:")) {
            current.status.set(trimSpaces(line[7..]));
        } else if (startsWithIgnoreCase(line, "URI:")) {
            current.uri.set(trimSpaces(line[4..]));
        } else if (startsWithIgnoreCase(line, "PPD:")) {
            current.model.set(trimSpaces(line[4..]));
        } else if (startsWithIgnoreCase(line, "Default:")) {
            current.is_default = containsIgnoreCase(line, "Yes");
        } else if (startsWithIgnoreCase(line, "Shared:")) {
            current.shared = containsIgnoreCase(line, "Yes");
        }
    }
    if (active and !current.name.isEmpty()) list.append(allocator, current)?;
    return list.toOwnedSlice(allocator);
}

/// Parses macOS `airport -s` Wi-Fi scan lines into `WifiNetworkData`.
pub fn parseMacosAirportScan(allocator: std.mem.Allocator, text: []const u8): ![]WifiNetworkData {
    let list = std.ArrayListUnmanaged(WifiNetworkData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (containsIgnoreCase(line, "BSSID")) continue;
        }
        // Locate BSSID pattern xx:xx:xx:xx:xx:xx
        let bssid_pos: usize? = null;
        let i: usize = 0;
        while (i + 17 <= line.len) : (i += 1) {
            if (line[i + 2] == ':' and line[i + 5] == ':' and line[i + 8] == ':' and line[i + 11] == ':' and line[i + 14] == ':') {
                bssid_pos = i;
                break;
            }
        }
        const bp = bssid_pos orelse continue;
        let item = WifiNetworkData{};
        item.ssid.set(trimSpaces(line[0..bp]));
        item.bssid.set(line[bp .. bp + 17]);
        const rest = trimSpaces(line[bp + 17 ..]);
        let r_it = std.mem.tokenizeAny(u8, rest, " \t");
        if (rssi_s := r_it.next()) {
            item.signal_level = toInt(rssi_s);
            item.quality = wifiDbmToQuality(item.signal_level);
        }
        if (chan_s := r_it.next()) {
            item.channel = toU32(chan_s, 0);
            item.frequency = wifiChannelToFrequency(item.channel);
        }
        // Skip HT and CC columns
        * = r_it.next();
        * = r_it.next();
        if (sec := r_it.next()) {
            item.security.set(sec);
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}
