// Filesystem sizes, open files, block devices, disk I/O stats, and disk layout.
// Ported from systeminformation/lib/filesystem.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileIntoBuf,
    readFileTrimmedBuf,
    readFileAlloc,
    listDirNamesAlloc,
    freeStringSlice,
    joinPathBuf,
    joinPath3Buf,
    decodeEscapeSequence,
    getValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
    toU64,
    toFloat,
    roundTo,
    parseHumanSize,
    currentTimeMillis,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct FsSizeData {
    pub fs: MedStr = MedStr.empty(),
    pub fs_type: SmallStr = SmallStr.empty(),
    pub size: u64 = 0,
    pub used: u64 = 0,
    pub available: u64 = 0,
    pub use_pct: f64 = 0.0,
    pub mount: MedStr = MedStr.empty(),
    pub rw: bool = true,
}

pub struct FsOpenFilesData {
    pub max: u64 = 0,
    pub allocated: u64 = 0,
    pub available: u64 = 0,
}

pub struct BlockDevicesData {
    pub name: SmallStr = SmallStr.empty(),
    pub dev_type: SmallStr = SmallStr.empty(),
    pub fs_type: SmallStr = SmallStr.empty(),
    pub mount: MedStr = MedStr.empty(),
    pub size: u64 = 0,
    pub physical: SmallStr = SmallStr.empty(),
    pub uuid: SmallStr = SmallStr.empty(),
    pub label: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub serial: SmallStr = SmallStr.empty(),
    pub removable: bool = false,
    pub protocol: SmallStr = SmallStr.empty(),
    pub group: SmallStr = SmallStr.empty(),
    pub device: MedStr = MedStr.empty(),
}

pub struct FsStatsData {
    pub rx: u64 = 0,
    pub wx: u64 = 0,
    pub tx: u64 = 0,
    pub rx_sec: f64 = 0.0,
    pub wx_sec: f64 = 0.0,
    pub tx_sec: f64 = 0.0,
    pub ms: i64 = 0,
}

pub struct DisksIoData {
    pub r_io: u64 = 0,
    pub w_io: u64 = 0,
    pub t_io: u64 = 0,
    pub r_io_sec: f64 = 0.0,
    pub w_io_sec: f64 = 0.0,
    pub t_io_sec: f64 = 0.0,
    pub r_wait_time: u64 = 0,
    pub w_wait_time: u64 = 0,
    pub t_wait_time: u64 = 0,
    pub r_wait_percent: f64 = 0.0,
    pub w_wait_percent: f64 = 0.0,
    pub t_wait_percent: f64 = 0.0,
    pub ms: i64 = 0,
}

pub struct DiskLayoutData {
    pub device: SmallStr = SmallStr.empty(),
    pub disk_type: SmallStr = SmallStr.empty(),
    pub name: MedStr = MedStr.empty(),
    pub vendor: SmallStr = SmallStr.empty(),
    pub size: u64 = 0,
    pub bytes_per_sector: u32 = 512,
    pub total_cylinders: u64 = 0,
    pub total_heads: u32 = 0,
    pub total_sectors: u64 = 0,
    pub total_tracks: u64 = 0,
    pub tracks_per_cylinder: u32 = 0,
    pub sectors_per_track: u32 = 0,
    pub firmware_revision: SmallStr = SmallStr.empty(),
    pub serial_num: SmallStr = SmallStr.empty(),
    pub interface_type: SmallStr = SmallStr.empty(),
    pub smart_status: SmallStr = SmallStr.empty(),
    pub temperature: f64 = -1.0,
}

pub struct MountEntry {
    pub device: MedStr = MedStr.empty(),
    pub mount_point: MedStr = MedStr.empty(),
    pub fs_type: SmallStr = SmallStr.empty(),
    pub options: MedStr = MedStr.empty(),
    pub rw: bool = true,
}

// ============================================================================
// `/proc/sys/fs/file-nr` (fsOpenFiles)
// ============================================================================

/// Parses Linux `/proc/sys/fs/file-nr` (`allocated  unused  max`).
pub fn parseLinuxFileNr(text: []const u8): FsOpenFilesData {
    let out = FsOpenFilesData{};
    let toks: [4][]const u8 = undefined;
    const n = splitWhitespace(text, &toks);
    if (n >= 3) {
        out.allocated = toU64(toks[0], 0);
        out.max = toU64(toks[2], 0);
        if (out.max >= out.allocated) {
            out.available = out.max - out.allocated;
        }
    }
    return out;
}

/// Reads live open file descriptor counts from `/proc/sys/fs/file-nr`.
pub fn fsOpenFiles(): FsOpenFilesData {
    if (comptime builtin.os.tag == .linux) {
        let buf: [128]u8 = undefined;
        if (text := readFileTrimmedBuf("/proc/sys/fs/file-nr", &buf)) {
            return parseLinuxFileNr(text);
        }
    }
    return FsOpenFilesData{};
}

// ============================================================================
// `/proc/mounts` & `df` Parser (fsSize)
// ============================================================================

fn isVirtualFsType(fs_type: []const u8): bool {
    return eqlIgnoreCase(fs_type, "proc") or
        eqlIgnoreCase(fs_type, "sysfs") or
        eqlIgnoreCase(fs_type, "devpts") or
        eqlIgnoreCase(fs_type, "cgroup") or
        eqlIgnoreCase(fs_type, "cgroup2") or
        eqlIgnoreCase(fs_type, "pstore") or
        eqlIgnoreCase(fs_type, "securityfs") or
        eqlIgnoreCase(fs_type, "debugfs") or
        eqlIgnoreCase(fs_type, "tracefs") or
        eqlIgnoreCase(fs_type, "configfs") or
        eqlIgnoreCase(fs_type, "fusectl") or
        eqlIgnoreCase(fs_type, "mqueue") or
        eqlIgnoreCase(fs_type, "hugetlbfs") or
        eqlIgnoreCase(fs_type, "autofs") or
        eqlIgnoreCase(fs_type, "rpc_pipefs") or
        eqlIgnoreCase(fs_type, "binfmt_misc") or
        eqlIgnoreCase(fs_type, "nsfs");
}

/// Parses Linux `/proc/mounts` entries into an allocated slice of `MountEntry`.
pub fn parseProcMounts(allocator: std.mem.Allocator, text: []const u8, include_virtual: bool): ![]MountEntry {
    let list = std.ArrayListUnmanaged(MountEntry).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [6][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;
        if (!include_virtual and isVirtualFsType(toks[2])) continue;

        let entry = MountEntry{};
        let dec_buf: [256]u8 = undefined;
        entry.device.set(decodeEscapeSequence(toks[0], &dec_buf));
        entry.mount_point.set(decodeEscapeSequence(toks[1], &dec_buf));
        entry.fs_type.set(toks[2]);
        entry.options.set(toks[3]);
        entry.rw = !startsWithIgnoreCase(toks[3], "ro,") and !eqlIgnoreCase(toks[3], "ro");
        list.append(allocator, entry)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses POSIX `df -kPT` output into an allocated slice of `FsSizeData`.
pub fn parseDfOutput(allocator: std.mem.Allocator, text: []const u8): ![]FsSizeData {
    let list = std.ArrayListUnmanaged(FsSizeData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (startsWithIgnoreCase(line, "Filesystem")) continue;
        }
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 7) continue;

        let item = FsSizeData{};
        item.fs.set(toks[0]);
        item.fs_type.set(toks[1]);
        item.size = toU64(toks[2], 0) * 1024;
        item.used = toU64(toks[3], 0) * 1024;
        item.available = toU64(toks[4], 0) * 1024;
        item.use_pct = roundTo(toFloat(toks[5], 0.0), 2);
        item.mount.set(toks[6]);
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Queries live mounted filesystems from `/proc/mounts` on Linux.
pub fn fsSize(allocator: std.mem.Allocator): ![]FsSizeData {
    let list = std.ArrayListUnmanaged(FsSizeData).empty;
    errdefer list.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        const text = readFileAlloc(allocator, "/proc/mounts", 256 * 1024) catch return list.toOwnedSlice(allocator);
        defer { unsafe { allocator.free(text); } }
        const mounts = parseProcMounts(allocator, text, false)?;
        defer { unsafe { allocator.free(mounts); } }

        for (m of mounts) {
            let item = FsSizeData{};
            item.fs = m.device;
            item.fs_type = m.fs_type;
            item.mount = m.mount_point;
            item.rw = m.rw;
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// `/proc/diskstats` Parser (fsStats & disksIO)
// ============================================================================

pub struct DiskStatRow {
    pub major: u32 = 0,
    pub minor: u32 = 0,
    pub name: SmallStr = SmallStr.empty(),
    pub reads_completed: u64 = 0,
    pub reads_merged: u64 = 0,
    pub sectors_read: u64 = 0,
    pub read_time_ms: u64 = 0,
    pub writes_completed: u64 = 0,
    pub writes_merged: u64 = 0,
    pub sectors_written: u64 = 0,
    pub write_time_ms: u64 = 0,
    pub ios_in_progress: u64 = 0,
    pub io_time_ms: u64 = 0,
    pub weighted_io_time_ms: u64 = 0,
}

/// Checks if a Linux block device name is a whole disk (not a partition or loop/ram device).
pub fn isWholeDiskName(name: []const u8): bool {
    if (name.len == 0) return false;
    if (startsWithIgnoreCase(name, "loop") or startsWithIgnoreCase(name, "ram") or startsWithIgnoreCase(name, "dm-")) {
        return false;
    }
    // nvme0n1 is whole disk; nvme0n1p1 is partition
    if (startsWithIgnoreCase(name, "nvme") or startsWithIgnoreCase(name, "mmcblk")) {
        return std.mem.indexOfScalar(u8, name, 'p') == null;
    }
    // sda, vda, xvda, hda -> whole disk if last char is not a digit
    const last = name[name.len - 1];
    return !(last >= '0' and last <= '9');
}

/// Parses a single `/proc/diskstats` line into `DiskStatRow`.
pub fn parseDiskStatLine(line: []const u8): DiskStatRow? {
    let toks: [16][]const u8 = undefined;
    const n = splitWhitespace(line, &toks);
    if (n < 14) return null;
    let r = DiskStatRow{};
    r.major = toU32(toks[0], 0);
    r.minor = toU32(toks[1], 0);
    r.name.set(toks[2]);
    r.reads_completed = toU64(toks[3], 0);
    r.reads_merged = toU64(toks[4], 0);
    r.sectors_read = toU64(toks[5], 0);
    r.read_time_ms = toU64(toks[6], 0);
    r.writes_completed = toU64(toks[7], 0);
    r.writes_merged = toU64(toks[8], 0);
    r.sectors_written = toU64(toks[9], 0);
    r.write_time_ms = toU64(toks[10], 0);
    r.ios_in_progress = toU64(toks[11], 0);
    r.io_time_ms = toU64(toks[12], 0);
    r.weighted_io_time_ms = toU64(toks[13], 0);
    return r;
}

/// Aggregates `/proc/diskstats` text into `FsStatsData` (bytes read/written, 512 bytes/sector).
pub fn parseProcDiskStatsFs(text: []const u8): FsStatsData {
    let out = FsStatsData{};
    out.ms = currentTimeMillis();
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        if (row := parseDiskStatLine(raw)) {
            if (!isWholeDiskName(row.name.slice())) continue;
            out.rx += row.sectors_read * 512;
            out.wx += row.sectors_written * 512;
        }
    }
    out.tx = out.rx + out.wx;
    return out;
}

/// Aggregates `/proc/diskstats` text into `DisksIoData` (IOPS and wait times).
pub fn parseProcDiskStatsIo(text: []const u8): DisksIoData {
    let out = DisksIoData{};
    out.ms = currentTimeMillis();
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        if (row := parseDiskStatLine(raw)) {
            if (!isWholeDiskName(row.name.slice())) continue;
            out.r_io += row.reads_completed;
            out.w_io += row.writes_completed;
            out.r_wait_time += row.read_time_ms;
            out.w_wait_time += row.write_time_ms;
        }
    }
    out.t_io = out.r_io + out.w_io;
    out.t_wait_time = out.r_wait_time + out.w_wait_time;
    return out;
}

/// Reads live filesystem byte transfer stats from `/proc/diskstats`.
pub fn fsStats(allocator: std.mem.Allocator): FsStatsData {
    if (comptime builtin.os.tag == .linux) {
        const text = readFileAlloc(allocator, "/proc/diskstats", 256 * 1024) catch return FsStatsData{};
        defer { unsafe { allocator.free(text); } }
        return parseProcDiskStatsFs(text);
    }
    return FsStatsData{};
}

/// Reads live disk I/O operation counts from `/proc/diskstats`.
pub fn disksIO(allocator: std.mem.Allocator): DisksIoData {
    if (comptime builtin.os.tag == .linux) {
        const text = readFileAlloc(allocator, "/proc/diskstats", 256 * 1024) catch return DisksIoData{};
        defer { unsafe { allocator.free(text); } }
        return parseProcDiskStatsIo(text);
    }
    return DisksIoData{};
}

// ============================================================================
// `/sys/block/*` Block Devices & Disk Layout Readers
// ============================================================================

fn detectDiskInterface(name: []const u8): []const u8 {
    if (startsWithIgnoreCase(name, "nvme")) return "NVMe";
    if (startsWithIgnoreCase(name, "vd")) return "VirtIO";
    if (startsWithIgnoreCase(name, "xvd")) return "Xen";
    if (startsWithIgnoreCase(name, "mmcblk")) return "MMC/SD";
    if (startsWithIgnoreCase(name, "sd")) return "SATA/SCSI";
    if (startsWithIgnoreCase(name, "hd")) return "IDE";
    return "";
}

/// Reads live block devices from Linux `/sys/block/*`.
pub fn blockDevices(allocator: std.mem.Allocator): ![]BlockDevicesData {
    let list = std.ArrayListUnmanaged(BlockDevicesData).empty;
    errdefer list.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        const names = listDirNamesAlloc(allocator, "/sys/block") catch return list.toOwnedSlice(allocator);
        defer freeStringSlice(allocator, names);

        for (dev_name of names) {
            if (startsWithIgnoreCase(dev_name, "loop") or startsWithIgnoreCase(dev_name, "ram")) continue;
            let item = BlockDevicesData{};
            item.name.set(dev_name);
            item.dev_type.set("disk");
            item.device.set("/dev/");
            item.device.append(dev_name);
            item.protocol.set(detectDiskInterface(dev_name));

            let pbuf: [256]u8 = undefined;
            let vbuf: [256]u8 = undefined;

            if (p := joinPath3Buf("/sys/block", dev_name, "size", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.size = toU64(v, 0) * 512;
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "removable", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.removable = eqlIgnoreCase(v, "1");
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "queue/rotational", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    if (eqlIgnoreCase(v, "0")) {
                        item.physical.set(if (startsWithIgnoreCase(dev_name, "nvme")) "NVMe" else "SSD");
                    } else {
                        item.physical.set("HDD");
                    }
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "device/model", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.model.set(v);
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "device/serial", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.serial.set(v);
                }
            }
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

/// Reads physical disk layout from Linux `/sys/block/*`.
pub fn diskLayout(allocator: std.mem.Allocator): ![]DiskLayoutData {
    let list = std.ArrayListUnmanaged(DiskLayoutData).empty;
    errdefer list.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        const names = listDirNamesAlloc(allocator, "/sys/block") catch return list.toOwnedSlice(allocator);
        defer freeStringSlice(allocator, names);

        for (dev_name of names) {
            if (!isWholeDiskName(dev_name)) continue;
            let item = DiskLayoutData{};
            item.device.set("/dev/");
            item.device.append(dev_name);
            item.interface_type.set(detectDiskInterface(dev_name));
            item.smart_status.set("unknown");

            let pbuf: [256]u8 = undefined;
            let vbuf: [256]u8 = undefined;

            if (p := joinPath3Buf("/sys/block", dev_name, "size", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.total_sectors = toU64(v, 0);
                    item.size = item.total_sectors * 512;
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "queue/hw_sector_size", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.bytes_per_sector = toU32(v, 512);
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "queue/rotational", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    if (startsWithIgnoreCase(dev_name, "nvme")) {
                        item.disk_type.set("NVMe");
                    } else if (eqlIgnoreCase(v, "0")) {
                        item.disk_type.set("SSD");
                    } else {
                        item.disk_type.set("HD");
                    }
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "device/vendor", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.vendor.set(v);
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "device/model", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.name.set(v);
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "device/serial", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.serial_num.set(v);
                }
            }
            if (p := joinPath3Buf("/sys/block", dev_name, "device/firmware_rev", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    item.firmware_revision.set(v);
                }
            }
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

/// Parses `smartctl -i -H` output to enrich a `DiskLayoutData` entry.
pub fn parseSmartctlInfo(text: []const u8, disk: *DiskLayoutData) {
    const model = getValue(text, "Device Model", ':', true, false);
    const model_nvme = getValue(text, "Model Number", ':', true, false);
    const serial = getValue(text, "Serial Number", ':', true, false);
    const fw = getValue(text, "Firmware Version", ':', true, false);
    const cap = getValue(text, "User Capacity", ':', true, false);
    const health = getValue(text, "SMART overall-health", ':', true, true);
    const temp = getValue(text, "Temperature:", ':', true, true);

    if (model.len > 0) {
        disk.name.set(model);
    } else if (model_nvme.len > 0) {
        disk.name.set(model_nvme);
    }
    if (serial.len > 0) disk.serial_num.set(serial);
    if (fw.len > 0) disk.firmware_revision.set(fw);
    if (cap.len > 0 and disk.size == 0) disk.size = parseHumanSize(cap);
    if (health.len > 0) {
        if (containsIgnoreCase(health, "PASSED") or containsIgnoreCase(health, "OK")) {
            disk.smart_status.set("Ok");
        } else {
            disk.smart_status.set("Predicted Failure");
        }
    }
    if (temp.len > 0) {
        disk.temperature = toFloat(temp, -1.0);
    }
}
