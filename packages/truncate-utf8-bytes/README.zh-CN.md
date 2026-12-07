[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# truncate-utf8-bytes

> 版本：`1.0.2` | 许可证：`WTFPL` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Truncate string to given length in bytes without splitting multi-byte UTF-8 sequences (npm truncate-utf8-bytes 1:1 port in pure CP)

## 安装与导入

```bash
cap add truncate-utf8-bytes
```

```cp
import { truncate } from "truncate-utf8-bytes";
```

## 核心导出 API

- `export fn truncate(input: &[]u8, byteLength: usize): &[]u8;`
- `export fn truncateFast(input: &[]u8, byteLength: usize): &[]u8;`
- `export fn truncateAlloc(alloc: std.mem.Allocator, input: &[]u8, byteLength: usize): ![]u8;`
- `export fn truncatedByteLen(input: &[]u8, byteLength: usize): usize;`
- `export fn isTruncated(input: &[]u8, byteLength: usize): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`truncate-utf8-bytes@1.0.2`)，许可证：WTFPL
