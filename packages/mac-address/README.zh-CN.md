[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# mac-address

> 版本：`1.2.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cross-platform MAC address retrieval, parsing, formatting, and interface iteration — pure CP port of crates.io/mac_address

## 安装与导入

```bash
cap add mac-address
```

```cp
import { macAddressErrorMessage } from "mac-address";
```

## 核心导出 API

- `export enum MacFormat`
- `export fn macAddressErrorMessage(err: MacAddressError): &[]u8;`
- `export fn macParseErrorMessage(err: MacParseError): &[]u8;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn parseHexByte(hi_ch: u8, lo_ch: u8): u8 ! MacParseError;`
- `export fn isAllAscii(s: &[]u8): bool;`
- `export fn getMacAddress(alloc: std.mem.Allocator): MacAddress? ! MacAddressError;`
- `export fn macAddressByName(alloc: std.mem.Allocator, name: &[]u8): MacAddress? ! MacAddressError;`
- `export fn nameByMacAddress(alloc: std.mem.Allocator, mac: MacAddress): ([]u8)? ! MacAddressError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`mac_address@1.2.2`)，许可证：MIT OR Apache-2.0
