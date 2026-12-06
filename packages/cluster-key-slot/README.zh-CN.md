[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cluster-key-slot

> 版本：`1.1.2` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Calculate Redis Cluster hash slot using CRC16-XMODEM with {hashtag} extraction and multi-key validation (npm cluster-key-slot 1:1 port in pure CP)

## 安装与导入

```bash
cap add cluster-key-slot
```

```cp
import { crc16 } from "cluster-key-slot";
```

## 核心导出 API

- `export fn crc16(bytes: &[]u8): u16;`
- `export fn toUTF8Array(allocator: std.mem.Allocator, units: &[]u16): ![]u8;`
- `export fn extractHashTag(key: &[]u8): &[]u8;`
- `export fn generate(key: &[]u8): u16;`
- `export fn calculate(key: &[]u8): u16;`
- `export fn generateMulti(keys: &[]&[]u8): i32;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`cluster-key-slot@1.1.2`)，许可证：Apache-2.0
