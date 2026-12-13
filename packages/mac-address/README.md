[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# mac-address

> Version: `1.2.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cross-platform MAC address retrieval, parsing, formatting, and interface iteration — pure CP port of crates.io/mac_address

## Install & Import

```bash
cap add mac-address
```

```cp
import { macAddressErrorMessage } from "mac-address";
```

## Core Exported API

- `export enum MacFormat`
- `export class MacAddress`
- `export fn macAddressErrorMessage(err: MacAddressError): &[]u8;`
- `export fn macParseErrorMessage(err: MacParseError): &[]u8;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn parseHexByte(hi_ch: u8, lo_ch: u8): u8 ! MacParseError;`
- `export fn isAllAscii(s: &[]u8): bool;`
- `export fn getMacAddress(alloc: std.mem.Allocator): MacAddress? ! MacAddressError;`
- `export fn macAddressByName(alloc: std.mem.Allocator, name: &[]u8): MacAddress? ! MacAddressError;`
- `export fn nameByMacAddress(alloc: std.mem.Allocator, mac: MacAddress): ([]u8)? ! MacAddressError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`mac_address@1.2.2`) (https://github.com/repnop/mac_address), License: MIT OR Apache-2.0
