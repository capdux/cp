# mac-address@1.2.2 (Agent Quickref)

> Cross-platform MAC address retrieval, parsing, formatting, and interface iteration — pure CP port of crates.io/mac_address | License: MIT OR Apache-2.0
> Import: `import { ... } from "mac-address";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum MacFormat`

## Functions
- `export fn macAddressErrorMessage(err: MacAddressError): &[]u8;`
- `export fn macParseErrorMessage(err: MacParseError): &[]u8;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn parseHexByte(hi_ch: u8, lo_ch: u8): u8 ! MacParseError;`
- `export fn isAllAscii(s: &[]u8): bool;`
- `export fn getMacAddress(alloc: std.mem.Allocator): MacAddress? ! MacAddressError;`
- `export fn macAddressByName(alloc: std.mem.Allocator, name: &[]u8): MacAddress? ! MacAddressError;`
- `export fn nameByMacAddress(alloc: std.mem.Allocator, mac: MacAddress): ([]u8)? ! MacAddressError;`
