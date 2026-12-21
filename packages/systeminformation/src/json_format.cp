// Zero-dependency JSON serializer for all `systeminformation` data types
// and `getSelectedJson(allocator, spec)` implementing `si.get(valueObject)`.
const std = @import("std");
import { SmallStr, MedStr } from "./util.cp";
import { SystemData, BiosData, BaseboardData, ChassisData, system, bios, baseboard, chassis } from "./system.cp";
import { CpuData, CpuCacheData, CpuCurrentSpeedData, CpuTemperatureData, CurrentLoadData, cpu, currentLoad } from "./cpu.cp";
import { MemData, MemLayoutData, mem } from "./memory.cp";
import { OsData, UuidData, VersionsData, TimeData, osInfo, uuid, time } from "./osinfo.cp";
import { FsSizeData, FsOpenFilesData, BlockDevicesData, FsStatsData, DisksIoData, DiskLayoutData, fsSize, fsOpenFiles, fsStats, disksIO } from "./filesystem.cp";
import { NetworkInterfacesData, NetworkStatsData, NetworkConnectionsData, networkInterfaces, networkStats } from "./network.cp";
import { ProcessesData, ServicesData, processes } from "./processes.cp";
import { GraphicsData, graphics } from "./graphics.cp";
import { BatteryData, battery } from "./battery.cp";
import { AudioData } from "./audio.cp";
import { BluetoothDeviceData } from "./bluetooth.cp";
import { UsbData } from "./usb.cp";
import { PrinterData } from "./printer.cp";
import { WifiNetworkData, WifiConnectionData } from "./wifi.cp";
import { DockerInfoData, DockerContainerData } from "./docker.cp";
import { UserData, users } from "./users.cp";
import { VboxInfoData } from "./virtualbox.cp";
import { ValueSelector, parseSelectorSpec } from "./cli.cp";

// ============================================================================
// Low-level JSON Writer
// ============================================================================

pub struct JsonWriter {
    pub buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): JsonWriter {
        return JsonWriter{ .allocator = allocator };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.allocator);
    }

    pub fn raw(*_, s: []const u8): !void {
        _.buf.appendSlice(_.allocator, s)?;
    }

    pub fn writeEscapedString(*_, s: []const u8): !void {
        _.buf.append(_.allocator, '"')?;
        for (c of s) {
            if (c == '"') {
                _.buf.appendSlice(_.allocator, "\\\"")?;
            } else if (c == '\\') {
                _.buf.appendSlice(_.allocator, "\\\\")?;
            } else if (c == '\n') {
                _.buf.appendSlice(_.allocator, "\\n")?;
            } else if (c == '\r') {
                _.buf.appendSlice(_.allocator, "\\r")?;
            } else if (c == '\t') {
                _.buf.appendSlice(_.allocator, "\\t")?;
            } else if (c < 0x20) {
                let ubuf: [8]u8 = undefined;
                const ustr = std.fmt.bufPrint(&ubuf, "\\u{x:0>4}", .{c}) catch "";
                _.buf.appendSlice(_.allocator, ustr)?;
            } else {
                _.buf.append(_.allocator, c)?;
            }
        }
        _.buf.append(_.allocator, '"')?;
    }

    pub fn fieldStr(*_, key: []const u8, val: []const u8, comma: bool): !void {
        if (comma) _.buf.append(_.allocator, ',')?;
        _.writeEscapedString(key)?;
        _.buf.append(_.allocator, ':')?;
        _.writeEscapedString(val)?;
    }

    pub fn fieldBool(*_, key: []const u8, val: bool, comma: bool): !void {
        if (comma) _.buf.append(_.allocator, ',')?;
        _.writeEscapedString(key)?;
        _.buf.appendSlice(_.allocator, if (val) ":true" else ":false")?;
    }

    pub fn fieldU64(*_, key: []const u8, val: u64, comma: bool): !void {
        if (comma) _.buf.append(_.allocator, ',')?;
        _.writeEscapedString(key)?;
        _.buf.append(_.allocator, ':')?;
        let nbuf: [32]u8 = undefined;
        const nstr = std.fmt.bufPrint(&nbuf, "{d}", .{val}) catch "0";
        _.buf.appendSlice(_.allocator, nstr)?;
    }

    pub fn fieldI64(*_, key: []const u8, val: i64, comma: bool): !void {
        if (comma) _.buf.append(_.allocator, ',')?;
        _.writeEscapedString(key)?;
        _.buf.append(_.allocator, ':')?;
        let nbuf: [32]u8 = undefined;
        const nstr = std.fmt.bufPrint(&nbuf, "{d}", .{val}) catch "0";
        _.buf.appendSlice(_.allocator, nstr)?;
    }

    pub fn fieldF64(*_, key: []const u8, val: f64, comma: bool): !void {
        if (comma) _.buf.append(_.allocator, ',')?;
        _.writeEscapedString(key)?;
        _.buf.append(_.allocator, ':')?;
        let nbuf: [64]u8 = undefined;
        const nstr = std.fmt.bufPrint(&nbuf, "{d:.2}", .{val}) catch "0";
        _.buf.appendSlice(_.allocator, nstr)?;
    }
}

// ============================================================================
// Per-Module JSON Serializers
// ============================================================================

pub fn writeSystemJson(w: *JsonWriter, s: SystemData): !void {
    w.raw("{")?;
    w.fieldStr("manufacturer", s.manufacturer.slice(), false)?;
    w.fieldStr("model", s.model.slice(), true)?;
    w.fieldStr("version", s.version.slice(), true)?;
    w.fieldStr("serial", s.serial.slice(), true)?;
    w.fieldStr("uuid", s.uuid.slice(), true)?;
    w.fieldStr("sku", s.sku.slice(), true)?;
    w.fieldBool("virtual", s.virtual, true)?;
    w.fieldStr("virtualHost", s.virtual_host.slice(), true)?;
    w.raw("}")?;
}

pub fn systemToJson(allocator: std.mem.Allocator, s: SystemData): ![]u8 {
    let w = JsonWriter.init(allocator);
    errdefer w.deinit();
    writeSystemJson(&w, s)?;
    return w.toOwnedSlice();
}

pub fn writeBiosJson(w: *JsonWriter, b: BiosData): !void {
    w.raw("{")?;
    w.fieldStr("vendor", b.vendor.slice(), false)?;
    w.fieldStr("version", b.version.slice(), true)?;
    w.fieldStr("releaseDate", b.release_date.slice(), true)?;
    w.fieldStr("revision", b.revision.slice(), true)?;
    w.fieldStr("serial", b.serial.slice(), true)?;
    w.fieldStr("language", b.language.slice(), true)?;
    w.raw("}")?;
}

pub fn biosToJson(allocator: std.mem.Allocator, b: BiosData): ![]u8 {
    let w = JsonWriter.init(allocator);
    errdefer w.deinit();
    writeBiosJson(&w, b)?;
    return w.toOwnedSlice();
}

pub fn writeBaseboardJson(w: *JsonWriter, b: BaseboardData): !void {
    w.raw("{")?;
    w.fieldStr("manufacturer", b.manufacturer.slice(), false)?;
    w.fieldStr("model", b.model.slice(), true)?;
    w.fieldStr("version", b.version.slice(), true)?;
    w.fieldStr("serial", b.serial.slice(), true)?;
    w.fieldStr("assetTag", b.asset_tag.slice(), true)?;
    w.fieldU64("memMax", b.mem_max, true)?;
    w.fieldU64("memSlots", b.mem_slots, true)?;
    w.raw("}")?;
}

pub fn writeChassisJson(w: *JsonWriter, c: ChassisData): !void {
    w.raw("{")?;
    w.fieldStr("manufacturer", c.manufacturer.slice(), false)?;
    w.fieldStr("model", c.model.slice(), true)?;
    w.fieldStr("type", c.chassis_type.slice(), true)?;
    w.fieldStr("version", c.version.slice(), true)?;
    w.fieldStr("serial", c.serial.slice(), true)?;
    w.fieldStr("assetTag", c.asset_tag.slice(), true)?;
    w.fieldStr("sku", c.sku.slice(), true)?;
    w.raw("}")?;
}

pub fn writeCpuCacheJson(w: *JsonWriter, c: CpuCacheData): !void {
    w.raw("{")?;
    w.fieldU64("l1d", c.l1d, false)?;
    w.fieldU64("l1i", c.l1i, true)?;
    w.fieldU64("l2", c.l2, true)?;
    w.fieldU64("l3", c.l3, true)?;
    w.raw("}")?;
}

pub fn writeCpuJson(w: *JsonWriter, c: CpuData): !void {
    w.raw("{")?;
    w.fieldStr("manufacturer", c.manufacturer.slice(), false)?;
    w.fieldStr("brand", c.brand.slice(), true)?;
    w.fieldStr("vendor", c.vendor.slice(), true)?;
    w.fieldStr("family", c.family.slice(), true)?;
    w.fieldStr("model", c.model.slice(), true)?;
    w.fieldStr("stepping", c.stepping.slice(), true)?;
    w.fieldStr("revision", c.revision.slice(), true)?;
    w.fieldF64("speed", c.speed, true)?;
    w.fieldF64("speedMin", c.speed_min, true)?;
    w.fieldF64("speedMax", c.speed_max, true)?;
    w.fieldStr("governor", c.governor.slice(), true)?;
    w.fieldU64("cores", c.cores, true)?;
    w.fieldU64("physicalCores", c.physical_cores, true)?;
    w.fieldU64("performanceCores", c.performance_cores, true)?;
    w.fieldU64("efficiencyCores", c.efficiency_cores, true)?;
    w.fieldU64("processors", c.processors, true)?;
    w.fieldStr("socket", c.socket.slice(), true)?;
    w.fieldBool("virtualization", c.virtualization, true)?;
    w.raw(",\"cache\":")?;
    writeCpuCacheJson(w, c.cache)?;
    w.raw("}")?;
}

pub fn cpuToJson(allocator: std.mem.Allocator, c: CpuData): ![]u8 {
    let w = JsonWriter.init(allocator);
    errdefer w.deinit();
    writeCpuJson(&w, c)?;
    return w.toOwnedSlice();
}

pub fn writeCurrentLoadJson(w: *JsonWriter, l: CurrentLoadData): !void {
    w.raw("{")?;
    w.fieldF64("avgLoad", l.avg_load, false)?;
    w.fieldF64("currentLoad", l.current_load, true)?;
    w.fieldF64("currentLoadUser", l.current_load_user, true)?;
    w.fieldF64("currentLoadSystem", l.current_load_system, true)?;
    w.fieldF64("currentLoadNice", l.current_load_nice, true)?;
    w.fieldF64("currentLoadIdle", l.current_load_idle, true)?;
    w.fieldF64("currentLoadIrq", l.current_load_irq, true)?;
    w.fieldF64("currentLoadSteal", l.current_load_steal, true)?;
    w.fieldU64("cpuCount", l.cpu_count, true)?;
    w.raw("}")?;
}

pub fn writeMemJson(w: *JsonWriter, m: MemData): !void {
    w.raw("{")?;
    w.fieldU64("total", m.total, false)?;
    w.fieldU64("free", m.free, true)?;
    w.fieldU64("used", m.used, true)?;
    w.fieldU64("active", m.active, true)?;
    w.fieldU64("available", m.available, true)?;
    w.fieldU64("buffers", m.buffers, true)?;
    w.fieldU64("cached", m.cached, true)?;
    w.fieldU64("slab", m.slab, true)?;
    w.fieldU64("buffcache", m.buffcache, true)?;
    w.fieldU64("reclaimable", m.reclaimable, true)?;
    w.fieldU64("swaptotal", m.swaptotal, true)?;
    w.fieldU64("swapused", m.swapused, true)?;
    w.fieldU64("swapfree", m.swapfree, true)?;
    w.raw("}")?;
}

pub fn memToJson(allocator: std.mem.Allocator, m: MemData): ![]u8 {
    let w = JsonWriter.init(allocator);
    errdefer w.deinit();
    writeMemJson(&w, m)?;
    return w.toOwnedSlice();
}

pub fn writeOsJson(w: *JsonWriter, o: OsData): !void {
    w.raw("{")?;
    w.fieldStr("platform", o.platform.slice(), false)?;
    w.fieldStr("distro", o.distro.slice(), true)?;
    w.fieldStr("release", o.release.slice(), true)?;
    w.fieldStr("codename", o.codename.slice(), true)?;
    w.fieldStr("kernel", o.kernel.slice(), true)?;
    w.fieldStr("arch", o.arch.slice(), true)?;
    w.fieldStr("hostname", o.hostname.slice(), true)?;
    w.fieldStr("fqdn", o.fqdn.slice(), true)?;
    w.fieldStr("codepage", o.codepage.slice(), true)?;
    w.fieldStr("logofile", o.logofile.slice(), true)?;
    w.fieldStr("serial", o.serial.slice(), true)?;
    w.fieldStr("build", o.build.slice(), true)?;
    w.fieldBool("uefi", o.uefi, true)?;
    w.fieldBool("wsl", o.wsl, true)?;
    w.fieldBool("container", o.container, true)?;
    w.raw("}")?;
}

pub fn osToJson(allocator: std.mem.Allocator, o: OsData): ![]u8 {
    let w = JsonWriter.init(allocator);
    errdefer w.deinit();
    writeOsJson(&w, o)?;
    return w.toOwnedSlice();
}

pub fn writeTimeJson(w: *JsonWriter, t: TimeData): !void {
    w.raw("{")?;
    w.fieldI64("current", t.current, false)?;
    w.fieldF64("uptime", t.uptime, true)?;
    w.fieldStr("timezone", t.timezone.slice(), true)?;
    w.fieldStr("timezoneName", t.timezone_name.slice(), true)?;
    w.raw("}")?;
}

pub fn writeUuidJson(w: *JsonWriter, u: UuidData): !void {
    w.raw("{")?;
    w.fieldStr("os", u.os.slice(), false)?;
    w.fieldStr("hardware", u.hardware.slice(), true)?;
    w.raw("}")?;
}

pub fn writeBatteryJson(w: *JsonWriter, b: BatteryData): !void {
    w.raw("{")?;
    w.fieldBool("hasBattery", b.has_battery, false)?;
    w.fieldU64("cycleCount", b.cycle_count, true)?;
    w.fieldBool("isCharging", b.is_charging, true)?;
    w.fieldU64("designedCapacity", b.designed_capacity, true)?;
    w.fieldU64("maxCapacity", b.max_capacity, true)?;
    w.fieldU64("currentCapacity", b.current_capacity, true)?;
    w.fieldF64("voltage", b.voltage, true)?;
    w.fieldStr("capacityUnit", b.capacity_unit.slice(), true)?;
    w.fieldF64("percent", b.percent, true)?;
    w.fieldBool("acConnected", b.ac_connected, true)?;
    w.fieldStr("type", b.bat_type.slice(), true)?;
    w.fieldStr("model", b.model.slice(), true)?;
    w.fieldStr("manufacturer", b.manufacturer.slice(), true)?;
    w.raw("}")?;
}

pub fn writeFsSizeListJson(w: *JsonWriter, list: []const FsSizeData): !void {
    w.raw("[")?;
    let first = true;
    for (item of list) {
        if (!first) w.raw(",")?;
        first = false;
        w.raw("{")?;
        w.fieldStr("fs", item.fs.slice(), false)?;
        w.fieldStr("type", item.fs_type.slice(), true)?;
        w.fieldU64("size", item.size, true)?;
        w.fieldU64("used", item.used, true)?;
        w.fieldU64("available", item.available, true)?;
        w.fieldF64("use", item.use_pct, true)?;
        w.fieldStr("mount", item.mount.slice(), true)?;
        w.fieldBool("rw", item.rw, true)?;
        w.raw("}")?;
    }
    w.raw("]")?;
}

pub fn writeNetInterfacesListJson(w: *JsonWriter, list: []const NetworkInterfacesData): !void {
    w.raw("[")?;
    let first = true;
    for (item of list) {
        if (!first) w.raw(",")?;
        first = false;
        w.raw("{")?;
        w.fieldStr("iface", item.iface.slice(), false)?;
        w.fieldBool("default", item.is_default, true)?;
        w.fieldStr("ip4", item.ip4.slice(), true)?;
        w.fieldStr("ip4subnet", item.ip4subnet.slice(), true)?;
        w.fieldStr("ip6", item.ip6.slice(), true)?;
        w.fieldStr("mac", item.mac.slice(), true)?;
        w.fieldBool("internal", item.internal, true)?;
        w.fieldBool("virtual", item.virtual, true)?;
        w.fieldStr("operstate", item.operstate.slice(), true)?;
        w.fieldStr("type", item.iface_type.slice(), true)?;
        w.fieldU64("mtu", item.mtu, true)?;
        w.fieldI64("speed", item.speed, true)?;
        w.raw("}")?;
    }
    w.raw("]")?;
}

pub fn writeDockerInfoJson(w: *JsonWriter, d: DockerInfoData): !void {
    w.raw("{")?;
    w.fieldStr("id", d.id.slice(), false)?;
    w.fieldU64("containers", d.containers, true)?;
    w.fieldU64("containersRunning", d.containers_running, true)?;
    w.fieldU64("containersPaused", d.containers_paused, true)?;
    w.fieldU64("containersStopped", d.containers_stopped, true)?;
    w.fieldU64("images", d.images, true)?;
    w.fieldStr("driver", d.driver.slice(), true)?;
    w.fieldU64("ncpu", d.ncpu, true)?;
    w.fieldU64("memTotal", d.mem_total, true)?;
    w.fieldStr("serverVersion", d.server_version.slice(), true)?;
    w.raw("}")?;
}

/// Executes a selector spec (e.g. `"os, cpu, mem, time"`) and returns a JSON object string.
/// Mirrors `si.get(valueObject)`.
pub fn getSelectedJson(allocator: std.mem.Allocator, spec: []const u8): ![]u8 {
    const sel = parseSelectorSpec(spec);
    let w = JsonWriter.init(allocator);
    errdefer w.deinit();

    w.raw("{")?;
    let need_comma = false;

    if (sel.want_system) {
        if (need_comma) w.raw(",")?;
        w.raw("\"system\":")?;
        writeSystemJson(&w, system())?;
        need_comma = true;
    }
    if (sel.want_bios) {
        if (need_comma) w.raw(",")?;
        w.raw("\"bios\":")?;
        writeBiosJson(&w, bios())?;
        need_comma = true;
    }
    if (sel.want_baseboard) {
        if (need_comma) w.raw(",")?;
        w.raw("\"baseboard\":")?;
        writeBaseboardJson(&w, baseboard())?;
        need_comma = true;
    }
    if (sel.want_chassis) {
        if (need_comma) w.raw(",")?;
        w.raw("\"chassis\":")?;
        writeChassisJson(&w, chassis())?;
        need_comma = true;
    }
    if (sel.want_os) {
        if (need_comma) w.raw(",")?;
        w.raw("\"os\":")?;
        writeOsJson(&w, osInfo())?;
        need_comma = true;
    }
    if (sel.want_uuid) {
        if (need_comma) w.raw(",")?;
        w.raw("\"uuid\":")?;
        writeUuidJson(&w, uuid())?;
        need_comma = true;
    }
    if (sel.want_cpu) {
        if (need_comma) w.raw(",")?;
        w.raw("\"cpu\":")?;
        writeCpuJson(&w, cpu(allocator))?;
        need_comma = true;
    }
    if (sel.want_mem) {
        if (need_comma) w.raw(",")?;
        w.raw("\"mem\":")?;
        writeMemJson(&w, mem())?;
        need_comma = true;
    }
    if (sel.want_battery) {
        if (need_comma) w.raw(",")?;
        w.raw("\"battery\":")?;
        writeBatteryJson(&w, battery(allocator))?;
        need_comma = true;
    }
    if (sel.want_time) {
        if (need_comma) w.raw(",")?;
        w.raw("\"time\":")?;
        writeTimeJson(&w, time())?;
        need_comma = true;
    }
    if (sel.want_fs) {
        if (need_comma) w.raw(",")?;
        const fss = fsSize(allocator)?;
        defer { unsafe { allocator.free(fss); } }
        w.raw("\"fsSize\":")?;
        writeFsSizeListJson(&w, fss)?;
        need_comma = true;
    }
    if (sel.want_network) {
        if (need_comma) w.raw(",")?;
        const nets = networkInterfaces(allocator)?;
        defer { unsafe { allocator.free(nets); } }
        w.raw("\"networkInterfaces\":")?;
        writeNetInterfacesListJson(&w, nets)?;
        need_comma = true;
    }
    if (sel.want_processes) {
        if (need_comma) w.raw(",")?;
        let procs = processes(allocator)?;
        defer procs.deinit(allocator);
        w.raw("\"processes\":{")?;
        w.fieldU64("all", procs.all, false)?;
        w.fieldU64("running", procs.running, true)?;
        w.fieldU64("blocked", procs.blocked, true)?;
        w.fieldU64("sleeping", procs.sleeping, true)?;
        w.raw("}")?;
        need_comma = true;
    }
    * = need_comma;
    w.raw("}")?;
    return w.toOwnedSlice();
}
