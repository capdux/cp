[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unbzip2-stream

> 版本：`1.4.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Streaming BZip2 decompressor in pure CP (BitIterator, BWT inverse transform, Huffman tables, MTF/RLE, CRC-32 verification) — pure CP port of npm/unbzip2-stream

## 安装与导入

```bash
cap add unbzip2-stream
```

```cp
import { decompress } from "unbzip2-stream";
```

## 核心导出 API

- `export fn decompress(allocator: std.mem.Allocator, compressed: &[]u8): []u8 ! Bzip2Error;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`unbzip2-stream@1.4.3`)，许可证：MIT
