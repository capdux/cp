[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# netmask

> 版本：`2.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Parse and lookup IP network blocks

## 安装与导入

```bash
cap add netmask
```

```cp
import { long2ip } from "netmask";
```

## 核心导出 API

- `export fn long2ip(allocator: std.mem.Allocator, longVal: u32): ![]u8;`
- `export fn parseNum(s: &[]u8): !ParsedNum;`
- `export fn ip2long(ip: &[]u8): !u32;`
- `export fn parseHexGroup(g: &[]u8): !u16;`
- `export fn parseIPv6Pure(ip: &[]u8): !u128;`
- `export fn ip6bigint(ipInput: &[]u8): !u128;`
- `export fn bigint2ip6(allocator: std.mem.Allocator, nInput: u128): ![]u8;`
- `export fn countDots(s: &[]u8): usize;`
- `export fn ipv4MaskFromBits(bits: u32): u32;`
- `export fn ipv6MaskFromBits(bits: u32): u128;`
