[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/rustybuzz

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

rustybuzz native Rust HarfBuzz-compatible OpenType text shaping engine C-ABI bindings for CP

## 安装与导入

```bash
cap add @cap/rustybuzz
```

```cp
import { version } from "@cap/rustybuzz";
```

## 核心导出 API

- `export error RustybuzzError { ShapeFailed, OutOfMemory }`
- `export class ShapeMetrics`
- `export fn version(): &[]u8;`
- `export fn shapeTsv(alloc: std.mem.Allocator, font_data: &[]u8, face_index: u32, text: &[]u8): ![]u8;`
- `export fn measure(font_data: &[]u8, face_index: u32, text: &[]u8): !ShapeMetrics;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`rustybuzz@0.20.1`)（https://github.com/harfbuzz/rustybuzz），许可证：MIT
