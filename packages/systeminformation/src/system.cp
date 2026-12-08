// Hardware, System, BIOS, Baseboard, and Chassis information.
// Ported from systeminformation/lib/system.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileTrimmedBuf,
    readFileIntoBuf,
    normalizeDmiValue,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU16,
    toU32,
    toU64,
    parseDateTime,
    formatIsoDate,
    decodeRpiRevision,
    isRaspberryCpuInfo,
} from "./util.cp";
import {
    lookupChassisType,
    detectVirtualHost,
    lookupLegacyRpi,
} from "./util_tables.cp";

// ============================================================================
// Public Data Structures (matching upstream TypeScript interfaces)
// ============================================================================

pub struct SystemData {
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub version: SmallStr = SmallStr.empty(),
    pub serial: SmallStr = SmallStr.empty(),
    pub uuid: SmallStr = SmallStr.empty(),
    pub sku: SmallStr = SmallStr.empty(),
    pub virtual: bool = false,
    pub virtual_host: SmallStr = SmallStr.empty(),
    pub raspberry_manufacturer: SmallStr = SmallStr.empty(),
    pub raspberry_processor: SmallStr = SmallStr.empty(),
    pub raspberry_type: SmallStr = SmallStr.empty(),
    pub raspberry_revision: SmallStr = SmallStr.empty(),
}

pub struct BiosData {
    pub vendor: SmallStr = SmallStr.empty(),
    pub version: SmallStr = SmallStr.empty(),
    pub release_date: SmallStr = SmallStr.empty(),
    pub revision: SmallStr = SmallStr.empty(),
    pub serial: SmallStr = SmallStr.empty(),
    pub language: SmallStr = SmallStr.empty(),
    pub features: MedStr = MedStr.empty(),
}

pub struct BaseboardData {
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub version: SmallStr = SmallStr.empty(),
    pub serial: SmallStr = SmallStr.empty(),
    pub asset_tag: SmallStr = SmallStr.empty(),
    pub mem_max: u64 = 0,
    pub mem_slots: u32 = 0,
}

pub struct ChassisData {
    pub manufacturer: SmallStr = SmallStr.empty(),
    pub model: SmallStr = SmallStr.empty(),
    pub chassis_type: SmallStr = SmallStr.empty(),
    pub version: SmallStr = SmallStr.empty(),
    pub serial: SmallStr = SmallStr.empty(),
    pub asset_tag: SmallStr = SmallStr.empty(),
    pub sku: SmallStr = SmallStr.empty(),
}

// ============================================================================
// Helper: read a DMI attribute from `/sys/class/dmi/id/<name>`
// ============================================================================

fn readDmiField(attr: []const u8, out: []u8): []const u8 {
    let path_buf: [128]u8 = undefined;
    const prefix = "/sys/class/dmi/id/";
    if (prefix.len + attr.len > path_buf.len) return "";
    @memcpy(path_buf[0..prefix.len], prefix);
    @memcpy(path_buf[prefix.len .. prefix.len + attr.len], attr);
    const path = path_buf[0 .. prefix.len + attr.len];
    if (raw := readFileIntoBuf(path, out)) {
        return normalizeDmiValue(std.mem.trim(u8, out[0..raw.len], " \t\r\n\x00"));
    }
    return "";
}

fn readDeviceTreeField(attr: []const u8, out: []u8): []const u8 {
    let path_buf: [128]u8 = undefined;
    const prefix = "/proc/device-tree/";
    if (prefix.len + attr.len > path_buf.len) return "";
    @memcpy(path_buf[0..prefix.len], prefix);
    @memcpy(path_buf[prefix.len .. prefix.len + attr.len], attr);
    const path = path_buf[0 .. prefix.len + attr.len];
    if (raw := readFileIntoBuf(path, out)) {
        return normalizeDmiValue(std.mem.trim(u8, out[0..raw.len], " \t\r\n\x00"));
    }
    return "";
}

// ============================================================================
// Linux live collectors
// ============================================================================

/// Reads system hardware information from Linux DMI / device-tree / cpuinfo.
pub fn system(): SystemData {
    let data = SystemData{};
    if (comptime builtin.os.tag == .linux) {
        let buf: [256]u8 = undefined;

        const mfg = readDmiField("sys_vendor", &buf);
        if (mfg.len > 0) data.manufacturer.set(mfg);

        const model = readDmiField("product_name", &buf);
        if (model.len > 0) data.model.set(model);

        const ver = readDmiField("product_version", &buf);
        if (ver.len > 0) data.version.set(ver);

        const serial = readDmiField("product_serial", &buf);
        if (serial.len > 0) data.serial.set(serial);

        const uuid = readDmiField("product_uuid", &buf);
        if (uuid.len > 0) data.uuid.set(uuid);

        const sku = readDmiField("product_sku", &buf);
        if (sku.len > 0) data.sku.set(sku);

        // Fallback to /proc/device-tree for ARM / SBC boards
        if (data.model.isEmpty()) {
            const dt_model = readDeviceTreeField("model", &buf);
            if (dt_model.len > 0) data.model.set(dt_model);
        }
        if (data.serial.isEmpty()) {
            const dt_serial = readDeviceTreeField("serial-number", &buf);
            if (dt_serial.len > 0) data.serial.set(dt_serial);
        }

        // Check /proc/cpuinfo for Raspberry Pi details
        let cpu_buf: [4096]u8 = undefined;
        if (cpuinfo := readFileIntoBuf("/proc/cpuinfo", &cpu_buf)) {
            if (isRaspberryCpuInfo(cpuinfo)) {
                applyRpiFromCpuInfo(&data, cpuinfo);
            }
        }

        // Virtualization / Hypervisor detection
        detectSystemVirtual(&data);
    }
    return data;
}

/// Applies Raspberry Pi hardware details parsed from `/proc/cpuinfo`.
pub fn applyRpiFromCpuInfo(data: *SystemData, cpuinfo: []const u8) {
    const rev = getValue(cpuinfo, "Revision", ':', true, false);
    const serial = getValue(cpuinfo, "Serial", ':', true, false);
    const model_line = getValue(cpuinfo, "Model", ':', true, false);

    if (data.manufacturer.isEmpty()) data.manufacturer.set("Raspberry Pi Foundation");
    if (data.serial.isEmpty() and serial.len > 0) data.serial.set(serial);
    if (rev.len > 0) data.raspberry_revision.set(rev);

    const decoded = decodeRpiRevision(rev);
    if (decoded.valid) {
        if (data.model.isEmpty()) data.model.set(decoded.model);
        data.raspberry_manufacturer.set(decoded.manufacturer);
        data.raspberry_processor.set(decoded.processor);
        data.raspberry_type.set(decoded.model);
    } else if (legacy := lookupLegacyRpi(rev)) {
        if (data.model.isEmpty()) data.model.set(legacy.model);
        data.raspberry_manufacturer.set(legacy.manufacturer);
        data.raspberry_type.set(legacy.model);
        data.raspberry_revision.set(legacy.revision);
    } else if (data.model.isEmpty() and model_line.len > 0) {
        data.model.set(model_line);
    }
}

/// Detects virtualized / cloud host status from manufacturer, model, and version fields.
pub fn detectSystemVirtual(data: *SystemData) {
    const vh1 = detectVirtualHost(data.manufacturer.slice());
    if (vh1.len > 0) {
        data.virtual = true;
        data.virtual_host.set(vh1);
        return;
    }
    const vh2 = detectVirtualHost(data.model.slice());
    if (vh2.len > 0) {
        data.virtual = true;
        data.virtual_host.set(vh2);
        return;
    }
    const vh3 = detectVirtualHost(data.version.slice());
    if (vh3.len > 0) {
        data.virtual = true;
        data.virtual_host.set(vh3);
        return;
    }
}

/// Reads BIOS/UEFI firmware information from Linux `/sys/class/dmi/id/*`.
pub fn bios(): BiosData {
    let data = BiosData{};
    if (comptime builtin.os.tag == .linux) {
        let buf: [256]u8 = undefined;

        const vendor = readDmiField("bios_vendor", &buf);
        if (vendor.len > 0) data.vendor.set(vendor);

        const ver = readDmiField("bios_version", &buf);
        if (ver.len > 0) data.version.set(ver);

        const rdate = readDmiField("bios_date", &buf);
        if (rdate.len > 0) {
            const dt = parseDateTime(rdate);
            if (dt.valid) {
                let iso_buf: [16]u8 = undefined;
                data.release_date.set(formatIsoDate(dt, &iso_buf));
            } else {
                data.release_date.set(rdate);
            }
        }

        const rev = readDmiField("bios_release", &buf);
        if (rev.len > 0) data.revision.set(rev);
    }
    return data;
}

/// Reads motherboard / baseboard information from Linux `/sys/class/dmi/id/*`.
pub fn baseboard(): BaseboardData {
    let data = BaseboardData{};
    if (comptime builtin.os.tag == .linux) {
        let buf: [256]u8 = undefined;

        const mfg = readDmiField("board_vendor", &buf);
        if (mfg.len > 0) data.manufacturer.set(mfg);

        const model = readDmiField("board_name", &buf);
        if (model.len > 0) data.model.set(model);

        const ver = readDmiField("board_version", &buf);
        if (ver.len > 0) data.version.set(ver);

        const serial = readDmiField("board_serial", &buf);
        if (serial.len > 0) data.serial.set(serial);

        const tag = readDmiField("board_asset_tag", &buf);
        if (tag.len > 0) data.asset_tag.set(tag);
    }
    return data;
}

/// Reads chassis / enclosure information from Linux `/sys/class/dmi/id/*`.
pub fn chassis(): ChassisData {
    let data = ChassisData{};
    if (comptime builtin.os.tag == .linux) {
        let buf: [256]u8 = undefined;

        const mfg = readDmiField("chassis_vendor", &buf);
        if (mfg.len > 0) data.manufacturer.set(mfg);

        const ver = readDmiField("chassis_version", &buf);
        if (ver.len > 0) data.version.set(ver);

        const serial = readDmiField("chassis_serial", &buf);
        if (serial.len > 0) data.serial.set(serial);

        const tag = readDmiField("chassis_asset_tag", &buf);
        if (tag.len > 0) data.asset_tag.set(tag);

        const type_raw = readDmiField("chassis_type", &buf);
        if (type_raw.len > 0) {
            const code = toU16(type_raw, 0);
            const name = lookupChassisType(code);
            if (name.len > 0) {
                data.chassis_type.set(name);
            } else {
                data.chassis_type.set(type_raw);
            }
        }
    }
    return data;
}

// ============================================================================
// Cross-platform parsers (dmidecode, macOS system_profiler, Windows WMI/CIM)
// ============================================================================

/// Parses `dmidecode -t system` output into `SystemData`.
pub fn parseDmidecodeSystem(text: []const u8): SystemData {
    let data = SystemData{};
    const mfg = normalizeDmiValue(getValue(text, "Manufacturer", ':', true, false));
    const prod = normalizeDmiValue(getValue(text, "Product Name", ':', true, false));
    const ver = normalizeDmiValue(getValue(text, "Version", ':', true, false));
    const serial = normalizeDmiValue(getValue(text, "Serial Number", ':', true, false));
    const uuid = normalizeDmiValue(getValue(text, "UUID", ':', true, false));
    const sku = normalizeDmiValue(getValue(text, "SKU Number", ':', true, false));

    if (mfg.len > 0) data.manufacturer.set(mfg);
    if (prod.len > 0) data.model.set(prod);
    if (ver.len > 0) data.version.set(ver);
    if (serial.len > 0) data.serial.set(serial);
    if (uuid.len > 0) data.uuid.set(uuid);
    if (sku.len > 0) data.sku.set(sku);
    detectSystemVirtual(&data);
    return data;
}

/// Parses `dmidecode -t bios` output into `BiosData`.
pub fn parseDmidecodeBios(text: []const u8): BiosData {
    let data = BiosData{};
    const vendor = normalizeDmiValue(getValue(text, "Vendor", ':', true, false));
    const ver = normalizeDmiValue(getValue(text, "Version", ':', true, false));
    const rdate = normalizeDmiValue(getValue(text, "Release Date", ':', true, false));
    const rev = normalizeDmiValue(getValue(text, "BIOS Revision", ':', true, false));
    const lang = normalizeDmiValue(getValue(text, "Currently Installed Language", ':', true, false));

    if (vendor.len > 0) data.vendor.set(vendor);
    if (ver.len > 0) data.version.set(ver);
    if (rdate.len > 0) {
        const dt = parseDateTime(rdate);
        if (dt.valid) {
            let iso: [16]u8 = undefined;
            data.release_date.set(formatIsoDate(dt, &iso));
        } else {
            data.release_date.set(rdate);
        }
    }
    if (rev.len > 0) data.revision.set(rev);
    if (lang.len > 0) data.language.set(lang);
    return data;
}

/// Parses `dmidecode -t baseboard` (plus optional `-t memory` array info) into `BaseboardData`.
pub fn parseDmidecodeBaseboard(text: []const u8): BaseboardData {
    let data = BaseboardData{};
    const mfg = normalizeDmiValue(getValue(text, "Manufacturer", ':', true, false));
    const prod = normalizeDmiValue(getValue(text, "Product Name", ':', true, false));
    const ver = normalizeDmiValue(getValue(text, "Version", ':', true, false));
    const serial = normalizeDmiValue(getValue(text, "Serial Number", ':', true, false));
    const tag = normalizeDmiValue(getValue(text, "Asset Tag", ':', true, false));
    const slots = getValue(text, "Number Of Devices", ':', true, false);
    const max_cap = getValue(text, "Maximum Capacity", ':', true, false);

    if (mfg.len > 0) data.manufacturer.set(mfg);
    if (prod.len > 0) data.model.set(prod);
    if (ver.len > 0) data.version.set(ver);
    if (serial.len > 0) data.serial.set(serial);
    if (tag.len > 0) data.asset_tag.set(tag);
    if (slots.len > 0) data.mem_slots = toU32(slots, 0);
    if (max_cap.len > 0) {
        const num = toU64(max_cap, 0);
        if (containsIgnoreCase(max_cap, "TB")) {
            data.mem_max = num * 1024 * 1024 * 1024 * 1024;
        } else if (containsIgnoreCase(max_cap, "GB")) {
            data.mem_max = num * 1024 * 1024 * 1024;
        } else if (containsIgnoreCase(max_cap, "MB")) {
            data.mem_max = num * 1024 * 1024;
        } else {
            data.mem_max = num;
        }
    }
    return data;
}

/// Parses `dmidecode -t chassis` output into `ChassisData`.
pub fn parseDmidecodeChassis(text: []const u8): ChassisData {
    let data = ChassisData{};
    const mfg = normalizeDmiValue(getValue(text, "Manufacturer", ':', true, false));
    const ctype = normalizeDmiValue(getValue(text, "Type", ':', true, false));
    const ver = normalizeDmiValue(getValue(text, "Version", ':', true, false));
    const serial = normalizeDmiValue(getValue(text, "Serial Number", ':', true, false));
    const tag = normalizeDmiValue(getValue(text, "Asset Tag", ':', true, false));
    const sku = normalizeDmiValue(getValue(text, "SKU Number", ':', true, false));

    if (mfg.len > 0) data.manufacturer.set(mfg);
    if (ctype.len > 0) data.chassis_type.set(ctype);
    if (ver.len > 0) data.version.set(ver);
    if (serial.len > 0) data.serial.set(serial);
    if (tag.len > 0) data.asset_tag.set(tag);
    if (sku.len > 0) data.sku.set(sku);
    return data;
}

/// Parses macOS `system_profiler SPHardwareDataType` output into `SystemData`.
pub fn parseMacosHardware(text: []const u8): SystemData {
    let data = SystemData{};
    data.manufacturer.set("Apple Inc.");

    const model_id = getValue(text, "Model Identifier", ':', true, false);
    const model_name = getValue(text, "Model Name", ':', true, false);
    const model_num = getValue(text, "Model Number", ':', true, false);
    const serial = getValue(text, "Serial Number", ':', true, true);
    const uuid = getValue(text, "Hardware UUID", ':', true, false);

    if (model_id.len > 0) {
        data.model.set(model_id);
    } else if (model_name.len > 0) {
        data.model.set(model_name);
    }
    if (model_num.len > 0) data.sku.set(model_num);
    if (serial.len > 0) data.serial.set(serial);
    if (uuid.len > 0) data.uuid.set(uuid);
    if (model_name.len > 0 and !eqlIgnoreCase(model_name, data.model.slice())) {
        data.version.set(model_name);
    }
    detectSystemVirtual(&data);
    return data;
}

/// Parses Windows WMI/PowerShell `Win32_ComputerSystem` + `Win32_ComputerSystemProduct` text.
pub fn parseWindowsSystem(text: []const u8): SystemData {
    let data = SystemData{};
    const mfg = normalizeDmiValue(getValue(text, "Manufacturer", ':', true, false));
    const model = normalizeDmiValue(getValue(text, "Model", ':', true, false));
    const version = normalizeDmiValue(getValue(text, "Version", ':', true, false));
    const serial = normalizeDmiValue(getValue(text, "IdentifyingNumber", ':', true, false));
    const uuid = normalizeDmiValue(getValue(text, "UUID", ':', true, false));
    const sku = normalizeDmiValue(getValue(text, "SystemSKUNumber", ':', true, false));

    if (mfg.len > 0) data.manufacturer.set(mfg);
    if (model.len > 0) data.model.set(model);
    if (version.len > 0) data.version.set(version);
    if (serial.len > 0) data.serial.set(serial);
    if (uuid.len > 0) data.uuid.set(uuid);
    if (sku.len > 0) data.sku.set(sku);
    detectSystemVirtual(&data);
    return data;
}

/// Parses Windows WMI/PowerShell `Win32_BIOS` key-value text.
pub fn parseWindowsBios(text: []const u8): BiosData {
    let data = BiosData{};
    const vendor = normalizeDmiValue(getValue(text, "Manufacturer", ':', true, false));
    const ver = normalizeDmiValue(getValue(text, "SMBIOSBIOSVersion", ':', true, false));
    const rdate = normalizeDmiValue(getValue(text, "ReleaseDate", ':', true, false));
    const serial = normalizeDmiValue(getValue(text, "SerialNumber", ':', true, false));

    if (vendor.len > 0) data.vendor.set(vendor);
    if (ver.len > 0) data.version.set(ver);
    if (serial.len > 0) data.serial.set(serial);
    if (rdate.len > 0) {
        const dt = parseDateTime(rdate);
        if (dt.valid) {
            let iso: [16]u8 = undefined;
            data.release_date.set(formatIsoDate(dt, &iso));
        } else {
            data.release_date.set(rdate);
        }
    }
    return data;
}
