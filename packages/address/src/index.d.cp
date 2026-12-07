// Type definitions for CP

import { exists, readFileSync } from "cap:fs";
import { DEFAULT_SYSFS_NET_DIR, MacFormat, collectInterfacesFromDir, readInterfaceMacFromDir } from "mac-address";
export enum AddressFamily {
    IPv4,
    IPv6
}

export class NetworkInterfaceInfo {
    name: []u8,
    address: []u8,
    family: AddressFamily,
    mac: []u8,
    scopeid: u32,
    internal: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AddressInfo {
    ip: ([]u8)?,
    ipv6: ([]u8)?,
    mac: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn getDefaultInterfaceName(): (&[]u8)?;
export fn getIfconfigCmd(): &[]u8;
export fn isValidIpv4(s: &[]u8): bool;
export fn isValidMacToken(s: &[]u8): bool;
export fn isIgnoredMac(mac_str: &[]u8): bool;
export fn parseIfconfigStartName(line: &[]u8): (&[]u8)?;
export fn extractTokenAfter(line: &[]u8, marker: &[]u8): (&[]u8)?;
export fn getMacFromIfconfig(content: &[]u8, interface_name: &[]u8, match_ip: &[]u8): (&[]u8)?;
export fn findAddressFromList(items: &[]NetworkInterfaceInfo, iface_filter: (&[]u8)?, family: AddressFamily, ignore_lo: bool): NetworkInterfaceInfo?;
export fn getInterfaceAddressFromList(items: &[]NetworkInterfaceInfo, family: AddressFamily, name: (&[]u8)?): NetworkInterfaceInfo?;
export fn formatHexIpv6(hex32: &[]u8, out: &mut [39]u8): (&[]u8)?;
export fn collectSystemInterfaces(allocator: std.mem.Allocator): !std.ArrayList(NetworkInterfaceInfo);
export fn parseDnsContent(allocator: std.mem.Allocator, content: &[]u8): !std.ArrayList([]u8);
export fn dns(allocator: std.mem.Allocator, filepath: (&[]u8)?): !std.ArrayList([]u8);
export fn freeInterfaces(allocator: std.mem.Allocator, list: &mut std.ArrayList(NetworkInterfaceInfo));
export fn ip(allocator: std.mem.Allocator, interface_name: (&[]u8)?): !([]u8)?;
export fn ipv6(allocator: std.mem.Allocator, interface_name: (&[]u8)?): !([]u8)?;
export fn mac(allocator: std.mem.Allocator, interface_name: (&[]u8)?): !([]u8)?;
export fn address(allocator: std.mem.Allocator, interface_name: (&[]u8)?): !AddressInfo;
