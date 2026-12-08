// Windows WMI / CIM / PowerShell parsers for baseboard, chassis, disks,
// network adapters, TCP connections, USB, Bluetooth, and CPU load.
// Ported from systeminformation/lib/{system,filesystem,network,usb,bluetooth,cpu}.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    trimSpaces,
    normalizeDmiValue,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU16,
    toU32,
    toU64,
    toFloat,
    roundTo,
} from "./util.cp";
import { lookupChassisType } from "./util_tables.cp";
import { BaseboardData, ChassisData } from "./system.cp";
import { DiskLayoutData } from "./filesystem.cp";
import { NetworkInterfacesData, NetworkConnectionsData } from "./network.cp";
import { UsbData } from "./usb.cp";
import { BluetoothDeviceData } from "./bluetooth.cp";

// ============================================================================
// Windows `Win32_BaseBoard` & `Win32_SystemEnclosure` Parsers
// ============================================================================

/// Parses Windows `Win32_BaseBoard` key-value text into `BaseboardData`.
pub fn parseWindowsBaseboard(text: []const u8): BaseboardData {
    let b = BaseboardData{};
    const mfg = normalizeDmiValue(getValue(text, "Manufacturer", ':', true, false));
    const prod = normalizeDmiValue(getValue(text, "Product", ':', true, false));
    const ver = normalizeDmiValue(getValue(text, "Version", ':', true, false));
    const serial = normalizeDmiValue(getValue(text, "SerialNumber", ':', true, false));
    const tag = normalizeDmiValue(getValue(text, "Tag", ':', true, false));

    if (mfg.len > 0) b.manufacturer.set(mfg);
    if (prod.len > 0) b.model.set(prod);
    if (ver.len > 0) b.version.set(ver);
    if (serial.len > 0) b.serial.set(serial);
    if (tag.len > 0) b.asset_tag.set(tag);
    return b;
}

/// Parses Windows `Win32_SystemEnclosure` key-value text into `ChassisData`.
pub fn parseWindowsChassis(text: []const u8): ChassisData {
    let c = ChassisData{};
    const mfg = normalizeDmiValue(getValue(text, "Manufacturer", ':', true, false));
    const model = normalizeDmiValue(getValue(text, "Model", ':', true, false));
    const ver = normalizeDmiValue(getValue(text, "Version", ':', true, false));
    const serial = normalizeDmiValue(getValue(text, "SerialNumber", ':', true, false));
    const tag = normalizeDmiValue(getValue(text, "SMBIOSAssetTag", ':', true, false));
    const sku = normalizeDmiValue(getValue(text, "SKU", ':', true, false));
    const types_raw = getValue(text, "ChassisTypes", ':', true, false);

    if (mfg.len > 0) c.manufacturer.set(mfg);
    if (model.len > 0) c.model.set(model);
    if (ver.len > 0) c.version.set(ver);
    if (serial.len > 0) c.serial.set(serial);
    if (tag.len > 0) c.asset_tag.set(tag);
    if (sku.len > 0) c.sku.set(sku);

    if (types_raw.len > 0) {
        const trimmed = std.mem.trim(u8, types_raw, " {}[]");
        const code = toU16(trimmed, 0);
        const name = lookupChassisType(code);
        if (name.len > 0) c.chassis_type.set(name);
    }
    return c;
}

// ============================================================================
// Windows `MSFT_PhysicalDisk` / `Win32_DiskDrive` Parser
// ============================================================================

/// Parses PowerShell `Get-PhysicalDisk | Format-List` output into `DiskLayoutData`.
pub fn parseWindowsPhysicalDisks(allocator: std.mem.Allocator, text: []const u8): ![]DiskLayoutData {
    let list = std.ArrayListUnmanaged(DiskLayoutData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const name = getValue(block, "FriendlyName", ':', true, false);
        const sz = toU64(getValue(block, "Size", ':', true, false), 0);
        if (name.len == 0 and sz == 0) continue;

        let d = DiskLayoutData{};
        d.name.set(name);
        d.device.set(getValue(block, "DeviceId", ':', true, false));
        d.size = sz;
        d.serial_num.set(getValue(block, "SerialNumber", ':', true, false));
        d.firmware_revision.set(getValue(block, "FirmwareVersion", ':', true, false));
        d.interface_type.set(getValue(block, "BusType", ':', true, false));
        const media = getValue(block, "MediaType", ':', true, false);
        if (eqlIgnoreCase(media, "SSD")) {
            d.disk_type.set(if (eqlIgnoreCase(d.interface_type.slice(), "NVMe")) "NVMe" else "SSD");
        } else if (eqlIgnoreCase(media, "HDD")) {
            d.disk_type.set("HD");
        } else {
            d.disk_type.set(media);
        }
        const health = getValue(block, "HealthStatus", ':', true, false);
        if (eqlIgnoreCase(health, "Healthy")) {
            d.smart_status.set("Ok");
        } else if (health.len > 0) {
            d.smart_status.set(health);
        }
        list.append(allocator, d)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Windows `Get-NetAdapter` & `Get-NetTCPConnection` Parsers
// ============================================================================

/// Parses PowerShell `Get-NetAdapter | Format-List` output into `NetworkInterfacesData`.
pub fn parseWindowsNetAdapters(allocator: std.mem.Allocator, text: []const u8): ![]NetworkInterfacesData {
    let list = std.ArrayListUnmanaged(NetworkInterfacesData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const name = getValue(block, "Name", ':', true, false);
        if (name.len == 0) continue;

        let item = NetworkInterfacesData{};
        item.iface.set(name);
        item.iface_name.set(getValue(block, "InterfaceDescription", ':', true, false));
        item.mac.set(getValue(block, "MacAddress", ':', true, false));
        const status = getValue(block, "Status", ':', true, false);
        item.operstate.set(if (eqlIgnoreCase(status, "Up")) "up" else "down");
        item.virtual = eqlIgnoreCase(getValue(block, "Virtual", ':', true, false), "True");

        const link_spd = getValue(block, "LinkSpeed", ':', true, false);
        if (link_spd.len > 0) {
            const num = toU32(link_spd, 0);
            if (containsIgnoreCase(link_spd, "Gbps")) {
                item.speed = @intCast(num * 1000);
            } else if (containsIgnoreCase(link_spd, "Mbps")) {
                item.speed = @intCast(num);
            }
        }
        item.duplex.set(if (eqlIgnoreCase(getValue(block, "FullDuplex", ':', true, false), "True")) "full" else "half");
        if (containsIgnoreCase(item.iface_name.slice(), "Wi-Fi") or containsIgnoreCase(item.iface_name.slice(), "Wireless")) {
            item.iface_type.set("wireless");
        } else if (item.virtual) {
            item.iface_type.set("virtual");
        } else {
            item.iface_type.set("wired");
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses PowerShell `Get-NetTCPConnection | Format-List` output into `NetworkConnectionsData`.
pub fn parseWindowsTcpConnections(allocator: std.mem.Allocator, text: []const u8): ![]NetworkConnectionsData {
    let list = std.ArrayListUnmanaged(NetworkConnectionsData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const laddr = getValue(block, "LocalAddress", ':', true, false);
        if (laddr.len == 0) continue;

        let conn = NetworkConnectionsData{};
        conn.protocol.set(if (std.mem.indexOfScalar(u8, laddr, ':') != null) "tcp6" else "tcp");
        conn.local_address.set(laddr);
        conn.local_port = toU16(getValue(block, "LocalPort", ':', true, false), 0);
        conn.peer_address.set(getValue(block, "RemoteAddress", ':', true, false));
        conn.peer_port = toU16(getValue(block, "RemotePort", ':', true, false), 0);
        conn.state.set(getValue(block, "State", ':', true, false));
        conn.pid = toU32(getValue(block, "OwningProcess", ':', true, false), 0);
        list.append(allocator, conn)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Windows `Get-PnpDevice` USB & Bluetooth Parsers
// ============================================================================

/// Parses Windows `Get-PnpDevice -Class USB | Format-List` output into `UsbData`.
pub fn parseWindowsUsbPnp(allocator: std.mem.Allocator, text: []const u8): ![]UsbData {
    let list = std.ArrayListUnmanaged(UsbData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const name = getValue(block, "FriendlyName", ':', true, false);
        if (name.len == 0) continue;

        let item = UsbData{};
        item.name.set(name);
        item.id.set(getValue(block, "InstanceId", ':', true, false));
        item.manufacturer.set(getValue(block, "Manufacturer", ':', true, false));
        item.usb_type.set(getValue(block, "Class", ':', true, false));
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Windows `Get-PnpDevice -Class Bluetooth | Format-List` output into `BluetoothDeviceData`.
pub fn parseWindowsBluetoothPnp(allocator: std.mem.Allocator, text: []const u8): ![]BluetoothDeviceData {
    let list = std.ArrayListUnmanaged(BluetoothDeviceData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitSequence(u8, text, "\n\n");
    while (raw := it.next()) {
        const block = trimSpaces(raw);
        if (block.len == 0) continue;
        const name = getValue(block, "FriendlyName", ':', true, false);
        if (name.len == 0) continue;

        let item = BluetoothDeviceData{};
        item.name.set(name);
        item.device.set(getValue(block, "InstanceId", ':', true, false));
        item.manufacturer.set(getValue(block, "Manufacturer", ':', true, false));
        item.connected = eqlIgnoreCase(getValue(block, "Status", ':', true, false), "OK");
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}
