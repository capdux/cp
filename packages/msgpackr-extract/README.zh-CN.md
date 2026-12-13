[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# msgpackr-extract

> 版本：`3.0.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast native MessagePack string block extractor and UTF-8/ASCII scanner (ported from npm/msgpackr-extract@3.0.7)

## 安装与导入

```bash
cap add msgpackr-extract
```

```cp
import { isAllAscii } from "msgpackr-extract";
```

## 核心导出 API

- `export class ExtractedStrings`
- `export class Extractor`
- `export fn isAllAscii(bytes: &[]u8): bool;`
- `export fn isValidUtf8(bytes: &[]u8): bool;`
- `export fn extractStrings(allocator: std.mem.Allocator, position: usize, size: usize, source: &[]u8): !ExtractedStrings;`
- `export fn packStrings(allocator: std.mem.Allocator, strings: &[]&[]u8): ![]u8;`
- `export fn isNativeAvailable(): bool;`
- `export fn extractStringViews(allocator: std.mem.Allocator, position: usize, size: usize, source: &[]u8): ![]&[]u8;`
- `export fn countPackedStrings(position: usize, size: usize, source: &[]u8): !usize;`
- `export fn utf16LengthOfUtf8(bytes: &[]u8): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`msgpackr-extract@3.0.7`)（https://github.com/kriszyp/msgpackr-extract），许可证：MIT
