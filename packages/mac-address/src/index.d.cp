// Type definitions for CP

import { DEFAULT_SYSFS_NET_DIR, InterfaceMac, MacAddressIterator, collectInterfacesFromDir, getIfnameFromDir, getMacFromDir, isLoopbackName, parseSysfsAddressContent, readInterfaceMacFromDir } from "./os.cp";
export fn macAddressErrorMessage(err: MacAddressError): &[]u8;
export fn macParseErrorMessage(err: MacParseError): &[]u8;
export enum MacFormat {
    colon_upper,
    colon_lower,
    hyphen_upper,
    hyphen_lower,
    dot_upper,
    dot_lower,
    raw_upper,
    raw_lower
}

export fn hexVal(ch: u8): u8?;
export fn parseHexByte(hi_ch: u8, lo_ch: u8): u8 ! MacParseError;
export fn isAllAscii(s: &[]u8): bool;
export class MacAddress {
    bytes: [6]u8,
    fn init(raw: [6]u8): MacAddress;
    fn default(): MacAddress;
    fn nil(): MacAddress;
    fn broadcast(): MacAddress;
    fn fromSlice(slice: &[]u8): MacAddress ! MacParseError;
    fn fromU64(val: u64): MacAddress;
    fn toU64(): u64;
    fn parse(input: &[]u8): MacAddress ! MacParseError;
    fn parseFlexible(input: &[]u8): MacAddress ! MacParseError;
    fn getBytes(): [6]u8;
    fn asSlice(_: auto): &[]u8;
    fn formatBuf(buf: &mut [17]u8): &[]u8;
    fn formatWithBuf(fmt_kind: MacFormat, buf: &mut [17]u8): &[]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn toStringWith(alloc: std.mem.Allocator, fmt_kind: MacFormat): ![]u8;
    fn eql(other: MacAddress): bool;
    fn order(other: MacAddress): std.math.Order;
    fn hash(): u64;
    fn isNil(): bool;
    fn isBroadcast(): bool;
    fn isMulticast(): bool;
    fn isUnicast(): bool;
    fn isLocallyAdministered(): bool;
    fn isUniversallyAdministered(): bool;
    fn oui(): [3]u8;
    fn nic(): [3]u8;
    fn toEui64(): [8]u8;
    fn toIpv6LinkLocal(): [16]u8;
}

export fn getMacAddress(alloc: std.mem.Allocator): MacAddress? ! MacAddressError;
export fn macAddressByName(alloc: std.mem.Allocator, name: &[]u8): MacAddress? ! MacAddressError;
export fn nameByMacAddress(alloc: std.mem.Allocator, mac: MacAddress): ([]u8)? ! MacAddressError;
