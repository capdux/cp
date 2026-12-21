// Audio devices and sound cards (ALSA / PulseAudio / CoreAudio / Win32).
// Ported from systeminformation/lib/audio.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileIntoBuf,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct AudioData {
    pub id: SmallStr = SmallStr.empty(),
    pub name: MedStr = MedStr.empty(),
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub revision: SmallStr = SmallStr.empty(),
    pub driver: SmallStr = SmallStr.empty(),
    pub is_default: bool = false,
    pub channel: SmallStr = SmallStr.empty(),
    pub audio_type: SmallStr = SmallStr.empty(),
    pub in_capable: bool = false,
    pub out_capable: bool = false,
    pub status: SmallStr = SmallStr.empty(),
}

// ============================================================================
// Linux `/proc/asound/cards` & `/proc/asound/pcm` Parsers
// ============================================================================

/// Infers audio device manufacturer from a descriptive card name.
pub fn inferAudioManufacturer(name: []const u8): []const u8 {
    if (containsIgnoreCase(name, "Intel")) return "Intel";
    if (containsIgnoreCase(name, "Realtek")) return "Realtek";
    if (containsIgnoreCase(name, "NVIDIA")) return "NVIDIA";
    if (containsIgnoreCase(name, "AMD") or containsIgnoreCase(name, "ATI")) return "AMD";
    if (containsIgnoreCase(name, "Creative") or containsIgnoreCase(name, "Sound Blaster")) return "Creative";
    if (containsIgnoreCase(name, "Apple")) return "Apple";
    if (containsIgnoreCase(name, "Focusrite")) return "Focusrite";
    if (containsIgnoreCase(name, "Logitech")) return "Logitech";
    if (containsIgnoreCase(name, "Behringer")) return "Behringer";
    if (containsIgnoreCase(name, "Conexant")) return "Conexant";
    if (containsIgnoreCase(name, "Cirrus")) return "Cirrus Logic";
    if (containsIgnoreCase(name, "C-Media")) return "C-Media";
    return "";
}

/// Parses Linux `/proc/asound/cards` text into an allocated slice of `AudioData`.
pub fn parseProcAsoundCards(allocator: std.mem.Allocator, text: []const u8): ![]AudioData {
    let list = std.ArrayListUnmanaged(AudioData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        // Card header lines look like: " 0 [PCH            ]: HDA-Intel - HDA Intel PCH"
        const lbrack = std.mem.indexOfScalar(u8, line, '[') orelse continue;
        const rbrack = std.mem.indexOfScalar(u8, line, ']') orelse continue;
        if (rbrack <= lbrack) continue;

        let item = AudioData{};
        item.id.set(trimSpaces(line[0..lbrack]));
        item.status.set("online");
        item.is_default = list.items.len == 0;
        item.out_capable = true;

        if (colon := std.mem.indexOfScalar(u8, line[rbrack..], ':')) {
            const desc = trimSpaces(line[rbrack + colon + 1 ..]);
            if (dash := std.mem.indexOf(u8, desc, " - ")) {
                item.driver.set(trimSpaces(desc[0..dash]));
                item.name.set(trimSpaces(desc[dash + 3 ..]));
            } else {
                item.name.set(desc);
            }
        } else {
            item.name.set(trimSpaces(line[lbrack + 1 .. rbrack]));
        }

        const mfg = inferAudioManufacturer(item.name.slice());
        if (mfg.len > 0) item.manufacturer.set(mfg);

        if (containsIgnoreCase(item.name.slice(), "HDMI")) {
            item.audio_type.set("HDMI");
        } else if (containsIgnoreCase(item.name.slice(), "USB")) {
            item.audio_type.set("USB");
        } else {
            item.audio_type.set("Speaker");
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Reads live audio devices from Linux `/proc/asound/cards`.
pub fn audio(allocator: std.mem.Allocator): ![]AudioData {
    if (comptime builtin.os.tag == .linux) {
        let buf: [8192]u8 = undefined;
        if (text := readFileIntoBuf("/proc/asound/cards", &buf)) {
            return parseProcAsoundCards(allocator, text);
        }
    }
    return unsafe { allocator.alloc(AudioData, 0) };
}

/// Parses Windows `Win32_SoundDevice` key-value blocks into `AudioData`.
pub fn parseWindowsAudio(allocator: std.mem.Allocator, text: []const u8): ![]AudioData {
    let list = std.ArrayListUnmanaged(AudioData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const name = getValue(block, "Name", ':', true, false);
        if (name.len == 0) continue;

        let item = AudioData{};
        item.name.set(name);
        item.id.set(getValue(block, "DeviceID", ':', true, false));
        item.manufacturer.set(getValue(block, "Manufacturer", ':', true, false));
        item.status.set(getValue(block, "Status", ':', true, false));
        item.out_capable = true;
        item.is_default = list.items.len == 0;
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}
