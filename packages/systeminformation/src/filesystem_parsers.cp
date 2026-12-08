// Extended filesystem, storage, RAID, ZFS, NVMe, and cross-platform disk parsers.
// Ported from systeminformation/lib/filesystem.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    splitWhitespace,
    stripQuotes,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
    toU64,
    toFloat,
    roundTo,
    parseHumanSize,
} from "./util.cp";
import { BlockDevicesData, DiskLayoutData, FsSizeData } from "./filesystem.cp";

// ============================================================================
// `lsblk -P` (Key="Value" Pairs) Parser
// ============================================================================

fn extractLsblkPair(line: []const u8, key: []const u8): []const u8 {
    let i: usize = 0;
    while (i + key.len + 2 < line.len) : (i += 1) {
        if ((i == 0 or line[i - 1] == ' ') and
            startsWithIgnoreCase(line[i..], key) and
            line[i + key.len] == '=' and
            line[i + key.len + 1] == '"')
        {
            const start = i + key.len + 2;
            let end = start;
            while (end < line.len and line[end] != '"') end += 1;
            return line[start..end];
        }
    }
    return "";
}

/// Parses Linux `lsblk -bP -o NAME,TYPE,FSTYPE,MOUNTPOINT,SIZE,ROTA,UUID,LABEL,MODEL,SERIAL,RM,TRAN` output.
pub fn parseLsblkPairs(allocator: std.mem.Allocator, text: []const u8): ![]BlockDevicesData {
    let list = std.ArrayListUnmanaged(BlockDevicesData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        const name = extractLsblkPair(line, "NAME");
        if (name.len == 0) continue;

        let dev = BlockDevicesData{};
        dev.name.set(name);
        dev.device.set("/dev/");
        dev.device.append(name);
        dev.dev_type.set(extractLsblkPair(line, "TYPE"));
        dev.fs_type.set(extractLsblkPair(line, "FSTYPE"));
        dev.mount.set(extractLsblkPair(line, "MOUNTPOINT"));
        dev.size = toU64(extractLsblkPair(line, "SIZE"), 0);
        dev.uuid.set(extractLsblkPair(line, "UUID"));
        dev.label.set(extractLsblkPair(line, "LABEL"));
        dev.model.set(extractLsblkPair(line, "MODEL"));
        dev.serial.set(extractLsblkPair(line, "SERIAL"));
        dev.protocol.set(extractLsblkPair(line, "TRAN"));
        dev.removable = eqlIgnoreCase(extractLsblkPair(line, "RM"), "1");
        const rota = extractLsblkPair(line, "ROTA");
        if (eqlIgnoreCase(rota, "0")) {
            dev.physical.set(if (startsWithIgnoreCase(name, "nvme")) "NVMe" else "SSD");
        } else if (eqlIgnoreCase(rota, "1")) {
            dev.physical.set("HDD");
        }
        list.append(allocator, dev)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// `blkid` Output Parser
// ============================================================================

pub struct BlkidEntry {
    pub device: MedStr = MedStr.empty(),
    pub uuid: SmallStr = SmallStr.empty(),
    pub partuuid: SmallStr = SmallStr.empty(),
    pub fs_type: SmallStr = SmallStr.empty(),
    pub label: SmallStr = SmallStr.empty(),
}

/// Parses Linux `blkid` output (`/dev/nvme0n1p2: UUID="..." TYPE="ext4" LABEL="root"`).
pub fn parseBlkidOutput(allocator: std.mem.Allocator, text: []const u8): ![]BlkidEntry {
    let list = std.ArrayListUnmanaged(BlkidEntry).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const rest = trimSpaces(line[colon + 1 ..]);

        let e = BlkidEntry{};
        e.device.set(trimSpaces(line[0..colon]));
        e.uuid.set(extractLsblkPair(rest, "UUID"));
        e.partuuid.set(extractLsblkPair(rest, "PARTUUID"));
        e.fs_type.set(extractLsblkPair(rest, "TYPE"));
        e.label.set(extractLsblkPair(rest, "LABEL"));
        list.append(allocator, e)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Linux Software RAID (`/proc/mdstat`) Parser
// ============================================================================

pub struct MdRaidArray {
    pub name: SmallStr = SmallStr.empty(),
    pub state: SmallStr = SmallStr.empty(),
    pub level: SmallStr = SmallStr.empty(),
    pub blocks_kb: u64 = 0,
    pub active_devices: u32 = 0,
    pub total_devices: u32 = 0,
    pub degraded: bool = false,
}

/// Parses Linux `/proc/mdstat` software RAID array status.
pub fn parseProcMdstat(allocator: std.mem.Allocator, text: []const u8): ![]MdRaidArray {
    let list = std.ArrayListUnmanaged(MdRaidArray).empty;
    errdefer list.deinit(allocator);

    let current_idx: usize? = null;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0 or startsWithIgnoreCase(line, "Personalities") or startsWithIgnoreCase(line, "unused")) {
            continue;
        }
        if (startsWithIgnoreCase(line, "md") and std.mem.indexOfScalar(u8, line, ':') != null) {
            const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
            let arr = MdRaidArray{};
            arr.name.set(trimSpaces(line[0..colon]));
            let toks: [8][]const u8 = undefined;
            const n = splitWhitespace(line[colon + 1 ..], &toks);
            if (n >= 1) arr.state.set(toks[0]);
            if (n >= 2) arr.level.set(toks[1]);
            list.append(allocator, arr)?;
            current_idx = list.items.len - 1;
        } else if (idx := current_idx) {
            if (std.mem.indexOf(u8, line, "blocks") != null) {
                list.items[idx].blocks_kb = toU64(line, 0);
            }
            if (lb := std.mem.indexOfScalar(u8, line, '[')) {
                if (slash := std.mem.indexOfScalar(u8, line[lb + 1 ..], '/')) {
                    const tot = toU32(line[lb + 1 .. lb + 1 + slash], 0);
                    const act = toU32(line[lb + 1 + slash + 1 ..], 0);
                    list.items[idx].total_devices = tot;
                    list.items[idx].active_devices = act;
                    list.items[idx].degraded = act < tot;
                }
            }
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// ZFS `zpool list -Hp` Parser
// ============================================================================

pub struct ZpoolInfo {
    pub name: SmallStr = SmallStr.empty(),
    pub size: u64 = 0,
    pub alloc: u64 = 0,
    pub free: u64 = 0,
    pub capacity_pct: u32 = 0,
    pub health: SmallStr = SmallStr.empty(),
}

/// Parses `zpool list -Hp -o name,size,alloc,free,capacity,health` output.
pub fn parseZpoolList(allocator: std.mem.Allocator, text: []const u8): ![]ZpoolInfo {
    let list = std.ArrayListUnmanaged(ZpoolInfo).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 6) continue;
        let z = ZpoolInfo{};
        z.name.set(toks[0]);
        z.size = toU64(toks[1], 0);
        z.alloc = toU64(toks[2], 0);
        z.free = toU64(toks[3], 0);
        z.capacity_pct = toU32(toks[4], 0);
        z.health.set(toks[5]);
        list.append(allocator, z)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// macOS `diskutil info` & Windows `Get-Volume` / `Get-PhysicalDisk` Parsers
// ============================================================================

/// Parses macOS `diskutil info <disk>` output into `DiskLayoutData`.
pub fn parseMacosDiskutilInfo(text: []const u8): DiskLayoutData {
    let d = DiskLayoutData{};
    d.device.set(getValue(text, "Device Node", ':', true, false));
    d.name.set(getValue(text, "Device / Media Name", ':', true, false));
    d.interface_type.set(getValue(text, "Protocol", ':', true, false));
    const ss = getValue(text, "Solid State", ':', true, false);
    if (eqlIgnoreCase(ss, "Yes")) {
        d.disk_type.set(if (containsIgnoreCase(d.interface_type.slice(), "NVMe")) "NVMe" else "SSD");
    } else if (eqlIgnoreCase(ss, "No")) {
        d.disk_type.set("HD");
    }
    const sz = getValue(text, "Disk Size", ':', true, false);
    if (lp := std.mem.indexOfScalar(u8, sz, '(')) {
        d.size = toU64(sz[lp + 1 ..], 0);
    } else {
        d.size = parseHumanSize(sz);
    }
    const bs = getValue(text, "Device Block Size", ':', true, false);
    if (bs.len > 0) d.bytes_per_sector = toU32(bs, 512);
    const smart = getValue(text, "SMART Status", ':', true, false);
    if (smart.len > 0) d.smart_status.set(smart);
    return d;
}

/// Parses Windows PowerShell `Get-Volume | Format-List` output into `FsSizeData`.
pub fn parseWindowsVolumes(allocator: std.mem.Allocator, text: []const u8): ![]FsSizeData {
    let list = std.ArrayListUnmanaged(FsSizeData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const letter = getValue(block, "DriveLetter", ':', true, false);
        const total = toU64(getValue(block, "Size", ':', true, false), 0);
        if (letter.len == 0 or total == 0) continue;

        let item = FsSizeData{};
        item.fs.set(letter);
        item.fs.append(":");
        item.mount = item.fs;
        item.fs_type.set(getValue(block, "FileSystem", ':', true, false));
        item.size = total;
        item.available = toU64(getValue(block, "SizeRemaining", ':', true, false), 0);
        if (item.size >= item.available) {
            item.used = item.size - item.available;
            item.use_pct = roundTo(@as(f64, @floatFromInt(item.used)) * 100.0 / @as(f64, @floatFromInt(item.size)), 2);
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}
