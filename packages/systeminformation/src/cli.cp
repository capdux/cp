// Aggregated static/dynamic/all collectors, selector engine, and CLI summary formatter.
// Ported from systeminformation/lib/index.js and systeminformation/lib/cli.js.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    LIB_VERSION,
    SmallStr,
    MedStr,
    trimSpaces,
    eqlIgnoreCase,
    formatBytes,
} from "./util.cp";
import { SystemData, BiosData, BaseboardData, ChassisData, system, bios, baseboard, chassis } from "./system.cp";
import { CpuData, CpuCurrentSpeedData, CpuTemperatureData, CurrentLoadData, cpu, cpuCurrentSpeed, cpuTemperature, currentLoad } from "./cpu.cp";
import { MemData, MemLayoutData, mem, memLayout } from "./memory.cp";
import { OsData, UuidData, VersionsData, TimeData, osInfo, uuid, versions, time } from "./osinfo.cp";
import { FsSizeData, FsOpenFilesData, BlockDevicesData, FsStatsData, DisksIoData, DiskLayoutData, fsSize, fsOpenFiles, blockDevices, fsStats, disksIO, diskLayout } from "./filesystem.cp";
import { NetworkInterfacesData, NetworkStatsData, NetworkConnectionsData, networkInterfaces, networkStats, networkConnections } from "./network.cp";
import { ProcessesData, ServicesData, processes, services } from "./processes.cp";
import { GraphicsData, graphics } from "./graphics.cp";
import { BatteryData, battery } from "./battery.cp";
import { AudioData, audio } from "./audio.cp";
import { BluetoothDeviceData, bluetoothDevices } from "./bluetooth.cp";
import { UsbData, usb } from "./usb.cp";
import { PrinterData, printer } from "./printer.cp";
import { UserData, users } from "./users.cp";

// ============================================================================
// Version & Aggregated Snapshot Structures
// ============================================================================

/// Returns the ported `systeminformation` library version string (`5.33.32`).
pub fn version(): []const u8 {
    return LIB_VERSION;
}

/// Static hardware & OS snapshot (mirrors `si.getStaticData()`).
pub struct StaticData {
    pub version: []const u8 = LIB_VERSION,
    pub system: SystemData = SystemData{},
    pub bios: BiosData = BiosData{},
    pub baseboard: BaseboardData = BaseboardData{},
    pub chassis: ChassisData = ChassisData{},
    pub os: OsData = OsData{},
    pub uuid: UuidData = UuidData{},
    pub versions: VersionsData = VersionsData{},
    pub cpu: CpuData = CpuData{},
    pub graphics: GraphicsData = GraphicsData{},
    pub net: []NetworkInterfacesData = &.{},
    pub mem_layout: []MemLayoutData = &.{},
    pub disk_layout: []DiskLayoutData = &.{},
    pub audio: []AudioData = &.{},
    pub bluetooth: []BluetoothDeviceData = &.{},
    pub usb: []UsbData = &.{},
    pub printer: []PrinterData = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.graphics.deinit(allocator);
        if (_.net.len > 0) unsafe { allocator.free(_.net); }
        if (_.mem_layout.len > 0) unsafe { allocator.free(_.mem_layout); }
        if (_.disk_layout.len > 0) unsafe { allocator.free(_.disk_layout); }
        if (_.audio.len > 0) unsafe { allocator.free(_.audio); }
        if (_.bluetooth.len > 0) unsafe { allocator.free(_.bluetooth); }
        if (_.usb.len > 0) unsafe { allocator.free(_.usb); }
        if (_.printer.len > 0) unsafe { allocator.free(_.printer); }
        _.net = &.{};
        _.mem_layout = &.{};
        _.disk_layout = &.{};
        _.audio = &.{};
        _.bluetooth = &.{};
        _.usb = &.{};
        _.printer = &.{};
    }
}

/// Dynamic runtime telemetry snapshot (mirrors `si.getDynamicData()`).
pub struct DynamicData {
    pub time: TimeData = TimeData{},
    pub cpu_current_speed: CpuCurrentSpeedData = CpuCurrentSpeedData{},
    pub temp: CpuTemperatureData = CpuTemperatureData{},
    pub current_load: CurrentLoadData = CurrentLoadData{},
    pub mem: MemData = MemData{},
    pub battery: BatteryData = BatteryData{},
    pub fs_size: []FsSizeData = &.{},
    pub fs_stats: FsStatsData = FsStatsData{},
    pub disks_io: DisksIoData = DisksIoData{},
    pub network_stats: []NetworkStatsData = &.{},
    pub network_connections: []NetworkConnectionsData = &.{},
    pub processes: ProcessesData = ProcessesData{},
    pub services: []ServicesData = &.{},
    pub users: []UserData = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.fs_size.len > 0) unsafe { allocator.free(_.fs_size); }
        if (_.network_stats.len > 0) unsafe { allocator.free(_.network_stats); }
        if (_.network_connections.len > 0) unsafe { allocator.free(_.network_connections); }
        _.processes.deinit(allocator);
        if (_.services.len > 0) unsafe { allocator.free(_.services); }
        if (_.users.len > 0) unsafe { allocator.free(_.users); }
        _.fs_size = &.{};
        _.network_stats = &.{};
        _.network_connections = &.{};
        _.services = &.{};
        _.users = &.{};
    }
}

/// Combined static + dynamic system snapshot (mirrors `si.getAllData()`).
pub struct AllData {
    pub static_data: StaticData = StaticData{},
    pub dynamic_data: DynamicData = DynamicData{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.static_data.deinit(allocator);
        _.dynamic_data.deinit(allocator);
    }
}

// ============================================================================
// Aggregated Collectors
// ============================================================================

/// Collects all static hardware and OS information.
pub fn getStaticData(allocator: std.mem.Allocator): !StaticData {
    let data = StaticData{};
    errdefer data.deinit(allocator);

    data.system = system();
    data.bios = bios();
    data.baseboard = baseboard();
    data.chassis = chassis();
    data.os = osInfo();
    data.uuid = uuid();
    data.versions = versions();
    data.cpu = cpu(allocator);
    data.graphics = graphics(allocator)?;
    data.net = networkInterfaces(allocator)?;
    data.mem_layout = memLayout(allocator)?;
    data.disk_layout = diskLayout(allocator)?;
    data.audio = audio(allocator)?;
    data.bluetooth = bluetoothDevices(allocator)?;
    data.usb = usb(allocator)?;
    data.printer = printer(allocator)?;
    return data;
}

/// Collects all dynamic telemetry (CPU load, memory, disk I/O, network, processes, users).
pub fn getDynamicData(allocator: std.mem.Allocator, srv: []const u8, iface: []const u8): !DynamicData {
    let data = DynamicData{};
    errdefer data.deinit(allocator);

    data.time = time();
    data.cpu_current_speed = cpuCurrentSpeed(allocator);
    data.temp = cpuTemperature();
    data.current_load = currentLoad(allocator);
    data.mem = mem();
    data.battery = battery(allocator);
    data.fs_size = fsSize(allocator)?;
    data.fs_stats = fsStats(allocator);
    data.disks_io = disksIO(allocator);
    data.network_stats = networkStats(allocator, iface)?;
    data.network_connections = networkConnections(allocator)?;
    data.processes = processes(allocator)?;
    data.services = if (srv.len > 0) services(allocator, srv)? else unsafe { allocator.alloc(ServicesData, 0) }?;
    data.users = users(allocator)?;
    return data;
}

/// Collects both static and dynamic system data in one call.
pub fn getAllData(allocator: std.mem.Allocator, srv: []const u8, iface: []const u8): !AllData {
    let all = AllData{};
    errdefer all.deinit(allocator);
    all.static_data = getStaticData(allocator)?;
    all.dynamic_data = getDynamicData(allocator, srv, iface)?;
    return all;
}

// ============================================================================
// Selector Engine (`si.get(valueObject)`) & CLI Summary Formatter
// ============================================================================

/// Selector flags specifying which subsystems to collect (mirrors `si.get({...})`).
pub struct ValueSelector {
    pub want_system: bool = false,
    pub want_bios: bool = false,
    pub want_baseboard: bool = false,
    pub want_chassis: bool = false,
    pub want_os: bool = false,
    pub want_uuid: bool = false,
    pub want_cpu: bool = false,
    pub want_mem: bool = false,
    pub want_battery: bool = false,
    pub want_graphics: bool = false,
    pub want_network: bool = false,
    pub want_fs: bool = false,
    pub want_processes: bool = false,
    pub want_users: bool = false,
    pub want_time: bool = false,
}

/// Parses a comma-separated selector specification (e.g. `"cpu, mem, osInfo, networkInterfaces"`).
pub fn parseSelectorSpec(spec: []const u8): ValueSelector {
    let sel = ValueSelector{};
    let it = std.mem.splitScalar(u8, spec, ',');
    while (raw := it.next()) {
        const key = trimSpaces(raw);
        if (key.len == 0) continue;
        if (eqlIgnoreCase(key, "system")) sel.want_system = true;
        if (eqlIgnoreCase(key, "bios")) sel.want_bios = true;
        if (eqlIgnoreCase(key, "baseboard")) sel.want_baseboard = true;
        if (eqlIgnoreCase(key, "chassis")) sel.want_chassis = true;
        if (eqlIgnoreCase(key, "os") or eqlIgnoreCase(key, "osInfo")) sel.want_os = true;
        if (eqlIgnoreCase(key, "uuid")) sel.want_uuid = true;
        if (eqlIgnoreCase(key, "cpu")) sel.want_cpu = true;
        if (eqlIgnoreCase(key, "mem") or eqlIgnoreCase(key, "memory")) sel.want_mem = true;
        if (eqlIgnoreCase(key, "battery")) sel.want_battery = true;
        if (eqlIgnoreCase(key, "graphics")) sel.want_graphics = true;
        if (eqlIgnoreCase(key, "net") or eqlIgnoreCase(key, "networkInterfaces")) sel.want_network = true;
        if (eqlIgnoreCase(key, "fs") or eqlIgnoreCase(key, "fsSize")) sel.want_fs = true;
        if (eqlIgnoreCase(key, "processes")) sel.want_processes = true;
        if (eqlIgnoreCase(key, "users")) sel.want_users = true;
        if (eqlIgnoreCase(key, "time")) sel.want_time = true;
    }
    return sel;
}

/// Formats a concise multi-line human-readable system summary (matching `systeminformation` CLI).
pub fn formatSystemSummary(allocator: std.mem.Allocator, s: StaticData, d: DynamicData): ![]u8 {
    let out = OwnedBytes.init(allocator);

    let mem_tot_buf: [32]u8 = undefined;
    let mem_used_buf: [32]u8 = undefined;
    const mem_tot = formatBytes(d.mem.total, &mem_tot_buf);
    const mem_used = formatBytes(d.mem.active, &mem_used_buf);

    let line_buf: [512]u8 = undefined;
    const l1 = std.fmt.bufPrint(&line_buf, "systeminformation v{s}\n", .{s.version}) catch "";
    out.appendSlice(l1)?;

    const l2 = std.fmt.bufPrint(&line_buf, "OS: {s} {s} ({s}/{s}) kernel {s}\n", .{
        s.os.distro.slice(), s.os.release.slice(), s.os.platform.slice(), s.os.arch.slice(), s.os.kernel.slice(),
    }) catch "";
    out.appendSlice(l2)?;

    const l3 = std.fmt.bufPrint(&line_buf, "CPU: {s} {s} ({d} cores / {d} physical @ {d:.2} GHz)\n", .{
        s.cpu.manufacturer.slice(), s.cpu.brand.slice(), s.cpu.cores, s.cpu.physical_cores, s.cpu.speed,
    }) catch "";
    out.appendSlice(l3)?;

    const l4 = std.fmt.bufPrint(&line_buf, "Memory: {s} active / {s} total\n", .{ mem_used, mem_tot }) catch "";
    out.appendSlice(l4)?;

    const l5 = std.fmt.bufPrint(&line_buf, "Processes: {d} total ({d} running, {d} sleeping)\n", .{
        d.processes.all, d.processes.running, d.processes.sleeping,
    }) catch "";
    out.appendSlice(l5)?;

    return out.toOwnedSlice();
}
