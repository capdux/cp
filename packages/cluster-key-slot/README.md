[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cluster-key-slot

> Version: `1.1.2` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Calculate Redis Cluster hash slot using CRC16-XMODEM with {hashtag} extraction and multi-key validation (npm cluster-key-slot 1:1 port in pure CP)

## Install & Import

```bash
cap add cluster-key-slot
```

```cp
import { crc16 } from "cluster-key-slot";
```

## Core Exported API

- `export fn crc16(bytes: &[]u8): u16;`
- `export fn toUTF8Array(allocator: std.mem.Allocator, units: &[]u16): ![]u8;`
- `export fn extractHashTag(key: &[]u8): &[]u8;`
- `export fn generate(key: &[]u8): u16;`
- `export fn calculate(key: &[]u8): u16;`
- `export fn generateMulti(keys: &[]&[]u8): i32;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`cluster-key-slot@1.1.2`) (https://github.com/Salakar/cluster-key-slot), License: Apache-2.0
